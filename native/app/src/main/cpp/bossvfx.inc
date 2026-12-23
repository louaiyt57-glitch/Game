// ---- bossvfx.inc (owner: graphics): visual effects for the boss abilities, the boss-fight atmosphere and camera cues.
// Calling convention (iface.inc): every vfx* except vfxBurst / vfxGhost(al < 0) is called every frame from update code while the effect lives.
// The calls of one update frame are collected in gVfxNew; vfxFrame() (top of updateCamera, after the updates) makes them the list that is drawn,
// so an effect that is no longer called disappears by itself, and a paused game keeps its last picture. Everything is drawn by drawBossVfx() in the
// particle pass with two draw calls (an alpha-blended "paper" layer and an additive glow layer); dust, sand, leaves and snow are small flat motes
// of our own plus a few puffs in the shared smoke pool. Particle rates follow the effects setting (Q(): none at Off, half at Low).
// Look: calm cut-paper cartoon. Flat tones, soft edges, no comic words, no speed lines, no tall light beams.
// Parameters (bosses: please keep to these meanings):
//   vfxTelegraph(c, r, col, k)       c = centre (snapped to the ground when within 40 m of it), r = radius, k = 0..1 progress (1 = impact now)
//   vfxTornado(base, r, h, col, spin, al)  base on the ground, r = funnel radius at the top, h = height, spin = extra twist angle in radians
//                                    (the bands also turn by themselves), al = 0..1 fade
//   vfxShockRing(c, r, col, al)      c = centre on the ground, r = current radius (the band is about 5% of r wide, 6-16 m)
//   vfxBolt(a, b, col, w, al)        one lightning link a -> b, w = core half width in metres (1-2 reads well)
//   vfxBubble(c, r, col, al)         shield / mirror bubble of radius r around c
//   vfxGust(p, dir, w, col, al)      band starts at p; dir = band vector (its length is the band length; a unit vector means 420 m); w = band width
//   vfxGhost(p, r, col, al)          al >= 0: shimmer around a decoy of radius r; al < 0: one-shot pop
//   vfxBurst(p, r, col)              one-shot coloured burst of radius about r
//   vfxBossArena(k, col)             k 0..1 while a boss lives: fog and sky lean up to 8% toward col (eases in and out over about a second)
//   camCue(cue, at, dur)             CC_BOSS_INTRO: glance toward the boss, the player keeps full control; CC_BOSS_DOWN: slow follow of the falling
//                                    boss; CC_FINALE: a longer, wider one. `at` is followed live while the boss is up.
static int gCamCue = CC_NONE; static V3 gCamCueAt; static float gCamCueT = 0, gCamCueDur = 0;
enum { VX_TELE, VX_TORN, VX_SHOCK, VX_BOLT, VX_BUBBLE, VX_GHOST };
struct VfxCmd { int kind; V3 a, b; float r, h, w, al; uint32_t col; };
struct Mote { V3 p, v, ax; float life, max, s, rot, spin, curl; uint32_t col; int shape; };   // shape 0 leaf, 1 snow flake, 2 grain, 3 sparkle
static std::vector<VfxCmd> gVfxNew, gVfxDraw; static std::vector<Mote> gMotes; static float gVfxDt = 1 / 30.f;
static float gArenaK = 0, gArenaWant = 0, gArenaNewK = 0; static uint32_t gArenaCol = 0xffffff, gArenaNewCol = 0xffffff;
static GLuint gVfxVbo = 0; static int gVfxVerts = 0, gVfxPeakMotes = 0;   // last frame's vertex count and the most motes alive (harness numbers)
static const int MOTE_CAP = 160;
static void vfxForgetGl() { gVfxVbo = 0; }

