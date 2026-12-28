// ---- land.inc: what sits on the terrain. No buildings: groves of trees, boulders, small military outposts (the mission targets)
// and tanks that patrol the slopes. Everything here is authored in final world units (the Gen builders divide by WK on flush).
static bool nearCourse(float x, float z);
static bool baseNear(float x, float z, float m); static bool roadNear(float x, float z, float m);   // airbase.inc
#include "airbase.inc"

struct LandStyle { int tree; uint32_t leaf, leaf2, trunk; float density, rock; uint32_t rockC; float treeMaxH; float snow = 0; float warm = .02f; };   // snow: how much snow sits on the upward faces of trees and rocks
static const LandStyle LSTYLE[9] = {
  {2, 0x566e32, 0x3f582a, 0x5a3f2a, 1.0f, .7f, 0x8a8480, 120},              // Highlands: broadleaf + pine
  {0, 0, 0, 0, 0, 1.0f, 0xb88a54, 0},                                         // Dune sea: no trees, sandstone boulders
  {1, 0x3e5a44, 0x2e4a3a, 0x4a3a30, .9f, .6f, 0x9aa8b6, 90, .85f},           // Frostbite: dark pines under snow
  {1, 0x3c5a42, 0x2e4a3c, 0x3a3028, .9f, .8f, 0x6a6e78, 110},                // Midnight: dark pines in moonlight
  {0, 0, 0, 0, 0, 1.2f, 0x2a2220, 0},                                         // Ash caldera: charred boulders
  {2, 0x7a7e34, 0x94742c, 0x5a3f2a, .9f, .6f, 0x8a7a70, 110, 0, .30f},      // Sunset valley: autumn woods
  {1, 0x44603a, 0x36523a, 0x4a3a30, .5f, 1.3f, 0x6a6e70, 90},                // Gauntlet: pines on the canyon floor
  {0, 0, 0, 0, 0, 1.3f, 0x8a5238, 0},                                         // Razor badlands: red rock
  {2, 0x587434, 0x44622e, 0x6a4a30, 1.0f, .5f, 0x8a8a84, 60},                // Archipelago: island broadleaf
};
static const uint32_t TREE_JIT = 0;

