// ---- land.inc: what sits on the terrain. No buildings: groves of trees, boulders, small military outposts (the mission targets)
// and tanks that patrol the slopes. Everything here is authored in final world units (the Gen builders divide by WK on flush).
static bool nearCourse(float x, float z);

struct LandStyle { int tree; uint32_t leaf, leaf2, trunk; float density, rock; uint32_t rockC; float treeMaxH; };
static const LandStyle LSTYLE[9] = {
  {2, 0x4f8f3a, 0x3d7a33, 0x5a3f2a, 1.0f, .7f, 0x8a8480, 120},     // Highlands: broadleaf + pine
  {0, 0, 0, 0, 0, 1.0f, 0xb88a54, 0},                                // Dune sea: no trees, sandstone boulders
  {1, 0xe9f1f8, 0xcfe0ee, 0x4a3a30, .8f, .6f, 0x9aa8b6, 90},         // Frostbite: snow-laden pines
  {1, 0x5b3fb0, 0x3f2f8a, 0x2a2048, .7f, .8f, 0x4a4468, 100},        // Midnight: violet pines
  {0, 0, 0, 0, 0, 1.2f, 0x2a2220, 0},                                // Ash caldera: charred boulders
  {2, 0x86b03c, 0xc8a238, 0x5a3f2a, .9f, .6f, 0x8a7a70, 110},        // Sunset valley: warm broadleaf
  {0, 0, 0, 0, 0, 1.3f, 0x3a4a52, 0},                                // Gauntlet: steel-blue rock
  {0, 0, 0, 0, 0, 1.3f, 0x5a2a3a, 0},                                // Razor badlands: crimson rock
  {2, 0x3fa04a, 0x58b84a, 0x6a4a30, 1.0f, .5f, 0x8a8a84, 60},       // Archipelago: island broadleaf
};
static const uint32_t TREE_JIT = 0;

static bool landOk(float x, float z, float margin, float minUp) {
  float h = terrainH(x, z); if (h < gTP.wl + margin) return false;
  return terrainN(x, z).y > minUp;
}
static void landTree(VC& b, Rng& rnd, const LandStyle& L, float x, float z, float sc) {
  float y0 = gH(x, z) - .6f; auto jit = [&](uint32_t c) { return c; };
  float h = (13 + rnd() * 9) * sc; uint32_t lc = rnd() < .5f ? L.leaf : L.leaf2; (void)jit;
  if (L.tree == 1) {   // pine: trunk + 3 stacked cones
    b.cyl(.9f * sc, 1.3f * sc, h * .35f, 5, x, y0 + h * .17f, z, L.trunk);
    for (int k = 0; k < 3; k++) { float r = (6.2f - k * 1.7f) * sc, ch = h * .42f; b.cyl(0.f, r, ch, 7, x, y0 + h * (.3f + k * .22f) + ch * .5f, z, lc, 0, 0, 1, 1); }
  } else {             // broadleaf: trunk + two squashed round crowns
    b.cyl(.8f * sc, 1.2f * sc, h * .5f, 5, x, y0 + h * .25f, z, L.trunk);
    float r = (5.2f + rnd() * 1.6f) * sc; b.cyl(r * .55f, r, h * .42f, 7, x, y0 + h * .62f, z, lc);
    b.cyl(0.f, r * .62f, h * .3f, 7, x + (rnd() - .5f) * 1.4f, y0 + h * .88f, z + (rnd() - .5f) * 1.4f, L.leaf2);
  }
}
static void rock(VC& b, Rng& rnd, uint32_t col, float x, float z, float r) {
  float y0 = gH(x, z); float sy = .55f + rnd() * .4f, ry = rnd() * 6.28f; uint32_t c = col;
  b.cyl(r * .45f, r, r * 1.1f * sy, 6, x, y0 + r * .3f * sy, z, c, (rnd() - .5f) * .3f, (rnd() - .5f) * .3f, 1.f, .8f + rnd() * .5f);
  if (rnd() < .6f) b.cyl(r * .3f, r * .62f, r * .8f * sy, 5, x + std::cos(ry) * r * .7f, y0 + r * .22f * sy, z + std::sin(ry) * r * .7f, c);
}
// groves and boulders for the square [cx +- half, cz +- half]
static void landScenery(Gen& G, Rng& rnd, float cx, float cz, float half, int mapIdx, float density) {
  const LandStyle& L = LSTYLE[mapIdx]; VC b(&G, rnd, false); G.setCell(0);
  if (L.tree && L.density > 0) {
    int groves = (int)std::lround((3 + rnd() * 3) * L.density * density);
    for (int g = 0; g < groves; g++) {
      float gx = cx + (rnd() * 2 - 1) * half * .92f, gz = cz + (rnd() * 2 - 1) * half * .92f, gr = 26 + rnd() * 34; int n = 7 + (int)(rnd() * 9);
      if (std::hypot(gx, gz - 561) < 150 || std::hypot(gx, gz) < 120) continue;
      for (int i = 0; i < n; i++) {
        float a = rnd() * 6.283f, rr = std::sqrt(rnd()) * gr, x = gx + std::cos(a) * rr, z = gz + std::sin(a) * rr;
        float h = terrainH(x, z); if (h < gTP.wl + 3.f || h > L.treeMaxH || terrainN(x, z).y < .84f) continue;
        landTree(b, rnd, L, x, z, .8f + rnd() * .6f);
      }
    }
  }
  int rocks = (int)std::lround((5 + rnd() * 6) * L.rock * density);
  for (int i = 0; i < rocks; i++) {
    float x = cx + (rnd() * 2 - 1) * half, z = cz + (rnd() * 2 - 1) * half; if (terrainH(x, z) < gTP.wl + 1.5f) continue;
    float r = 2.5f + rnd() * rnd() * 9; rock(b, rnd, L.rockC, x, z, r);
  }
}