static float vfxRate(float perSec) { float n = perSec * Q() * gVfxDt; int k = (int)n; if (frand() < n - k) k++; return (float)k; }   // particles to emit this frame
static uint32_t vfxShade(uint32_t c, float k) { V3 v = rgbV(c) * k; auto ch = [](float x) { return (uint32_t)(clampf(x, 0.f, 1.f) * 255.f + .5f); }; return ch(v.x) << 16 | ch(v.y) << 8 | ch(v.z); }
static void vfxMote(V3 p, V3 v, float life, float s, uint32_t col, int shape, V3 ax = V3(), float curl = 0) {
  if ((int)gMotes.size() >= MOTE_CAP) return;
  Mote m; m.p = p; m.v = v; m.ax = ax; m.life = m.max = life; m.s = s; m.rot = frand() * 6.2832f; m.spin = (frand() - .5f) * 7.f; m.curl = curl; m.col = col; m.shape = shape; gMotes.push_back(m);
}
static int vfxMoteShape() { int m = curMapIdx; return m == 2 ? 1 : (m == 1 || m == 4 || m == 7) ? 2 : (m == 3 || m == 6) ? 3 : 0; }   // snow on Frostbite, grains in sand and ash, pale motes at night, leaves elsewhere
static uint32_t vfxMoteCol(int shape, uint32_t col) {
  static const uint32_t leaf[4] = {0x7aa04a, 0x9ab454, 0xc8a048, 0x5e8a3e};
  uint32_t base = shape == 1 ? 0xf4f8ff : shape == 2 ? (curMapIdx == 4 ? 0x6a6260 : curMapIdx == 7 ? 0xb87a64 : 0xe0c48a) : shape == 3 ? 0xe8e4ff : leaf[(int)(frand() * 4) & 3];
  return plMix(base, col, shape == 0 ? .12f : .2f);
}
static uint32_t vfxDustCol(uint32_t col) { uint32_t g = curMapIdx == 2 ? 0xdde6f0 : curMapIdx == 4 ? 0x5c5654 : curMapIdx == 7 ? 0xa0705c : (curMapIdx == 3 || curMapIdx == 6) ? 0x6a6a80 : 0xc8b490; return plMix(g, col, .22f); }
static V3 vfxGroundPt(V3 c, float lift) { return V3(c.x, gH(c.x, c.z) + lift, c.z); }
static V3 vfxRandDir() { return V3(frand() - .5f, frand() - .5f, frand() - .5f).norm(); }