static bool landOk(float x, float z, float margin, float minUp) {
  float h = terrainH(x, z); if (h < gTP.wl + margin) return false;
  return terrainN(x, z).y > minUp;
}
#ifdef BR_DBG
static std::vector<V3> gDbgTrees;
#endif
static void landPlant(Gen& G, Rng& rnd, const LandStyle& L, float x, float z, int kind, float h, float w) {
  TInst T; T.pos = V3(x, gH(x, z) - .5f, z); T.yaw = rnd() * 6.283f; T.kind = (uint8_t)kind; T.var = (uint8_t)((int)(rnd() * TR_VAR) % TR_VAR); T.h = h; T.w = w; T.tint = .82f + rnd() * .34f; T.leafA = rgbV(L.leaf); T.leafB = rgbV(L.leaf2); T.snow = L.snow;
  if (kind != TR_PINE && L.snow <= 0 && rnd() < L.warm) { static const uint32_t WARM[3][2] = {{0x9a7a2c, 0x8a5a24}, {0xa08a34, 0x7a7a2c}, {0x8a4a24, 0x9a6a2a}}; int k = L.warm < .1f ? 1 : (int)(rnd() * 3) % 3; T.leafA = rgbV(WARM[k][0]); T.leafB = rgbV(WARM[k][1]); }   // turning leaves
  G.trees.push_back(T);
}
static void landTree(Gen& G, Rng& rnd, const LandStyle& L, float x, float z, float sc) {
#ifdef BR_DBG
  gDbgTrees.push_back(V3(x, gH(x, z), z));
#endif
  const bool pine = L.tree == 1 || (L.tree == 2 && gH(x, z) > 46.f + 24.f * rnd());   // broadleaf down low, pines on the slopes
  const float h = (pine ? 15 + rnd() * 13 : 12 + rnd() * 9) * sc; landPlant(G, rnd, L, x, z, pine ? TR_PINE : TR_BROAD, h, h * (pine ? .85f + rnd() * .3f : .92f + rnd() * .35f));
}
static void landBush(Gen& G, Rng& rnd, const LandStyle& L, float x, float z, float sc) { float h = sc * (3.2f + rnd() * 2.f); landPlant(G, rnd, L, x, z, TR_BUSH, h, h * (1.2f + rnd() * .5f)); }
static void rock(Gen& G, Rng& rnd, const LandStyle& L, float x, float z, float r) {
  floraBuild(); const float sy = .75f + rnd() * .6f; V3 s(r * 2.2f * (.8f + rnd() * .5f), r * 2.2f * sy, r * 2.2f * (.8f + rnd() * .5f)); uint8_t c[4]; terrainColor(gH(x, z) + 1, 1.f, 0, x, z, c);
  const int cell = G.cellId; G.setCell(100 + ((int)std::floor(x / 180.f) + 512) * 1024 + (int)std::floor(z / 180.f) + 512);   // perf: boulders are batched per 180 m square, so the ones behind you (and outside the shadow box) are skipped
  stampRock(G.batch(K_ROCK), (int)(rnd() * 2) & 1, r > 3.2f ? 1 : 0, V3(x, gH(x, z) - r * .30f, z), rnd() * 6.283f, s, V3(c[0] / 255.f, c[1] / 255.f, c[2] / 255.f), .35f + .6f * rnd()); G.setCell(cell);
  if (r > .30f) { Stone s_ = rockLast; s_.y = r; if (s_.top > gH(x, z)) G.stones.push_back(s_); }
}
// woods, meadows and boulders for the square [cx +- half, cz +- half]
static void landScenery(Gen& G, Rng& rnd, float cx, float cz, float half, int mapIdx, float density) {
  const LandStyle& L = LSTYLE[mapIdx]; G.setCell(0); auto clear = [&](float x, float z) { return std::hypot(x, z - 561) < 60 || std::hypot(x, z) < 60; };
  if (L.tree && L.density > 0) {   // a woodland map: trees stand close together where the noise says forest, thin out toward its edge, and leave open meadows between
    const int N = (int)(half * 2 / 13.f), s0 = 9100 + mapIdx; const float st = half * 2 / N;
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { float x = cx - half + (i + rnd()) * st, z = cz - half + (j + rnd()) * st, a = rnd(), q = rnd();
      float w = tfbm(x * .0052f + 40.f, z * .0052f + 12.f, 3, s0), p = tsm(.47f, .60f, w); float want = (p * .66f + .012f) * L.density * density; if (a > want) { if (a < want + .05f * tsm(.40f, .5f, w) && q < .8f) { float h = terrainH(x, z); if (h > gTP.wl + 2.f && h < L.treeMaxH && terrainN(x, z).y > .8f && !baseNear(x, z, 8.f) && !clear(x, z)) landBush(G, rnd, L, x, z, .7f + rnd() * .7f); } continue; }
      float h = terrainH(x, z); if (h < gTP.wl + 3.f || h > L.treeMaxH + (q - .5f) * 40.f || clear(x, z) || baseNear(x, z, 16.f) || roadNear(x, z, 7.f) || terrainN(x, z).y < .80f) continue; landTree(G, rnd, L, x, z, (.72f + .75f * q * q) * (.8f + .3f * p)); }
  }
  int rocks = (int)std::lround((7 + rnd() * 8) * L.rock * density);
  for (int i = 0; i < rocks; i++) {
    float x = cx + (rnd() * 2 - 1) * half, z = cz + (rnd() * 2 - 1) * half; if (terrainH(x, z) < gTP.wl + .5f || baseNear(x, z, 12.f) || roadNear(x, z, 9.f)) continue;
    float r = 1.4f + rnd() * rnd() * rnd() * 11; rock(G, rnd, L, x, z, r);
    int peb = 2 + (int)(rnd() * 5.f); for (int q = 0; q < peb; q++) { float a = rnd() * 6.283f, d = r * (1.0f + rnd() * 1.6f) + 1.f, px = x + std::cos(a) * d, pz = z + std::sin(a) * d; if (terrainH(px, pz) > gTP.wl + .5f) rock(G, rnd, L, px, pz, r * (.12f + rnd() * .3f)); }
  }
}

