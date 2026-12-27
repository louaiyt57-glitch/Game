// ---- openworld.inc: the ground of the OPEN WORLD mode. All nine lands lie side by side in one world without an end, and every entry makes a new one from a 64-bit seed.
// Included from terrain.inc. While owOn is set, terrainH and terrainColor ask owH / owColor instead of the tables of a single map.
//   Lands: cells of about 2 - 3 km with wandering borders. A climate noise decides which lands can be neighbours (ice far from desert, most of the time), the seed decides the
//   rest. Across a border everything glides from one land into the other over half a kilometre: heights, soil, rock, plants, water, light and weather.
//   Precision: the world is computed in double precision from absolute coordinates. What is drawn and simulated lives in floats near an origin (gOX, gOZ), which moves along
//   with the player in steps of OW_SHIFT, so an hour of flight is as steady as the first metre (owRebase in openenv.inc).
static bool owOn = false; static double gOX = 0, gOZ = 0;   // origin: absolute = local + origin. Changed only while the background threads are idle
static const double OW_SHIFT = 30000.0;                     // every ground and water texture repeats a whole number of times in this distance, so a move of the origin cannot be seen
static const float OW_WL = 3.f;                             // one water level for lakes, sea, ice and lava
static int owHere = 0;                                      // the land you are in (index into MAPS)
struct OwEnv {   // sky and weather right now (openenv.inc moves them)
  float tod = .3f, cover = 0, wet = 0, fog = 0, wxN = 0, flash = 0, wind = 0, cirrus = .3f, star = 0, haze = .05f, rain = 0; int wx = 0; V3 sky[5], disc, discD; float discK = 1; float cvA = 1, cvB = 0; };
static OwEnv oe; static bool owWantShift = false;   // owWantShift: the origin wants to move, no new background jobs until it has
struct OwWorld { uint64_t seed = 1; uint32_t gen = 0; float land = 2400, warp = 520, band = 560, rar[9], amp = 1, sunAz = 0; };
static OwWorld ow; static int landId();
static inline uint32_t owMix(uint64_t v) { v ^= v >> 33; v *= 0xff51afd7ed558ccdull; v ^= v >> 33; v *= 0xc4ceb9fe1a85ec53ull; v ^= v >> 33; return (uint32_t)v; }
static inline uint32_t owS(uint32_t ch) { return owMix(ow.seed + ch * 0x9e3779b97f4a7c15ull); }   // the seed of one noise channel
static inline float owHash(int64_t x, int64_t z, uint32_t ch) { return (owMix(((uint64_t)x * 0x8da6b343ull) ^ ((uint64_t)z * 0xd8163841ull << 1) ^ ((uint64_t)owS(ch) << 20)) & 0xffffffu) / 16777216.f; }
// the noises of terrain.inc on double coordinates
static float oNoise(double x, double z, uint32_t s) {
  const double flx = std::floor(x), flz = std::floor(z); const int ix = (int)(int64_t)flx, iz = (int)(int64_t)flz; float fx = (float)(x - flx), fz = (float)(z - flz); fx = fx * fx * (3 - 2 * fx); fz = fz * fz * (3 - 2 * fz);
  const float k = 1.f / 65535.f, a = (thash(ix, iz, s) & 0xffff) * k, b = (thash(ix + 1, iz, s) & 0xffff) * k, c = (thash(ix, iz + 1, s) & 0xffff) * k, d = (thash(ix + 1, iz + 1, s) & 0xffff) * k;
  return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fz);
}
static float oFbm(double x, double z, int oct, uint32_t s) { float a = .5f, sum = 0, nrm = 0; for (int i = 0; i < oct; i++) { sum += a * oNoise(x, z, s + i * 17u); nrm += a; x = x * 2.03 + 31.7; z = z * 2.03 - 17.3; a *= .5f; } return sum / nrm; }
static float oRidge(double x, double z, int oct, float pw, uint32_t s) { float a = .5f, sum = 0, nrm = 0; for (int i = 0; i < oct; i++) { const float n = 1.f - std::fabs(oNoise(x, z, s + i * 29u) * 2.f - 1.f); sum += a * std::pow(n, pw); nrm += a; x = x * 2.07 + 11.3; z = z * 2.07 - 23.9; a *= .5f; } return sum / nrm; }

