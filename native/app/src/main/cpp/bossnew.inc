// ---- bossnew.inc (owner: bosses-B): the nine new ability kinds of chapters 2-4 (PLAN 2.2). Included from enemy.inc after bossai.inc.
// bsNewKind(kind, t, dt, dir, dist, ex, col) is called by the ability dispatcher every frame while such an ability runs (t = 0 on the first
// call); it returns true when the ability is over. dir / dist: from the boss to the player, ex: strength 0..3, col: the boss colour.
// Every kind has a clear telegraph (pose + sAbility(kind, 0) + a vfx warning) before anything can hurt, and a real counter:
//   TORNADO   columns hunt your ground track        -> fly above them (160 m) or turn away (they turn slowly)
//   GUST      a wind band pushes you sideways         -> turn into the wind (cuts the push) or leave the 120 m band
//   SPLITTER  slow shells burst into a fan            -> break sideways or climb before the burst, or shoot the shell
//   CHAIN     pylons drop across your path, lightning -> fly through the open gap, or shoot a pylon (2 hits)
//   EMP       a sphere grows to 600 m                 -> be farther away, or roll through it (dodge = immune)
//   SHOCKWAVE rings race along the ground             -> climb above 45 m (COLOSSUS: 70 m)
//   BOOMERANG orbs fly out 300 m and come back        -> watch for the return pass
//   TETHER    a beam between two nodes sweeps at you  -> go over or under it, or shoot a node
//   DIVEBOMB  ground discs mark the dive line         -> leave the line, then punish the stunned boss (x1.5)
// Thrown objects (shells, pylons, nodes, boomerangs) are ordinary boss orbs in `shots` (drawn, shootable and harmful like any orb),
// found again each frame by a tag in their damage value; everything else is drawn through the vfx* hooks.

struct BnState {
  int kind = -1, gen = 0, n = 0, stage = 0, gapI = -1; float lastT = 0, t0 = 0, sideK = 1, prevR = 0, prevD = 0; bool hitDone = false, rel = false;
  V3 c, d, a, b, w;                                           // per-kind geometry (centre, direction, end points, wind / sweep direction)
  V3 p[8], v[8]; float age[8] = {}, aux[8] = {}, tick[8] = {}; int hp[8] = {}; bool on[8] = {}, hit[8] = {};
};
static BnState bn;
#ifdef BR_DBG
static int gBnEmp[2] = {0, 0};   // harness: EMP blasts that caught the player / that the player rolled through
#endif

static float bnTag(int i, float base) { return base + 1e-4f * (float)(1 + i + 10 * (bn.gen % 20)); }   // damage value that marks our own orb i
static Shot* bnFind(float tag, uint32_t col) { for (Shot& s : shots) if (s.kind == 3 && s.dmg == tag && s.col == col && s.life > 0) return &s; return nullptr; }
static bool bnSpawn(V3 p, V3 v, float r, float tag, uint32_t col, float life) {
  size_t n0 = shots.size(); float sp = v.len(); bsFire(p, sp > 1e-3f ? v * (1.f / sp) : V3(0, 1, 0), sp, 3, tag, r, col, life); return shots.size() > n0;
}
static void bnSteerShot(Shot& s, V3 target, float dt, float life) { s.v = (target - s.p) * (1.f / std::max(dt, 1e-3f)); s.life = life; }   // updateShots moves it there this frame
static void bnKill(float tag, uint32_t col, bool burst) { if (Shot* s = bnFind(tag, col)) { if (burst) vfxBurst(s->p, s->r * 4.f, col); s->life = 0; } }
static void bnHurt(float dmg, float& timer, float per, float dt) {   // contact damage at a steady rate while the player stays inside
  timer -= dt; if (timer > 0) return; timer = per; DBG_DO(gDbgSrc = 6); damagePlayer(dmg, dmg >= .9f); sparkBurst(shipPos, 0, 1, 0, 4);
}
static V3 bnHeading(float& spH) {   // the player's ground track: horizontal direction and speed
  V3 h(vel.x, 0, vel.z); spH = h.len(); if (spH > 15.f) return h * (1.f / spH);
  V3 f(fwdV.x, 0, fwdV.z); spH = std::max(spH, 40.f); return f.len() > .1f ? f.norm() : V3(0, 0, -1);
}
static V3 bnArena(V3 q, float m) { const float lx = 300.f * WK - m, lz = 330.f * WK - m; q.x = clampf(q.x, -lx, lx); q.z = clampf(q.z, -lz, lz); return q; }
static float bnAlt(V3 q) { return q.y - gH(q.x, q.z); }   // height above the ground