// perf: about half of the woods' trees are taken out again, the way a forester would: where crowns stand closest together, one of the neighbours goes. The spacing follows
// a slow noise, so some groves stay close and others open into clearings; lone trees always stay, and those near water, roads, the airbase and outposts stand closer.
// Works on the finished list and draws nothing from the level's random numbers, so targets, boulders and enemies are placed exactly as before.
static const float TREE_GAP = 1.f;
static void landThin(std::vector<TInst>& T) {
  if (T.size() < 2) return; const float CELL_ = 24.f; const uint32_t sd = 7700u + (uint32_t)SAVE.map; struct Ord { float key, gap; int i; }; std::vector<Ord> o; o.reserve(T.size());
  for (int i = 0; i < (int)T.size(); i++) { const TInst& t = T[i]; const float x = t.pos.x, z = t.pos.z; const bool edge = t.pos.y < gTP.wl + 7.f || roadNear(x, z, 22.f) || baseNear(x, z, 45.f);
    const float open = tsm(.40f, .66f, tnoise(x * .0085f + 7.f, z * .0085f - 3.f, sd)), h = (thash((int)std::floor(x * 8), (int)std::floor(z * 8), sd) & 0xffff) / 65535.f;
    const float gap = std::min(CELL_, (t.kind == TR_BUSH ? 9.f : 13.5f + 9.f * open) * TREE_GAP * (edge ? .72f : 1.f)); o.push_back({(edge ? 1.f : 0.f) + h * .8f + t.h * .012f, gap, i}); }
  std::sort(o.begin(), o.end(), [](const Ord& a, const Ord& b) { return a.key != b.key ? a.key > b.key : a.i < b.i; });
  std::map<int64_t, std::vector<int>> grid; std::vector<char> keep(T.size(), 0); auto cell = [&](float v) { return (int64_t)std::floor(v / CELL_) + 100000; };
  for (const Ord& q : o) { const V3 p = T[q.i].pos; const int64_t cx = cell(p.x), cz = cell(p.z); bool ok = true;
    for (int64_t j = cz - 1; ok && j <= cz + 1; j++) for (int64_t i = cx - 1; ok && i <= cx + 1; i++) { auto it = grid.find(i << 24 | j); if (it == grid.end()) continue; for (int k : it->second) { const float dx = T[k].pos.x - p.x, dz = T[k].pos.z - p.z; if (dx * dx + dz * dz < q.gap * q.gap) { ok = false; break; } } }
    if (ok) { keep[q.i] = 1; grid[cx << 24 | cz].push_back(q.i); } }
  size_t w = 0; for (size_t i = 0; i < T.size(); i++) if (keep[i]) T[w++] = T[i]; T.resize(w);
}