// ---------- which land lies where
struct OwCell { int64_t cx = 0, cz = 0; uint32_t gen = 0; double x = 0, z = 0; int land = 0; float mtn = 1, hill = 1; double ox = 0, oz = 0; };   // x, z: centre. mtn, hill: this land's own mountains; ox, oz: its own piece of the noise, so no two deserts are alike
struct OwW { int n = 0; const OwCell* c[3]; float w[3]; };
static void owCellMake(OwCell& C, int64_t cx, int64_t cz) {
  C.cx = cx; C.cz = cz; C.gen = ow.gen; C.x = (cx + .5 + (owHash(cx, cz, 1) - .5f) * .72) * ow.land; C.z = (cz + .5 + (owHash(cx, cz, 2) - .5f) * .72) * ow.land;
  static const float CT[9] = {.50f, .90f, .06f, .24f, .76f, .60f, .36f, .82f, .52f}, CW[9] = {.17f, .17f, .17f, .16f, .17f, .16f, .17f, .16f, .30f}, CR[9] = {1.f, 1.f, 1.f, .9f, .62f, 1.f, .8f, .9f, .55f};
  const float T = clampf((oNoise(cx * .43 + 7.3, cz * .43 - 2.9, owS(3)) - .5f) * 1.45f + .5f + (owHash(cx, cz, 4) - .5f) * .22f, 0.f, 1.f); float w[9], sum = 0;
  for (int i = 0; i < 9; i++) { const float d = (T - CT[i]) / CW[i]; w[i] = std::exp(-d * d) * CR[i] * ow.rar[i]; sum += w[i]; } float r = owHash(cx, cz, 5) * sum; C.land = 0; for (int i = 0; i < 9; i++) { C.land = i; if ((r -= w[i]) <= 0) break; }
  C.mtn = .62f + .72f * owHash(cx, cz, 6); C.hill = .75f + .6f * owHash(cx, cz, 7); C.ox = std::floor(owHash(cx, cz, 8) * 4000.f) * 64.0; C.oz = std::floor(owHash(cx, cz, 9) * 4000.f) * 64.0;
}
static const OwCell& owCell(int64_t cx, int64_t cz) { static thread_local OwCell T[256]; OwCell& C = T[((uint32_t)cx & 15) << 4 | ((uint32_t)cz & 15)]; if (C.gen != ow.gen || C.cx != cx || C.cz != cz) owCellMake(C, cx, cz); return C; }
static void owLands(double X, double Z, OwW& W) {   // the lands that share this point and how much of it each one has
  const double f = 1.0 / 980.0; const double x = X + (oFbm(X * f, Z * f, 3, owS(10)) - .5f) * 2.f * ow.warp, z = Z + (oFbm(X * f + 53.1, Z * f - 21.7, 3, owS(11)) - .5f) * 2.f * ow.warp;
  const int64_t cx = (int64_t)std::floor(x / ow.land), cz = (int64_t)std::floor(z / ow.land); const OwCell* q[9]; float d[9], m = 1e18f; int k = 0;
  for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { const OwCell& C = owCell(cx + i, cz + j); const float a = (float)(C.x - x), b = (float)(C.z - z); q[k] = &C; d[k] = std::sqrt(a * a + b * b); m = std::min(m, d[k]); k++; }
  W.n = 0; float s = 0; for (k = 0; k < 9; k++) { float t = 1.f - (d[k] - m) / ow.band; if (t <= .02f) continue; t = t * t * (3 - 2 * t); t *= t;
    if (W.n < 3) { W.c[W.n] = q[k]; W.w[W.n++] = t; } else { int lo = 0; for (int i = 1; i < 3; i++) if (W.w[i] < W.w[lo]) lo = i; if (t > W.w[lo]) { W.w[lo] = t; W.c[lo] = q[k]; } } }
  int n = 0; float mx = 0; for (int i = 0; i < W.n; i++) mx = std::max(mx, W.w[i]); for (int i = 0; i < W.n; i++) if (W.w[i] > mx * .012f) { W.w[n] = W.w[i] - mx * .012f; W.c[n++] = W.c[i]; s += W.w[n - 1]; } W.n = n; for (int i = 0; i < n; i++) W.w[i] /= s;
}
static inline int owKind(int land) { return land == 2 ? 1 : land == 4 ? -1 : 0; }   // what fills the hollows: 1 ice, 0 water, -1 lava
static void owKinds(const OwW& W, float& ice, float& lava) { ice = lava = 0; for (int i = 0; i < W.n; i++) { const int k = owKind(W.c[i]->land); if (k > 0) ice += W.w[i]; else if (k < 0) lava += W.w[i]; } }