// ---------- TORNADO: 1-2 columns start under the boss and chase the player's ground track
static bool bnTornado(float t, float dt, float ex, uint32_t col) {
  const float tel = .8f, life = 5.f + .35f * ex, R = 26.f, H = 160.f; const V3 Y(0, 1, 0);
  gPs = 1.f; gPc = t < tel ? 1.f : .4f;
  if (bn.stage == 0) {
    bn.stage = 1; bn.n = (bs.id == B_BOREAS || ex >= 2.5f || bs.phase >= 2) ? 2 : 1; sAbility(AK_TORNADO, 0);
    V3 to(shipPos.x - bs.p.x, 0, shipPos.z - bs.p.z); to = to.len() > 1.f ? to.norm() : V3(0, 0, 1); V3 sd = to.cross(Y).norm();
    for (int i = 0; i < bn.n; i++) { V3 q = bnArena(bs.p + sd * (bn.n == 2 ? (i ? 55.f : -55.f) : 0.f), 20.f); q.y = gH(q.x, q.z); bn.p[i] = q; bn.v[i] = bn.n == 2 ? (to + sd * (i ? .35f : -.35f)).norm() : to; }
  }
  if (t < tel) {   // the ground starts to swirl where the columns will rise
    float k = t / tel; for (int i = 0; i < bn.n; i++) { vfxTelegraph(bn.p[i], R * 1.6f, col, k); vfxTornado(bn.p[i], R * .35f * k, H * .2f * k, col, 1.5f, .45f * k); }
    sLoop(LP_WIND, .3f * k); return false;
  }
  if (!bn.rel) { bn.rel = true; sAbility(AK_TORNADO, 1); }
  const float tt = t - tel, al = std::min(1.f, tt / .3f) * clampf((life - tt) / .5f, 0.f, 1.f), spd = std::min(60.f, 42.f + 6.f * ex), pull = 40.f + 10.f * ex, rate = 6.f + 1.34f * ex;
  for (int i = 0; i < bn.n; i++) {
    V3& p = bn.p[i]; V3 tg(shipPos.x + vel.x * .5f - p.x, 0, shipPos.z + vel.z * .5f - p.z);   // hunt the ground under the player, but turn slowly
    if (tg.len() > 1.f) { tg = tg.norm(); float a = std::atan2(bn.v[i].cross(tg).y, bn.v[i].dot(tg)), st = clampf(a, -.9f * dt, .9f * dt); bn.v[i] = rotAxis(bn.v[i], Y, st).norm(); }
    p = bnArena(p + bn.v[i] * (spd * dt), 10.f); p.y = gH(p.x, p.z);
    vfxTornado(p, R, H, col, 3.f, al);
    V3 dx(shipPos.x - p.x, 0, shipPos.z - p.z); float hd = dx.len(), alt = shipPos.y - p.y;
    if (S.state == 1 && al > .3f && alt < H && alt > -10.f && hd < 3.f * R) {   // pull toward the axis (full inside 1.6 r, fading out to 3 r), with a little swirl
      float k = hd < 1.6f * R ? 1.f : (3.f * R - hd) / (1.4f * R); V3 in = hd > .5f ? dx * (-1.f / hd) : V3(); knockV += (in + in.cross(Y) * .5f) * (pull * k * dt);
      if (hd < 1.6f * R) bnHurt(.3f, bn.tick[i], .3f, dt);
    }
    bn.aux[i] += dt * rate * al;   // flings orbs from the column
    while (bn.aux[i] >= 1.f) { bn.aux[i] -= 1.f; float a = frand() * 6.2832f, h = (.1f + .7f * frand()) * H; V3 o(std::cos(a), 0, std::sin(a)); bsOrb(p + o * (R * .6f) + Y * h, (o + Y * (.04f + .11f * frand())).norm(), 46.f, 4.f, col, 2.4f, .5f); }
  }
  sLoop(LP_WIND, .8f * al);
  return tt > life;
}