// ---------- the calls
static void vfxTelegraph(V3 c, float r, uint32_t col, float k) { if (r > .5f) gVfxNew.push_back({VX_TELE, c, V3(), r, 0, 0, clampf(k, 0.f, 1.f), col}); }
static void vfxTornado(V3 base, float r, float h, uint32_t col, float spin, float al) {
  al = clampf(al, 0.f, 1.f); if (al < .01f || r < .5f || h < 1.f) return;
  gVfxNew.push_back({VX_TORN, base, V3(), r, h, spin, al, col});
  if ((base - camPos).len2() > 1500.f * 1500.f) return;
  const uint32_t dc = vfxDustCol(col);
  for (int n = (int)vfxRate(18.f * al); n > 0; n--) {   // dust kicked up round the foot of the funnel, swirling outward
    float a = frand() * 6.2832f, rr = r * (.25f + .3f * frand()); V3 o(std::cos(a), 0, std::sin(a)), t(-o.z, 0, o.x); V3 q = vfxGroundPt(base + o * rr, 2.f);
    PEmit e; e.life = 1.1f + frand() * .6f; e.s0 = r * .25f; e.s1 = r * .7f; e.ease = true; e.spin = 1.2f; e.c0 = dc; e.c1 = vfxShade(dc, .8f); e.a = .45f * al; e.drag = 1.1f; e.g = 2.f;
    V3 v = t * (16.f + frand() * 10.f) + o * 8.f + V3(0, 6.f + frand() * 6.f, 0); pSmoke.emit(q, v.x, v.y, v.z, e); }
  const int sh = vfxMoteShape();
  for (int n = (int)vfxRate(12.f * al); n > 0; n--) {   // grains / flakes riding up the funnel
    float a = frand() * 6.2832f, y = frand() * h * .7f, rr = r * (.3f + .9f * std::pow(y / h, .85f)); V3 o(std::cos(a), 0, std::sin(a)), t(-o.z, 0, o.x);
    vfxMote(base + o * rr + V3(0, y, 0), t * (22.f + frand() * 14.f) + V3(0, 14.f + frand() * 10.f, 0), 1.4f + frand(), sh == 2 ? .9f : 1.5f, vfxMoteCol(sh, col), sh, V3(0, 1, 0), 1.6f); }
}
static void vfxShockRing(V3 c, float r, uint32_t col, float al) {
  al = clampf(al, 0.f, 1.f); if (al < .01f || r < 1.f) return;
  gVfxNew.push_back({VX_SHOCK, c, V3(), r, 0, 0, al, col});
  const uint32_t dc = vfxDustCol(col);
  for (int n = (int)vfxRate(34.f * al); n > 0; n--) {   // dust thrown up by the crest, only where it can be seen
    float a = frand() * 6.2832f; V3 o(std::cos(a), 0, std::sin(a)); V3 q = vfxGroundPt(c + o * r, 1.5f); if ((q - camPos).len2() > 900.f * 900.f) continue;
    PEmit e; e.life = 1.f + frand() * .5f; e.s0 = 5.f; e.s1 = 15.f; e.ease = true; e.spin = 1.f; e.c0 = dc; e.c1 = vfxShade(dc, .75f); e.a = .5f * al; e.drag = 1.4f; e.g = 1.5f;
    pSmoke.emit(q, o.x * 14.f, 5.f + frand() * 5.f, o.z * 14.f, e); }
}
static void vfxBolt(V3 a, V3 b, uint32_t col, float w, float al) { al = clampf(al, 0.f, 1.f); if (al > .01f) gVfxNew.push_back({VX_BOLT, a, b, 0, 0, std::max(.3f, w), al, col}); }
static void vfxBubble(V3 c, float r, uint32_t col, float al) { al = clampf(al, 0.f, 1.f); if (al > .01f && r > .5f) gVfxNew.push_back({VX_BUBBLE, c, V3(), r, 0, 0, al, col}); }
static void vfxGust(V3 p, V3 dir, float w, uint32_t col, float al) {
  al = clampf(al, 0.f, 1.f); if (al < .01f) return;
  float L = dir.len(); V3 D = L > 1e-4f ? dir * (1.f / L) : V3(0, 0, -1); if (L < 2.f) L = 420.f; w = std::max(10.f, w);
  V3 side = D.cross(V3(0, 1, 0)); if (side.len2() < 1e-4f) side = V3(1, 0, 0); side = side.norm(); V3 up = side.cross(D).norm();
  const int sh = vfxMoteShape(); const float sp = 42.f + 10.f * al;
  for (int n = (int)vfxRate((26.f + L * .04f) * al); n > 0; n--) {   // leaves / snow / sand drifting along the band, curling a little round its axis
    V3 q = p + D * (std::sqrt(frand()) * L * .95f) + side * ((frand() - .5f) * w) + up * ((frand() - .35f) * w * .4f);   // denser toward the far end (the player)
    if ((q - camPos).len2() > 700.f * 700.f) continue; float gy = gH(q.x, q.z) + 3.f; if (q.y < gy) q.y = gy;
    vfxMote(q, D * (sp + frand() * 22.f) + up * ((frand() - .5f) * 6.f), 1.6f + frand() * 1.2f, sh == 2 ? 1.7f : sh == 1 ? 2.1f : 2.6f, vfxMoteCol(sh, col), sh, D, 1.2f + frand());
  }
  for (int n = (int)vfxRate(7.f * al); n > 0; n--) {   // a few big soft dust puffs carried by the wind
    V3 q = p + D * (frand() * L * .8f) + side * ((frand() - .5f) * w * .8f) + up * ((frand() - .4f) * w * .25f); if ((q - camPos).len2() > 800.f * 800.f) continue; float gy = gH(q.x, q.z) + 6.f; if (q.y < gy) q.y = gy;
    uint32_t dc = vfxDustCol(col); PEmit e; e.life = 1.6f + frand() * .6f; e.s0 = 8.f; e.s1 = 20.f; e.ease = true; e.spin = .6f; e.c0 = plMix(dc, 0xffffff, .3f); e.c1 = dc; e.a = .38f * al; e.drag = .5f;
    V3 v = D * (sp * .8f); pSmoke.emit(q, v.x, v.y, v.z, e); }
}
static void vfxGhost(V3 p, float r, uint32_t col, float al) {
  uint32_t pale = plMix(col, 0xffffff, .55f); r = std::max(1.f, r);
  if (al < 0) {   // pop: a soft puff, one thin ring, a few sparkles
    for (int i = 0; i < (Q() > 0 ? 9 : 0); i++) { V3 d = vfxRandDir(); PEmit e; e.life = .7f + frand() * .4f; e.s0 = r * .35f; e.s1 = r * .9f; e.ease = true; e.spin = 1.f; e.c0 = pale; e.c1 = col; e.a = .5f; e.drag = 2.f; pSmoke.emit(p + d * (r * .3f), d.x * 22.f, d.y * 22.f, d.z * 22.f, e); }
    { PEmit e; e.life = .45f; e.s0 = r * .5f; e.s1 = r * 3.f; e.ease = true; e.c0 = pale; e.c1 = col; e.a = .55f; pRing.emit(p, 0, 0, 0, e); }
    { PEmit g; g.life = .2f; g.s0 = r * .8f; g.s1 = r * 1.4f; g.ease = true; g.c0 = pale; g.c1 = col; g.a = .45f; pGlow.emit(p, 0, 0, 0, g); }
    for (int i = 0; i < (int)(10 * Q()); i++) { V3 d = vfxRandDir(); vfxMote(p + d * r * .5f, d * (20.f + frand() * 18.f), .8f + frand() * .4f, 1.4f, pale, 3); }
    return; }
  al = clampf(al, 0.f, 1.f); if (al < .01f) return;
  gVfxNew.push_back({VX_GHOST, p, V3(), r, 0, 0, al, col});
  for (int n = (int)vfxRate(6.f * al); n > 0; n--) { V3 d = V3(frand() - .5f, frand() * .5f, frand() - .5f).norm(); vfxMote(p + d * r * (.6f + .5f * frand()), V3(0, 4.f + frand() * 4.f, 0), 1.f + frand() * .6f, 1.2f, pale, 3); }
}
static void vfxBurst(V3 p, float r, uint32_t col) {
  r = std::max(1.f, r); uint32_t pale = plMix(col, 0xffffff, .5f);
  { PEmit g; g.life = .28f; g.s0 = r * .5f; g.s1 = r * 1.4f; g.ease = true; g.c0 = pale; g.c1 = col; g.a = .7f; g.pw = 1.5f; pGlow.emit(p, 0, 0, 0, g); }
  { PEmit e; e.life = .5f; e.s0 = r * .3f; e.s1 = r * 2.6f; e.ease = true; e.c0 = pale; e.c1 = col; e.a = .6f; pRing.emit(p, 0, 0, 0, e); }
  for (int i = 0; i < (int)(12 * Q() + .5f); i++) { V3 d = vfxRandDir(); float sp = r * (2.f + frand() * 2.f);
    PEmit e; e.life = .35f + frand() * .35f; e.s0 = std::min(2.f, r * .08f + .4f); e.s1 = .15f; e.stretch = .04f; e.c0 = pale; e.c1 = col; e.a = .95f; e.drag = 1.2f; e.g = -10.f; pGlow.emit(p, d.x * sp, d.y * sp, d.z * sp, e); }
  for (int i = 0; i < (int)(5 * Q() + .5f); i++) { V3 d = vfxRandDir(); PEmit e; e.life = .9f + frand() * .4f; e.s0 = r * .3f; e.s1 = r * .8f; e.ease = true; e.spin = 1.f; e.c0 = plMix(col, 0xffffff, .3f); e.c1 = vfxShade(col, .5f); e.a = .4f; e.drag = 1.8f; pSmoke.emit(p + d * r * .2f, d.x * r, d.y * r, d.z * r, e); }
}
static void vfxBossArena(float k, uint32_t col) { k = clampf(k, 0.f, 1.f); if (k >= gArenaNewK) { gArenaNewK = k; gArenaNewCol = col; } }
static void camCue(int cue, V3 at, float dur) { gCamCue = cue; gCamCueAt = at; gCamCueT = 0; gCamCueDur = std::max(.2f, dur); }