// ---------- outposts: the mission targets (hp 2). Meshes are vertex-coloured and authored around the origin, base at y = 0.
static void padBox(VC& v, float w, float d, uint32_t c) { v.box(w, 6.f, d, 0, -2.75f, 0, c); v.box(w * .96f, .1f, .5f, 0, .27f, 0, 0x4a4c4a).box(.5f, .1f, d * .96f, 0, .27f, 0, 0x4a4c4a); }   // sunk foundation so the site sits on a slope
static std::vector<Vert> outpostMesh(Rng& rnd, int kind, Dim& dm) {
  VC v(nullptr, rnd, true);
  if (kind == 0) {   // radar station
    padBox(v, 34, 34, 0x74787c); v.box(14, 8, 12, -6, 4.f, 4, 0x9aa0a4, .05f).box(15, 1.2f, 13, -6, 8.4f, 4, 0x5a5f64).box(6, 5, 6, 9, 2.5f, -8, 0x6a7a58, .05f);
    v.cyl(1.7f, 2.4f, 30, 8, 8, 15, 4, 0xaeb4b8).cyl(10, 1.2f, 4.5f, 14, 8, 31, 4, 0xe6eaec, -.9f, 0).cyl(.5f, .5f, 8, 4, 8, 36, 7.5f, 0xd9402e);
    v.box(1.2f, 1.2f, 1.2f, 8, 30, 4, 0xd9402e); dm = {34, 34, 38};
  } else if (kind == 1) {   // fuel depot
    padBox(v, 46, 34, 0x6c7074); static const uint32_t TC[3] = {0xe8e4d8, 0xd8d4c4, 0xc9d2d6};
    for (int i = 0; i < 3; i++) { v.cyl(9, 9, 11, 12, -14 + i * 14.f, 6.5f, -4, TC[i]).cyl(9.4f, 9.4f, 1.2f, 12, -14 + i * 14.f, 12.4f, -4, 0x8a8f94); v.box(1, 5, 1, -14 + i * 14.f + 5, 15, -4, 0x4a4f55); }
    v.box(40, 1.4f, 1.4f, 0, 3.4f, 9, 0xb0302a).box(12, 5, 8, 14, 2.5f, 12, 0x5a6a50, .05f).cyl(3.2f, 3.2f, 7, 8, -16, 3.5f, 12, 0xd9782e); dm = {46, 34, 18};
  } else if (kind == 2) {   // command bunker
    padBox(v, 38, 28, 0x6f6a60); v.box(28, 8, 18, 0, 4, 0, 0x8a8478, .05f).box(30, 1.6f, 20, 0, 8.6f, 0, 0x5c5a52).box(10, 4, 8, -4, 11.2f, -2, 0x7a766c);
    v.cyl(.45f, .45f, 18, 4, 9, 18, -6, 0xaeb4b8).box(1.2f, 5, 1.2f, 9, 28, -6, 0xd9402e); for (int i = 0; i < 6; i++) v.box(5, 2, 2.4f, -14 + i * 5.6f, 1.2f, 12, 0xb0a078, .1f);
    v.box(8, 5, 5, 16, 2.5f, -12, 0x4a5a42, .05f); dm = {38, 28, 24};
  } else {   // comms tower with generator hut
    padBox(v, 30, 30, 0x74787c); v.box(12, 6, 10, 8, 3, 8, 0x8a8f90, .05f).box(13, 1, 11, 8, 6.4f, 8, 0x4a4f55);
    for (int i = 0; i < 4; i++) { float a = i * 1.5708f + .785f; v.cyl(.5f, .9f, 46, 4, std::cos(a) * 3.2f, 23, std::sin(a) * 3.2f, 0xc4c8cc); }
    v.box(9, .8f, 9, 0, 14, 0, 0xd9402e).box(8, .8f, 8, 0, 30, 0, 0xe8e8e8).box(7, .8f, 7, 0, 44, 0, 0xd9402e).cyl(.35f, .35f, 10, 4, 0, 51, 0, 0xaeb4b8).cyl(2.2f, 2.2f, 4, 8, -9, 2, -8, 0xd9782e); dm = {30, 30, 52};
  }
  return v.local;
}
static Target* outpost(Gen& G, Rng& rnd, float x, float z, int kind, bool mission) {
  Dim dm; std::vector<Vert> m = outpostMesh(rnd, kind, dm); static const char* NM[4] = {"Radar", "Fuel depot", "Bunker", "Comms tower"};
  float gy = gH(x, z), ry = std::floor(rnd() * 4) * 1.5708f;
  Target* t = propTarget(G, rnd, m, x, z, ry, dm, 2, NM[kind], mission, mission, 0);
  t->gy = gy; t->b.y0 = gy / WK; t->b.y1 = (gy + dm.h) / WK; t->center = V3(x / WK, (gy + dm.h * .55f) / WK, z / WK); return t;
}
// a tent camp for the Camp strike mode: three small targets close together, 'house' scoring
static std::vector<Vert> tentMesh(Rng& rnd, Dim& dm) {
  VC v(nullptr, rnd, true); static const uint32_t TC[4] = {0x6a7a4a, 0x8a7a5a, 0x5a6a52, 0x9a8a68};
  v.box(16, 8, 16, 0, -2.f, 0, 0x6a6458); uint32_t c = TC[(int)(rnd() * 4)];
  v.cyl(0.f, 10.5f, 8.5f, 4, 0, 6.2f, 0, c, 0, 0, 1, 1).box(2.6f, 3.6f, .6f, 0, 2.2f, 7.6f, 0x2a2824).box(3, 2, 3, 9, 1.2f, 5, 0x8a6a3a).box(2.4f, 1.6f, 2.4f, 10.5f, 1.0f, 1.f, 0x4a5a42);
  dm = {17, 17, 11}; return v.local;
}
static void camp(Gen& G, Rng& rnd, float x, float z) {
  for (int i = 0; i < 3; i++) {
    float a = rnd() * 6.283f, r = 14 + rnd() * 22, px = x + std::cos(a) * r, pz = z + std::sin(a) * r; if (terrainH(px, pz) < gTP.wl + 3.f) continue;
    Dim dm; std::vector<Vert> m = tentMesh(rnd, dm); float gy = gH(px, pz);
    Target* t = propTarget(G, rnd, m, px, pz, rnd() * 6.283f, dm, 3, "Camp", true, false, 0);
    t->house = true; t->gy = gy; t->b.y0 = gy / WK; t->b.y1 = (gy + dm.h) / WK; t->center = V3(px / WK, (gy + dm.h * .55f) / WK, pz / WK);
  }
}