// ---------- GUST: a 120 m wide band from the boss past the player; the wind blows across it and carries slow orbs
static bool bnGust(float t, float dt, float ex, uint32_t col) {
  const float tel = .9f, dur = 2.f + .15f * ex, W = 120.f; const V3 Y(0, 1, 0);
  gPo = 1.f; gPc = t < tel ? .8f : .3f;
  if (bn.stage == 0) { bn.stage = 1; bn.sideK = frand() < .5f ? -1.f : 1.f; sAbility(AK_GUST, 0); }
  if (t < tel * .7f || bn.t0 <= 0) {   // the band follows you while it forms, then locks
    bn.c = bs.p; bn.d = (shipPos - bs.p).norm(); bn.t0 = shipPos.dist(bs.p) + 220.f; V3 h(bn.d.x, 0, bn.d.z); h = h.len() > .1f ? h.norm() : V3(0, 0, 1); bn.w = h.cross(Y).norm() * bn.sideK;
  }
  const float L = bn.t0; V3 up = bn.d.cross(bn.w).norm(); if (up.y < 0) up = up * -1.f;
  float al = t < tel ? .5f * t / tel : clampf((tel + dur - t) / .4f, 0.f, 1.f);
  for (int k = 0; k < 5; k++) vfxGust(bn.c + bn.d * (L * (k + .5f) / 5.f), bn.w, W, col, al);   // the band in five patches, dust drifting along the wind
  sLoop(LP_WIND, al);
  if (t < tel) return false;
  if (!bn.rel) { bn.rel = true; sAbility(AK_GUST, 1); }
  V3 rel = shipPos - bn.c; float along = rel.dot(bn.d), across = rel.dot(bn.w), vert = rel.dot(up);
  if (S.state == 1 && al > .2f && along > 0 && along < L && std::fabs(across) < W * .5f && std::fabs(vert) < 70.f) {
    float into = std::max(0.f, -fwdV.dot(bn.w));   // nose into the wind: most of the push is gone
    knockV += bn.w * ((60.f + 10.f * ex) * (1.f - .75f * into) * dt);
  }
  if (al > .2f) bn.aux[0] += dt * (3.f + .5f * ex);   // rows of slow orbs ride the wind across the band, upwind of you: a curtain you can see coming
  while (bn.aux[0] >= 1.f) {
    bn.aux[0] -= 1.f; float lead = (across + W * .5f + 15.f) / 42.f, s0 = clampf(along + vel.dot(bn.d) * lead, 30.f, L - 30.f) + (frand() - .5f) * 30.f, h0 = clampf(vert + vel.dot(up) * lead, -55.f, 55.f) + (frand() - .5f) * 24.f;
    for (int j = -2; j <= 2; j++) { V3 q = bn.c + bn.d * (s0 + j * 22.f) - bn.w * (W * .5f + 15.f) + up * (h0 + (j & 1) * 9.f); bsOrb(q, bn.w, 42.f, 3.8f, col, 2.6f, .5f); }
  }
  return t > tel + dur + .2f;
}