// ---------- height
static float owLandH(const OwCell& C, double X, double Z, float w, bool mixed, float bump) {   // the height function of one map (terrainH), with this land's own mountains. mixed: fire, ice and water meet here, so lakes stay away from the border
  const TP& P = TERR[C.land]; const uint32_t sd = owS(40 + C.land); const double x = X + C.ox, z = Z + C.oz; const float up = OW_WL - P.wl;
  const float hills = clampf((oFbm(x * P.hillF, z * P.hillF, 5, sd) - .5f) * 3.2f, -1.4f, 1.4f) * C.hill; float h = P.baseH + P.hillA * hills;
  const float mm = oFbm(x * P.mtnF * .22 + 71., z * P.mtnF * .22 - 33., 3, sd + 101); float mask = tsm(P.mtnTh - .06f, P.mtnTh + .10f, mm), rg = 0;
  if (mask > 0 || P.style == TS_CANYON) rg = clampf((oRidge(x * P.mtnF, z * P.mtnF, 6, P.ridgeP, sd + 202) - .22f) / .5f, 0.f, 1.f);
  float ld = 0; if (P.lakeTh > 0) { ld = tsm(P.lakeTh + .03f, P.lakeTh - .05f, oFbm(x * .0016 + 5., z * .0016 - 9., 3, sd + 303)); if (mixed) ld *= tsm(.62f, .97f, w); }
  const float A = P.mtnA * C.mtn * ow.amp;
  switch (P.style) {
    case TS_MESA: { const float t = rg * 5.f; rg = (std::floor(t) + tsm(.55f, .92f, t - std::floor(t))) / 5.f; break; }
    case TS_SPIRE: rg = std::pow(rg, 1.5f) * (.8f + .4f * oNoise(x * .02, z * .02, sd + 7)); break;
    case TS_CANYON: { const float wx = (oFbm(x * .0009 + 3., z * .0009 + 8., 2, sd + 404) - .5f) * 700.f, d = std::fabs((oFbm((x + wx) * .0013, z * .0013, 3, sd + 505) - .5f) * 2.f); h = P.baseH + P.hillA * hills * .5f + A * tsm(.07f, .26f, d) * (.5f + .5f * rg); mask = 0; break; }
    default: break;
  }
  if (P.style != TS_CANYON) h += A * mask * (1.f - ld) * (.1f + .9f * rg);
  return h - ld * P.lakeDepth + bump * (.35f + .65f * mask) * (1.f - ld) + up;
}
static float owRaw(double X, double Z, OwW& W) {   // without the levelled ground of the airfields
  owLands(X, Z, W); const float b = oFbm(X * .021 + 13., Z * .021 - 7., 3, owS(20)) - .5f, r2 = oNoise(X * .07, Z * .07, owS(21)) - .5f, bump = b * 9.f + r2 * 2.2f;
  bool mixed = false; for (int i = 1; i < W.n; i++) mixed = mixed || owKind(W.c[i]->land) != owKind(W.c[0]->land); float h = 0; for (int i = 0; i < W.n; i++) h += W.w[i] * owLandH(*W.c[i], X, Z, W.w[i], mixed, bump); return h;
}

