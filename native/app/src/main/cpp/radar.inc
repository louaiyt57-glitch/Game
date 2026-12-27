// ---- radar.inc: round minimap on the left of the HUD. It turns with the camera (up = the way you are looking), shows the terrain around you
// as a smooth shaded map (a polar mesh with per-vertex colours: water, lowland, rock, snow, lit from the sun, softly toned down so marks pop),
// and marks enemy jets, drones, the boss, tanks, outposts and incoming missiles. A soft sweep passes round and blips brighten as it crosses
// them. Things beyond the range sit on the rim, smaller and dimmer; far objectives get a rim arrow. Tap the disc to change the range.
static void radarDisc(float cx, float cy, float r, uint32_t col, int seg = 32) {
  for (int k = 0; k < seg; k++) {
    float a0 = k * 6.2832f / seg, a1 = (k + 1) * 6.2832f / seg;
    fillQuad(V3(cx, cy, 0), V3(cx + std::cos(a0) * r, cy + std::sin(a0) * r, 0), V3(cx + std::cos(a1) * r, cy + std::sin(a1) * r, 0), V3(cx, cy, 0), col);
  }
}
static void radarRing(float cx, float cy, float r0, float r1, uint32_t col, int seg = 40) {
  for (int k = 0; k < seg; k++) {
    float a0 = k * 6.2832f / seg, a1 = (k + 1) * 6.2832f / seg, c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
    fillQuad(V3(cx + c0 * r0, cy + s0 * r0, 0), V3(cx + c0 * r1, cy + s0 * r1, 0), V3(cx + c1 * r1, cy + s1 * r1, 0), V3(cx + c1 * r0, cy + s1 * r0, 0), col);
  }
}
static void radarTri(float x, float y, float dx, float dy, float s, uint32_t col) {   // arrow-head pointing along (dx,dy)
  float l = std::sqrt(dx * dx + dy * dy); if (l < 1e-4f) { dx = 0; dy = -1; } else { dx /= l; dy /= l; }
  float px = -dy, py = dx;
  fillQuad(V3(x + dx * s * 1.3f, y + dy * s * 1.3f, 0), V3(x - dx * s * .8f + px * s * .85f, y - dy * s * .8f + py * s * .85f, 0), V3(x - dx * s * .35f, y - dy * s * .35f, 0), V3(x - dx * s * .8f - px * s * .85f, y - dy * s * .8f - py * s * .85f, 0), col);
}
static void radarDiamond(float x, float y, float s, uint32_t col) { fillQuad(V3(x, y - s, 0), V3(x + s, y, 0), V3(x, y + s, 0), V3(x - s, y, 0), col); }
static uint32_t radarMixC(uint32_t a, uint32_t b, float t) {
  auto ch = [&](int sh) { return (uint32_t)(((a >> sh) & 255) * (1 - t) + ((b >> sh) & 255) * t); };
  return (ch(16) << 16) | (ch(8) << 8) | ch(0);
}
static int radarZoom = 1; static const float RADAR_RNG[3] = {600.f, 1150.f, 2300.f};   // tap the radar to cycle: close / normal / far
static void radarGeom(float& R, float& cx, float& cy) { R = 11.2f * U; cx = 17.4f * U; cy = 15.6f * U; }   // top left corner, inside a steel bezel
static bool radarTap(float x, float y) {   // true (and zoom cycled) when the touch lands on the radar disc
  if (!SAVE.set.radar) return false; float R, cx, cy; radarGeom(R, cx, cy); float dx = x - cx, dy = y - cy;
  if (dx * dx + dy * dy > (R + 3.f * U) * (R + 3.f * U)) return false; radarZoom = (radarZoom + 1) % 3; return true;
}
static inline void radarTriC(float ax, float ay, uint32_t ca, float bx, float by, uint32_t cb, float qx, float qy, uint32_t cq) { uiTri(ax, ay, ca, bx, by, cb, qx, qy, cq); }
// terrain map: world-aligned polar grid around the player, sampled only when you have moved a little or the range changed (cheap), then
// turned to the view every frame. Each vertex carries its colour, so the GPU blends it smoothly - no blocky mosaic.
static uint32_t radarKey() { return owOn ? 0x4f570000u + ow.gen : gTPal.low ^ (gTPal.water << 1) ^ (uint32_t)SAVE.map; }
static const int RD_NR = 14, RD_NS = 48;
static float rdOx[RD_NR + 1][RD_NS], rdOz[RD_NR + 1][RD_NS]; static uint32_t rdCol[RD_NR + 1][RD_NS]; static V3 rdP(1e9f, 0, 0); static float rdRng = -1, rdT = -1; static uint32_t rdMap = 0xffffffffu;
static void radarShift(float dx, float dz) { rdP.x -= dx; rdP.z -= dz; }
static uint32_t radarLandC(float h, float lit, const TPal& gTPal) {
  uint32_t c;
  if (h <= gTP.wl + .4f) { float d = clampf((h - (gTP.wl - 40.f)) / 40.f, 0.f, 1.f); c = gTPal.lava ? radarMixC(0x7a2a10, 0xd8641e, d) : radarMixC(radarMixC(gTPal.deep, 0x16365e, .35f), radarMixC(gTPal.water, 0x3a7fb8, .3f), d * .7f + .2f); lit = 1.f; }
  else { float t = clampf((h - gTP.wl) / 330.f, 0.f, 1.f); c = t < .36f ? radarMixC(gTPal.low, gTPal.mid, t / .36f) : t < .7f ? radarMixC(gTPal.mid, gTPal.rock, (t - .36f) / .34f) : radarMixC(gTPal.rock, gTPal.high, (t - .7f) / .3f);
    float lum = (((c >> 16) & 255) * .3f + ((c >> 8) & 255) * .59f + (c & 255) * .11f) / 255.f;
    c = lum > .72f ? radarMixC(c, 0xdfe8f6, .25f) : radarMixC(c, 0x3a4a5e, .22f); }   // a map, not a photo: calmer, a little toward slate (snow stays a clean cool white)
  c = radarMixC(radarMixC(0x0a1014, c, clampf(lit, 0.f, 1.f)), 0x1b272e, .62f);   // a dark instrument dial: the land is only a hint, the marks stand out
  if (lit > 1.f) c = radarMixC(c, 0xf2f4ff, std::min(.35f, (lit - 1.f) * .7f));
  return c;
}
static void radarSample(V3 P, float RNG) {   // heights on the polar grid, one light blur (broad shapes read better than every gully), then slope light from the grid itself
  rdP = P; rdRng = RNG; rdT = S.t; rdMap = radarKey(); V3 sd(env.sunD.x, 0, env.sunD.z); sd = sd.len() < .05f ? V3(.6f, 0, .8f) : sd.norm();
  static float h0[RD_NR + 1][RD_NS], h1[RD_NR + 1][RD_NS]; const float dr = RNG / RD_NR, dth = 6.2832f / RD_NS;
  for (int i = 0; i <= RD_NR; i++) for (int j = 0; j < RD_NS; j++) {
    float a = j * dth, r = dr * i, ox = std::cos(a) * r, oz = std::sin(a) * r; rdOx[i][j] = ox; rdOz[i][j] = oz;
    h0[i][j] = (i == 0 && j > 0) ? h0[0][0] : terrainHFast(P.x + ox, P.z + oz);   // perf: cached clipmap heights
  }
  for (int i = 0; i <= RD_NR; i++) for (int j = 0; j < RD_NS; j++) {
    if (i == 0) { h1[0][j] = h0[0][0]; continue; } int jm = (j + RD_NS - 1) % RD_NS, jp = (j + 1) % RD_NS, ii = std::min(i + 1, RD_NR);
    h1[i][j] = h0[i][j] * .4f + (h0[i][jm] + h0[i][jp]) * .15f + (h0[i - 1][j] + h0[ii][j]) * .15f; }
  for (int i = 0; i <= RD_NR; i++) for (int j = 0; j < RD_NS; j++) {
    float lit = .86f;
    if (i > 0) { int jm = (j + RD_NS - 1) % RD_NS, jp = (j + 1) % RD_NS, ii = std::min(i + 1, RD_NR); float a = j * dth, cr = std::cos(a), sr = std::sin(a);
      float dhr = (h1[ii][j] - h1[i - 1][j]) / (dr * (ii - i + 1)), dht = (h1[i][jp] - h1[i][jm]) / (2.f * dr * i * dth);
      float gx = dhr * cr - dht * sr, gz = dhr * sr + dht * cr; lit = .86f + (gx * sd.x + gz * sd.z) * 1.6f; }
    lit = clampf(lit, .5f, 1.3f); if (i == RD_NR) lit *= .8f; else if (i == RD_NR - 1) lit *= .93f;   // soft vignette at the rim
    if (owOn) { OwW W; static TPal q; owLands(gOX + P.x + rdOx[i][j], gOZ + P.z + rdOz[i][j], W); owPal(W, q); rdCol[i][j] = radarLandC(h1[i][j], lit, q); }
    else rdCol[i][j] = radarLandC(h1[i][j], lit, gTPal);
  }
}
static void drawRadar() {
  if (!SAVE.set.radar || S.state != 1) return;
  float R, cx, cy; radarGeom(R, cx, cy); const float RNG = RADAR_RNG[radarZoom];
  V3 P = focusPos(), fH(camFwd.x, 0, camFwd.z); if (fH.len() < .15f) fH = V3(fwdV.x, 0, fwdV.z); fH = fH.len() < .05f ? V3(0, 0, -1) : fH.norm();
  V3 rH(-fH.z, 0, fH.x); const float k = R / RNG;
  auto place = [&](V3 w, float& x, float& y) -> bool {
    V3 d = w - P; float a = d.dot(rH), b = d.dot(fH), dist = std::sqrt(a * a + b * b); bool in = dist <= RNG * .97f; float s = in ? 1.f : RNG * .97f / std::max(dist, 1.f);
    x = cx + a * s * k; y = cy - b * s * k; return in;
  };
  const uint32_t NAVY = 0x060b0e;
  radarDisc(cx, cy, R + .4f * U, rgba(0x0d1418, .92f), 40);
  // terrain
  { V3 dP = P - rdP; if (rdRng != RNG || rdT < 0 || rdMap != radarKey() || S.t < rdT || S.t - rdT > .6f || dP.x * dP.x + dP.z * dP.z > (RNG / RD_NR * .2f) * (RNG / RD_NR * .2f)) radarSample(P, RNG);
    static float sx[RD_NR + 1][RD_NS], sy[RD_NR + 1][RD_NS]; float offx = rdP.x - P.x, offz = rdP.z - P.z;
    for (int i = 0; i <= RD_NR; i++) for (int j = 0; j < RD_NS; j++) {
      float ox = rdOx[i][j] + offx, oz = rdOz[i][j] + offz, a = ox * rH.x + oz * rH.z, b = ox * fH.x + oz * fH.z, x = a * k, y = -b * k;
      if (i == RD_NR) { float l = std::sqrt(x * x + y * y); if (l > 1e-3f) { x *= R / l; y *= R / l; } }   // keep the rim a clean circle
      sx[i][j] = cx + x; sy[i][j] = cy + y; }
    const float AL = .96f;
    for (int i = 0; i < RD_NR; i++) for (int j = 0; j < RD_NS; j++) { int j1 = (j + 1) % RD_NS;
      uint32_t c00 = rgba(rdCol[i][j], AL), c01 = rgba(rdCol[i][j1], AL), c10 = rgba(rdCol[i + 1][j], AL), c11 = rgba(rdCol[i + 1][j1], AL);
      if (i == 0) radarTriC(cx + (rdP.x - P.x) * rH.x * k + (rdP.z - P.z) * rH.z * k, cy - ((rdP.x - P.x) * fH.x + (rdP.z - P.z) * fH.z) * k, c00, sx[1][j], sy[1][j], c10, sx[1][j1], sy[1][j1], c11);
      else { radarTriC(sx[i][j], sy[i][j], c00, sx[i + 1][j], sy[i + 1][j], c10, sx[i + 1][j1], sy[i + 1][j1], c11); radarTriC(sx[i][j], sy[i][j], c00, sx[i + 1][j1], sy[i + 1][j1], c11, sx[i][j1], sy[i][j1], c01); }
    } }
  // view cone and one faint mid-range ring
  { float h = .62f; uint32_t c0 = rgba(0xffffff, .13f), c1 = rgba(0xffffff, 0);
    radarTriC(cx, cy, c0, cx + std::sin(-h) * R, cy - std::cos(-h) * R, c1, cx, cy - R, c1); radarTriC(cx, cy, c0, cx, cy - R, c1, cx + std::sin(h) * R, cy - std::cos(h) * R, c1); }
  radarRing(cx, cy, R * .5f - .06f * U, R * .5f + .06f * U, rgba(0xffffff, .16f), 36);
  // sweep: a soft fading wedge with a gentle leading edge
  float sw = std::fmod(S.t * 2.2f, 6.2832f);
  { const int N = 10; const float span = 1.1f; for (int s = 0; s < N; s++) { float a0 = sw - span * s / N, a1 = sw - span * (s + 1) / N, f0 = 1.f - (float)s / N, f1 = 1.f - (float)(s + 1) / N;
      radarTriC(cx, cy, rgba(0x9af0d0, .05f * f0), cx + std::cos(a0) * R, cy + std::sin(a0) * R, rgba(0x9af0d0, .2f * f0 * f0), cx + std::cos(a1) * R, cy + std::sin(a1) * R, rgba(0x9af0d0, .2f * f1 * f1)); }
    float c = std::cos(sw), sn = std::sin(sw), w = .12f * U; fillQuad(V3(cx - sn * w, cy + c * w, 0), V3(cx + c * R - sn * w, cy + sn * R + c * w, 0), V3(cx + c * R + sn * w, cy + sn * R - c * w, 0), V3(cx + sn * w, cy - c * w, 0), rgba(0xc8fff0, .38f)); }
  auto glow = [&](float x, float y) { float a = std::atan2(y - cy, x - cx); float age = std::fmod(sw - a + 12.566f, 6.2832f) / 6.2832f; return .72f + .28f * (1.f - age); };   // brightest right after the sweep passes
  const uint32_t RED = 0xff4a3c, ORG = 0xff9a3a, AMB = 0xffbe55;
  // outposts and camps (mission targets), tanks. Objectives beyond the range become an arrow on the rim that points at them.
  float nearOut = 1e9f;
  for (Target* t : targets) {
    if (!t->alive || t->deco) continue; float x, y; bool in = place(t->center, x, y);
    if (!in) {
      V3 d = t->center - P; float dist = std::sqrt(d.x * d.x + d.z * d.z); nearOut = std::min(nearOut, dist);
      float ax = x - cx, ay = y - cy, al = std::max(1e-3f, std::sqrt(ax * ax + ay * ay)); float ux = ax / al, uy = ay / al, g = glow(x, y);
      float rx = cx + ux * (R - 1.2f * U), ry = cy + uy * (R - 1.2f * U); uint32_t c = t->tank ? ORG : AMB;
      radarTri(rx, ry, ux, uy, 1.4f * U, rgba(NAVY, .9f)); radarTri(rx, ry, ux, uy, 1.05f * U, rgba(c, .7f + .3f * g)); continue;
    }
    if (t->tank) { float s = .8f * U, g = glow(x, y); rRect(x - s - .25f * U, y - s - .25f * U, 2 * s + .5f * U, 2 * s + .5f * U, s * .5f, rgba(NAVY, .9f)); rRect(x - s, y - s, 2 * s, 2 * s, s * .4f, rgba(ORG, .75f + .25f * g)); }
    else { float s = 1.25f * U, g = glow(x, y); radarDiamond(x, y, s + .35f * U, rgba(NAVY, .9f)); radarDiamond(x, y, s, rgba(AMB, .75f + .25f * g)); radarDiamond(x, y, s * .42f, rgba(NAVY, .9f)); }
  }
  if (racing() && S.ringI < (int)raceRings.size()) { float x, y; place(raceRings[S.ringI].pos, x, y); radarRing(x, y, .85f * U, 1.65f * U, rgba(NAVY, .85f), 18); radarRing(x, y, 1.0f * U, 1.5f * U, rgba(0x5ae8ff, 1), 18); }
  if (ally.on && ally.alive && !ally.done) { float x, y; bool in = place(ally.p, x, y); float s = (in ? 1.5f : 1.f) * U; radarDiamond(x, y, s + .35f * U, rgba(NAVY, .9f)); radarDiamond(x, y, s, rgba(0x4ee8a8, 1)); radarDiamond(x, y, s * .4f, rgba(NAVY, .9f)); }   // friendly: green
  // aircraft
  for (const Enemy& e : enemies) {
    if (!e.alive) continue; float x, y; bool in = place(e.p, x, y); float g = glow(x, y) * (in ? 1.f : .7f), s = (in ? 1.15f : .8f) * U * (e.type == EN_DRONE ? .78f : 1.f);
    float ha = e.fwd.dot(rH), hb = e.fwd.dot(fH); radarTri(x, y, ha, -hb, s + .38f * U, rgba(NAVY, .9f)); radarTri(x, y, ha, -hb, s, rgba(RED, .7f + .3f * g));
    float dy = e.p.y - P.y; if (in && std::fabs(dy) > 70.f) { float by = y + (dy > 0 ? -s * 2.0f : s * 1.7f); rRect(x - .55f * U, by - .05f * U, 1.1f * U, .42f * U, .2f * U, rgba(NAVY, .85f)); rRect(x - .45f * U, by + .04f * U, .9f * U, .24f * U, .12f * U, rgba(RED, g)); }   // small bar above / below: higher or lower than you
  }
  if (bs.on && !bs.dead) { float x, y; bool in = place(bs.p, x, y); float pulse = .6f + .4f * std::sin(S.t * 6.f), s = (in ? 2.1f : 1.4f) * U;
    radarDiamond(x, y, s + .4f * U, rgba(NAVY, .9f)); radarDiamond(x, y, s, rgba(RED, .65f + .35f * pulse)); radarDiamond(x, y, s * .45f, rgba(0xffe6da, 1)); }
  for (const EMsl& m : emsls) { if (m.life <= 0) continue; float x, y; if (!place(m.p, x, y)) continue; float a = .5f + .5f * std::sin(S.t * 16.f), r = .55f * U;
    rRect(x - r - .2f * U, y - r - .2f * U, 2 * r + .4f * U, 2 * r + .4f * U, r + .2f * U, rgba(NAVY, .85f)); rRect(x - r, y - r, 2 * r, 2 * r, r, rgba(0xffe46a, .55f + .45f * a)); }
  // you
  radarTri(cx, cy + .2f * U, 0, -1, 1.45f * U, rgba(NAVY, .95f)); radarTri(cx, cy + .2f * U, 0, -1, 1.05f * U, rgba(0xffffff, 1));
  // compass letters and heading ticks turn with you inside the bezel; the cyan notch on top is your nose
  { static const char* const L[4] = {"N", "E", "S", "W"}; const V3 no(0, 0, -1); const float n0 = std::atan2(-no.dot(fH), no.dot(rH));
    for (int k = 0; k < 24; k++) { if (k % 6 == 0) continue; float a = n0 + k * 6.2832f / 24, c = std::cos(a), sn = std::sin(a), r0 = R - (k % 3 ? .9f : 1.5f) * U, w = .09f * U; fillQuad(V3(cx + c * r0 - sn * w, cy + sn * r0 + c * w, 0), V3(cx + c * R - sn * w, cy + sn * R + c * w, 0), V3(cx + c * R + sn * w, cy + sn * R - c * w, 0), V3(cx + c * r0 + sn * w, cy + sn * r0 - c * w, 0), rgba(0xbfe6ee, k % 3 ? .4f : .7f)); }
    for (int k = 0; k < 4; k++) { float a = n0 + k * PI_ * .5f; drawText(L[k], cx + std::cos(a) * (R - 1.9f * U), cy + std::sin(a) * (R - 1.9f * U) - 1.1f * U, 2.1f * U, rgba(k ? C_CYAN : 0xffffff, 1), 1, false, F_HEAVY); } }
  { const float D = (R / 111.f) * SK_RIM.w; skImg(SK_RIM, cx - D * .5f, cy - D * .5f, D, D); }
  { Pt p[3] = {{cx - 1.1f * U, cy - R - 1.7f * U}, {cx + 1.1f * U, cy - R - 1.7f * U}, {cx, cy - R + .5f * U}}; polyFill(p, 3, rgba(C_CYAN, 1), rgba(C_CYAN, 1)); }
  char zl[40]; std::snprintf(zl, 40, "%.1f KM", RNG / 1000.f); const float ly = cy + R + 3.2f * U, pz = 2.2f * U, h = 3.8f * U;   // range (tap the dial to change it) and the nearest target when it is off the dial
  if (nearOut < 1e8f) { char gl[40]; std::snprintf(gl, 40, "GOAL %.1f", nearOut / 1000.f); float w1 = heavyW(zl, pz), w = w1 + heavyW(gl, pz) + 5.6f * U; smokedBar(cx - w / 2, ly, w, h); drawText(zl, cx - w / 2 + 2.f * U, ly + .75f * U, pz, rgba(C_HUD, 1), 0, false, F_HEAVY); drawText(gl, cx + w / 2 - 2.f * U, ly + .75f * U, pz, rgba(AMB, 1), 2, false, F_HEAVY); }
  else { float w = heavyW(zl, pz) + 4.6f * U; smokedBar(cx - w / 2, ly, w, h); drawText(zl, cx, ly + .75f * U, pz, rgba(C_HUD, 1), 1, false, F_HEAVY); }
}