// ---------- SPLITTER: big slow shells that swell, then burst into a flat fan along their path
static bool bnSplitter(float t, float dt, float ex, uint32_t col) {
  const float tel = .7f, gapT = .55f, burstT = 2.2f, burstD = 110.f; const V3 Y(0, 1, 0);
  const int n = std::min(3, 1 + (ex >= 1.f) + (ex >= 2.f) + (bs.phase >= 2)), m = 10 + (int)std::lround(1.34f * ex);
  if (bn.stage == 0) { bn.stage = 1; bn.n = 0; sAbility(AK_SPLITTER, 0); }
  gPc = 1.f; gPo = .5f;
  if (t < tel) { if (frand() < .5f) addFlare(bs.p + (shipPos - bs.p).norm() * (bossROf(bs.id) * .6f), 10.f + 25.f * t / tel, col, .08f); return false; }
  if (bn.n < n && t >= tel + bn.n * gapT) {   // launch the next shell, aimed where you will be
    int i = bn.n++; V3 from = bs.p + (shipPos - bs.p).norm() * (bossROf(bs.id) * .6f); float sp = 62.f, tt = from.dist(shipPos) / sp; V3 aim = (shipPos + vel * (tt * .6f) - from).norm();
    bn.on[i] = bnSpawn(from, aim * sp, 4.f, bnTag(i, .9f), col, 8.f); bn.age[i] = 0; sShell(); addFlare(from, 30.f, col, .12f);
  }
  int live = 0;
  for (int i = 0; i < bn.n; i++) {
    if (!bn.on[i]) continue; Shot* s = bnFind(bnTag(i, .9f), col); if (!s) { bn.on[i] = false; continue; }   // shot down, or it hit you
    live++; bn.age[i] += dt; float k = std::min(1.f, bn.age[i] / burstT); s->r = 4.f + 3.5f * k; s->life = 3.f;
    if (frand() < .6f) addFlare(s->p, s->r * (2.2f + .5f * std::sin(bn.age[i] * (8.f + 14.f * k))), col, .05f);   // pulses faster as the burst nears
    if (bn.age[i] >= burstT || (bn.age[i] > .6f && s->p.dist(shipPos) < burstD)) {   // armed after 0.6 s
      V3 d = s->v.norm(); d = V3(d.x, d.y * .3f, d.z).norm();
      for (int j = 0; j < m; j++) bsOrb(s->p, rotAxis(d, Y, (j - (m - 1) * .5f) * (.7f / (m - 1))), 78.f, 4.f, col, 2.6f, .5f);
      vfxBurst(s->p, 26.f, col); sAbility(AK_SPLITTER, 1); s->life = 0; bn.on[i] = false;
    }
  }
  return bn.n >= n && live == 0 && t > tel + (n - 1) * gapT + .3f;
}

// ---------- CHAIN: 3-5 pylons drop across your path, blink, then a fence of lightning (3 bolts, ~40 m tall) joins neighbours; one link stays open
static bool bnChain(float t, float dt, float ex, uint32_t col) {
  const float drop = .6f, tel = .9f, live = 1.8f, tail = .3f; const V3 Y(0, 1, 0);
  if (bn.stage == 0) {
    bn.stage = 1; bn.n = 3 + (int)std::lround(.67f * ex); sAbility(AK_CHAIN, 0);
    float spH; V3 h = bnHeading(spH); bn.d = h; bn.w = h.cross(Y).norm();
    bn.c = bnArena(shipPos + h * (clampf(spH, 40.f, 110.f) * (drop + tel + .4f)), 60.f);
    bn.gapI = bn.n >= 4 ? (int)(frand() * (bn.n - 1)) % (bn.n - 1) : -1;
    for (int i = 0; i < bn.n; i++) {
      V3 q = bnArena(bn.c + bn.w * ((i - (bn.n - 1) * .5f) * 78.f), 10.f); q.y = std::max(q.y, gH(q.x, q.z) + 34.f);
      bn.p[i] = q; bn.hp[i] = 2; bn.on[i] = bnSpawn(q + Y * 150.f, V3(), 5.5f, bnTag(i, .5f), col, 6.f);
    }
  }
  for (int i = 0; i < bn.n; i++) {   // pylons: shootable orbs that take two hits
    if (!bn.on[i]) continue; Shot* s = bnFind(bnTag(i, .5f), col);
    if (!s && --bn.hp[i] > 0 && bnSpawn(bn.p[i], V3(), 4.5f, bnTag(i, .5f), col, 6.f)) { addFlare(bn.p[i], 26.f, 0xffffff, .12f); s = bnFind(bnTag(i, .5f), col); }
    if (!s) { bn.on[i] = false; vfxBurst(bn.p[i], 30.f, col); continue; }
    float k = std::min(1.f, t / drop); bnSteerShot(*s, bn.p[i] + Y * (150.f * (1.f - k) * (1.f - k)), dt, 2.f);
  }
  auto linked = [&](int i) { return bn.on[i] && bn.on[i + 1] && i != bn.gapI; };
  if (t < drop + tel) {   // blink, and thin guide lines show where the lightning will run
    float k = clampf((t - drop) / tel, 0.f, 1.f); bool blink = std::fmod(t * 6.f, 1.f) < .5f;
    for (int i = 0; i < bn.n; i++) if (bn.on[i]) { if (blink) addFlare(bn.p[i], 18.f, col, .06f); if (t > drop) vfxTelegraph(V3(bn.p[i].x, gH(bn.p[i].x, bn.p[i].z), bn.p[i].z), 16.f, col, k); }
    if (t > drop) for (int i = 0; i + 1 < bn.n; i++) if (linked(i)) for (int j = -1; j <= 1; j++) vfxBolt(bn.p[i] + Y * (14.f * j), bn.p[i + 1] + Y * (14.f * j), col, .2f, .2f + .2f * k);
    return false;
  }
  if (!bn.rel) { bn.rel = true; sAbility(AK_CHAIN, 1); }
  float tl = t - drop - tel;
  if (tl < live) {
    for (int i = 0; i + 1 < bn.n; i++) if (linked(i)) {
      bool in = false;
      for (int j = -1; j <= 1; j++) { V3 a = bn.p[i] + Y * (14.f * j), b = bn.p[i + 1] + Y * (14.f * j); vfxBolt(a, b, col, 1.4f, .8f + .2f * std::sin(t * 40.f + i * 3 + j)); in = in || segSphere(a, b, shipPos, plHitR() + 5.f); }
      if (S.state == 1 && in) bnHurt(.35f + .05f * ex, bn.tick[i], .2f, dt);
    }
    sLoop(LP_BEAM, .6f); return false;
  }
  if (tl < live + tail) return false;
  for (int i = 0; i < bn.n; i++) if (bn.on[i]) { bnKill(bnTag(i, .5f), col, true); bn.on[i] = false; }
  return true;
}

