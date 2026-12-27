// ---- terrain.inc: procedural heightfield world (rolling land, slopes, mountains, lakes / sea) shared by every map.
// terrainH(x, z) is the single source of truth: rendering (4 clipmap levels), collisions, camera, enemies and tank placement all call it.
// Included from world.inc after the map table. Pure math first (testable), GL mesh code after.

static inline float tsm(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
static inline uint32_t thash(int x, int z, uint32_t s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u + s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static float tnoise(float x, float z, uint32_t s) {
  int ix = (int)std::floor(x), iz = (int)std::floor(z); float fx = x - ix, fz = z - iz; fx = fx * fx * (3 - 2 * fx); fz = fz * fz * (3 - 2 * fz);
  const float k = 1.f / 65535.f; float a = (thash(ix, iz, s) & 0xffff) * k, b = (thash(ix + 1, iz, s) & 0xffff) * k, c = (thash(ix, iz + 1, s) & 0xffff) * k, d = (thash(ix + 1, iz + 1, s) & 0xffff) * k;
  return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fz);
}
static float tfbm(float x, float z, int oct, uint32_t s) {   // 0..1, clusters around .5
  float a = .5f, sum = 0, nrm = 0;
  for (int i = 0; i < oct; i++) { sum += a * tnoise(x, z, s + i * 17u); nrm += a; x = x * 2.03f + 31.7f; z = z * 2.03f - 17.3f; a *= .5f; }
  return sum / nrm;
}
static float tridge(float x, float z, int oct, float pw, uint32_t s) {   // ridged multifractal, 0..1: sharp crests, gentler flanks
  float a = .5f, sum = 0, nrm = 0;
  for (int i = 0; i < oct; i++) { float n = 1.f - std::fabs(tnoise(x, z, s + i * 29u) * 2.f - 1.f); sum += a * std::pow(n, pw); nrm += a; x = x * 2.07f + 11.3f; z = z * 2.07f - 23.9f; a *= .5f; }
  return sum / nrm;
}

enum { TS_HILLS, TS_CANYON, TS_MESA, TS_SPIRE, TS_ISLES };
struct TP { uint32_t seed; float baseH, hillA, hillF, mtnA, mtnF, mtnTh, ridgeP, lakeTh, lakeDepth, wl; int style; float snowH, waterA; };
struct TPal { uint32_t shore, low, mid, rock, high, bed, deep, water; bool lava; };
// one terrain per map (same order as MAPS)
static const TP TERR[9] = {
  {11, 14, 14, .0042f, 190, .0021f, .52f, 2.0f, .44f, 30, 3, TS_HILLS, 150, .86f},     // Highlands: green hills, big mountains, blue lakes
  {23, 12, 9, .0035f, 125, .0022f, .54f, 1.6f, .40f, 22, 2, TS_MESA, 99999, .88f},     // Desert: dunes, stepped mesas, oasis lakes
  {37, 16, 12, .0040f, 215, .0020f, .48f, 2.2f, .45f, 26, 3, TS_HILLS, 40, .96f},      // Frozen: snow everywhere, ice lakes
  {53, 12, 13, .0045f, 180, .0022f, .50f, 2.0f, .45f, 28, 3, TS_HILLS, 130, .85f},     // Midnight: dark ridges, glowing lakes
  {71, 16, 10, .0040f, 200, .0020f, .50f, 2.6f, .46f, 30, 3, TS_SPIRE, 99999, 1.0f},   // Volcanic: black ash, lava lakes
  {89, 10, 16, .0038f, 150, .0019f, .58f, 1.8f, .50f, 34, 3, TS_HILLS, 130, .84f},     // Sunset valley: soft hills, wide lakes
  {97, 8, 6, .0050f, 215, .0021f, .50f, 2.0f, 0.f, 0, 2, TS_CANYON, 99999, .85f},      // Gauntlet: a winding canyon between high walls
  {113, 14, 12, .0045f, 170, .0028f, .50f, 3.0f, .42f, 24, 3, TS_SPIRE, 99999, .85f},  // Badlands: needles and cliffs
  {131, -16, 16, .0040f, 170, .0025f, .52f, 2.0f, 0.f, 0, 0, TS_ISLES, 120, .78f},     // Archipelago: islands in open sea
};
static const TPal TPAL[9] = {   // shore, low, mid, rock, high, bed, deep, water: colours measured by eye against photographs, nothing glows but the lava
  {0xc4b48a, 0x5a6a38, 0x6c7046, 0x7c7870, 0xf0f2f4, 0x5e6450, 0x1c3c4c, 0x2a5c78, false},
  {0xd8c294, 0xc49c66, 0xb27e4e, 0x96643f, 0xdcc294, 0xa08a62, 0x2a5e60, 0x2f7476, false},
  {0xdce8f0, 0xe6eef6, 0xcfdce8, 0x7a8490, 0xffffff, 0x9ab0c4, 0x4a6a8a, 0x9cc8ea, false},
  {0x74746e, 0x48523e, 0x525c4a, 0x5c5e62, 0xb2bac2, 0x2c3436, 0x101a22, 0x1c3440, false},
  {0x4c4440, 0x4a4340, 0x58493f, 0x322e2c, 0x7c6454, 0x3a2a24, 0xa02800, 0xff6a14, true},
  {0xc8b088, 0x687038, 0x8a7e4a, 0x82766a, 0xf4ede6, 0x6a6c4c, 0x22384a, 0x2e5870, false},
  {0x8e9288, 0x4c5a3c, 0x606a4c, 0x686c6e, 0xdce2e2, 0x3c4840, 0x163038, 0x2c5c66, false},
  {0xbc966c, 0x9c6442, 0xae744c, 0x8c4e38, 0xdab08c, 0x6e4a38, 0x24403e, 0x3a7070, false},
  {0xe2d4aa, 0x5c7440, 0x747e50, 0x86847c, 0xf0f2f0, 0xc8ba88, 0x0e4470, 0x1c72a0, false},
};
static TP gTP = TERR[0]; static TPal gTPal = TPAL[0];
static float terrTime = 0;   // seconds, copied from the game clock each frame (State is declared after this file)
static bool terrIce = false;   // frozen lakes (Frostbite)
static bool terrMapDirty = true;   // set when the map changes: terrainUpdate then rebuilds every level
// levelled ground: one airbase per map (runway along (dx, dz), aprons on one side) and small pads under the outposts. Part of the height function, so everything stands and lands on it.
static const float AB_HL = 185.f, AB_HW = 13.f, AB_APR = 104.f;   // runway half length and half width, depth of the apron side
struct AirBase { bool on = false; float x = 0, z = 0, dx = 0, dz = 1, side = 1, h = 0;   // the across axis points from the runway toward the hangars
  float rx() const { return dz * side; } float rz() const { return -dx * side; } float wx(float u, float v) const { return x + dx * u + rx() * v; } float wz(float u, float v) const { return z + dz * u + rz() * v; }
  void local(float X, float Z, float& u, float& v) const { float a = X - x, b = Z - z; u = a * dx + b * dz; v = a * rx() + b * rz(); } };
static AirBase gBase; struct Pad { float x, z, r, h; }; static std::vector<Pad> gPads;
static void baseFind(int mi); static void roadsReset();   // airbase.inc
static V3 tmixv(V3 a, V3 b, float t) { return a * (1 - t) + b * t; }
#include "openworld.inc"
static void terrainSetMap(int mi) { bgWait(); owOn = false; gOX = gOZ = 0; mi = std::max(0, std::min(8, mi)); gTP = TERR[mi]; gTPal = TPAL[mi]; terrIce = mi == 2; terrMapDirty = true; gPads.clear(); gBase = AirBase(); roadsReset(); baseFind(mi); }

static float terrainLevel(float x, float z, float h) {
  if (gBase.on) { float u, v; gBase.local(x, z, u, v); float a = std::max(0.f, std::fabs(u) - AB_HL - 14.f), b = v < 0 ? std::max(0.f, -v - 24.f) : std::max(0.f, v - AB_APR - 8.f); if (a < 90 && b < 90) h = lerpf(gBase.h, h, tsm(0.f, 90.f, std::sqrt(a * a + b * b))); }
  for (const Pad& p : gPads) { float dx = x - p.x, dz = z - p.z, d2 = dx * dx + dz * dz, R = p.r + 34.f; if (d2 < R * R) h = lerpf(p.h, h, tsm(p.r, R, std::sqrt(d2))); }
  return h;
}
static float terrainH(float x, float z) {
  if (owOn) return owH(x, z);
  const TP& P = gTP;
  float dsp = std::min(std::hypot(x, z - 561.f), std::hypot(x, z));   // the two start points: keep them on calm ground
  float flat = tsm(110.f, 380.f, dsp);
  float hills = clampf((tfbm(x * P.hillF, z * P.hillF, 5, P.seed) - .5f) * 3.2f, -1.4f, 1.4f);
  float h = P.baseH + P.hillA * hills;
  float mm = tfbm(x * P.mtnF * .22f + 71.f, z * P.mtnF * .22f - 33.f, 3, P.seed + 101);
  float mask = tsm(P.mtnTh - .06f, P.mtnTh + .10f, mm);
  float rg = clampf((tridge(x * P.mtnF, z * P.mtnF, 6, P.ridgeP, P.seed + 202) - .22f) / .5f, 0.f, 1.f);
  float ld = 0;
  if (P.lakeTh > 0) { float lk = tfbm(x * .0016f + 5.f, z * .0016f - 9.f, 3, P.seed + 303); ld = tsm(P.lakeTh + .03f, P.lakeTh - .05f, lk); }
  switch (P.style) {
    case TS_MESA: { float t = rg * 5.f; rg = (std::floor(t) + tsm(.55f, .92f, t - std::floor(t))) / 5.f; break; }   // flat-topped steps
    case TS_SPIRE: rg = std::pow(rg, 1.5f) * (.8f + .4f * tnoise(x * .02f, z * .02f, P.seed + 7)); break;               // needles
    case TS_CANYON: {
      float wx = (tfbm(x * .0009f + 3.f, z * .0009f + 8.f, 2, P.seed + 404) - .5f) * 700.f;   // domain warp makes the canyon wind
      float d = std::fabs((tfbm((x + wx) * .0013f, z * .0013f, 3, P.seed + 505) - .5f) * 2.f);
      float wall = tsm(.07f, .26f, d);
      h = P.baseH + P.hillA * hills * .5f + P.mtnA * wall * (.5f + .5f * rg); mask = 0; break; }
    default: break;
  }
  if (P.style != TS_CANYON) h += P.mtnA * mask * (1.f - ld) * (.1f + .9f * rg);
  h -= ld * P.lakeDepth;
  { float b = tfbm(x * .021f + 13.f, z * .021f - 7.f, 3, P.seed + 909) - .5f, r2 = tnoise(x * .07f, z * .07f, P.seed + 919) - .5f; h += (b * 9.f + r2 * 2.2f) * (.35f + .65f * mask) * (1.f - ld); }   // fine bumps, knolls and gullies
  float spawnH = P.style == TS_ISLES ? 6.f : P.baseH + 2.f;
  h = lerpf(spawnH, h, flat);
  h = terrainLevel(x, z, h);
  return std::max(h, P.wl - 34.f);
}
static inline float gH(float x, float z) { return std::max(terrainH(x, z), gTP.wl); }   // solid height: the water surface counts as ground
static V3 terrainN(float x, float z) {
  if (terrainH(x, z) <= gTP.wl) return V3(0, 1, 0);
  const float e = 3.f; float hl = gH(x - e, z), hr = gH(x + e, z), hd = gH(x, z - e), hu = gH(x, z + e); return V3(hl - hr, 2 * e, hd - hu).norm();
}

// ---------- colour
static void terrainColor(float h, float ny, float cav, float x, float z, uint8_t* o) {   // rgb = soil, sand, snow ...; alpha = how much bare rock shows (the shader paints the rock itself, in full detail)
  if (owOn) { owColor(h, ny, cav, x, z, o); return; }
  float rockW = 0;
  const TP& P = gTP; const TPal& C = gTPal;
  float nz = tnoise(x * .045f, z * .045f, P.seed + 5) - .5f, nz2 = tnoise(x * .17f, z * .17f, P.seed + 9) - .5f;
  float slope = 1.f - ny; V3 c;
  if (h < P.wl) { float dep = P.wl - h; c = tmixv(rgbV(C.bed), rgbV(C.deep), tsm(0.f, 16.f, dep)); }
  else {
    float hh = h + nz * 16.f;
    c = rgbV(C.low);
    c = tmixv(c, rgbV(C.mid), tsm(P.snowH * .22f > 70.f ? 70.f : P.snowH * .22f, P.snowH * .6f > 150.f ? 150.f : P.snowH * .6f, hh) * (P.snowH > 5000 ? .75f : 1.f));
    c = tmixv(c, rgbV(C.shore), 1.f - tsm(P.wl + .5f, P.wl + 4.f + nz * 2.5f, h + nz * 3.f));   // beaches hug the water line instead of blotching low meadows
    rockW = tsm(.13f, .42f, slope + nz * .16f + nz2 * .1f);
    float sn = tsm(P.snowH, P.snowH + 28.f, hh + nz2 * 10.f) * (1.f - tsm(.32f, .6f, slope));
    c = tmixv(c, rgbV(C.high), sn); rockW *= 1.f - .75f * sn;
  }
  c = c * (.93f + nz2 * .24f);
  float sh = clampf(1.f - cav * .05f, .72f, 1.18f); c = c * sh;
  o[0] = (uint8_t)(clampf(c.x, 0.f, 1.f) * 255.f); o[1] = (uint8_t)(clampf(c.y, 0.f, 1.f) * 255.f); o[2] = (uint8_t)(clampf(c.z, 0.f, 1.f) * 255.f); o[3] = (uint8_t)(rockW * 255.f);
}

// ---------- clipmap: 6 nested 64x64 grids (8 .. 256 units per cell; the two outer ones are the far mountains out to ~8 km) that follow the camera on world-aligned snaps
struct TLevel { GLuint vbo = 0, ibo = 0, iboW = 0; int nIdx = 0, nIdxW = 0; float cx = 1e9f, cz = 1e9f; bool idxDirty = true; std::vector<uint8_t> wet; float ox = 0, oz = 0; };   // wet: cells that touch the water (the water pass only draws those)
static const int T_N = 96, T_LV = 6; static const float T_SP0 = 6.f;   // finer grid: 6 m cells near you
static const int T_H0 = T_N / 4 - 3, T_HW = T_N / 2 + 7;   // vertex window that holds every possible edge of the hole cut for the finer level
static TLevel tlv[T_LV]; static Mesh waterMesh; static bool terrBuilt = false;
static inline float tSp(int L) { return T_SP0 * (float)(1 << L); }
static inline float tSnap(int L) { return tSp(L) * 4.f; }
static inline float tSnapTo(float v, double org, float s) { return (float)(std::round((org + v) / s) * s - org); }   // ring centres sit on an absolute grid
static int tEpoch = 0;
static void terrainGlLost() { for (int i = 0; i < T_LV; i++) tlv[i] = TLevel(); waterMesh = Mesh(); terrBuilt = false; terrMapDirty = true; }

// perf: height cache per level. A level moves by a few cells at a time, so most of the grid it needs was already sampled at the same world points
// (all grid coordinates are exact multiples of the cell size, so the reused values are bit-identical). Only the new rows and columns call terrainH,
// which turns a ~10k-sample rebuild (a frame hitch on the phone) into about a tenth of that.
static std::vector<float> tHC[T_LV]; static int tHCx[T_LV], tHCz[T_LV], tHCm[T_LV]; static bool tHCok[T_LV];
static void terrainFillH(int L, float* H, int M, float ox, float oz, float sp) {
  const int gx = (int)std::llround((gOX + ox) / sp), gz = (int)std::llround((gOZ + oz) / sp);   // absolute grid: survives a move of the origin
  const std::vector<float>& C = tHC[L]; const bool ok = tHCok[L] && tHCm[L] == M; const int dx = gx - tHCx[L], dz = gz - tHCz[L];
  for (int j = 0; j < M; j++) { const int oj = j + dz; const bool rowOk = ok && oj >= 0 && oj < M;
    for (int i = 0; i < M; i++) { const int oi = i + dx; H[j * M + i] = (rowOk && oi >= 0 && oi < M) ? C[oj * M + oi] : terrainH(ox + i * sp, oz + j * sp); } }
}
// perf: approximate height for overview displays (the radar backdrop): bilinear from the finest cached clipmap grid that holds the point, exact terrainH outside them
static float terrainHFast(float x, float z) {
  for (int L = 0; L < T_LV; L++) { if (!tHCok[L]) continue; const int M = tHCm[L]; const float sp = tSp(L), fx = (float)((gOX + x) / sp - tHCx[L]), fz = (float)((gOZ + z) / sp - tHCz[L]);
    if (fx < 0 || fz < 0 || fx >= M - 1 || fz >= M - 1) continue;
    const int i = (int)fx, j = (int)fz; const float u = fx - i, v = fz - j; const float* C = &tHC[L][j * M + i];
    return (C[0] * (1 - u) + C[1] * u) * (1 - v) + (C[M] * (1 - u) + C[M + 1] * u) * v; }
  return terrainH(x, z);
}
// one ring, computed away from GL (by the background thread during play). Besides its own shape every vertex knows the shape the next, coarser ring has at
// that spot (height in u, normal + rockiness in v, colour in ny; the vertex shader unpacks them), and glides over to it before the ring ends:
// mountains no longer jump into a new shape when a finer ring reaches them.
static const int T_BRD = 2;   // extra samples around the grid
struct TBlk { int i0 = 0, i1 = 0, w0 = 0, w1 = 0; V3 c; float r = 1e9f; };
static const int T_NB = 4;
struct TIdx { std::vector<unsigned short> I, IW; TBlk blk[T_NB * T_NB]; int rest = 0; };
struct TVerts { std::vector<float> H; std::vector<Vert> V; std::vector<uint8_t> wet; int gx = 0, gz = 0; };
static void terrainVerts(int L, float cx, float cz, TVerts& R) {
  std::vector<float>& H = R.H; std::vector<Vert>& V = R.V;
  const int N = T_N, B = T_BRD, M = N + 1 + 2 * B; const float sp = tSp(L); H.resize(M * M);
  float x0 = cx - N / 2 * sp, z0 = cz - N / 2 * sp; R.gx = (int)std::llround((gOX + x0 - B * sp) / sp); R.gz = (int)std::llround((gOZ + z0 - B * sp) / sp);
  terrainFillH(L, H.data(), M, x0 - B * sp, z0 - B * sp, sp);   // perf: heights the level already had are reused
  const int stride = N + 1; V.assign(stride * stride + 4 * N + T_HW * T_HW, Vert());
  auto h = [&](int i, int j) { return H[(j + B) * M + i + B]; };
  { std::vector<uint8_t>& W = R.wet; W.assign(N * N, 0); const float lim = gTP.wl + .3f;
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) W[j * N + i] = (std::min(std::min(h(i, j), h(i + 1, j)), std::min(h(i, j + 1), h(i + 1, j + 1))) < lim) ? 1 : 0; }
  struct Co { float h, nx, nz, c[4]; }; static thread_local std::vector<Co> C; C.resize(stride * stride);
  for (int j = 0; j <= N; j += 2) for (int i = 0; i <= N; i += 2) {   // the coarser ring's own vertices ...
    float hc = h(i, j), hl = h(i - 2, j), hr = h(i + 2, j), hd = h(i, j - 2), hu = h(i, j + 2); V3 n = V3(hl - hr, 4 * sp, hd - hu).norm(); uint8_t c[4]; terrainColor(hc, n.y, (hl + hr + hd + hu) * .25f - hc, x0 + i * sp, z0 + j * sp, c);
    C[j * stride + i] = {hc, n.x, n.z, {(float)c[0], (float)c[1], (float)c[2], (float)c[3]}}; }
  auto mid = [&](const Co& a, const Co& b) { Co o; o.h = (a.h + b.h) * .5f; o.nx = (a.nx + b.nx) * .5f; o.nz = (a.nz + b.nz) * .5f; for (int k = 0; k < 4; k++) o.c[k] = (a.c[k] + b.c[k]) * .5f; return o; };
  for (int j = 0; j <= N; j++) for (int i = (j & 1) ? 0 : 1; i <= N; i += (j & 1) ? 1 : 2) { const int q = j * stride + i;   // ... and points on its triangles in between
    C[q] = !(j & 1) ? mid(C[q - 1], C[q + 1]) : !(i & 1) ? mid(C[q - stride], C[q + stride]) : mid(C[q - stride + 1], C[q + stride - 1]); }
  for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) {
    float hc = h(i, j), hl = h(i - 1, j), hr = h(i + 1, j), hd = h(i, j - 1), hu = h(i, j + 1);
    V3 n = V3(hl - hr, 2 * sp, hd - hu).norm(); float x = x0 + i * sp, z = z0 + j * sp; float cav = (hl + hr + hd + hu) * .25f - hc; const Co& o = C[j * stride + i];
    Vert& v = V[j * stride + i]; v.x = x; v.y = hc; v.z = z; v.nx = n.x; v.nz = n.z; v.u = o.h;
    v.ny = std::floor(o.c[0] + .5f) * 65536.f + std::floor(o.c[1] + .5f) * 256.f + std::floor(o.c[2] + .5f);   // 24 bits: exact in a float
    v.v = std::floor((o.nx * .5f + .5f) * 511.f + .5f) + 512.f * std::floor((o.nz * .5f + .5f) * 511.f + .5f) + 262144.f * std::floor(o.c[3] * (63.f / 255.f) + .5f);
    terrainColor(hc, n.y, cav, x, z, &v.r);
  }
  int k = stride * stride;   // skirts: a copy of each perimeter vertex dropped below the surface hides the cracks between levels
  auto sk = [&](int idx) { Vert v = V[idx]; v.y -= sp * 2.f + 24.f; v.u -= sp * 2.f + 24.f; V[k++] = v; };
  for (int i = 0; i < N; i++) sk(0 * stride + i);
  for (int j = 0; j < N; j++) sk(j * stride + N);
  for (int i = N; i > 0; i--) sk(N * stride + i);
  for (int j = N; j > 0; j--) sk(j * stride + 0);
  for (int j = 0; j < T_HW; j++) for (int i = 0; i < T_HW; i++) sk((j + T_H0) * stride + i + T_H0);   // dropped copies around the hole the finer level fills (inner skirts)
}
static void terrainAdopt(int L, float cx, float cz, TVerts& R) {   // main thread: a finished ring goes to the GPU
  TLevel& T = tlv[L]; if (!T.vbo) glGenBuffers(1, &T.vbo);
  glBindBuffer(GL_ARRAY_BUFFER, T.vbo); glBufferData(GL_ARRAY_BUFFER, R.V.size() * sizeof(Vert), R.V.data(), GL_STREAM_DRAW);
  T.wet.swap(R.wet); tHC[L].swap(R.H); tHCx[L] = R.gx; tHCz[L] = R.gz; tHCm[L] = T_N + 1 + 2 * T_BRD; tHCok[L] = true;
  T.cx = cx; T.cz = cz; T.ox = T.oz = 0; T.idxDirty = true; if (L + 1 < T_LV) tlv[L + 1].idxDirty = true;
}
// perf: per-block index ranges and bounding spheres (from the height cache), so drawTerrain / drawWater skip blocks outside the view (or the shadow box)
static TBlk tBlk[T_LV][T_NB * T_NB]; static int tBlkRest[T_LV];
static void terrainBlockBounds(TBlk* out, const std::vector<float>& C, float x0, float z0, float sp) {   // C: the heights of this very ring
  const int M = T_N + 1 + 2 * T_BRD, BS = T_N / T_NB;
  for (int bq = 0; bq < T_NB * T_NB; bq++) { TBlk& b = out[bq]; const int bi = bq % T_NB, bj = bq / T_NB; if ((int)C.size() != M * M) { b.r = 1e9f; continue; }
    float lo = 1e9f, hi = -1e9f; for (int j = bj * BS; j <= (bj + 1) * BS; j++) for (int i = bi * BS; i <= (bi + 1) * BS; i++) { float h = C[(j + T_BRD) * M + i + T_BRD]; lo = std::min(lo, h); hi = std::max(hi, h); }
    lo = std::min(lo - sp * 2.f - 24.f, gTP.wl); hi = std::max(hi, gTP.wl);   // skirts hang below; the water pass flattens wet cells to the water level
    const float hx = BS * sp * .5f, hy = (hi - lo) * .5f; b.c = V3(x0 + (bi * BS) * sp + hx, lo + hy, z0 + (bj * BS) * sp + hx); b.r = std::sqrt(2.f * hx * hx + hy * hy) + sp;
  }
}
static V3 tFogCam; static float tFogFar = 1e9f;   // set by drawTerrain / drawWater: thick fog hides everything beyond, so it is not drawn
static void terrainDrawRanges(int L, bool water) {   // draws the visible blocks of one level, merging neighbours that are contiguous in the index buffer
  int s0 = -1, s1 = -1;
  for (int bq = 0; bq < T_NB * T_NB; bq++) { const TBlk& b = tBlk[L][bq]; int a = water ? b.w0 : b.i0, e = water ? b.w1 : b.i1; if (e <= a) continue;
    if (b.r < 1e8f && (!clipVisible(b.c, b.r) || std::hypot(b.c.x - tFogCam.x, b.c.z - tFogCam.z) - b.r > tFogFar)) continue;
    if (s1 == a) { s1 = e; continue; }
    if (s1 > s0) { glDrawElements(GL_TRIANGLES, s1 - s0, GL_UNSIGNED_SHORT, (void*)(size_t)(s0 * 2)); drawCalls++; }
    s0 = a; s1 = e; }
  if (s1 > s0) { glDrawElements(GL_TRIANGLES, s1 - s0, GL_UNSIGNED_SHORT, (void*)(size_t)(s0 * 2)); drawCalls++; }
}
struct TIdxIn { int L; float cx, cz; bool hole; float fx, fz; const std::vector<uint8_t>* wet; const std::vector<float>* H; };   // fx, fz: centre of the finer ring that fills the hole
static void terrainIdx(const TIdxIn& Q, TIdx& O) {
  std::vector<unsigned short>&I = O.I, &IW = O.IW; I.clear(); IW.clear(); I.reserve(T_N * T_N * 6 + T_N * 24);
  const int L = Q.L, N = T_N, stride = N + 1; const float sp = tSp(L);
  float x0 = Q.cx - N / 2 * sp, z0 = Q.cz - N / 2 * sp;
  const bool hole = Q.hole; const float hh = N / 2 * tSp(L - (L > 0 ? 1 : 0)) - 1.f, fx = Q.fx, fz = Q.fz;
  auto inHole = [&](int i, int j) { if (!hole || i < 0 || j < 0 || i >= N || j >= N) return false; float mx = x0 + (i + .5f) * sp - fx, mz = z0 + (j + .5f) * sp - fz; return std::fabs(mx) < hh && std::fabs(mz) < hh; };
  const int db = stride * stride + 4 * N;
  auto dv = [&](int i, int j) { i -= T_H0; j -= T_H0; return (i < 0 || j < 0 || i >= T_HW || j >= T_HW) ? -1 : db + j * T_HW + i; };
  auto wall = [&](int i0, int j0, int i1, int j1) {   // a skirt hanging from this level's edge of the hole: where this level sits higher than the finer one, it closes the gap you would see the sky through
    int d0 = dv(i0, j0), d1 = dv(i1, j1); if (d0 < 0 || d1 < 0) return;
    unsigned short a = (unsigned short)(j0 * stride + i0), b = (unsigned short)(j1 * stride + i1);
    I.push_back(a); I.push_back((unsigned short)d0); I.push_back(b); I.push_back(b); I.push_back((unsigned short)d0); I.push_back((unsigned short)d1); };
  TBlk* bk = O.blk; const int BS = T_N / T_NB;   // perf: cells are emitted block by block (T_NB x T_NB blocks) so each block can be frustum-culled on its own
  for (int bq = 0; bq < T_NB * T_NB; bq++) { bk[bq].i0 = (int)I.size(); bk[bq].w0 = (int)IW.size();
  for (int j = (bq / T_NB) * BS; j < (bq / T_NB + 1) * BS; j++) for (int i = (bq % T_NB) * BS; i < (bq % T_NB + 1) * BS; i++) {
    if (inHole(i, j)) continue;
    if (hole) { if (inHole(i - 1, j)) wall(i, j, i, j + 1); if (inHole(i + 1, j)) wall(i + 1, j, i + 1, j + 1); if (inHole(i, j - 1)) wall(i, j, i + 1, j); if (inHole(i, j + 1)) wall(i, j + 1, i + 1, j + 1); }
    unsigned short a = (unsigned short)(j * stride + i), b = a + 1, c = (unsigned short)(a + stride), d = c + 1;
    I.push_back(a); I.push_back(c); I.push_back(b); I.push_back(b); I.push_back(c); I.push_back(d);
    if (j < (int)(Q.wet->size() / N) && (*Q.wet)[j * N + i]) { IW.push_back(a); IW.push_back(c); IW.push_back(b); IW.push_back(b); IW.push_back(c); IW.push_back(d); }
  }
  bk[bq].i1 = (int)I.size(); bk[bq].w1 = (int)IW.size(); }
  terrainBlockBounds(O.blk, *Q.H, x0, z0, sp); O.rest = (int)I.size();   // indices after this point: the outer skirt ring, always drawn
  int base = stride * stride; int per[4][2];   // perimeter order matches the skirt copies
  std::vector<int> ring; for (int i = 0; i < N; i++) ring.push_back(i); for (int j = 0; j < N; j++) ring.push_back(j * stride + N);
  for (int i = N; i > 0; i--) ring.push_back(N * stride + i); for (int j = N; j > 0; j--) ring.push_back(j * stride);
  (void)per;
  for (int q = 0; q < 4 * N; q++) { int q2 = (q + 1) % (4 * N); unsigned short a = (unsigned short)ring[q], b = (unsigned short)ring[q2], sa = (unsigned short)(base + q), sb = (unsigned short)(base + q2);
    I.push_back(a); I.push_back(sa); I.push_back(b); I.push_back(b); I.push_back(sa); I.push_back(sb); }
}
static void terrainAdoptIdx(int L, const TIdx& O) {
  TLevel& T = tlv[L]; for (int k = 0; k < T_NB * T_NB; k++) tBlk[L][k] = O.blk[k]; tBlkRest[L] = O.rest;
  if (!T.ibo) glGenBuffers(1, &T.ibo);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, T.ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, O.I.size() * sizeof(unsigned short), O.I.data(), GL_STREAM_DRAW);
  T.nIdx = (int)O.I.size(); T.idxDirty = false;
  if (!T.iboW) glGenBuffers(1, &T.iboW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, T.iboW); glBufferData(GL_ELEMENT_ARRAY_BUFFER, O.IW.size() * sizeof(unsigned short), O.IW.data(), GL_STREAM_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); T.nIdxW = (int)O.IW.size();
}
static void terrainBuildIdx(int L) {   // on the spot (map load)
  static TIdx O; const TLevel& T = tlv[L]; const bool hole = L > 0 && tlv[L - 1].vbo; terrainIdx({L, T.cx, T.cz, hole, hole ? tlv[L - 1].cx : 0, hole ? tlv[L - 1].cz : 0, &T.wet, &tHC[L]}, O); terrainAdoptIdx(L, O);
}
// a ring on its way: its vertices, its index list, and that of the next ring, whose hole moves along. While it is computed the main thread leaves tHC and tlv alone.
struct TJob : BgJob { int L = 0; float cx = 0, cz = 0; TVerts v; TIdx a, b; };
static TJob tJob; static bool tJobOn = false; static V3 tLastCam; 
static void terrainAdoptJob() {
  TJob& j = tJob; tJobOn = false; terrainAdopt(j.L, j.cx, j.cz, j.v); terrainAdoptIdx(j.L, j.a); if (j.L + 1 < T_LV && tlv[j.L + 1].vbo) terrainAdoptIdx(j.L + 1, j.b);
}
static void terrainStartJob(int L, float cx, float cz) {
  TJob& j = tJob; j.L = L; j.cx = cx; j.cz = cz; tJobOn = true; const bool hole = L > 0 && tlv[L - 1].vbo, next = L + 1 < T_LV && tlv[L + 1].vbo; const float fx = hole ? tlv[L - 1].cx : 0, fz = hole ? tlv[L - 1].cz : 0, nx = next ? tlv[L + 1].cx : 0, nz = next ? tlv[L + 1].cz : 0;
  j.run = [&j, hole, next, fx, fz, nx, nz] { terrainVerts(j.L, j.cx, j.cz, j.v); terrainIdx({j.L, j.cx, j.cz, hole, fx, fz, &j.v.wet, &j.v.H}, j.a); if (next) terrainIdx({j.L + 1, nx, nz, true, j.cx, j.cz, &tlv[j.L + 1].wet, &tHC[j.L + 1]}, j.b); };
  bgStart(j);
}
// call every frame with the camera position; a map change or restart rebuilds every level at once, otherwise the rings follow in the background, finest first,
// started a little ahead of the camera so they are ready when it gets there
static void terrainUpdate(V3 cam, V3 camVel) {
  if (tEpoch != glEpoch) { bgWait(); tJobOn = false; terrainGlLost(); tEpoch = glEpoch; }
  const bool all = terrMapDirty; terrMapDirty = false;
  if (all) { bgWait(); tJobOn = false; static TVerts R; for (int L = 0; L < T_LV; L++) tHCok[L] = false;
    for (int L = 0; L < T_LV; L++) { const float s = tSnap(L), cx = tSnapTo(cam.x, gOX, s), cz = tSnapTo(cam.z, gOZ, s); terrainVerts(L, cx, cz, R); terrainAdopt(L, cx, cz, R); }
    for (int L = 0; L < T_LV; L++) terrainBuildIdx(L); }
  if (tJobOn && tJob.done.load(std::memory_order_acquire)) terrainAdoptJob();
  if (!tJobOn && !owWantShift) for (int L = 0; L < T_LV; L++) {
    const float s = tSnap(L), dx = cam.x + clampf(camVel.x * .15f, -s * .4f, s * .4f) - tlv[L].cx, dz = cam.z + clampf(camVel.z * .15f, -s * .4f, s * .4f) - tlv[L].cz;
    if (std::fabs(dx) <= s * .55f && std::fabs(dz) <= s * .55f) continue;   // a little slack, so hovering on a border does not flip back and forth
    terrainStartJob(L, tSnapTo(tlv[L].cx + dx, gOX, s), tSnapTo(tlv[L].cz + dz, gOZ, s)); if (bgSync) terrainAdoptJob(); break;
  }
  if (!waterMesh.vbo) {
    const float R = 14000.f, Hh = 7000.f; std::vector<Vert> w;   // frame: the clipmap water covers the middle, this ring carries it out to the horizon
    auto quad = [&](float x0, float z0, float x1, float z1) { V3 q[4] = {V3(x0, 0, z0), V3(x1, 0, z0), V3(x0, 0, z1), V3(x1, 0, z1)}; int ix[6] = {0, 2, 1, 1, 2, 3};
      for (int i = 0; i < 6; i++) { Vert v; v.x = q[ix[i]].x; v.y = -999.f; v.z = q[ix[i]].z; v.nx = 0; v.ny = 1; v.nz = 0; v.u = v.v = 0; v.r = v.g = v.b = v.a = 255; w.push_back(v); } };
    quad(-R, -R, R, -Hh); quad(-R, Hh, R, R); quad(-R, -Hh, -Hh, Hh); quad(Hh, -Hh, R, Hh);
    waterMesh = makeMesh(w);
  }
  terrBuilt = true;
}
static void bindLevel(const TLevel& T) {
  glBindBuffer(GL_ARRAY_BUFFER, T.vbo);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)0); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)12);
  glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)24); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vert), (void*)32);
}
// where a ring starts and ends its glide into the next one, in metres from the camera. Vertex data of the rings is packed (terrainVerts), so this is set for every ring;
// zero = an ordinary mesh
static void terrainMorph(int L, V3 cam) { cam.x -= tlv[L].ox; cam.z -= tlv[L].oz; const float sp = tSp(L); if (L + 1 < T_LV) glUniform4f(wU[U_MOR], cam.x, cam.z, sp * 30.f, sp * 43.f); else glUniform4f(wU[U_MOR], cam.x, cam.z, 1e8f, 2e8f); }
static void drawTerrain(V3 cam, int maxLevel = T_LV - 1, float far = 1e9f) {
  if (!terrBuilt) return; tFogCam = cam; tFogFar = far;
  for (int L = 0; L <= maxLevel; L++) {   // near rings first: hills in front hide what is behind before it is shaded
    TLevel& T = tlv[L]; if (!T.vbo || !T.ibo || !T.nIdx) continue; if (L && T_N / 2 * tSp(L - 1) * .9f > far) break;
    glUniformMatrix4fv(wU[U_MODEL], 1, GL_FALSE, mTrans(T.ox, 0, T.oz).m); bindLevel(T); terrainMorph(L, cam); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, T.ibo); terrainDrawRanges(L, false);
    if (T.nIdx > tBlkRest[L]) { glDrawElements(GL_TRIANGLES, T.nIdx - tBlkRest[L], GL_UNSIGNED_SHORT, (void*)(size_t)(tBlkRest[L] * 2)); drawCalls++; }
  }
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glUniform4f(wU[U_MOR], 0, 0, 0, 0);
}
// water: the terrain grids again (cells that touch the water only), flattened to the surface by the vertex shader, which keeps the depth below it
// for the fragment shader: clear shallows, foam line along the shore, deep colour further out. A plain ring carries the water to the horizon.
static void owWaterUniforms();   // openenv.inc
static void drawWater(V3 cam, float far = 1e9f) {
  if (!terrBuilt || !waterMesh.vbo) return; tFogCam = cam; tFogFar = far;
  Mat w; w.tint = rgbV(gTPal.water); w.alpha = gTP.waterA; w.blend = true; w.depthWrite = false;
  if (gTPal.lava && !owOn) { w.emis = rgbV(0xff5a10) * .85f; w.tint = rgbV(0x8a2a08); }
  useW(WV_WATER); setMat(w); glUniform3f(wU[U_VX], terrTime, gTP.wl, terrIce ? 1.f : 0.f); glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, tWav); glActiveTexture(GL_TEXTURE0);
  if (owOn) owWaterUniforms();
  for (int L = T_LV - 1; L >= 0; L--) {
    TLevel& T = tlv[L]; if (!T.vbo || !T.iboW || !T.nIdxW || (L && T_N / 2 * tSp(L - 1) * .9f > far)) continue;
    glUniformMatrix4fv(wU[U_MODEL], 1, GL_FALSE, mTrans(T.ox, 0, T.oz).m); bindLevel(T); terrainMorph(L, cam); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, T.iboW); terrainDrawRanges(L, true);
  }
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glUniform4f(wU[U_MOR], 0, 0, 0, 0);
  if (far > 6500.f) drawMesh(waterMesh, mTrans(std::round(cam.x / 64.f) * 64.f, 0, std::round(cam.z / 64.f) * 64.f));
  useW(WV_OBJECT);
}