// ---------- placement
struct LandSpots { std::vector<V3> v; bool far(float x, float z, float d) const { for (const V3& p : v) if (std::hypot(p.x - x, p.z - z) < d) return false; return true; } };
// a gently sloping dry spot: all four footprint corners within 5 units of the centre height
static bool landSpot(Rng& rnd, LandSpots& S_, float x0, float x1, float z0, float z1, float sep, float& ox, float& oz, bool course) {
  for (int tr = 0; tr < 240; tr++) {
    float x = x0 + rnd() * (x1 - x0), z = z0 + rnd() * (z1 - z0);
    if (std::hypot(x, z - 561) < 190 || std::hypot(x, z) < 150 || baseNear(x, z, 34.f)) continue;
    if (!S_.far(x, z, sep) || (course && nearCourse(x, z))) continue;
    float h = terrainH(x, z); if (h < gTP.wl + 4.f) continue;
    float mn = h, mx = h; for (int k = 0; k < 4; k++) { float hh = terrainH(x + ((k & 1) ? 18 : -18), z + ((k & 2) ? 18 : -18)); mn = std::min(mn, hh); mx = std::max(mx, hh); }
    if (mx - mn > (tr < 80 ? 5.f : tr < 160 ? 9.f : 13.f) || mn < gTP.wl + 1.5f) continue;
    ox = x; oz = z; S_.v.push_back(V3(x, 0, z)); return true;
  }
  return false;
}
// tanks patrol a straight lane that is cut short where it meets water or a steep slope
static bool landTank(Gen& G, Rng& rnd, float x, float z) {
  bool axisX = rnd() < .5f; auto ok = [&](float s) { float px = axisX ? x + s : x, pz = axisX ? z : z + s; return landOk(px, pz, 2.5f, .84f); };
  float lo = 0, hi = 0; for (float s = 8; s <= 190; s += 8) { if (!ok(s)) break; hi = s; } for (float s = 8; s <= 190; s += 8) { if (!ok(-s)) break; lo = s; }
  if (hi + lo < 56) return false;
  float a = axisX ? x : z, lane = axisX ? z : x; G.tank(lane / WK, (a - lo) / WK, (a + hi) / WK, axisX); return true;
}