// ---------- EMP: charge, then a sphere races out to 600 m. Caught: boost empty and missiles locked 3 s. A dodge roll passes through it
static bool bnEmp(float t, float dt, float ex, uint32_t col) {
  const float charge = 1.2f, spd = 140.f, maxR = 600.f; (void)ex;
  if (bn.stage == 0) { bn.stage = 1; sAbility(AK_EMP, 0); }
  if (t < charge) {
    gHold = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 2.5f)); gPc = 1.f; float k = t / charge, R = bossROf(bs.id);
    vfxBubble(bs.p, R * (.8f + 1.4f * k), col, .3f + .5f * k); sLoop(LP_CHARGE, k); if (frand() < 6.f * dt) bsTint(bs.p, col, 4, 20.f, 50.f);
    return false;
  }
  if (!bn.rel) { bn.rel = true; bn.c = bs.p; bn.prevR = 0; bn.prevD = shipPos.dist(bs.p); sAbility(AK_EMP, 1); flash(col, .12f); }
  float r = (t - charge) * spd, d = shipPos.dist(bn.c);
  if (r < 150.f) { gHold = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 2.5f)); }
  vfxBubble(bn.c, r, col, clampf(1.f - r / maxR, 0.f, 1.f));
  if (!bn.hitDone && S.state == 1 && bn.prevR < bn.prevD + 2.f && r >= d - 2.f && r <= maxR) {   // the front passes over you this frame
    bn.hitDone = true;
    if (S.dodgeT > 0 || S.warpT > 0) { sparkBurst(shipPos, 0, 1, 0, 8); addFlare(shipPos, 14.f, col, .15f); DBG_DO(gBnEmp[1]++); }
    else { S.energy = 0; S.boostOn = false; fireCd = std::max(fireCd, 3.f); flash(col, .25f); toast("Systems jammed", "Boost empty, missiles locked for 3 s", 1.6f); DBG_DO(gBnEmp[0]++); }
  }
  bn.prevR = r; bn.prevD = d;
  return r > maxR;
}

