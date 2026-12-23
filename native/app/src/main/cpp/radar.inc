// ---- radar.inc: round minimap on the left of the HUD. It turns with the camera (up = the way you are looking), shows the terrain around you
// (water, lowland, rock, snow, lit from the sun), and marks enemy jets, drones, the boss, tanks, outposts and incoming missiles.
// A sweep line passes round every 2.6 s and blips glow as it crosses them. Things beyond the range sit on the rim, smaller and dimmer.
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
static bool radarTap(float x, float y) {   // true (and zoom cycled) when the touch lands on the radar disc
  if (!SAVE.set.radar) return false; const float R = 12.f * U, cx = 4.f * U + R, cy = 25.f * U + R; float dx = x - cx, dy = y - cy;
  if (dx * dx + dy * dy > (R + 1.5f * U) * (R + 1.5f * U)) return false; radarZoom = (radarZoom + 1) % 3; return true;
}
static void drawRadar() {
  if (!SAVE.set.radar || S.state != 1) return;
  const float R = 12.f * U, cx = 4.f * U + R, cy = 25.f * U + R, RNG = RADAR_RNG[radarZoom];
  V3 P = focusPos(), fH(camFwd.x, 0, camFwd.z); if (fH.len() < .15f) fH = V3(fwdV.x, 0, fwdV.z); fH = fH.len() < .05f ? V3(0, 0, -1) : fH.norm();
  V3 rH(-fH.z, 0, fH.x); const float k = R / RNG;
  auto place = [&](V3 w, float& x, float& y) -> bool {
    V3 d = w - P; float a = d.dot(rH), b = d.dot(fH), dist = std::sqrt(a * a + b * b); bool in = dist <= RNG * .97f; float s = in ? 1.f : RNG * .97f / std::max(dist, 1.f);
    x = cx + a * s * k; y = cy - b * s * k; return in;
  };
  radarDisc(cx, cy, R + .5f * U, rgba(C_INK, .72f));
  // terrain backdrop: a coarse grid in the radar's own (rotating) frame, shaded by slope against the sun
  { const int G = 21; static float hs[(G + 2) * (G + 2)]; const float step = 2 * RNG / G;
    for (int j = 0; j < G + 2; j++) for (int i = 0; i < G + 2; i++) { V3 w = P + rH * ((i - 1 - G / 2) * step) + fH * ((G / 2 - (j - 1)) * step); hs[j * (G + 2) + i] = terrainHFast(w.x, w.z); }   // perf: cached clipmap heights
    V3 sd = env.sunD; float sa = sd.dot(rH), sb = sd.dot(fH), cell = 2 * R / G; const uint32_t lo = gTPal.low, mi = gTPal.mid, rk = gTPal.rock, hi = gTPal.high;
    for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) {
      float x = cx + (i - G / 2) * cell, y = cy + (j - G / 2) * cell; float dx = x - cx, dy = y - cy; if (std::sqrt(dx * dx + dy * dy) > R - cell * .25f) continue;
      auto H = [&](int ii, int jj) { return hs[(jj + 1) * (G + 2) + ii + 1]; };
      float h = H(i, j), dhda = (H(i + 1, j) - H(i - 1, j)) / (2 * step), dhdb = (H(i, j - 1) - H(i, j + 1)) / (2 * step); uint32_t c;
      if (h <= gTP.wl + .4f) c = gTPal.lava ? 0xb8400f : radarMixC(gTPal.deep, gTPal.water, clampf((h - (gTP.wl - 30.f)) / 30.f, 0.f, 1.f) * .6f + .15f);
      else { float t = clampf((h - gTP.wl) / 330.f, 0.f, 1.f); c = t < .36f ? radarMixC(lo, mi, t / .36f) : t < .7f ? radarMixC(mi, rk, (t - .36f) / .34f) : radarMixC(rk, hi, (t - .7f) / .3f);
        float l = clampf(.78f + (-dhda * sa - dhdb * sb) * 1.5f, .45f, 1.25f); c = radarMixC(0x000000, c, clampf(l, 0.f, 1.f)); if (l > 1.f) c = radarMixC(c, 0xffffff, (l - 1.f) * .6f); }
      fillRect(x - cell * .5f, y - cell * .5f, cell + .6f, cell + .6f, rgba(c, .9f));
    } }
  // range rings, cardinal ticks
  radarRing(cx, cy, R * .333f - .08f * U, R * .333f + .08f * U, rgba(C_HUD, .16f), 28); radarRing(cx, cy, R * .666f - .08f * U, R * .666f + .08f * U, rgba(C_HUD, .16f), 32);
  fillRect(cx - .08f * U, cy - R, .16f * U, 2 * R, rgba(C_HUD, .1f)); fillRect(cx - R, cy - .08f * U, 2 * R, .16f * U, rgba(C_HUD, .1f));
  // sweep
  float sw = std::fmod(S.t * 2.4f, 6.2832f);
  for (int s = 0; s < 7; s++) { float a0 = sw - s * .13f, a1 = a0 - .13f, f = 1.f - s / 7.f;
    fillQuad(V3(cx, cy, 0), V3(cx + std::cos(a0) * R, cy + std::sin(a0) * R, 0), V3(cx + std::cos(a1) * R, cy + std::sin(a1) * R, 0), V3(cx, cy, 0), rgba(0x66ffb0, .16f * f)); }
  fillQuad(V3(cx, cy, 0), V3(cx + std::cos(sw) * R, cy + std::sin(sw) * R, 0), V3(cx + std::cos(sw) * R - std::sin(sw) * .22f * U, cy + std::sin(sw) * R + std::cos(sw) * .22f * U, 0), V3(cx, cy, 0), rgba(0x9affc8, .5f));
  auto glow = [&](float x, float y) { float a = std::atan2(y - cy, x - cx); float age = std::fmod(sw - a + 12.566f, 6.2832f) / 6.2832f; return .55f + .45f * (1.f - age); };   // brightest right after the sweep passes
  const uint32_t RED = 0xff3a2a, ORG = 0xff8a1e;
  // outposts and camps (mission targets), tanks. Objectives beyond the range become an arrow on the rim that points at them.
  float nearOut = 1e9f;
  for (Target* t : targets) {
    if (!t->alive || t->deco) continue; float x, y; bool in = place(t->center, x, y);
    if (!in) {
      V3 d = t->center - P; float dist = std::sqrt(d.x * d.x + d.z * d.z); nearOut = std::min(nearOut, dist);
      float ax = x - cx, ay = y - cy, al = std::max(1e-3f, std::sqrt(ax * ax + ay * ay)); float ux = ax / al, uy = ay / al, g = glow(x, y);
      float rx = cx + ux * (R - 1.1f * U), ry = cy + uy * (R - 1.1f * U); uint32_t c = t->tank ? ORG : C_AMBER;
      radarTri(rx, ry, ux, uy, 1.35f * U, rgba(0x000000, .85f)); radarTri(rx, ry, ux, uy, 1.05f * U, rgba(c, .55f + .45f * g)); continue;
    }
    if (t->tank) { float s = .75f * U, g = glow(x, y); fillRect(x - s, y - s, 2 * s, 2 * s, rgba(0x000000, .8f * g)); fillRect(x - s * .7f, y - s * .7f, s * 1.4f, s * 1.4f, rgba(ORG, g)); }
    else { float s = 1.25f * U, g = glow(x, y); radarDiamond(x, y, s + .25f * U, rgba(0x000000, .8f * g)); radarDiamond(x, y, s, rgba(C_AMBER, g)); radarDiamond(x, y, s * .45f, rgba(0x000000, .85f * g)); }
  }
  if (racing() && S.ringI < (int)raceRings.size()) { float x, y; place(raceRings[S.ringI].pos, x, y); radarRing(x, y, 1.0f * U, 1.5f * U, rgba(0x38e8ff, .95f), 14); }
  if (ally.on && ally.alive && !ally.done) { float x, y; bool in = place(ally.p, x, y); float s = (in ? 1.5f : 1.f) * U; radarDiamond(x, y, s + .3f * U, rgba(0x000000, .9f)); radarDiamond(x, y, s, rgba(0x38e8a0, 1)); radarDiamond(x, y, s * .4f, rgba(0x000000, .9f)); }   // friendly: green
  // aircraft
  for (const Enemy& e : enemies) {
    if (!e.alive) continue; float x, y; bool in = place(e.p, x, y); float g = glow(x, y) * (in ? 1.f : .6f), s = (in ? 1.15f : .75f) * U * (e.type == EN_DRONE ? .75f : 1.f);
    float ha = e.fwd.dot(rH), hb = e.fwd.dot(fH); radarTri(x, y, ha, -hb, s * 1.12f, rgba(0x000000, .85f * g)); radarTri(x, y, ha, -hb, s, rgba(RED, g));
    float dy = e.p.y - P.y; if (in && std::fabs(dy) > 70.f) fillRect(x - .45f * U, y + (dy > 0 ? -s * 1.9f : s * 1.6f), .9f * U, .22f * U, rgba(RED, g));   // small bar above / below: higher or lower than you
  }
  if (bs.on && !bs.dead) { float x, y; bool in = place(bs.p, x, y); float pulse = .6f + .4f * std::sin(S.t * 7.f), s = (in ? 2.1f : 1.4f) * U;
    radarDiamond(x, y, s + .35f * U, rgba(0x000000, .85f)); radarDiamond(x, y, s, rgba(RED, .6f + .4f * pulse)); radarDiamond(x, y, s * .5f, rgba(0xffe0d0, 1)); }
  for (const EMsl& m : emsls) { if (m.life <= 0) continue; float x, y; if (!place(m.p, x, y)) continue; float a = .5f + .5f * std::sin(S.t * 18.f); fillRect(x - .35f * U, y - .35f * U, .7f * U, .7f * U, rgba(0xffe14a, .5f + .5f * a)); }
  // you
  radarTri(cx, cy, 0, -1, 1.35f * U, rgba(0x000000, .9f)); radarTri(cx, cy, 0, -1, 1.05f * U, rgba(C_HUD, 1));
  radarRing(cx, cy, R, R + .5f * U, rgba(C_HUD, .92f), 44); fillRect(cx - .3f * U, cy - R - .9f * U, .6f * U, 1.6f * U, rgba(C_AMBER, 1));   // rim, with a tick at the forward direction
  char zl[40]; std::snprintf(zl, 40, "RADAR %.1fKM", RNG / 1000.f); drawText(zl, cx, cy + R + 1.6f * U, 1.7f * U, rgba(C_HAZE, 1), 1);
  if (nearOut < 1e8f) { std::snprintf(zl, 40, "GOAL %.1fKM", nearOut / 1000.f); drawText(zl, cx, cy + R + 3.8f * U, 1.7f * U, rgba(C_AMBER, 1), 1); }
}