static void buildLandCampaign(Gen& G, Rng& rnd, int level) {
  int mi = SAVE.map; terrainSetMap(mi);   // waits for the background thread: from here to the end of the build nothing else reads the terrain
  const float X = 300 * WK, Z = 330 * WK; LandSpots sp; float x, z;
  int nT = std::min(7, 3 + level), nK = std::min(5, 1 + (level + 1) / 2);
  for (int i = 0; i < nT; i++) if (landSpot(rnd, sp, -X * .92f, X * .92f, -Z * .92f, Z * .5f, 150, x, z, false)) { int k = (int)(rnd() * 4); gPads.push_back({x, z, 24, std::max(terrainH(x, z), gTP.wl + 3.f)}); outpost(G, rnd, x, z, k, true); }
  for (int i = 0; i < 5; i++) if (landSpot(rnd, sp, -X, X, -Z, Z, 120, x, z, false)) { int k = (int)(rnd() * 4); gPads.push_back({x, z, 24, std::max(terrainH(x, z), gTP.wl + 3.f)}); outpost(G, rnd, x, z, k, false); }   // decorative outposts: no objective
  for (int i = 0; i < nK; i++) { for (int tr = 0; tr < 14; tr++) { LandSpots one; if (landSpot(rnd, one, -X * .9f, X * .9f, -Z * .9f, Z * .5f, 0, x, z, false) && sp.far(x, z, 70) && landTank(G, rnd, x, z)) { sp.v.push_back(V3(x, 0, z)); break; } } }
  { std::vector<V3> e; for (const Pad& p : gPads) e.push_back(V3(p.x, 0, p.z)); std::sort(e.begin(), e.end(), [](const V3& a, const V3& b) { return std::hypot(a.x - gBase.x, a.z - gBase.z) < std::hypot(b.x - gBase.x, b.z - gBase.z); }); if (e.size() > 6) e.resize(6); buildRoads(e); }
  buildBase(G, rnd); terrMapDirty = true;
  for (int cj = -3; cj <= 3; cj++) for (int ci = -2; ci <= 2; ci++) landScenery(G, rnd, ci * CSIZE * .72f, cj * CSIZE * .72f, CSIZE * .36f, mi, 1.f);
  landThin(G.trees);
}
static void landChunk(Gen& G, Rng& rnd, int ci, int cj, int mode) {
  float ox = ci * CSIZE, oz = cj * CSIZE; float half = CSIZE * .5f; LandSpots sp; float x, z;
  if (gBase.on && std::fabs(gBase.x - ox) <= half && std::fabs(gBase.z - oz) <= half) buildBase(G, rnd);
  for (const Pad& p : gPads) if (p.x >= ox - half && p.x < ox + half && p.z >= oz - half && p.z < oz + half) outpost(G, rnd, p.x, p.z, (int)(rnd() * 4), false);
  landScenery(G, rnd, ox, oz, half, SAVE.map, 1.f); landThin(G.trees);
  int nOut = mode == MD_ENDLESS ? 2 : mode == MD_FREE ? 1 : 0;
  for (int i = 0; i < nOut; i++) if (landSpot(rnd, sp, ox - half * .85f, ox + half * .85f, oz - half * .85f, oz + half * .85f, 160, x, z, true)) outpost(G, rnd, x, z, (int)(rnd() * 4), mode == MD_ENDLESS);
  if (mode == MD_HOUSES) { int n = 2 + (int)(rnd() * 3); for (int i = 0; i < n; i++) if (landSpot(rnd, sp, ox - half * .85f, ox + half * .85f, oz - half * .85f, oz + half * .85f, 110, x, z, true)) camp(G, rnd, x, z); }
  if (mode != MD_HOUSES && mode != MD_CAMPAIGN && rnd() < (mode == MD_RACE ? .35f : .55f)) { for (int tr = 0; tr < 8; tr++) if (landSpot(rnd, sp, ox - half * .8f, ox + half * .8f, oz - half * .8f, oz + half * .8f, 90, x, z, true) && landTank(G, rnd, x, z)) break; }
}

static void landInfinite() {   // free flight: the airbase and three outposts at the ends of its roads; beyond them the wild goes on for ever
  Rng rnd(515 + SAVE.map * 7); LandSpots sp; float x, z; bgWait(); gPads.clear(); std::vector<V3> e;
  for (int i = 0; i < 3; i++) if (landSpot(rnd, sp, -520, 520, -480, 700, 260, x, z, false)) { gPads.push_back({x, z, 24, std::max(terrainH(x, z), gTP.wl + 3.f)}); e.push_back(V3(x, 0, z)); }
  buildRoads(e); terrMapDirty = true;
}