// ---------- SHOCKWAVE: the boss drops low, the ground glows, then 1-3 rings race out along the ground. Climb to stay clear
static bool bnShockwave(float t, float dt, float ex, uint32_t col) {
  const float hurtH = bs.id == B_COLOSSUS ? 70.f : 45.f, rs = 90.f, maxR = 480.f + 40.f * ex, tel = .8f, gapT = .75f; const V3 Y(0, 1, 0);
  const int rings = std::min(3, 1 + (ex >= 1.f) + (ex >= 2.f));
  if (bn.stage == 0) bn.stage = 1;
  if (bn.stage == 1) {   // drop toward the ground
    gHold = true; gPc = 1.f; float g = gH(bs.p.x, bs.p.z), ty = g + 72.f;
    bs.v.x *= 1.f - std::min(1.f, dt * 2.f); bs.v.z *= 1.f - std::min(1.f, dt * 2.f); bs.v.y = clampf((ty - bs.p.y) * 2.2f, -120.f, 40.f);
    if (bs.p.y - g < 86.f || t > 1.8f) { bn.stage = 2; bn.t0 = t; bn.c = V3(bs.p.x, g, bs.p.z); sAbility(AK_SHOCKWAVE, 0); }
    return false;
  }
  if (bn.stage == 2) {   // the ground ring glows and dust rises under the boss
    gHold = true; gPc = 1.f; gPo = 1.f; bs.v = bs.v * (1.f - std::min(1.f, dt * 4.f)); float k = (t - bn.t0) / tel;
    vfxTelegraph(bn.c, 70.f, col, std::min(k, 1.f)); if (frand() < 8.f * dt * Q()) bsTint(bn.c + V3((frand() - .5f) * 80.f, 2.f, (frand() - .5f) * 80.f), col, 2, 8.f, 20.f);
    if (k >= 1.f) { bn.stage = 3; bn.t0 = t; sAbility(AK_SHOCKWAVE, 1); flash(col, .12f); vfxBurst(bn.c + Y * 4.f, 50.f, col); }
    return false;
  }
  float ts = t - bn.t0; bool any = false;
  if (ts < .5f) { gHold = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 3.f)); gPo = 1.f; }
  for (int i = 0; i < rings; i++) {
    float r = (ts - i * gapT) * rs; if (r < 0) { any = true; continue; } if (r > maxR) continue; any = true;
    vfxShockRing(bn.c, r, col, clampf(1.f - r / maxR, .15f, 1.f));
    float hd = V3(shipPos.x - bn.c.x, 0, shipPos.z - bn.c.z).len(), r0 = r - rs * dt;
    if (!bn.hit[i] && S.state == 1 && hd > r0 - 9.f && hd < r + 9.f && bnAlt(shipPos) < hurtH) {
      bn.hit[i] = true; DBG_DO(gDbgSrc = 6); damagePlayer((.5f + .08f * ex) * (bn.hitDone ? .5f : 1.f), false); bn.hitDone = true;   // later rings of the same slam hurt half knockV += Y * 22.f + V3(shipPos.x - bn.c.x, 0, shipPos.z - bn.c.z).norm() * 12.f;
    }
  }
  return !any;
}

// ---------- BOOMERANG: big orbs fly out in a fan 300 m and loop back to the boss on the other side, passing you twice
static bool bnBoomerang(float t, float dt, float ex, uint32_t col) {
  const float tel = .7f, T = 4.6f, reach = 300.f, swing = 55.f, fan = .9f; const V3 Y(0, 1, 0);
  if (bn.stage == 0) { bn.stage = 1; bn.n = 4 + (int)std::lround(1.34f * ex); sAbility(AK_BOOMERANG, 0); }
  if (t < tel) { gPo = 1.f; gPs = .6f; return false; }
  if (!bn.rel) {
    bn.rel = true; bn.c = bs.p; V3 f = (shipPos - bs.p).norm(); f = V3(f.x, f.y * .5f, f.z).norm(); sAbility(AK_BOOMERANG, 1);
    for (int i = 0; i < bn.n; i++) { float a = (i - (bn.n - 1) * .5f) * (fan / (bn.n - 1)); bn.v[i] = rotAxis(f, Y, a); bn.aux[i] = a >= 0 ? 1.f : -1.f; bn.on[i] = bnSpawn(bs.p, bn.v[i] * 100.f, 4.2f, bnTag(i, .7f), col, 6.f); }
  }
  float u = (t - tel) / T, u1 = (t + dt - tel) / T; bool any = false;
  for (int i = 0; i < bn.n; i++) {
    if (!bn.on[i]) continue; Shot* s = bnFind(bnTag(i, .7f), col); if (!s) { bn.on[i] = false; continue; }
    if (u >= 1.f) { s->life = 0; bn.on[i] = false; addFlare(bs.p, 16.f, col, .1f); continue; }
    any = true; V3 lat = bn.v[i].cross(Y).norm() * bn.aux[i];
    auto at = [&](float q) { q = clampf(q, 0.f, 1.f); return bn.c + (bs.p - bn.c) * q + bn.v[i] * (reach * std::sin(PI_ * q)) + lat * (swing * std::sin(2.f * PI_ * q)); };
    bnSteerShot(*s, at(u1), dt, 2.f); if (frand() < .25f) addFlare(s->p, 9.f, col, .06f);
  }
  return u >= 1.f && !any;
}