// ---------- airfields: here and there a flat dry place carries a base with a runway and gravel roads to three outposts. One at most per square of 6 km, always the same one for a world.
static const double OW_SITE = 6000.0;
struct OwSite { int64_t cx = 0, cz = 0; uint32_t gen = 0; bool ok = false; double x = 0, z = 0; AirBase b; int np = 0; Pad p[3]; std::vector<uint8_t> road, px; bool roadOk = false; };   // b, p: around (x, z). road: distance map (airbase.inc)
static std::mutex owSiteMx; static std::map<std::pair<int64_t, int64_t>, std::shared_ptr<OwSite>> owSites; static uint32_t owSitesGen = 0;
static void owSiteFind(OwSite& S_, int64_t cx, int64_t cz) {
  S_ = OwSite(); S_.cx = cx; S_.cz = cz; S_.gen = ow.gen; if (owHash(cx, cz, 60) > .80f) return; Rng r(owMix(((uint64_t)owS(61) << 32) ^ ((uint64_t)cx * 73856093ull) ^ ((uint64_t)cz * 19349663ull))); OwW W; float bc = 1e9f;
  for (int k = 0; k < 22; k++) { AirBase b; const int ax = (int)(r() * 4) & 3; b.dx = (ax & 1) ? 1.f : 0.f; b.dz = (ax & 1) ? 0.f : 1.f; b.side = (ax & 2) ? 1.f : -1.f; const double X = std::floor((cx + .5) * OW_SITE + (r() - .5f) * 2800.f), Z = std::floor((cz + .5) * OW_SITE + (r() - .5f) * 2800.f); float s = 0, s2 = 0, mn = 1e9f, mx = -1e9f, wet = 0; int n = 0;
    for (int i = -3; i <= 3; i++) for (int j = -1; j <= 3; j++) { const float h = owRaw(X + b.wx(i * AB_HL / 3.f, j * 34.f), Z + b.wz(i * AB_HL / 3.f, j * 34.f), W), q = std::max(h, OW_WL - 4.f); s += q; s2 += q * q; mn = std::min(mn, h); mx = std::max(mx, h); wet += h < OW_WL + 1; n++; }
    const float m = s / n, c = std::sqrt(std::max(0.f, s2 / n - m * m)) * 3.f + (mx - mn) * .5f + wet * 3.2f; if (c < bc) { bc = c; S_.b = b; S_.b.h = std::max(m, OW_WL + 3.5f); S_.x = X; S_.z = Z; } }
  if (bc > 58.f) return; S_.ok = S_.b.on = true;
  for (int k = 0; k < 60 && S_.np < 3; k++) { const float a = r() * 6.2832f, R = 250.f + r() * 330.f, x = std::cos(a) * R, z = std::sin(a) * R; float u, v; S_.b.local(x, z, u, v); if (std::fabs(u) < AB_HL + 70 && v > -70 && v < AB_APR + 70) continue; bool far = true; for (int i = 0; i < S_.np; i++) far = far && std::hypot(S_.p[i].x - x, S_.p[i].z - z) > 240.f; if (!far) continue;
    float mn = 1e9f, mx = -1e9f; const float hc = owRaw(S_.x + x, S_.z + z, W); for (int q = 0; q < 4; q++) { const float h = owRaw(S_.x + x + ((q & 1) ? 18 : -18), S_.z + z + ((q & 2) ? 18 : -18), W); mn = std::min(mn, h); mx = std::max(mx, h); } if (mx - mn > (k < 30 ? 7.f : 12.f) || mn < OW_WL + 2.f) continue; S_.p[S_.np++] = {x, z, 24, std::max(hc, OW_WL + 3.f)}; }
}
static std::shared_ptr<OwSite> owSiteAt(int64_t cx, int64_t cz) {
  { std::lock_guard<std::mutex> l(owSiteMx); if (owSitesGen != ow.gen) { owSites.clear(); owSitesGen = ow.gen; } auto it = owSites.find({cx, cz}); if (it != owSites.end()) return it->second; }
  auto p = std::make_shared<OwSite>(); owSiteFind(*p, cx, cz); std::lock_guard<std::mutex> l(owSiteMx); auto it = owSites.find({cx, cz}); if (it != owSites.end()) return it->second;
  if (owSites.size() > 60) for (auto q = owSites.begin(); q != owSites.end();) { if (std::abs((long long)(q->first.first - cx)) > 4 || std::abs((long long)(q->first.second - cz)) > 4) q = owSites.erase(q); else ++q; }   // a long flight does not collect them
  owSites[{cx, cz}] = p; return p;
}
static const std::shared_ptr<OwSite>& owSiteOf(double X, double Z) {
  struct E { int64_t cx = 0, cz = 0; uint32_t gen = 0; std::shared_ptr<OwSite> s; }; static thread_local E T[16]; const int64_t cx = (int64_t)std::floor(X / OW_SITE), cz = (int64_t)std::floor(Z / OW_SITE); E& e = T[((uint32_t)cx & 3) << 2 | ((uint32_t)cz & 3)];
  if (e.gen != ow.gen || e.cx != cx || e.cz != cz || !e.s) { e.s = owSiteAt(cx, cz); e.cx = cx; e.cz = cz; e.gen = ow.gen; } return e.s;
}
static bool owNearBase(const OwSite& s, float x, float z, float m) { if (!s.ok) return false; float u, v; s.b.local(x, z, u, v); if (std::fabs(u) < AB_HL + 30 + m && v > -26 - m && v < AB_APR + 14 + m) return true; for (int i = 0; i < s.np; i++) if (std::hypot(x - s.p[i].x, z - s.p[i].z) < s.p[i].r + m * .4f) return true; return false; }
static float owHAbs(double X, double Z) {
  OwW W; float h = owRaw(X, Z, W); const OwSite& s = *owSiteOf(X, Z);
  if (s.ok) { const float x = (float)(X - s.x), z = (float)(Z - s.z); if (std::fabs(x) < 700.f && std::fabs(z) < 700.f) {
      float u, v; s.b.local(x, z, u, v); const float a = std::max(0.f, std::fabs(u) - AB_HL - 14.f), b = v < 0 ? std::max(0.f, -v - 24.f) : std::max(0.f, v - AB_APR - 8.f), R = 130.f; if (a < R && b < R) h = lerpf(s.b.h, h, tsm(0.f, R, std::sqrt(a * a + b * b)));
      for (int i = 0; i < s.np; i++) { const Pad& p = s.p[i]; const float dx = x - p.x, dz = z - p.z, d2 = dx * dx + dz * dz, Q_ = p.r + 34.f; if (d2 < Q_ * Q_) h = lerpf(p.h, h, tsm(p.r, Q_, std::sqrt(d2))); } } }
  return std::max(h, OW_WL - 34.f);
}
static float owH(float x, float z) { return owHAbs(gOX + x, gOZ + z); }

