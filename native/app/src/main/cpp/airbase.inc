// ---- airbase.inc: what people built on this land, and only a little of it: one airbase with a runway, and gravel roads from it to the outposts.
// The ground under the base and the outposts is levelled in terrainH itself; runway, aprons and roads are painted by the ground shader (uniforms and a distance map), so they fit the terrain at any distance.
// ---------- finding a place for the base: a long flat dry strip not far ahead of the start. Same place every time for a map.
static void baseFind(int mi) {
  static bool have[9] = {false}; static AirBase cache[9]; if (have[mi]) { gBase = cache[mi]; return; }
  gBase = AirBase(); AirBase best; float bc = 1e9f;
  for (int cx = -5; cx <= 5; cx++) for (int cz = -3; cz <= 5; cz++) for (int ax = 0; ax < 4; ax++) {
    if (mi == 0 && (cx != -4 || cz != -3 || ax != 0)) continue;   // Golden Highlands: the airfield keeps its place on the hillside (the rounder land has a flatter spot on top of the mountain across)
    AirBase b; b.x = cx * 70.f; b.z = 300 + cz * 66.f; b.dx = (ax & 1) ? 1.f : 0.f; b.dz = (ax & 1) ? 0.f : 1.f; b.side = (ax & 2) ? 1.f : -1.f; float s = 0, s2 = 0, wet = 0, mx = -1e9f, mn = 1e9f; int n = 0; bool ok = true;
    for (int i = -4; i <= 4 && ok; i++) for (int j = -1; j <= 3; j++) { float u = i * AB_HL / 4.f, v = j * 34.f, x = b.wx(u, v), z = b.wz(u, v); if (std::hypot(x, z - 440) < 56 || std::hypot(x, z) < 90 || std::fabs(x) > 520 || std::fabs(z) > 600) { ok = false; break; } float h = terrainH(x, z); s += std::max(h, gTP.wl - 4.f); s2 += std::max(h, gTP.wl - 4.f) * std::max(h, gTP.wl - 4.f); mx = std::max(mx, h); mn = std::min(mn, h); if (h < gTP.wl + 1) wet++; n++; }
    if (!ok) continue; float m = s / n, var = std::sqrt(std::max(0.f, s2 / n - m * m)), c = var * 3.f + (mx - mn) * .5f + wet * 3.2f + std::hypot(b.x, b.z - 420) * .02f; if (c < bc) { bc = c; best = b; best.h = std::max(m, gTP.wl + 3.5f); }
  }
  best.on = bc < 1e8f; cache[mi] = best; have[mi] = true; gBase = best;
}
static bool baseNear(float x, float z, float m) { if (gBase.on) { float u, v; gBase.local(x, z, u, v); if (std::fabs(u) < AB_HL + 30 + m && v > -26 - m && v < AB_APR + 14 + m) return true; } for (const Pad& p : gPads) if (std::hypot(x - p.x, z - p.z) < p.r + m * .4f) return true; return false; }
// ---------- roads: cheapest paths over a coarse grid (steep ground is expensive, water nearly forbidden, an existing road cheap), smoothed, then drawn into a distance map
static const int RD_N = 512; static const float RD_X0 = -700.f, RD_Z0 = -640.f, RD_S = 1400.f, RD_R = 14.f;   // map: 512 texels over 1.4 km, stores the distance to the nearest road up to 14 m
static float gRdX = RD_X0, gRdZ = RD_Z0; static const std::vector<uint8_t>* gRoadPx = nullptr;   // where the map lies; ready-made pixels for it (open world)
static bool roadDirty = true; static void roadsReset() { gRdX = RD_X0; gRdZ = RD_Z0; if (gRoadPx) { gRoadPx = nullptr; roadDirty = true; } }
static std::vector<uint8_t> gRoadD; static GLuint tRoad = 0; static int roadEpoch = -1; static std::vector<V3> gRoadEnds;
static bool roadNear(float x, float z, float m) { if (gRoadD.empty()) return false; int i = (int)((x - RD_X0) / RD_S * RD_N), j = (int)((z - RD_Z0) / RD_S * RD_N); return i >= 0 && j >= 0 && i < RD_N && j < RD_N && gRoadD[j * RD_N + i] < (uint8_t)std::min(254.f, m / RD_R * 255.f); }
static void roadSeg(std::vector<uint8_t>& D, float X0, float Z0, V3 a, V3 b) { const float t = RD_S / RD_N; int x0 = (int)((std::min(a.x, b.x) - RD_R - X0) / t), x1 = (int)((std::max(a.x, b.x) + RD_R - X0) / t) + 1, z0 = (int)((std::min(a.z, b.z) - RD_R - Z0) / t), z1 = (int)((std::max(a.z, b.z) + RD_R - Z0) / t) + 1; float dx = b.x - a.x, dz = b.z - a.z, l2 = std::max(1e-4f, dx * dx + dz * dz);
  for (int j = std::max(0, z0); j <= std::min(RD_N - 1, z1); j++) for (int i = std::max(0, x0); i <= std::min(RD_N - 1, x1); i++) { float x = X0 + (i + .5f) * t, z = Z0 + (j + .5f) * t, k = clampf(((x - a.x) * dx + (z - a.z) * dz) / l2, 0, 1), d = std::hypot(a.x + dx * k - x, a.z + dz * k - z) / RD_R; uint8_t v = (uint8_t)(255 * std::min(1.f, d)); uint8_t& o = D[j * RD_N + i]; o = std::min(o, v); } }