// ---------- TETHER: two nodes fly out to either side of your path, then a beam between them sweeps toward you
static bool bnTether(float t, float dt, float ex, uint32_t col) {
  const float tel = .8f, burn = 2.5f, half = 150.f; const V3 Y(0, 1, 0);
  float spH; V3 h = bnHeading(spH);
  if (bn.stage == 0) {
    bn.stage = 1; sAbility(AK_TETHER, 0); float R = bossROf(bs.id);
    for (int i = 0; i < 2; i++) { bn.p[i] = bs.p + bs.rgt * (R * (i ? -.6f : .6f)); bn.on[i] = bnSpawn(bn.p[i], V3(), 5.f, bnTag(i, .5f), col, 6.f); }
  }
  gPo = 1.f;
  if (t < tel) {   // aim: the nodes fly to where your path will be in ~1.5 s
    bn.d = h; bn.c = bnArena(shipPos + h * (clampf(spH, 40.f, 110.f) * 1.5f), 40.f); bn.w = h.cross(Y).norm();
    float k = t / tel; for (int i = 0; i < 2; i++) { V3 tg = bn.c + bn.w * (i ? -half : half); bn.p[i] = bn.p[i] + (tg - bn.p[i]) * std::min(1.f, dt * (2.f + 6.f * k)); }
  } else {
    if (!bn.rel) { bn.rel = true; sAbility(AK_TETHER, 1); }
    float sp = 55.f + 10.f * ex, dy = clampf(shipPos.y - bn.p[0].y, -6.f * dt, 6.f * dt);   // sweeps along your track toward you; follows your height only slowly
    for (int i = 0; i < 2; i++) { bn.p[i] = bn.p[i] - bn.d * (sp * dt) + Y * dy; bn.p[i].y = std::max(bn.p[i].y, gH(bn.p[i].x, bn.p[i].z) + 12.f); }
  }
  bool ok = true;
  for (int i = 0; i < 2; i++) { if (!bn.on[i]) { ok = false; continue; } Shot* s = bnFind(bnTag(i, .5f), col); if (!s) { bn.on[i] = false; ok = false; vfxBurst(bn.p[i], 26.f, col); continue; } bnSteerShot(*s, bn.p[i], dt, 2.f); }
  if (t < tel) { if (ok) vfxBolt(bn.p[0], bn.p[1], col, .3f, .35f); return false; }
  if (t < tel + burn && ok) {   // a node shot down breaks the beam
    vfxBolt(bn.p[0], bn.p[1], col, 2.4f, 1.f); sLoop(LP_BEAM, .8f);
    if (S.state == 1 && segSphere(bn.p[0], bn.p[1], shipPos, plHitR() + 2.4f)) bnHurt(.45f + .05f * ex, bn.tick[0], .16f, dt);
    return false;
  }
  for (int i = 0; i < 2; i++) if (bn.on[i]) { bnKill(bnTag(i, .5f), col, true); bn.on[i] = false; }
  return true;
}