// ---------- once per frame (updateCamera): make this frame's calls the drawn list, move the motes, ease the arena lean
static void vfxFrame(float dt) {
  if (S.state != 1 && S.state != 2) { gVfxNew.clear(); gVfxDraw.clear(); gMotes.clear(); gArenaNewK = 0; gArenaK = gArenaWant = 0; return; }
  if (S.state == 1 && S.pause) return;   // paused: keep the last picture
  gVfxDraw.swap(gVfxNew); gVfxNew.clear(); gVfxDt = clampf(dt, .001f, .05f);
  gArenaWant = gArenaNewK; if (gArenaNewK > 0) gArenaCol = gArenaNewCol; gArenaNewK = 0;
  gArenaK += (gArenaWant - gArenaK) * std::min(1.f, dt * 1.4f);
  size_t w = 0;
  for (size_t i = 0; i < gMotes.size(); i++) {
    Mote m = gMotes[i]; m.life -= dt; if (m.life <= 0) continue;
    if (m.curl > 0 && m.ax.len2() > .5f) m.v = rotAxis(m.v, m.ax, m.curl * dt);   // gentle loops round the wind direction (or up a funnel)
    m.v = m.v * (1.f - .25f * dt); if (m.shape == 0 || m.shape == 1) m.v.y -= 3.f * dt;   // leaves and flakes settle slowly
    m.p += m.v * dt; m.rot += m.spin * dt; gMotes[w++] = m;
  }
  gMotes.resize(w); gVfxPeakMotes = std::max(gVfxPeakMotes, (int)w);
}