static void roadsInto(std::vector<uint8_t>& gRoadD, const AirBase& gBase, float RD_X0, float RD_Z0, float wl, const std::vector<V3>& ends, const std::function<float(float, float)>& terrainH) {   // may run on a background thread
  gRoadD.assign(RD_N * RD_N, 255); if (!gBase.on || ends.empty()) return; const int G = 54; const float C = RD_S / G; std::vector<float> H(G * G), cost(G * G); std::vector<int> from(G * G); std::vector<uint8_t> isRoad(G * G, 0);
  for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) H[j * G + i] = terrainH(RD_X0 + (i + .5f) * C, RD_Z0 + (j + .5f) * C); auto cell = [&](float x, float z) { int i = std::max(0, std::min(G - 1, (int)((x - RD_X0) / C))), j = std::max(0, std::min(G - 1, (int)((z - RD_Z0) / C))); return j * G + i; };
  V3 gate(gBase.wx(-30, AB_APR + 4), 0, gBase.wz(-30, AB_APR + 4)), gate2(gBase.wx(-30, AB_APR + 40), 0, gBase.wz(-30, AB_APR + 40)); int src = cell(gate2.x, gate2.z);
  for (const V3& e : ends) { int dst = cell(e.x, e.z); std::fill(cost.begin(), cost.end(), 1e9f); std::vector<std::pair<float, int>> q; cost[src] = 0; from[src] = -1; q.push_back({0, src}); auto cmp = [](const std::pair<float, int>& a, const std::pair<float, int>& b) { return a.first > b.first; };
    while (!q.empty()) { std::pop_heap(q.begin(), q.end(), cmp); auto t = q.back(); q.pop_back(); if (t.first > cost[t.second] + 1e-3f) continue; if (t.second == dst) break; int i = t.second % G, j = t.second / G;
      for (int k = 0; k < 8; k++) { static const int DI[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DJ[8] = {0, 0, 1, -1, 1, -1, 1, -1}; int a = i + DI[k], b = j + DJ[k]; if (a < 1 || b < 1 || a >= G - 1 || b >= G - 1) continue; int c = b * G + a; float L = k < 4 ? 1.f : 1.414f, sl = std::fabs(H[c] - H[t.second]) / (C * L), w = L * (1 + 26 * sl * sl + 5 * sl); if (H[c] < wl + 2.f) w += 60; if (isRoad[c]) w *= .3f; float x = RD_X0 + (a + .5f) * C, z = RD_Z0 + (b + .5f) * C, u, v; gBase.local(x, z, u, v); if (std::fabs(u) < AB_HL + 24 && v > -40 && v < AB_APR + 8) w += 40;
        if (cost[t.second] + w < cost[c]) { cost[c] = cost[t.second] + w; from[c] = t.second; q.push_back({cost[c], c}); std::push_heap(q.begin(), q.end(), cmp); } } }
    { bool steep = false; for (int c = dst; c >= 0 && from[c] >= 0; c = from[c]) steep |= std::fabs(H[c] - H[from[c]]) > C * .62f; if (steep) continue; }
    if (cost[dst] > 75.f) continue;   // only reachable over a cliff or through water: this outpost is supplied by air
    std::vector<V3> P; P.push_back(e); for (int c = dst; c >= 0; c = from[c]) { isRoad[c] = 1; float jx = (pfHash(c % G, c / G, 5) - .5f) * C * .5f, jz = (pfHash(c % G, c / G, 6) - .5f) * C * .5f; if (c != dst) P.push_back(V3(RD_X0 + (c % G + .5f) * C + jx, 0, RD_Z0 + (c / G + .5f) * C + jz)); } P.push_back(gate2); P.push_back(gate);
    for (int s = 0; s < 3; s++) { std::vector<V3> Q; Q.push_back(P[0]); for (size_t i = 0; i + 1 < P.size(); i++) { Q.push_back(P[i] * .75f + P[i + 1] * .25f); Q.push_back(P[i] * .25f + P[i + 1] * .75f); } Q.push_back(P.back()); P.swap(Q); }
    for (size_t i = 0; i + 1 < P.size(); i++) roadSeg(gRoadD, RD_X0, RD_Z0, P[i], P[i + 1]); }
}
static void buildRoads(const std::vector<V3>& ends) { roadDirty = true; roadsInto(gRoadD, gBase, RD_X0, RD_Z0, gTP.wl, ends, [](float x, float z) { return terrainH(x, z); }); }
static const int GB_N = 64; static uint8_t gBuiltCell[GB_N * GB_N]; static bool gBuiltAny = false;   // 22 m squares with a road in them
static int gBuilt(float x, float z, float hx) {   // 2: runway or apron in this square, 1: a road, 0: neither (terrain.inc)
  if (gBase.on) { float u, v; gBase.local(x, z, u, v); const float e = hx * (std::fabs(gBase.dx) + std::fabs(gBase.dz)); if (std::fabs(u) < AB_HL + 30 + e && v > -40 - e && v < AB_APR + 20 + e) return 2; }
  if (!gBuiltAny) return 0; const float C = RD_S / GB_N; const int i0 = std::max(0, (int)std::floor((x - hx - gRdX) / C)), i1 = std::min(GB_N - 1, (int)std::floor((x + hx - gRdX) / C)), j0 = std::max(0, (int)std::floor((z - hx - gRdZ) / C)), j1 = std::min(GB_N - 1, (int)std::floor((z + hx - gRdZ) / C));
  for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) if (gBuiltCell[j * GB_N + i]) return 1; return 0;
}
static void roadPrepare() {   // before the land is drawn: the distance map goes to the GPU when it changed
  if (roadEpoch != glEpoch) { tRoad = 0; roadEpoch = glEpoch; roadDirty = true; } if (!roadDirty) return; roadDirty = false; std::vector<uint8_t> px((size_t)RD_N * RD_N * 4, 255); std::memset(gBuiltCell, 0, sizeof gBuiltCell);
  const std::vector<uint8_t>* src = gRoadPx; gBuiltAny = src || !gRoadD.empty(); if (src) px = *src;   // the open world brings its roads ready made
  if (gBuiltAny) for (int i = 0; i < RD_N * RD_N; i++) { if (!src) px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = gRoadD[i]; if (px[i * 4] < 180) for (int e = 0; e < 4; e++) { const int x = std::max(0, std::min(RD_N - 1, i % RD_N + (e & 1 ? 1 : -1))), z = std::max(0, std::min(RD_N - 1, i / RD_N + (e & 2 ? 1 : -1))); gBuiltCell[z * GB_N / RD_N * GB_N + x * GB_N / RD_N] = 1; } }
  freeTex(tRoad); tRoad = makeTex(RD_N, RD_N, px.data(), false, false, true);
}
static void roadUniforms(int v) {   // v: the ground shader that is bound
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tRoad); GLuint p = progW[v]; glUniform1i(uLoc(p, "u_road"), 0); glUniform4f(uLoc(p, "u_rwp"), gBase.x, gBase.z, gBase.dx, gBase.dz); glUniform4f(uLoc(p, "u_rws"), gBase.on ? AB_HL : -1e6f, AB_HW, AB_APR, gBase.side); glUniform2f(uLoc(p, "u_rdo"), gRdX, gRdZ);
}
// ---------- buildings and machines, in world units, base at y = 0
struct Bld { std::vector<Vert> v; float x, y, z, cs, sn; Bld(float X, float Y, float Z, float yaw) : x(X), y(Y), z(Z), cs(std::cos(yaw)), sn(std::sin(yaw)) {}
  void to(std::vector<Vert>& o) { const float k = 1.f / WK; for (Vert q : v) { float a = q.x, b = q.z, n = q.nx, m = q.nz; q.x = (x + a * cs + b * sn) * k; q.y = (y + q.y) * k; q.z = (z - a * sn + b * cs) * k; q.nx = n * cs + m * sn; q.nz = -n * sn + m * cs; o.push_back(q); } }
  void box(float w, float h, float d, float px, float py, float pz, uint32_t c) { emitCol(v, V3(px - w / 2, py, pz - d / 2), V3(px + w / 2, py + h, pz + d / 2), c); }
  void cyl(float r0, float r1, float h, float px, float py, float pz, uint32_t c, int seg = 14, float rx = 0, float rz = 0) { emitCyl(v, r0, r1, h, seg, c, true, mul(mTrans(px, py + (rx == 0 && rz == 0 ? h / 2 : 0), pz), mul(mRotZ(rz), mRotX(rx)))); } };