// ---------- DIVEBOMB: climbs out of view, ground discs mark the line, a fast dive along it drops bombs, then it hangs stunned (x1.5)
static bool bnDivebomb(float t, float dt, float ex, uint32_t col) {
  const float climb = 1.3f, mark = 1.2f, dive = 1.9f - .1f * ex, stun = 1.f, top = 440.f, half = 270.f; const V3 Y(0, 1, 0);
  gHold = true;
  if (bn.stage == 0) { bn.stage = 1; sAbility(AK_DIVEBOMB, 0); }
  if (t < climb) {   // up and away
    gPo = 1.f; V3 aw(bs.p.x - shipPos.x, 0, bs.p.z - shipPos.z); aw = aw.len() > 1.f ? aw.norm() : V3(0, 0, 1);
    V3 tg = bnArena(V3(bs.p.x, top, bs.p.z) + aw * 60.f, 30.f); tg.y = top; bsSeek(tg, 170.f, 1.6f, dt); bsSteer((tg - bs.p).norm(), 2.f, dt); return false;
  }
  if (bn.stage == 1) {   // the line runs through where you will be at mid-dive if you fly on
    bn.stage = 2; V3 C = bnArena(shipPos + V3(vel.x, 0, vel.z) * (mark + dive * .5f), 60.f); C.y = std::max(shipPos.y, gH(C.x, C.z) + 75.f);
    V3 D(C.x - bs.p.x, 0, C.z - bs.p.z); D = D.len() > 1.f ? D.norm() : V3(0, 0, 1);
    bn.c = C; bn.d = D; bn.a = bnArena(C - D * half, 10.f); bn.b = bnArena(C + D * half, 10.f);
  }
  if (t < climb + mark) {   // discs on the ground mark the line; the boss lines up high above its start
    float k = (t - climb) / mark; for (int i = 0; i < 7; i++) { V3 q = bn.a + (bn.b - bn.a) * (i / 6.f); vfxTelegraph(V3(q.x, gH(q.x, q.z), q.z), 26.f, col, k); }
    bsSeek(V3(bn.a.x, top, bn.a.z), 280.f, 2.5f, dt); bsSteer((bn.c - bs.p).norm(), 3.f, dt); gPo = 1.f; gPc = k; return false;
  }
  float u = (t - climb - mark) / dive;
  if (u < 1.f) {
    if (!bn.rel) { bn.rel = true; sAbility(AK_DIVEBOMB, 1); bn.t0 = 0; }
    float y0 = top, yc = std::max(bn.c.y, gH(bn.c.x, bn.c.z) + 75.f), y1 = yc + 140.f, ym = 2.f * yc - .5f * (y0 + y1);
    auto at = [&](float q) { q = clampf(q, 0.f, 1.f); V3 hq = bn.a + (bn.b - bn.a) * q; hq.y = (1 - q) * (1 - q) * y0 + 2 * q * (1 - q) * ym + q * q * y1; return hq; };
    V3 v = (at(u + dt / dive) - bs.p) * (1.f / std::max(dt, 1e-3f)); float vl = v.len(); if (vl > 620.f) v = v * (620.f / vl); bs.v = v; if (vl > 1.f) bsSteer(v.norm(), 8.f, dt);
    gPc = 1.f; gPs = .5f;
    bn.t0 -= dt; if (bn.t0 <= 0) { bn.t0 = .075f - .008f * ex; bsOrb(bs.p - Y * (bossROf(bs.id) * .5f), (bn.d * .25f - Y).norm(), 55.f, 6.f, col, 4.2f, .8f); }   // the bomb line
    return false;
  }
  if (u < 1.f + stun / dive) {   // pulls up and hangs there, stunned: it takes x1.5 damage
    bs.stun = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 3.f)); if (Q() > 0 && frand() < 10.f * dt) sparkBurst(bs.p + V3(frand() - .5f, frand() - .5f, frand() - .5f) * 20.f, 0, 1, 0, 3); return false;
  }
  bs.stun = false; return true;
}

static bool bsNewKind(int kind, float t, float dt, V3 dir, float dist, float ex, uint32_t col) {
  (void)dir; (void)dist;
  if (t <= 0.f || kind != bn.kind || t < bn.lastT) { int g = bn.gen + 1; bn = BnState(); bn.kind = kind; bn.gen = g; }   // a new ability starts
  bn.lastT = t; ex = clampf(ex, 0.f, 3.f);
  switch (kind) {
    case AK_TORNADO: return bnTornado(t, dt, ex, col);
    case AK_GUST: return bnGust(t, dt, ex, col);
    case AK_SPLITTER: return bnSplitter(t, dt, ex, col);
    case AK_CHAIN: return bnChain(t, dt, ex, col);
    case AK_EMP: return bnEmp(t, dt, ex, col);
    case AK_SHOCKWAVE: return bnShockwave(t, dt, ex, col);
    case AK_BOOMERANG: return bnBoomerang(t, dt, ex, col);
    case AK_TETHER: return bnTether(t, dt, ex, col);
    case AK_DIVEBOMB: return bnDivebomb(t, dt, ex, col);
  }
  return true;
}