// ---------- drawing (particle pass: progP, depth test on, depth writes off)
static void drawBossVfx(V3 right, V3 up) {
  gVfxVerts = 0; if (gVfxDraw.empty() && gMotes.empty()) return;
  static std::vector<PVert> body, add; body.clear(); add.clear();
  auto pv = [](std::vector<PVert>& o, V3 q, uint32_t c, float a) { o.push_back({q.x, q.y, q.z, .5f, .5f, (uint8_t)((c >> 16) & 255), (uint8_t)((c >> 8) & 255), (uint8_t)(c & 255), (uint8_t)(clampf(a, 0.f, 1.f) * 255.f)}); };
  auto quad = [&](std::vector<PVert>& o, V3 a0, V3 a1, V3 b1, V3 b0, uint32_t ca, float aa, uint32_t cb, float ab) {   // a0-a1 one edge (colour ca, alpha aa), b0-b1 the other
    pv(o, a0, ca, aa); pv(o, a1, ca, aa); pv(o, b1, cb, ab); pv(o, a0, ca, aa); pv(o, b1, cb, ab); pv(o, b0, cb, ab); };
  auto ribbon = [&](std::vector<PVert>& o, V3 a, V3 b, float w, uint32_t c, float al) {   // camera-facing strip, opaque along its middle, soft to both edges
    V3 ax = b - a; if (ax.len2() < 1e-4f) return; V3 sd = ax.cross(camPos - (a + b) * .5f); float sl = sd.len(); if (sl < 1e-4f) return; sd = sd * (w / sl);
    quad(o, a - sd, b - sd, b, a, c, 0.f, c, al); quad(o, a, b, b + sd, a + sd, c, al, c, 0.f); };
  auto disc = [&](std::vector<PVert>& o, V3 c, float r, uint32_t col, float a) { for (int k = 0; k < 10; k++) { float a0 = k * .62831853f, a1 = (k + 1) * .62831853f;
      pv(o, c, col, a); pv(o, c + right * (std::cos(a0) * r) + up * (std::sin(a0) * r), col, 0); pv(o, c + right * (std::cos(a1) * r) + up * (std::sin(a1) * r), col, 0); } };
  const float T = S.t;
  // flat rings (annuli between two radii); `hug` puts every vertex on the terrain, lifted a little more with distance so it never sinks into a slope
  auto groundRing = [&](std::vector<PVert>& o, V3 c, bool hug, int seg, float r0, float r1, uint32_t c0, float a0, uint32_t c1, float a1) {
    float lift = 1.f + c.dist(camPos) * .002f;
    for (int i = 0; i < seg; i++) {
      float t0 = i * 6.2831853f / seg, t1 = (i + 1) * 6.2831853f / seg; V3 d0(std::cos(t0), 0, std::sin(t0)), d1(std::cos(t1), 0, std::sin(t1));
      V3 p00 = c + d0 * r0, p01 = c + d1 * r0, p10 = c + d0 * r1, p11 = c + d1 * r1;
      if (hug) { p00.y = gH(p00.x, p00.z) + lift; p01.y = gH(p01.x, p01.z) + lift; p10.y = gH(p10.x, p10.z) + lift; p11.y = gH(p11.x, p11.z) + lift; }
      quad(o, p00, p01, p11, p10, c0, a0, c1, a1);
    }
  };
  for (const VfxCmd& v : gVfxDraw) {
    if (v.kind == VX_TELE) {   // soft disc + rim + a ring that grows out to the rim as the hit comes; pulses slowly
      V3 c = v.a; float gy = gH(c.x, c.z); bool hug = c.y - gy < 40.f; if (hug) c.y = gy; float r = v.r, k = v.al, pu = 1.f + .14f * std::sin(T * 6.f);
      uint32_t rim = plMix(v.col, 0xffffff, .3f), deep = vfxShade(v.col, .7f); int seg = r > 60.f ? 32 : 24;
      groundRing(body, c, hug, seg, 0.f, r * .9f, deep, .14f * pu, v.col, .26f * pu);
      groundRing(body, c, hug, seg, r * .9f, r, v.col, .26f * pu, rim, .85f * pu);
      groundRing(body, c, hug, seg, r, r * 1.04f, rim, .85f * pu, rim, 0.f);
      if (k > .02f) { float rk = r * k; groundRing(add, c, hug, seg, std::max(0.f, rk - r * .07f), rk, v.col, 0.f, rim, .45f * pu); }
    } else if (v.kind == VX_SHOCK) {   // flat paper band: dark dust shadow trailing, the coloured body, a pale crest at the front edge
      float r = v.r, W = clampf(r * .05f, 6.f, 16.f), al = v.al; int seg = (int)clampf(r / 10.f, 28.f, 72.f);
      uint32_t crest = plMix(v.col, 0xffffff, .45f), dust = vfxShade(vfxDustCol(v.col), .7f);
      groundRing(body, v.a, true, seg, std::max(0.f, r - W * 2.2f), r - W, dust, 0.f, dust, .45f * al);
      groundRing(body, v.a, true, seg, r - W, r - W * .25f, dust, .45f * al, v.col, .85f * al);
      groundRing(body, v.a, true, seg, r - W * .25f, r, crest, .95f * al, crest, .95f * al);
      groundRing(body, v.a, true, seg, r, r + W * .3f, crest, .95f * al, crest, 0.f);
    } else if (v.kind == VX_TORN) {   // stacked cut-paper bands that turn round the axis; back halves darker and drawn first, a thin ink edge under each band
      const int NB = 7, SEG = 18; float r = v.r, h = v.h, al = v.al; uint32_t dc = vfxDustCol(v.col);
      uint32_t tone[3] = {plMix(plMix(v.col, dc, .3f), 0xffffff, .35f), vfxShade(plMix(v.col, dc, .35f), .62f), plMix(v.col, dc, .5f)};   // pale, deep, mid: reads on sand, snow and ash alike
      V3 toCam = camPos - v.a; toCam.y = 0; toCam = toCam.len2() > 1e-3f ? toCam.norm() : V3(0, 0, 1);
      for (int pass = 0; pass < 2; pass++) for (int i = 0; i < NB; i++) {
        float y0 = h * (i + .2f) / NB, y1 = h * (i + .82f) / NB, f0 = y0 / h, f1 = y1 / h;
        float r0 = r * (.26f + .95f * std::pow(f0, .85f)), r1 = r * (.26f + .95f * std::pow(f1, .85f));
        V3 sw(std::sin(T * 1.3f + i * .7f) * r * .12f, 0, std::cos(T * 1.1f + i * .9f) * r * .12f); V3 c0 = v.a + sw * f0 + V3(0, y0, 0), c1 = v.a + sw * f1 + V3(0, y1, 0);
        float ang = T * (2.2f + .25f * i) + v.w + i * 1.3f, arc = 5.2f; uint32_t tc = tone[i % 3];
        for (int s = 0; s < SEG; s++) {
          float a0 = ang + arc * s / SEG, a1 = ang + arc * (s + 1) / SEG; V3 d0(std::cos(a0), 0, std::sin(a0)), d1(std::cos(a1), 0, std::sin(a1));
          bool front = ((d0 + d1) * .5f).dot(toCam) > 0; if (front != (pass == 1)) continue;
          float edge = std::min(1.f, std::min(s, SEG - 1 - s) / 2.f + .35f);   // the ends of each strip fade a little (torn paper)
          uint32_t c = front ? tc : vfxShade(tc, .6f); float a = (front ? .92f : .7f) * al * edge;
          V3 b0 = c0 + d0 * r0, b1 = c0 + d1 * r0, t0 = c1 + d0 * r1, t1 = c1 + d1 * r1;
          quad(body, b0, b1, t1, t0, c, a, plMix(c, 0xffffff, front ? .12f : 0.f), a);
          if (front) { V3 e0 = b0 + (t0 - b0) * .2f, e1 = b1 + (t1 - b1) * .2f; uint32_t ink = vfxShade(tc, .3f); quad(body, b0, b1, e1, e0, ink, .7f * al * edge, ink, .1f * al * edge); }
        }
      }
    } else if (v.kind == VX_BOLT) {   // jagged 3-segment line that re-jags 9 times a second: soft wide glow, coloured body, pale core
      V3 a = v.a, b = v.b, ax = b - a; float len = ax.len(); if (len < .5f) continue; V3 dn = ax * (1.f / len), n1 = dn.cross(camPos - (a + b) * .5f); if (n1.len2() < 1e-6f) n1 = dn.cross(V3(0, 1, 0)); n1 = n1.norm(); V3 n2 = dn.cross(n1);
      uint32_t seed = (uint32_t)(int)std::floor(T * 9.f) * 2654435761u ^ (uint32_t)(int)(a.x * 3.f + b.z * 7.f) * 40503u;
      auto hs = [&](int k) { uint32_t x = seed + (uint32_t)k * 374761393u; x = (x ^ (x >> 13)) * 1274126177u; return ((x ^ (x >> 16)) & 0xffff) / 65535.f - .5f; };
      V3 P[4] = {a, a + ax * (.3f + .08f * hs(1)) + n1 * (len * .16f * hs(2)) + n2 * (len * .05f * hs(3)), a + ax * (.66f + .08f * hs(4)) + n1 * (len * .16f * hs(5)) + n2 * (len * .05f * hs(6)), b};
      uint32_t core = plMix(v.col, 0xffffff, .7f); float w = v.w * clampf(((a + b) * .5f).dist(camPos) / 90.f, 1.f, 3.f), al = v.al;   // thicker with distance so it never thins to a hair
      for (int s = 0; s < 3; s++) { ribbon(body, P[s], P[s + 1], w * 3.4f, v.col, .3f * al); ribbon(add, P[s], P[s + 1], w * 1.4f, v.col, .75f * al); ribbon(add, P[s], P[s + 1], w * .5f, core, .9f * al); }
      for (int s = 1; s < 3; s++) disc(add, P[s], w * 1.5f, core, .6f * al);
      disc(add, a, w * 4.f, v.col, .45f * al); disc(add, b, w * 4.f, v.col, .45f * al);
    } else if (v.kind == VX_BUBBLE) {   // camera-facing: faint fill that thickens toward a thin bright rim, one soft glint
      V3 toC = camPos - v.a; float d = toC.len(); if (d < v.r * 1.05f) continue; toC = toC * (1.f / d); float sk = (d - v.r * .85f) / d, R = v.r * sk; V3 c = v.a + toC * (v.r * .85f);
      const int SEG = 36; uint32_t rim = plMix(v.col, 0xffffff, .35f); float al = v.al;
      for (int i = 0; i < SEG; i++) {
        float t0 = i * 6.2831853f / SEG, t1 = (i + 1) * 6.2831853f / SEG, w0 = 1.f + .012f * std::sin(t0 * 3.f + T * 2.5f), w1 = 1.f + .012f * std::sin(t1 * 3.f + T * 2.5f);
        V3 d0 = right * std::cos(t0) + up * std::sin(t0), d1 = right * std::cos(t1) + up * std::sin(t1);
        pv(body, c, v.col, .05f * al); pv(body, c + d0 * (R * .74f * w0), v.col, .1f * al); pv(body, c + d1 * (R * .74f * w1), v.col, .1f * al);
        quad(body, c + d0 * (R * .74f * w0), c + d1 * (R * .74f * w1), c + d1 * (R * .95f * w1), c + d0 * (R * .95f * w0), v.col, .1f * al, v.col, .26f * al);
        quad(add, c + d0 * (R * .93f * w0), c + d1 * (R * .93f * w1), c + d1 * (R * w1), c + d0 * (R * w0), rim, 0.f, rim, .55f * al);
        quad(body, c + d0 * (R * w0), c + d1 * (R * w1), c + d1 * (R * 1.025f * w1), c + d0 * (R * 1.025f * w0), rim, .5f * al, rim, 0.f);
        if (t0 > 1.9f && t1 < 2.9f) quad(add, c + d0 * (R * .8f), c + d1 * (R * .8f), c + d1 * (R * .88f), c + d0 * (R * .88f), 0xffffff, .05f * al, 0xffffff, .3f * al);
      }
    } else if (v.kind == VX_GHOST) {   // heat-haze shimmer: three thin wobbling rings and a faint pale fill
      V3 c = v.a; float R = v.r; const int SEG = 28; uint32_t pale = plMix(v.col, 0xffffff, .55f);
      for (int i = 0; i < SEG; i++) { float t0 = i * 6.2831853f / SEG, t1 = (i + 1) * 6.2831853f / SEG; V3 d0 = right * std::cos(t0) + up * std::sin(t0), d1 = right * std::cos(t1) + up * std::sin(t1);
        pv(body, c, pale, .07f * v.al); pv(body, c + d0 * R, pale, 0.f); pv(body, c + d1 * R, pale, 0.f);
        for (int k = 0; k < 3; k++) { float rk = R * (1.02f + .1f * k), ph = T * (2.6f + .5f * k) + k * 2.1f, w0 = rk * (1.f + .045f * std::sin(t0 * 5.f + ph)), w1 = rk * (1.f + .045f * std::sin(t1 * 5.f + ph)), th = R * .025f, al = (.3f - .08f * k) * v.al;
          quad(body, c + d0 * (w0 - th), c + d1 * (w1 - th), c + d1 * w1, c + d0 * w0, pale, 0.f, pale, al); quad(body, c + d0 * w0, c + d1 * w1, c + d1 * (w1 + th), c + d0 * (w0 + th), pale, al, pale, 0.f); } }
    }
  }
  for (const Mote& m : gMotes) {   // flat little shapes facing the camera: leaves (long diamonds), snow flakes, grains, sparkles
    if ((m.p - camPos).len2() < 4.f) continue; float t = 1.f - m.life / m.max, a = std::min(1.f, t * 6.f) * std::min(1.f, m.life / (m.max * .35f));
    float cs = std::cos(m.rot), sn = std::sin(m.rot); V3 ax = (right * cs + up * sn) * m.s, ay = (up * cs - right * sn) * m.s;
    if (m.shape == 3) { disc(add, m.p, m.s * 1.2f, m.col, .8f * a); continue; }
    float wx = m.shape == 0 ? .42f : m.shape == 1 ? .75f : .55f, wy = m.shape == 0 ? 1.f : m.shape == 1 ? .75f : .7f;
    V3 top = m.p + ay * wy, bot = m.p - ay * wy, l = m.p - ax * wx, r = m.p + ax * wx; uint32_t dk = vfxShade(m.col, .72f);
    pv(body, top, m.col, .9f * a); pv(body, l, m.col, .9f * a); pv(body, bot, dk, .9f * a); pv(body, top, m.col, .9f * a); pv(body, bot, dk, .9f * a); pv(body, r, m.col, .9f * a);
  }
  if (body.empty() && add.empty()) return;
  if (!gVfxVbo) glGenBuffers(1, &gVfxVbo);
  glBindBuffer(GL_ARRAY_BUFFER, gVfxVbo); glBindTexture(GL_TEXTURE_2D, tWhite); glUniform1f(uLoc(progP, "u_cel"), 0.f);
  auto flush = [&](std::vector<PVert>& o, bool additive) {
    if (o.empty()) return; glBufferData(GL_ARRAY_BUFFER, o.size() * sizeof(PVert), o.data(), GL_STREAM_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PVert), (void*)20);
    sceneBlend(additive); glDrawArrays(GL_TRIANGLES, 0, (int)o.size()); drawCalls++; gVfxVerts += (int)o.size(); };
  flush(body, false); flush(add, true);
}
// boss-fight atmosphere: the fog leans toward the boss colour (renderScene applies it for the frame), the sky gets the same lean as a faint wash drawn right after it
static V3 vfxArenaFog(V3 fog) { float k = gArenaK * .08f; return k > .0005f ? fog * (1.f - k) + rgbV(gArenaCol) * k : fog; }
static void vfxSkyWash() {
  float k = gArenaK * .08f; if (k < .002f) return;
  glUseProgram(progU); glUniform2f(uLoc(progU, "u_scr"), (float)fbW, (float)fbH); glUniform1f(uLoc(progU, "u_mode"), 0.f); glUniform1i(uLoc(progU, "u_tex"), 0);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3);
  glEnable(GL_BLEND); sceneBlend(false); static std::vector<UVert> q; q.clear(); pushQ(q, 0, 0, (float)fbW, (float)fbH, 0, 0, 1, 1, gArenaCol | (uint32_t)(k * 255.f) << 24); flushBatch(q, tWhite); drawCalls++;
  glDisable(GL_BLEND);
}