static void bHangar(Bld& b, bool open) {   // arched steel hangar, door toward +z
  const float W = 15, D = 17; const int N = 14; for (int i = 0; i < N; i++) { float a0 = PI_ * i / N, a1 = PI_ * (i + 1) / N; auto P = [&](float a, float z, float r) { return V3(-std::cos(a) * W * r, 2.2f + std::sin(a) * 10.5f * r, z); }; const uint32_t c = (i & 1) ? 0x7d8478 : 0x747b70; pushTri(b.v, P(a0, D, 1), P(a1, D, 1), P(a1, -D, 1), c); pushTri(b.v, P(a0, D, 1), P(a1, -D, 1), P(a0, -D, 1), c);
    V3 m0(0, 2.2f, -D), m1(0, 2.2f, D - .8f); pushTri(b.v, m0, P(a0, -D, 1), P(a1, -D, 1), 0x6a7066); if (!open) pushTri(b.v, m1, P(a1, D - .8f, .985f), P(a0, D - .8f, .985f), 0x5f665c); pushTri(b.v, P(a0, D, 1), P(a0, D, .93f), P(a1, D, .93f), 0x9aa092); pushTri(b.v, P(a0, D, 1), P(a1, D, .93f), P(a1, D, 1), 0x9aa092); if (open) { pushTri(b.v, P(a0, D, .97f), P(a1, -D, .97f), P(a1, D, .97f), 0x3a3d38); pushTri(b.v, P(a0, D, .97f), P(a0, -D, .97f), P(a1, -D, .97f), 0x3a3d38); } }
  b.box(.8f, 2.4f, D * 2, -W, 0, 0, 0x8a8f86); b.box(.8f, 2.4f, D * 2, W, 0, 0, 0x8a8f86); b.box(W * 2, 2.3f, .6f, 0, 0, -D, 0x6a7066); if (!open) for (int i = 0; i < 6; i++) b.box(4.4f, 9.2f - std::fabs(i - 2.5f) * 1.6f, .3f, -12.f + i * 4.8f, 0, D - .6f + (i & 1) * .3f, (i & 1) ? 0x666d63 : 0x707769); else { b.box(W * 2, .12f, D * 2, 0, 0, 0, 0x5c5e5a); b.box(5, 9.6f, .4f, -12.2f, 0, D + .4f, 0x707769); b.box(5, 9.6f, .4f, 12.2f, 0, D + .4f, 0x707769); }
  for (int i = 0; i < 3; i++) b.cyl(.9f, .9f, 1.6f, 0, 12.4f, -10.f + i * 10, 0x9a9e98, 10); b.box(1.6f, 1.1f, 1.6f, 0, 12.6f, D - 3, 0x55594f);
}
static void bTower(Bld& b) {
  b.box(13, 5, 11, 3, 0, 0, 0xa39f94); b.box(13.6f, .5f, 11.6f, 3, 5, 0, 0x5a5c5a); for (int i = 0; i < 4; i++) b.box(1.7f, 1.6f, .12f, -1.5f + i * 3.f, 1.9f, 5.52f, 0x20282e); b.box(1.6f, 2.5f, .14f, 7.8f, 0, 5.52f, 0x4a4438);
  b.box(6, 19, 6, -4, 0, 0, 0xb4b0a4); for (int i = 0; i < 3; i++) b.box(.9f, 2.2f, .12f, -4, 6 + i * 4.2f, 3.02f, 0x232b31); b.cyl(4.2f, 5.6f, 1.6f, -4, 19, 0, 0x8d8a80, 8); b.cyl(5.1f, 6.1f, 3.3f, -4, 20.6f, 0, 0x1c2a33, 8); for (int k = 0; k < 8; k++) { float a = k * PI_ / 4; Bld m(0, 0, 0, 0); (void)m; b.cyl(.13f, .13f, 3.5f, -4 + std::sin(a) * 5.6f, 20.6f, std::cos(a) * 5.6f, 0xc8c8c0, 6); } b.cyl(6.6f, 6.2f, .7f, -4, 23.9f, 0, 0xa8a59a, 8);
  b.cyl(5.8f, 5.8f, .14f, -4, 20.3f, 0, 0x6c6e6a, 8); b.cyl(.1f, .06f, 7, -4, 24.6f, 0, 0xd0d0c8, 6); b.cyl(.07f, .07f, 4, -6, 24.6f, 1, 0xd0d0c8, 6); b.box(3.2f, 1.1f, .3f, -2.2f, 26.4f, 0, 0xb8b8b0); b.cyl(.35f, .35f, .5f, -4, 31.4f, 0, 0xc83020, 8);
}
static void bTruck(Bld& b, int kind) {
  const uint32_t c = kind == 1 ? 0xb8a43a : 0x5a6048, g = 0x1f2a30, t = 0x161718; b.box(2.3f, .35f, 7.2f, 0, .75f, 0, 0x2a2c2a); b.box(2.3f, 1.0f, 1.6f, 0, 1.0f, 2.7f, c); b.box(2.2f, .85f, 1.35f, 0, 2.0f, 2.45f, c); b.box(2.05f, .6f, .08f, 0, 2.12f, 3.15f, g); b.box(2.26f, .5f, .8f, 0, 2.15f, 2.5f, g);
  if (kind == 1) b.cyl(1.1f, 1.1f, 4.6f, 0, 2.05f, -1.1f, 0xc9c6b4, 16, PI_ / 2); else { b.box(2.3f, .8f, 4.4f, 0, 1.1f, -1.2f, c); b.cyl(1.15f, 1.15f, 4.3f, 0, 1.9f, -1.2f, 0x6b6e54, 12, PI_ / 2); }
  for (int s = -1; s <= 1; s += 2) for (float z : {2.5f, -1.4f, -2.7f}) { b.cyl(.55f, .55f, .4f, s * 1.0f, .55f, z, t, 14, 0, PI_ / 2); b.cyl(.26f, .26f, .44f, s * 1.0f, .55f, z, 0x6a6c68, 8, 0, PI_ / 2); } b.box(.3f, .2f, .06f, -.8f, 1.3f, 3.53f, 0xe8e2c8); b.box(.3f, .2f, .06f, .8f, 1.3f, 3.53f, 0xe8e2c8);
}
static void bTank(Bld& b, float r, float h) { b.cyl(r + 1.2f, r + 1.2f, .3f, 0, 0, 0, 0x6e6c66, 24); b.cyl(r, r, h, 0, .3f, 0, 0xc4c2b8, 24); b.cyl(r * 1.01f, r * 1.01f, .25f, 0, h * .35f, 0, 0x9c9a90, 24); b.cyl(r * 1.01f, r * 1.01f, .25f, 0, h * .7f, 0, 0x9c9a90, 24); b.cyl(r, r * .25f, r * .22f, 0, h + .3f, 0, 0xb2b0a6, 24); for (int i = 0; i < 10; i++) { float a = i * .23f; b.box(1.1f, .12f, .4f, std::sin(a) * (r + .6f), .6f + i * h / 10.f, std::cos(a) * (r + .6f), 0x77796f); } b.cyl(.12f, .12f, h, r + .25f, .3f, 0, 0x8a8c84, 6); }
static void bMast(Bld& b, float h) { b.cyl(.35f, .18f, h, 0, 0, 0, 0x8e9290, 8); b.box(3.2f, .25f, .3f, 0, h, 0, 0x5a5e5c); for (int i = -1; i <= 1; i++) b.box(.8f, .6f, .35f, i * 1.1f, h + .2f, .1f, 0xe6e2cc); }
static Mesh parkA[2], parkR[2], parkLA[2], parkLR[2]; static int parkEpoch = -1;
static void parkedPlane(Gen& G, Rng& rnd, float x, float y, float z, float yaw);
static void buildBase(Gen& G, Rng& rnd) {
  if (!gBase.on) return; G.setCell(1); std::vector<Vert>& o = G.batch(K_VC); const AirBase& B = gBase; const float yr = B.dz > .5f ? 0.f : PI_ / 2, face = std::atan2(-B.rx(), -B.rz());   // face: from the apron toward the runway
  auto put = [&](float u, float v, float yaw, std::function<void(Bld&)> f, float w, float h, float d) { float X = B.wx(u, v), Z = B.wz(u, v); Bld b(X, B.h, Z, yaw); f(b); b.to(o); if (h > 0) { bool sw = std::fabs(std::sin(yaw)) > .7f; float hx = (sw ? d : w) / 2, hz = (sw ? w : d) / 2; obFinal(G, X - hx, X + hx, B.h, B.h + h, Z - hz, Z + hz); } };
  for (int i = 0; i < 3; i++) put(-120 + i * 40.f, AB_APR - 14, face, [&](Bld& b) { bHangar(b, i == 1); }, 30, 12.5f, 34);
  put(34, AB_APR - 12, face, [&](Bld& b) { bTower(b); }, 20, 24, 12); put(150, AB_APR - 8, 0, [&](Bld& b) { bTank(b, 6, 8); }, 12, 9, 12); put(133, AB_APR - 8, 0, [&](Bld& b) { bTank(b, 6, 8); }, 12, 9, 12);
  put(114, AB_APR - 12, face, [&](Bld& b) { b.box(16, 4.2f, 9, 0, 0, 0, 0x9a968a); b.box(16.8f, .5f, 9.8f, 0, 4.2f, 0, 0x585a56); for (int k = 0; k < 4; k++) b.box(1.8f, 1.5f, .12f, -5.6f + k * 3.7f, 1.5f, 4.52f, 0x20282e); b.box(2, 1.2f, 2, 4, 4.7f, 0, 0x8a8c86); b.box(1.6f, 1, 1.6f, -4, 4.7f, 1, 0x8a8c86); }, 17, 5, 10);
  put(70, AB_APR - 22, face + .3f, [](Bld& b) { bTruck(b, 0); }, 0, 0, 0); put(76, AB_APR - 21, face + .25f, [](Bld& b) { bTruck(b, 0); }, 0, 0, 0); put(6, 52, yr + .5f, [](Bld& b) { bTruck(b, 1); }, 0, 0, 0); put(138, 74, yr, [](Bld& b) { bTruck(b, 1); }, 0, 0, 0);
  for (int i = 0; i < 4; i++) put(-140 + i * 88.f, 34, face, [](Bld& b) { bMast(b, 15); }, 0, 0, 0); put(-168, 30, 0, [](Bld& b) { b.cyl(.14f, .1f, 8, 0, 0, 0, 0xd8d8d0, 8); b.cyl(.55f, .3f, 2.6f, 1.4f, 7.7f, 0, 0xd2642a, 10, 0, PI_ / 2); }, 0, 0, 0);
  for (int i = 0; i < 5; i++) { float v = 58, u = -58 + i * 27.f; if (i == 3) continue; parkedPlane(G, rnd, B.wx(u, v), B.h, B.wz(u, v), face + PI_ + (rnd() - .5f) * .1f); }
}