// ---------- outposts: the mission targets (hp 2). Meshes are vertex-coloured and authored around the origin, base at y = 0.
static void padBox(VC& v, float w, float d, uint32_t c) { v.box(w, 16.f, d, 0, -6.f, 0, c); }   // sunk foundation so the site sits on a slope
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
    if (std::hypot(x, z - 561) < 190 || std::hypot(x, z) < 150) continue;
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
  int mi = SAVE.map; terrainSetMap(mi);
  const float X = 300 * WK, Z = 330 * WK; LandSpots sp; float x, z;
  int nT = std::min(7, 3 + level), nK = std::min(5, 1 + (level + 1) / 2);
  for (int i = 0; i < nT; i++) if (landSpot(rnd, sp, -X * .92f, X * .92f, -Z * .92f, Z * .5f, 150, x, z, false)) outpost(G, rnd, x, z, (int)(rnd() * 4), true);
  for (int i = 0; i < 5; i++) if (landSpot(rnd, sp, -X, X, -Z, Z, 120, x, z, false)) outpost(G, rnd, x, z, (int)(rnd() * 4), false);   // decorative outposts: no objective
  for (int i = 0; i < nK; i++) { for (int tr = 0; tr < 14; tr++) { LandSpots one; if (landSpot(rnd, one, -X * .9f, X * .9f, -Z * .9f, Z * .5f, 0, x, z, false) && sp.far(x, z, 70) && landTank(G, rnd, x, z)) { sp.v.push_back(V3(x, 0, z)); break; } } }
  for (int cj = -3; cj <= 3; cj++) for (int ci = -2; ci <= 2; ci++) landScenery(G, rnd, ci * CSIZE * .72f, cj * CSIZE * .72f, CSIZE * .36f, mi, 1.f);
}
static void landChunk(Gen& G, Rng& rnd, int ci, int cj, int mode) {
  float ox = ci * CSIZE, oz = cj * CSIZE; float half = CSIZE * .5f; LandSpots sp; float x, z;
  landScenery(G, rnd, ox, oz, half, SAVE.map, 1.f);
  int nOut = mode == MD_ENDLESS ? 2 : mode == MD_FREE ? 1 : 0;
  for (int i = 0; i < nOut; i++) if (landSpot(rnd, sp, ox - half * .85f, ox + half * .85f, oz - half * .85f, oz + half * .85f, 160, x, z, true)) outpost(G, rnd, x, z, (int)(rnd() * 4), mode == MD_ENDLESS);
  if (mode == MD_HOUSES) { int n = 2 + (int)(rnd() * 3); for (int i = 0; i < n; i++) if (landSpot(rnd, sp, ox - half * .85f, ox + half * .85f, oz - half * .85f, oz + half * .85f, 110, x, z, true)) camp(G, rnd, x, z); }
  if (mode != MD_HOUSES && mode != MD_CAMPAIGN && rnd() < (mode == MD_RACE ? .35f : .55f)) { for (int tr = 0; tr < 8; tr++) if (landSpot(rnd, sp, ox - half * .8f, ox + half * .8f, oz - half * .8f, oz + half * .8f, 90, x, z, true) && landTank(G, rnd, x, z)) break; }
}