// ---------- colours
static void owPal(const OwW& W, TPal& o) {   // the palette at a point, for the radar, the dust and the tyre tracks
  V3 c[8]; int k = 0; float best = 0; o.lava = false; for (int i = 0; i < W.n; i++) { const TPal& P = TPAL[W.c[i]->land]; const uint32_t q[8] = {P.shore, P.low, P.mid, P.rock, P.high, P.bed, P.deep, P.water}; for (k = 0; k < 8; k++) c[k] += rgbV(q[k]) * W.w[i]; if (W.w[i] > best) { best = W.w[i]; o.lava = P.lava; } }
  auto pk = [&](V3 v) { return (uint32_t)(clampf(v.x, 0, 1) * 255) << 16 | (uint32_t)(clampf(v.y, 0, 1) * 255) << 8 | (uint32_t)(clampf(v.z, 0, 1) * 255); }; o.shore = pk(c[0]); o.low = pk(c[1]); o.mid = pk(c[2]); o.rock = pk(c[3]); o.high = pk(c[4]); o.bed = pk(c[5]); o.deep = pk(c[6]); o.water = pk(c[7]);
}
static void owColor(float h, float ny, float cav, float x, float z, uint8_t* o) {   // terrainColor, mixed from the lands that meet here. Soil changes in ragged patches, not in one even fade
  const double X = gOX + x, Z = gOZ + z; OwW W; owLands(X, Z, W); const float nz = oNoise(X * .045, Z * .045, owS(30)) - .5f, nz2 = oNoise(X * .17, Z * .17, owS(31)) - .5f, slope = 1.f - ny; V3 c; float rockW = 0;
  if (W.n > 1) { const float pt = oFbm(X * .011, Z * .011, 3, owS(32)) - .5f; float s = 0; for (int i = 0; i < W.n; i++) { W.w[i] = std::max(0.f, W.w[i] + ((W.c[i]->cx + W.c[i]->cz * 3) & 1 ? pt : -pt) * 1.1f * W.w[i] * (1 - W.w[i]) * 2.f); W.w[i] = tsm(.02f, .98f, W.w[i]); s += W.w[i]; } for (int i = 0; i < W.n; i++) W.w[i] /= std::max(s, 1e-4f); }
  for (int i = 0; i < W.n; i++) { const TP& P = TERR[W.c[i]->land]; const TPal& C = TPAL[W.c[i]->land]; V3 q; float rk = 0;
    if (h < OW_WL) q = tmixv(rgbV(C.bed), rgbV(C.deep), tsm(0.f, 16.f, OW_WL - h));
    else { const float hh = h + nz * 16.f, base = P.style == TS_ISLES ? 0.f : 0.f; (void)base; q = rgbV(C.low); q = tmixv(q, rgbV(C.mid), tsm(P.snowH * .22f > 70.f ? 70.f : P.snowH * .22f, P.snowH * .6f > 150.f ? 150.f : P.snowH * .6f, hh) * (P.snowH > 5000 ? .75f : 1.f)); q = tmixv(q, rgbV(C.shore), 1.f - tsm(OW_WL + .5f, OW_WL + 4.f + nz * 2.5f, h + nz * 3.f));
      rk = tsm(.13f, .42f, slope + nz * .16f + nz2 * .1f); const float sn = tsm(P.snowH, P.snowH + 28.f, hh + nz2 * 10.f) * (1.f - tsm(.32f, .6f, slope)); q = tmixv(q, rgbV(C.high), sn); rk *= 1.f - .75f * sn; }
    c += q * W.w[i]; rockW += rk * W.w[i]; }
  c = c * ((.93f + nz2 * .24f) * clampf(1.f - cav * .05f, .72f, 1.18f)); auto b = [](float v) { return (uint8_t)(clampf(v, 0.f, 1.f) * 255.f); }; o[0] = b(c.x); o[1] = b(c.y); o[2] = b(c.z); o[3] = (uint8_t)(rockW * 255.f);
}
