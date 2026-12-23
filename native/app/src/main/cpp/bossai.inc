// ---- boss behaviour: the ability-kind library, movement styles, scheduler, phases, death. Included from enemy.inc after boss.inc.
// Abilities are data (bosstab.inc): each boss row lists six AbSpec entries, one kind function below plays any of them with the row's numbers.
// One ability runs at a time (clear telegraph, then fire). The chapter decides how many abilities and movement styles a boss starts with,
// how fast and how far it moves and how strong its abilities are (bossBegin); every lost third of its hull unlocks one more ability.
// Helpers other files build on (bossnew.inc): bsFire, bsShoot, bsOrb, bsMissile, bsRing, bsTint, bsBeam, bsSteer, bsSeek, bsBasis, bsDrones,
// the pose requests gPc / gPo / gPs / gHold and the running row gAb. Keep their names and signatures.
static void bsFire(V3 from, V3 d, float spd, int kind, float dmg, float r, uint32_t col, float life = 4.f) {
  if (shots.size() > 300) return; Shot s; s.p = from; s.v = d * spd; s.life = life; s.r = r; s.kind = kind; s.dmg = dmg; s.col = col; shots.push_back(s);
}
static void bsShoot(V3 from, float spd, float spread, int kind = 1, float dmg = 0, float r = 1.3f) {   // aimed shot with lead
  float t = from.dist(shipPos) / spd; V3 d = (shipPos + vel * (t * .8f) - from).norm(); d = (d + V3(frand() - .5f, frand() - .5f, frand() - .5f) * spread).norm();
  bsFire(from, d, spd, kind, dmg, r, 0); addFlare(from + d * 1.5f, kind == 2 ? 8.f : 4.5f, kind == 2 ? 0xffc070 : 0xff9060, .08f); if (kind == 2) sShell(); else sEnemyGun();
}
static void bsOrb(V3 from, V3 d, float spd, float life, uint32_t col, float r = 2.6f, float dmg = .5f) { bsFire(from, d, spd, 3, dmg, r, col, life); }
static void bsMissile(V3 from, V3 d, float speed = 70.f) { if (emsls.size() >= 8) return; EMsl m; m.p = from; m.d = d.norm(); m.life = 7.f; m.speed = speed; emsls.push_back(m); sWhoosh(); addFlare(from, 6.f, 0xffd090, .1f); }
static void bsRing(V3 c, V3 axis, int n, float spd, float ph, bool gap, uint32_t col) {
  V3 a = axis.norm(), u = (std::fabs(a.y) < .9f ? a.cross(V3(0, 1, 0)) : a.cross(V3(1, 0, 0))).norm(), w = a.cross(u); V3 to = shipPos - c; float ga = std::atan2(to.dot(w), to.dot(u));
  for (int k = 0; k < n; k++) { float an = ph + k * 2 * PI_ / n; if (gap && std::fabs(angDiff(an - ga)) < .3f) continue; bsOrb(c, u * std::cos(an) + w * std::sin(an), spd, 7.f, col); }
  sShell();
}
static void bsTint(V3 p, uint32_t col, int n, float sp0, float sp1) {   // sparks in the boss's own colour
  n = (int)std::lround(n * Q()); const uint32_t hot = plMix(col, 0xffffff, .65f);
  for (int i = 0; i < n; i++) { V3 d = V3(frand() - .5f, frand() * .9f + .1f, frand() - .5f).norm(); float sp = sp0 + frand() * (sp1 - sp0);
    PEmit e; e.life = .35f + frand() * .5f; e.s0 = .7f; e.s1 = .12f; e.stretch = .05f; e.c0 = hot; e.c1 = col; e.a = 1; e.g = -26; e.drag = .4f; e.pw = 1.4f; pGlow.emit(p, d.x * sp, d.y * sp, d.z * sp, e); }
}
static void bsBeam(V3 a, V3 d, float w, float al, uint32_t col, bool hurt, float dt) {
  V3 b = a + d * 900.f; bool strike = false;
  for (float t = 40.f; t <= 900.f; t += 40.f) { V3 q = a + d * t; if (q.y < gH(q.x, q.z) + 1.f) { float lo = t - 40.f, hi = t; for (int i = 0; i < 5; i++) { float m = (lo + hi) * .5f; V3 qm = a + d * m; if (qm.y < gH(qm.x, qm.z) + 1.f) hi = m; else lo = m; } b = a + d * hi; strike = true; break; } }
  beams.push_back({a, b, w, al, col});
  if (Q() > 0 && al > .3f) {   // the beam burns where it lands and glows where it leaves the boss
    { PEmit g; g.life = .07f; g.s0 = w * 7.f; g.s1 = w * 9.f; g.c0 = plMix(col, 0xffffff, .5f); g.c1 = col; g.a = .8f; pGlow.emit(a, 0, 0, 0, g); }
    if (strike) {
      { PEmit g; g.life = .12f; g.s0 = w * 8.f; g.s1 = w * 14.f; g.ease = true; g.c0 = plMix(col, 0xffffff, .6f); g.c1 = col; g.a = .85f; pGlow.emit(b + V3(0, 1.f, 0), 0, 0, 0, g); }
      bsTint(b + V3(0, 1.f, 0), col, 3, 18.f, 46.f);
      if (frand() < .5f * Q()) { PEmit e; e.life = 1.2f; e.s0 = w * 3.f; e.s1 = w * 9.f; e.ease = true; e.spin = 1.5f; e.c0 = 0x8a7c68; e.c1 = 0x3a342c; e.a = .5f; e.g = 1.5f; e.drag = 1.2f; pSmoke.emit(b, (frand() - .5f) * 6, 3 + frand() * 5, (frand() - .5f) * 6, e); }
    }
  }
  if (hurt && S.state == 1 && segSphere(a, b, shipPos, plHitR() + w)) { bs.st[5] -= dt; if (bs.st[5] <= 0) { bs.st[5] = .16f; DBG_DO(gDbgSrc = 6); damagePlayer(.3f, false); sparkBurst(shipPos, 0, 1, 0, 4); } }
}
static void bsSteer(V3 want, float turn, float dt) {
  want = want.norm(); float ang = std::acos(clampf(bs.fwd.dot(want), -1.f, 1.f)), step = std::min(ang, turn * dt);
  if (ang > 1e-4f) { V3 ax = bs.fwd.cross(want); float al = ax.len(); V3 k = al > 1e-5f ? ax * (1.f / al) : V3(0, 1, 0); bs.fwd = rotAxis(bs.fwd, k, step).norm(); }
  if (bs.fwd.y > .8f) { bs.fwd.y = .8f; bs.fwd = bs.fwd.norm(); } else if (bs.fwd.y < -.8f) { bs.fwd.y = -.8f; bs.fwd = bs.fwd.norm(); }
}
static void bsSeek(V3 tg, float maxSp, float k, float dt) { V3 w = (tg - bs.p) * k; float l = w.len(); if (l > maxSp) w = w * (maxSp / l); bs.v += (w - bs.v) * std::min(1.f, dt * 1.7f); }
static void bsBasis(float dt, float lat) {
  if (!bs.dead) bs.bank += (clampf(lat * .02f, -.45f, .45f) - bs.bank) * std::min(1.f, dt * 3.f);
  V3 r0 = bs.fwd.cross(V3(0, 1, 0)); if (r0.len() < 1e-3f) r0 = V3(1, 0, 0); r0 = r0.norm(); V3 u0 = r0.cross(bs.fwd).norm();
  bs.rgt = rotAxis(r0, bs.fwd, bs.bank).norm(); bs.up = rotAxis(u0, bs.fwd, bs.bank).norm();
}
static int bsDrones() { int n = 0; for (const Enemy& e : enemies) if (e.alive && e.type == EN_DRONE) n++; return n; }

static const char* bsAbName(int id, int k) { return k >= 0 && k < 6 ? BOSSD[bossClampId(id)].ab[k].name : "LASER"; }
static const char* bossAbNameOf(int id, int k) { return bsAbName(id, k); }
static float gPc = 0, gPo = 0, gPs = 0; static bool gHold = false;   // what the running ability asks of the pose (charge, open, spin) and of the movement (hold = it steers the boss itself)
static const AbSpec* gAb = nullptr;                                  // the row of the running own ability (nullptr while the laser runs)
static uint32_t bsLaserCol() { return bs.id == B_OMEGA ? chAccent(bs.lasN % CH_N) : BOSSD[bs.id].col; }   // OMEGA's laser walks through the four chapter colours

// ---------- the kind library. Every kind returns true once the ability is over; X holds the frame's context
struct BsCtx { V3 dir, hd, side, mz; float t = 0, dt = 0, dist = 0; int ex = 0, ph = 0; uint32_t bc = 0; };
static BsCtx X;
static const V3 BY(0, 1, 0);
static bool bsTick(float per) { bs.st[0] -= X.dt; if (bs.st[0] <= 0) { bs.st[0] += per; return true; } return false; }
static V3 bsAimD(V3 from, float spd) { float tt = from.dist(shipPos) / spd; return (shipPos + vel * (tt * .8f) - from).norm(); }
static void bsRel() { if (!bs.rel) { bs.rel = 1; sAbility(gAb ? gAb->kind : AK_LASER, 1); } }   // the release sound, once per ability
static void bsTrack(V3 want, float rate) { bs.aux = bs.aux.len() < .1f ? want : (bs.aux + (want - bs.aux) * std::min(1.f, X.dt * rate)).norm(); }
static void bsBrake(float k) { bs.v = bs.v * (1.f - std::min(1.f, X.dt * k)); }
static void bsAlarmOnce() { if (bs.cnt[1] == 0) { bs.cnt[1] = 1; sAlarm(); } }

static bool akLaser() {   // shared laser: locks on, then sweeps across you. More beams in later chapters and in the last phase
  const float t = X.t, dt = X.dt; const int ex = X.ex; const uint32_t lc = bsLaserCol();
  float wind = 1.15f - .05f * ex, burn = 1.55f + .12f * ex; int nb = std::min(3, bs.nBeam + (X.ph >= 2)); gHold = true; bsBrake(2.5f);
  if (t < wind) {
    gPc = 1; bsTrack(bsAimD(X.mz, 200.f), 5.f); bsSteer(bs.aux, 3.f, dt); bsAlarmOnce(); sLoop(LP_CHARGE, .5f);
    for (int i = 0; i < nb; i++) bsBeam(X.mz, rotAxis(bs.aux, BY, (i - (nb - 1) * .5f) * .3f), .25f, .5f, lc, false, dt);
    bs.cnt[2] = frand() < .5f ? 1 : -1;
  } else if (t < wind + burn) {
    gPc = 1; gPo = .5f; if (bs.cnt[1] == 1) { bs.cnt[1] = 2; sLaser(); bsRel(); flash(lc, .12f); } float sw = ((t - wind) / burn - .5f) * 1.1f * bs.cnt[2]; sLoop(LP_BEAM, 1.f);
    for (int i = 0; i < nb; i++) { V3 d = rotAxis(rotAxis(bs.aux, BY, (i - (nb - 1) * .5f) * .3f), BY, sw); bsBeam(X.mz, d, 3.2f, 1.f, lc, true, dt); if (i == 0) bsSteer(d, 6.f, dt); }
  } else return t > wind + burn + .25f;
  return false;
}
static bool akRing(const AbSpec& A) {   // rings of orbs with a gap toward you. style 0 pulse (tilted, from a charge), 1 wheel rolling at you, 2 wide flat rings
  const float t = X.t; const int ex = X.ex;
  if (A.style == 1) { gPs = 1; int rings = A.n + (ex >= 1);
    if (bs.cnt[0] < rings && t >= A.k + bs.cnt[0] * A.per) { bs.cnt[0]++; bsRing(X.mz, X.dir, A.m, A.spd, frand() * 6.f, true, X.bc); addFlare(X.mz, 30.f, X.bc, .15f); bsRel(); }
    return t > A.k + rings * A.per + .4f; }
  if (A.style == 2) { gPc = t < A.k ? 1.f : .4f; int rings = A.n + (ex >= 1);
    if (bs.cnt[0] < rings && t >= A.k + bs.cnt[0] * A.per) { bs.cnt[0]++; bsRing(X.mz, rotAxis(BY, X.side, (bs.cnt[0] & 1) ? .15f : -.15f), A.m + 2 * ex, A.spd, frand() * 6.f, true, X.bc); addFlare(X.mz, 36.f, X.bc, .15f); bsRel(); }
    return t > A.k + rings * A.per + .4f; }
  gPc = t < A.k ? 1.f : .3f; V3 ax = rotAxis(BY, X.side, .4f); int rings = A.n + (ex >= 2);
  if (bs.cnt[0] < rings && t >= A.k + bs.cnt[0] * A.per) { bs.cnt[0]++; bsRing(X.mz, ax, A.m + 2 * ex, A.spd, frand() * 6.f, true, X.bc); addFlare(X.mz, 30.f, X.bc, .15f); bsRel(); }
  return bs.cnt[0] >= rings && t > A.k + rings * A.per;
}
static bool akPodburst(const AbSpec& A) {   // aimed bursts alternating from the two pods
  gPo = 1; if (X.t > A.k && bsTick(A.per)) { bsShoot(bsPod(bs.cnt[0] & 1), A.spd, A.spread); bs.cnt[0]++; bsRel(); } return bs.cnt[0] >= A.n + 2 * X.ex;
}
static bool akFan(const AbSpec& A) {   // waves of orbs spread like a hand. style 1: crescents that shift every wave
  const float t = X.t; const bool cres = A.style == 1; int waves = A.n + (X.ex >= (cres ? 2 : 1)); if (cres) gPo = 1; else gPc = 1;
  if (bs.cnt[0] < waves && t >= A.k + bs.cnt[0] * A.per) { bs.cnt[0]++; V3 d = bsAimD(X.mz, A.spd); float off = !cres ? 0.f : (bs.cnt[0] & 1) ? .07f : -.07f;
    for (int j = -A.m; j <= A.m; j++) bsOrb(X.mz, rotAxis(d, BY, j * A.spread + off), A.spd, 6.f, X.bc); sShell(); bsRel(); }
  return t > A.k + waves * A.per + .4f;
}
static bool akShellfan(const AbSpec& A) {   // volleys of fast shells in a fan. style 1: heavier blades with an orb in the middle, one more volley when angry
  const float t = X.t; const bool blade = A.style == 1; int vol = A.n + (blade && X.ph >= 1) + (X.ex >= 2); gPo = 1;
  if (bs.cnt[0] < vol && t >= A.k + bs.cnt[0] * A.per) { bs.cnt[0]++; V3 d = bsAimD(X.mz, A.spd);
    for (int j = -A.m; j <= A.m; j++) bsFire(X.mz, rotAxis(d, BY, j * A.spread), A.spd, 2, blade ? 1.f : .8f, blade ? 2.6f : 2.4f, 0, 4.5f);
    if (blade) bsOrb(X.mz, d, 80.f, 5.f, X.bc); addFlare(X.mz, blade ? 26.f : 20.f, X.bc, blade ? .14f : .12f); sShell(); bsRel(); }
  return t > A.k + vol * A.per + .4f;
}
static bool akSeekers(const AbSpec& A) {   // homing missiles from the pods. style 0: pairs, style 1: a barrage one by one
  const float t = X.t; gPo = 1;
  if (A.style == 1) { int N = A.n + X.ex; if (t > A.k && bs.cnt[0] < N && bsTick(A.per)) { bsMissile(bsPod(bs.cnt[0] & 1), bsAimD(X.mz, 60.f), A.spd); bs.cnt[0]++; bsRel(); }
    return bs.cnt[0] >= N && t > A.k + N * A.per + .5f; }
  int pairs = A.n + (X.ex >= 1); if (bs.cnt[0] < pairs && t >= A.k + bs.cnt[0] * A.per) { bs.cnt[0]++; V3 f = bsAimD(X.mz, 60.f); bsMissile(bsPod(0), f, A.spd); bsMissile(bsPod(1), f, A.spd); bsRel(); }
  return t > A.k + pairs * A.per + .6f;
}
static bool akShield(const AbSpec& A) {   // invulnerable for k seconds. style 0: one ring bursts out at the end, style 1: rings pulse out while it lasts
  const float t = X.t; gPc = 1; gHold = true; bsBrake(2.f); if (t < A.k) { bs.god = std::max(bs.god, .15f); vfxBubble(X.mz, bsS() * .62f * std::min(1.f, t / .4f), X.bc, .55f); }
  if (A.style == 1) { if (bs.cnt[0] < A.n && t >= .5f + bs.cnt[0] * A.per) { bs.cnt[0]++; bsRing(X.mz, rotAxis(BY, X.side, A.spread * (bs.cnt[0] - 2)), A.m, A.spd, frand() * 6.f, false, X.bc); flash(X.bc, .1f); bsRel(); } }
  else if (bs.cnt[0] == 0 && t >= A.k) { bs.cnt[0] = 1; bsRing(X.mz, rotAxis(BY, X.side, A.spread), A.m + 2 * X.ex, A.spd, frand() * 6.f, true, X.bc); flash(X.bc, .15f); bsRel(); }
  return t > A.k + .4f;
}
static bool akLattice(const AbSpec& A) {   // a grid of slow orbs aimed around you: n columns of m
  const float t = X.t; gPc = t < A.k ? 1.f : .2f;
  for (int i = 0; i < A.n; i++) if (bs.cnt[0] == i && t >= A.k + i * A.per) { bs.cnt[0]++;
    for (int j = 0; j < A.m; j++) { V3 tp = shipPos + vel * .9f + X.side * ((i - (A.n - 1) * .5f) * A.spread) + BY * ((j - (A.m - 1) * .5f) * A.spread * (22.f / 26.f)); bsOrb(X.mz, (tp - X.mz).norm(), A.spd, 8.f, X.bc); } sShell(); bsRel(); }
  return t > A.k + A.n * A.per + .4f;
}
static bool akMines(const AbSpec& A) {   // orbs bloom in a ball around you and hang there
  gPc = .5f; if (X.t > A.k && bsTick(A.per)) { V3 o(frand() - .5f, (frand() - .5f) * .6f, frand() - .5f); o = o.norm() * (45.f + frand() * A.spread); V3 q = shipPos + vel * .5f + o;
    bsFire(q, (shipPos - q).norm(), A.spd, 3, .5f, 3.2f, X.bc, 12.f); addFlare(q, 12.f, X.bc, .35f); bs.cnt[0]++; bsRel(); }
  return bs.cnt[0] >= A.n + 2 * X.ex;
}
static bool akLash(const AbSpec& A) {   // m lines mark the sky, then orbs rush down them
  const float t = X.t;
  if (t < A.k) { gPo = 1; bsTrack(bsAimD(X.mz, 100.f), 4.f); for (int i = 0; i < A.m; i++) bsBeam(X.mz, rotAxis(bs.aux, BY, (i - (A.m - 1) * .5f) * A.spread), .25f, .45f, X.bc, false, X.dt); bsAlarmOnce(); return false; }
  gPo = 1; gPc = 1; if (bsTick(A.per)) { for (int i = 0; i < A.m; i++) bsOrb(X.mz, rotAxis(bs.aux, BY, (i - (A.m - 1) * .5f) * A.spread), A.spd, 4.f, X.bc, 2.4f); bs.cnt[0]++; if (bs.cnt[0] == 1) { sLaser(); bsRel(); } }
  return bs.cnt[0] >= A.n + X.ex;
}
static bool akSummon(const AbSpec& A) {   // drones, plus a jet when angry. style 1: fewer drones from a glow, style 2: a pack of jets
  const float t = X.t; gPo = 1; if (A.style == 1) gPc = .6f;
  if (bs.cnt[0] == 0 && t >= A.per) { bs.cnt[0] = 1; int n = std::min(A.n + (A.style == 0 ? X.ex : X.ex / 2), 8 - bsDrones());
    for (int i = 0; i < n; i++) addEnemy(EN_DRONE, 0, bs.p + X.side * ((i & 1) ? A.spread : -A.spread) + BY * (i * (A.style == 1 ? 5.f : 4.f)), X.dir + V3(frand() - .5f, 0, frand() - .5f));
    if (n > 0) sWhoosh(); if (A.style == 1) addFlare(X.mz, 50.f, X.bc, .25f); bsRel(); }
  if (bs.cnt[0] == 1 && t >= A.per + .6f) { bs.cnt[0] = 2;
    if (A.style == 2) { int J = 1 + (X.ph >= 1) + (X.ex >= 3); for (int j = 0; j < J; j++) if (liveEnemies() < 9) addEnemy(EN_JET, 0, bsW((j - (J - 1) * .5f) * 30.f, -8, -20), X.dir); }
    else if (X.ph >= 1 && liveEnemies() < 9) addEnemy(EN_JET, 0, bsW(0, -8, -20), X.dir); }
  return t > A.per + 1.1f;
}
static bool akSpiral(const AbSpec& A) {   // n arms of orbs twirl out (one more arm from phase m); spread = turn speed
  const float t = X.t; gPs = 1;
  if (bsTick(A.per)) { float an = t * A.spread, wob = A.m >= 2 ? .1f : .12f; int arms = A.n + (X.ph >= A.m); for (int a = 0; a < arms; a++) { float aa = an + a * (PI_ * 2.f / arms); bsOrb(X.mz, V3(std::cos(aa), wob * std::sin(t * 2.f), std::sin(aa)), A.spd, 6.f, X.bc); } bsRel(); }
  return t > A.k + .3f * X.ex;
}
static bool akRain(const AbSpec& A) {   // spots glow above you, then orbs fall. style 0 slow heavy drops, 1 fast crystals
  const float t = X.t; const bool fast = A.style == 1; gPc = t < A.k ? 1.f : .3f;
  if (t > A.k && bsTick(A.per)) { float a = frand() * 6.283f, rr = std::sqrt(frand()) * A.spread; V3 q = shipPos + vel * (fast ? 1.1f : 1.f) + V3(std::cos(a) * rr, fast ? 175.f : 170.f, std::sin(a) * rr);
    addFlare(q, fast ? 12.f : 14.f, X.bc, fast ? .22f : .25f); bsFire(q, V3(0, -1, 0), A.spd, 3, .5f, fast ? 2.6f : 3.f, X.bc, fast ? 3.f : 5.f); bs.cnt[0]++; bsRel(); }
  return bs.cnt[0] >= A.n + 2 * X.ex;
}
static bool akMeteors(const AbSpec& A) {   // shards fall in a line across your path
  const float t = X.t; gPo = 1; gPc = t < A.k ? 1.f : .2f;
  if (t > A.k && bsTick(A.per)) { V3 q = shipPos + vel * 1.5f + X.hd * (frand() * 160.f - 40.f) + X.side * ((frand() - .5f) * A.spread) + BY * 210.f; bsFire(q, V3(0, -1, 0), A.spd, 3, .5f, 2.8f, X.bc, 4.5f); addFlare(q, 12.f, X.bc, .25f); bs.cnt[0]++; bsRel(); }
  return bs.cnt[0] >= A.n + 2 * X.ex;
}
static bool akRam(const AbSpec& A) {   // winds up (k s), dashes straight through you, then hangs stunned (per s) and takes extra damage
  const float t = X.t, dt = X.dt; gHold = true;
  if (bs.cnt[0] == 0) { gPs = 1.4f; gPc = 1; bsBrake(3.f); if (t < A.k) { bs.aux = X.dir; bsSteer(X.dir, 3.f, dt); bsBeam(X.mz, X.dir, .3f, .5f, X.bc, false, dt); bsAlarmOnce(); } else { bs.cnt[0] = 1; bs.st[1] = 0; sWhoosh(); bsRel(); } }
  else if (bs.cnt[0] == 1) { bs.st[1] += dt; gPs = 1.f; gPo = .6f; bs.v = bs.aux * std::min(300.f, (A.spd + 16.f * X.ex) * std::max(1.f, std::min(bs.spd, 1.3f))); bsSteer(bs.aux, 6.f, dt); if (bs.st[1] > 1.5f || (X.dist < 40.f && bs.st[1] > .3f)) { bs.cnt[0] = 2; bs.st[1] = 0; bs.stun = true; } }
  else { bs.st[1] += dt; bsBrake(2.5f); gPo = 0; if (Q() > 0 && frand() < 10.f * dt) sparkBurst(bs.p + V3(frand() - .5f, frand() - .5f, frand() - .5f) * 20.f, 0, 1, 0, 3); if (bs.st[1] > A.per) { bs.stun = false; return true; } }
  return false;
}
static bool akSawspin(const AbSpec& A) {   // the whole boss spins and throws n arms of orbs flat out while it drifts at you
  const float t = X.t; gPs = 1.5f; bs.v += X.dir * 30.f * X.dt;
  if (bsTick(A.per)) { float an = t * A.spread; for (int a = 0; a < A.n; a++) { float aa = an + a * (PI_ * 2.f / A.n); bsOrb(X.mz, V3(std::cos(aa), .04f, std::sin(aa)), A.spd, 5.5f, X.bc); } bsRel(); }
  return t > A.k + .3f * X.ex;
}
static bool akBombs(const AbSpec& A) {   // big slow orbs that hit hard
  const float t = X.t; gPc = 1; gPo = .6f; int waves = A.n + (X.ex >= 2);
  if (bs.cnt[0] < waves && t >= A.k + bs.cnt[0] * A.per) { bs.cnt[0]++; V3 d = bsAimD(X.mz, A.spd); int n = A.m + (X.ex >= 1) * 2;
    for (int j = 0; j < n; j++) bsOrb(X.mz, rotAxis(d, BY, (j - (n - 1) * .5f) * A.spread), A.spd, 4.5f, X.bc, 5.f, 1.f); addFlare(X.mz, 34.f, X.bc, .16f); sShell(); bsRel(); }
  return t > A.k + waves * A.per + .4f;
}
static bool akSniper(const AbSpec& A) {   // a line tracks you for k s, then fast bolts
  const float t = X.t; int n = A.n + (X.ex + 1) / 2; const float lock = A.k;
  if (t < lock) { gPc = 1; bsTrack(bsAimD(X.mz, A.spd), 7.f); bsSteer(bs.aux, 4.f, X.dt); bsBeam(X.mz, bs.aux, .28f, .75f, X.bc, false, X.dt); bsAlarmOnce(); sLoop(LP_CHARGE, .4f); return false; }
  if (bs.cnt[0] < n && t >= lock + bs.cnt[0] * A.per) { bs.cnt[0]++; V3 d = bs.cnt[0] == 1 ? bs.aux : bsAimD(X.mz, A.spd); bsFire(X.mz, d, A.spd, 1, 1.f, 2.2f, 0, 3.5f); addFlare(X.mz + d * 8.f, 28.f, X.bc, .12f); sLaser(); bsRel(); }
  return t > lock + n * A.per + .35f;
}
static bool akGravity(const AbSpec& A) {   // pulls you in (strength k within spread metres), then pushes a ring out
  const float t = X.t; gPc = 1; gHold = true; bsBrake(2.f);
  if (t < .9f) bsAlarmOnce();
  else if (t < 2.5f) { V3 to = bs.p - shipPos; float dd = to.len(); if (dd < A.spread && S.state == 1) knockV += to.norm() * (A.k + 10.f * X.ex) * X.dt; sLoop(LP_GRAVITY, 1.f);
    if (Q() > 0 && frand() < 14.f * X.dt) { V3 o = V3(frand() - .5f, frand() - .5f, frand() - .5f).norm() * 120.f; addFlare(shipPos + o, 6.f, X.bc, .25f); } }
  else if (bs.cnt[0] == 0) { bs.cnt[0] = 1; bsRing(X.mz, rotAxis(BY, X.side, .2f), A.m + 2 * X.ex, A.spd, frand() * 6.f, true, X.bc); flash(X.bc, .15f); bsRel(); }
  return t > 2.9f;
}
static bool akBlinkfan(const AbSpec& A) {   // vanishes, reappears next to you and fires n fans of bullets
  const float t = X.t; bsBrake(4.f); gHold = true;
  if (t < .35f) { bs.fade = 1.f - t / .35f; bs.god = std::max(bs.god, .2f); }
  else if (bs.cnt[0] == 0) { bs.cnt[0] = 1; float b = frand() * 6.283f; V3 q = shipPos + V3(std::cos(b), 0, std::sin(b)) * (190.f + frand() * 40.f); q.y = std::max(shipPos.y + 20.f + frand() * 40.f, gH(q.x, q.z) + 90.f); q.x = clampf(q.x, -300 * WK, 300 * WK); q.z = clampf(q.z, -330 * WK, 330 * WK); bs.p = q; bs.v = V3(); addFlare(q, 60.f, X.bc, .25f); }
  else if (t < .7f) bs.fade = (t - .35f) / .35f; else bs.fade = 1.f;
  bsSteer((shipPos - bs.p).norm(), 5.f, X.dt);
  int fans = A.n + (X.ex >= 1); if (t > A.k && bs.cnt[1] < fans && t >= A.k + bs.cnt[1] * A.per) { bs.cnt[1]++; V3 d = bsAimD(bs.p, A.spd); for (int j = -A.m; j <= A.m; j++) bsFire(bs.p, rotAxis(d, BY, j * A.spread), A.spd, 1, 0, 1.3f, 0); addFlare(bs.p, 22.f, X.bc, .12f); sEnemyGun(); bsRel(); if (bs.cnt[1] == 2 && X.ph >= 1) { bsMissile(bsPod(0), d); bsMissile(bsPod(1), d); } }
  return t > A.k + fans * A.per + .5f;
}
static bool akCurtain(const AbSpec& A) {   // walls of orbs (2m+1 wide, spread apart) with a gap near you, every other wall seen from the side
  const float t = X.t; gPo = 1; int walls = A.n + (X.ex >= 2);
  if (bs.cnt[0] < walls && t >= A.k + bs.cnt[0] * A.per) { int w = bs.cnt[0]++; V3 d = bsAimD(X.mz, A.spd), ax = (w & 1) ? d.cross(X.side).norm() : d.cross(BY).norm(); V3 pv = shipPos - X.mz; float lim = (float)std::max(1, A.m - 2);
    int gapI = (int)std::round(clampf(pv.dot(ax) / A.spread, -lim, lim)) + (frand() < .5f ? 1 : -1);
    for (int j = -A.m; j <= A.m; j++) { if (std::abs(j - gapI) <= 1) continue; bsOrb(X.mz + ax * (j * A.spread), d, A.spd, 7.f, X.bc); } sShell(); bsRel(); }
  return t > A.k + walls * A.per + .6f;
}
static bool akPrism(const AbSpec& A) {   // n beams (one more from ex 1) spin around the boss: wind-up per s, burn k s, spread = turn speed
  const float t = X.t, wind = A.per, burn = A.k; int nb = std::min(4, A.n + (X.ex >= 1)); gHold = true; bsBrake(2.5f); gPs = 1;
  if (t < wind) { gPc = 1; bsTrack(X.hd, 3.f); bsAlarmOnce(); for (int i = 0; i < nb; i++) bsBeam(X.mz, rotAxis(bs.aux, BY, i * (PI_ * 2.f / nb) + t * .5f), .25f, .5f, X.bc, false, X.dt); }
  else if (t < wind + burn) { gPc = 1; if (bs.cnt[1] == 1) { bs.cnt[1] = 2; sLaser(); bsRel(); } sLoop(LP_BEAM, 1.f); float rot = .6f + (t - wind) * A.spread; for (int i = 0; i < nb; i++) bsBeam(X.mz, rotAxis(bs.aux, BY, i * (PI_ * 2.f / nb) + rot), 2.8f, 1.f, X.bc, true, X.dt); }
  else return t > wind + burn + .25f;
  return false;
}
static bool akBlackhole(const AbSpec& A) {   // a heavy orb drifts at you (spd) from per s to k s and drags you toward it (within spread m), then bursts into a ring of m
  const float t = X.t, tOut = A.per, tEnd = A.k; gPc = 1; gHold = true; bsBrake(2.f);
  if (t < tOut) bsAlarmOnce();
  else {
    if (bs.cnt[0] == 0) { bs.cnt[0] = 1; V3 d = bsAimD(X.mz, A.spd); bs.aux = d; bs.st[1] = X.mz.x; bs.st[2] = X.mz.y; bs.st[3] = X.mz.z; bsOrb(X.mz, d, A.spd, tEnd - tOut, X.bc, 6.5f, 1.f); bsRel(); }
    V3 hp = V3(bs.st[1], bs.st[2], bs.st[3]) + bs.aux * (A.spd * (t - tOut)); V3 to = hp - shipPos; float dd = to.len();
    if (t < tEnd) { if (dd < A.spread && S.state == 1) knockV += to.norm() * (32.f + 5.f * X.ex) * X.dt; addFlare(hp, 22.f, X.bc, .05f); sLoop(LP_GRAVITY, .8f); }
    else if (bs.cnt[0] == 1) { bs.cnt[0] = 2; bsRing(hp, V3(.3f, 1, .2f), A.m, 62.f, frand() * 6.f, true, X.bc); explode(hp, 1.4f); }
  }
  return t > tEnd + .3f;
}
// ---- the three new kinds of this file: decoys, the mirror bubble, satellites (the other nine new kinds are in bossnew.inc)
static bool akClones(const AbSpec& A) {   // fades, then n copies and the real one circle you at 220 m and fire weak fans (2m+1 orbs); a copy pops from one hit
  const float t = X.t, dt = X.dt, R = 220.f; gHold = true; bsSteer(X.dir, 2.f, dt);
  if (t < .4f) { bs.fade = std::max(.04f, 1.f - t / .4f); bs.god = std::max(bs.god, .2f); bsBrake(3.f); return false; }
  int slots = (int)bs.st[3], real = (int)bs.st[2];
  if (bs.cnt[0] == 0) { bs.cnt[0] = 1; int N = std::min((int)BS_DEC, A.n + (X.ex >= 2)); slots = N + 1; real = (int)(frand() * slots) % slots; float a0 = frand() * 6.283f; int di = 0;
    for (int s = 0; s < slots; s++) { float a = a0 + s * 6.2832f / slots; V3 q = shipPos + V3(std::cos(a), 0, std::sin(a)) * R; q.x = clampf(q.x, -300 * WK, 300 * WK); q.z = clampf(q.z, -330 * WK, 330 * WK); q.y = std::max(shipPos.y + 25.f + frand() * 45.f, gH(q.x, q.z) + 90.f);
      if (s == real) { bs.p = q; bs.v = V3(); } else { BsDecoy& d = bs.dec[di++]; d.on = true; d.p = q; d.al = 0; d.ph = frand() * 4.f; d.fwd = (shipPos - q).norm(); } addFlare(q, 50.f, X.bc, .25f); }
    bs.ndec = di; bs.realHits = 0; bs.st[1] = a0; bs.st[2] = (float)real; bs.st[3] = (float)slots; sAlarm(); bsRel(); }
  if (bs.cnt[2] == 0) {
    float fin = clampf((t - .4f) / .4f, 0.f, 1.f), rot = (t - .4f) * .22f; bs.fade = std::max(bs.fade, fin); int di = 0;
    for (int s = 0; s < slots; s++) { float a = bs.st[1] + s * 6.2832f / slots + rot; V3 q = shipPos + V3(std::cos(a), 0, std::sin(a)) * R; q.x = clampf(q.x, -300 * WK, 300 * WK); q.z = clampf(q.z, -330 * WK, 330 * WK); q.y = std::max(shipPos.y + 40.f, gH(q.x, q.z) + 90.f);
      if (s == real) bsSeek(q, 130.f, 1.2f, dt);
      else { BsDecoy& d = bs.dec[di++]; if (!d.on) continue; d.p += (q - d.p) * std::min(1.f, dt * 1.5f); d.fwd = (shipPos - d.p).norm(); d.al = fin; vfxGhost(d.p, bsS() * .5f, BOSSD[bs.id].col2, fin * .6f); } }
    if (t > 1.f && bsTick(A.per / slots)) { int who = bs.cnt[1]++ % slots; V3 from = bs.p; bool ok = true;
      if (who != real) { int k = who < real ? who : who - 1; ok = bs.dec[k].on; from = bs.dec[k].p; }
      if (ok) { V3 d = bsAimD(from, A.spd); for (int j = -A.m; j <= A.m; j++) bsOrb(from, rotAxis(d, BY, j * A.spread), A.spd, 5.f, X.bc, 2.2f, .3f); sShell(); } }
    if (t > A.k + .3f * X.ex || bs.realHits >= 3 || bs.ndec == 0) { bs.cnt[2] = 1; bs.st[4] = t; bsDecoysClear(); bs.fade = 1.f; }
    return false;
  }
  bs.fade = 1.f; return t > bs.st[4] + .3f;
}
static bool akMirror(const AbSpec& A) {   // a bubble grows for per s, then for k s cannon rounds that hit it come back as orbs (1 per n hits); missiles and zap still hurt
  const float t = X.t; gHold = true; bsBrake(2.f); bsSteer(X.dir, 2.f, X.dt); const float S = bsS(), dur = A.k + .3f * X.ex;
  if (t < A.per) { gPc = 1; vfxBubble(X.mz, S * .62f * (t / A.per), X.bc, .5f * (t / A.per)); bsAlarmOnce(); return false; }
  if (bs.cnt[0] == 0) { bs.cnt[0] = 1; bs.mirN = 0; bs.mirEvery = std::max(1, A.n - (X.ex >= 2)); bs.mirSpd = A.spd + 8.f * X.ex; flash(X.bc, .1f); }
  if (t < A.per + dur) { bs.mirT = .12f; gPo = .4f; vfxBubble(X.mz, S * .62f, X.bc, .75f + .15f * std::sin(t * 9.f)); return false; }
  bs.mirT = 0; return t > A.per + dur + .3f;
}
static void bsSatsArm(const AbSpec& A) {   // picks the satellites once (the model's orbit pieces, or glowing balls), later brings fallen ones back from phase 2
  OrbModel& m = OM[bs.id];
  if (bs.nsub == 0) { int N = std::max(1, std::min((int)BS_SUB, (int)A.n)), nb = (int)m.orbit.size(); bool bones = nb >= std::min(3, N); bs.nsat = bones ? std::min(N, nb) : N;
    for (int i = 0; i < bs.nsat; i++) { bs.satB[i] = bones ? m.orbit[i] : -1; bs.satDT[i] = 0; }
    bs.subMax = bs.maxHp * A.spread; for (int i = 0; i < bs.nsat; i++) bs.sub[i] = bs.subMax; bs.nsub = bs.nsat; toast(BOSSD[bs.id].name, "Shoot its satellites to reach the core", 1.8f); return; }
  for (int i = 0; i < bs.nsat; i++) if (bs.sub[i] <= 0 && X.ph >= 2 && bs.satDT[i] >= 20.f) { bs.sub[i] = bs.subMax; vfxBurst(bsSatP(i), bsSatR(i) * 2.f, X.bc); }
}
static bool akSatellites(const AbSpec& A) {   // the satellites light up (they shield the core while any lives), then each fires small aimed shots every per s for k s
  const float t = X.t;
  if (bs.cnt[2] == 0) { bs.cnt[2] = 1; bsSatsArm(A); }
  if (t < .8f) { gPc = .7f; for (int i = 0; i < bs.nsat; i++) if (bsSatLive(i)) addFlare(bsSatP(i), bsSatR(i) * 2.2f, X.bc, .06f); bsAlarmOnce(); return false; }
  gPo = .5f; if (bsTick(A.per)) { int fired = 0; for (int i = 0; i < bs.nsat; i++) if (bsSatLive(i)) { bsShoot(bsSatP(i), A.spd, .02f); fired++; } if (fired) bsRel(); }
  return t > .8f + A.k + .3f * X.ex;
}

// ---------- the dispatcher: k 0-5 = the boss's own abilities, 6 = the shared laser. t = bs.actT (seconds since it started)
static bool bsAbility(int k, float dt, V3 dir, float dist) {
  X.dt = dt; X.t = bs.actT; X.dir = dir; X.dist = dist; X.ex = bs.ex; X.ph = bs.phase; X.bc = BOSSD[bs.id].col; X.mz = bs.p;
  V3 hd(dir.x, 0, dir.z); X.hd = hd.len() > .1f ? hd.norm() : V3(0, 0, -1); X.side = X.hd.cross(BY).norm();
  if (k == 6) { gAb = nullptr; return akLaser(); }
  const AbSpec& A = BOSSD[bs.id].ab[std::max(0, std::min(5, k))]; gAb = &A;
  switch (A.kind) {
    case AK_RING: return akRing(A);         case AK_PODBURST: return akPodburst(A); case AK_FAN: return akFan(A);         case AK_SHELLFAN: return akShellfan(A);
    case AK_SEEKERS: return akSeekers(A);   case AK_SHIELD: return akShield(A);     case AK_LATTICE: return akLattice(A); case AK_MINES: return akMines(A);
    case AK_LASH: return akLash(A);         case AK_SUMMON: return akSummon(A);     case AK_SPIRAL: return akSpiral(A);   case AK_RAIN: return akRain(A);
    case AK_METEORS: return akMeteors(A);   case AK_RAM: return akRam(A);           case AK_BOMBS: return akBombs(A);     case AK_SNIPER: return akSniper(A);
    case AK_GRAVITY: return akGravity(A);   case AK_BLINKFAN: return akBlinkfan(A); case AK_CURTAIN: return akCurtain(A); case AK_PRISM: return akPrism(A);
    case AK_BLACKHOLE: return akBlackhole(A); case AK_SAWSPIN: return akSawspin(A); case AK_CLONES: return akClones(A); case AK_MIRROR: return akMirror(A);
    case AK_SATELLITES: return akSatellites(A);
    case AK_LASER: return akLaser();
    default: if (bossKindIsNew(A.kind)) return bsNewKind(A.kind, std::max(0.f, bs.actT - dt), dt, dir, dist, (float)X.ex, X.bc); return true;   // bosses-B, t = 0 on the first call
  }
}
static void bsAbilityEnd() { bs.mirT = 0; if (bs.ndec > 0) bsDecoysClear(); bs.fade = 1.f; gAb = nullptr; }

// ---------- movement styles. Each boss has three (bosstab.inc); the chapter unlocks them one by one
static void bsBlink(float dt, V3 dir, float period, bool ring) {   // fades out, reappears somewhere else around you
  const uint32_t bc = BOSSD[bs.id].col; (void)dir;
  if (bs.mvS == 0) { bs.mvT += dt; bs.v = bs.v * (1.f - std::min(1.f, dt * 1.5f)); if (bs.mvT > period && bs.act < 0) { bs.mvS = 1; } }
  else if (bs.mvS == 1) { bs.fade -= dt * 4.5f; bs.god = std::max(bs.god, .2f); bs.v = bs.v * .9f;
    if (bs.fade <= .04f) { bs.fade = .04f; float b = frand() * 6.283f, dd = (220.f + frand() * 120.f) * bs.range * BOSSD[bs.id].prefRange; V3 q = shipPos + V3(std::cos(b), 0, std::sin(b)) * dd; q.x = clampf(q.x, -300 * WK, 300 * WK); q.z = clampf(q.z, -330 * WK, 330 * WK); q.y = std::max(shipPos.y + 30.f + frand() * 70.f, gH(q.x, q.z) + 90.f); bs.p = q; bs.v = V3(); bs.mvS = 2; addFlare(q, 70.f, bc, .3f); if (ring) bsRing(q, V3(0, 1, 0), 16, 54.f, frand() * 6.f, true, bc); } }
  else { bs.fade = std::min(1.f, bs.fade + dt * 4.5f); if (bs.fade >= 1.f) { bs.mvS = 0; bs.mvT = 0; } }
}
static void bsMove(float dt, V3 dir, float dist) {
  const BossDef& D = BOSSD[bs.id]; const float sp = bs.spd, R = bs.range * D.prefRange; const V3 P = shipPos, Y(0, 1, 0); V3 hd(dir.x, 0, dir.z); hd = hd.len() > .1f ? hd.norm() : V3(0, 0, -1); V3 away = hd * -1.f, side = hd.cross(Y).norm();   // away: from you toward the boss
  V3 tg = bs.p; float maxSp = 50.f, k = .8f; float py = P.y; bool seek = true, low = false;
  const float lx = 300.f * WK, lz = 330.f * WK;
  bs.lowY = std::min(70.f, bs.lowY + 40.f * dt);
  switch (D.mv[bs.mode % 3]) {
    case MV_CIRCLE: bs.mvA += dt * .22f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * (240.f * R); tg.y = py + 55.f + 25.f * std::sin(bs.t * .5f); maxSp = 56.f * sp; break;                       // slow circle around you
    case MV_SLIDE: { bs.mvA += dt * .45f * sp; float sw = std::sin(bs.mvA); tg = P + away * (270.f * R) + side * (sw * 190.f * R); tg.y = py + 70.f + 15.f * std::sin(bs.t * .7f); maxSp = 80.f * sp; break; }  // lateral slides at a fixed range
    case MV_SWEEP: { bs.mvA += dt * sp; tg = V3(std::sin(bs.mvA * .13f) * lx * .8f * R, 200.f + 30.f * std::sin(bs.t * .4f), std::cos(bs.mvA * .1f) * lz * .8f * R); maxSp = 48.f * sp; break; }   // wide, high sweep over the arena
    case MV_FIG8: bs.mvA += dt * .9f * sp; tg = P + V3(std::sin(bs.mvA), 0, std::sin(bs.mvA * 2.f) * .7f) * (250.f * R); tg.y = py + 40.f + 40.f * std::sin(bs.mvA * 1.3f); maxSp = 105.f * sp; k = 1.1f; break;   // figure eight
    case MV_DART: bs.mvT -= dt; if (bs.mvT <= 0) { bs.mvT = 1.5f / sp; float a = frand() * 6.283f, dd = (170.f + frand() * 170.f) * R; bs.mvP = P + V3(std::cos(a), 0, std::sin(a)) * dd; bs.mvP.y = py + (frand() - .3f) * 100.f; } tg = bs.mvP; maxSp = 220.f * sp; k = 2.2f; break;   // darts
    case MV_CORKSCREW: bs.mvA += dt * 1.3f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * ((160.f + 100.f * std::sin(bs.t * .4f)) * R); tg.y = py + 70.f * std::sin(bs.t * .9f) + 30.f; maxSp = 130.f * sp; break;   // corkscrew
    case MV_STALK: tg = P + rotAxis(away, Y, std::sin(bs.t * .5f) * .5f) * (175.f * R); tg.y = py + 15.f; maxSp = 88.f * sp; break;                                                                    // stalks you
    case MV_HAMMER: {   // back off, wind up, run straight through you
      V3 aw = away * (340.f * R) + P;
      if (bs.mvS == 0) { tg = aw; tg.y = py + 60.f; maxSp = 120.f * sp; bs.mvT += dt; if (dist > 300.f * R || bs.mvT > 3.2f) { bs.mvS = 1; bs.mvT = 0; } }
      else if (bs.mvS == 1) { bs.v = bs.v * (1.f - std::min(1.f, dt * 4.f)); seek = false; gPs = 1.2f; bs.mvT += dt; bs.mvP = P + vel * .35f; if (bs.mvT > .7f / std::min(sp, 1.4f)) { bs.mvS = 2; bs.mvT = 0; sWhoosh(); } }
      else { V3 dd = (bs.mvP - bs.p); tg = bs.mvP; seek = false; bs.v = dd.norm() * std::min(300.f, 215.f * std::max(1.f, std::min(sp, 1.4f))); bs.mvT += dt; if (dd.len() < 50.f || bs.mvT > 1.7f) { bs.mvS = 0; bs.mvT = 0; } }
      break; }
    case MV_LOWORBIT: bs.mvA += dt * .7f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * (150.f * R); tg.y = std::max(py - 10.f, gH(tg.x, tg.z) + 80.f); maxSp = 125.f * sp; break;   // fast low orbit
    case MV_FARHOVER: tg = P + rotAxis(away, Y, std::sin(bs.t * .25f) * .8f) * (340.f * R); tg.y = py + 85.f; maxSp = 52.f * sp; break;                                                                   // far hover
    case MV_BLINK: bsBlink(dt, dir, 3.4f / sp, false); seek = false; break;                                                                                                                         // blinks
    case MV_STRAFE: bs.mvT -= dt; if (bs.pull == 0.f) bs.pull = 1.f; if (bs.mvT <= 0) { bs.mvT = 1.3f / sp; bs.pull = -bs.pull; } tg = P + away * (250.f * R) + side * (bs.pull * 230.f * R); tg.y = py + 50.f; maxSp = 160.f * sp; k = 1.5f; break;   // predator strafes
    case MV_LISSAJOUS: { bs.mvA += dt * sp; tg = P * .35f + V3(std::sin(bs.mvA * .21f) * lx * .85f * R, 0, std::sin(bs.mvA * .17f + 1.f) * lz * .85f * R); tg.y = 175.f + 60.f * std::sin(bs.mvA * .33f); maxSp = 52.f * sp; break; }   // lissajous glide
    case MV_PHASEHOP: bsBlink(dt, dir, 4.6f / sp, true); seek = false; break;                                                                                                                         // phase hops with a ring on arrival
    case MV_SPIRALDIVE: bs.mvA += dt * .8f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * ((140.f + 120.f * (.5f + .5f * std::sin(bs.t * .3f))) * R); tg.y = py + 20.f + 100.f * std::sin(bs.t * .7f); maxSp = 115.f * sp; break;   // spiral dive
    // ---- the new styles
    case MV_ZIGZAG:   // sharp sideways flips every 0.9 s at a fixed range
      bs.mvT -= dt; if (bs.pull == 0.f) bs.pull = 1.f; if (bs.mvT <= 0) { bs.mvT = .9f / std::min(sp, 1.6f); bs.pull = -bs.pull; bs.mvA = frand(); }
      tg = P + away * (240.f * R) + side * (bs.pull * 150.f * R); tg.y = py + 35.f + 50.f * std::fmod(std::fabs(bs.mvA), 1.f); maxSp = 170.f * sp; k = 1.8f; break;
    case MV_PENDULUM: { bs.mvA += dt * .55f * sp; float L = 170.f * R, a = std::sin(bs.mvA) * 1.05f; tg = P + away * (110.f * R) + side * (std::sin(a) * L); tg.y = py + 60.f + (1.f - std::cos(a)) * L * .9f; maxSp = 130.f * sp; k = 1.4f; break; }   // swings under a high anchor in front of you
    case MV_SHADOW: {   // sits behind and above your tail, slips sideways when you turn to face it
      V3 pf(fwdV.x, 0, fwdV.z); pf = pf.len() > .1f ? pf.norm() : hd; float D0 = 200.f + 60.f * clampf((R - .7f) / .65f, 0.f, 1.f); tg = P - pf * D0; tg.y = py + 70.f;
      V3 toB = bs.p - P; float fd = toB.len() > 1.f ? fwdV.dot(toB.norm()) : 0.f; bs.mvT -= dt; if (bs.pull == 0.f) bs.pull = 1.f;
      if (fd > .82f) { if (bs.mvT <= 0) { bs.pull = frand() < .5f ? 1.f : -1.f; bs.mvT = 2.5f; } tg = tg + side * (bs.pull * 240.f * R); tg.y += 60.f; maxSp = 190.f * sp; k = 1.6f; } else { maxSp = 120.f * sp; k = 1.3f; }
      break; }
    case MV_ANCHOR: {   // fortress: slow high drift around an anchor that follows you at a distance
      if (bs.mvT == 0.f) { bs.mvT = 1.f; bs.mvP = bs.p; } V3 want = P + away * (330.f * R); want.y = py + 120.f; bs.mvP += (want - bs.mvP) * std::min(1.f, dt * .08f);
      tg = bs.mvP + V3(std::sin(bs.t * .21f) * 40.f, 15.f * std::sin(bs.t * .33f), std::cos(bs.t * .17f) * 40.f); maxSp = 34.f * sp; k = .6f; break; }
    case MV_HUG: {   // skims 35-60 m above the ground around you, pops up before it attacks
      bs.lowY = 32.f; low = true; bs.mvA += dt * .6f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * (210.f * R); float g = gH(tg.x, tg.z); bool pop = bs.act >= 0 || bs.gap < 1.f;
      tg.y = std::max(g, gH(bs.p.x, bs.p.z)) + (pop ? 130.f : 45.f + 10.f * std::sin(bs.t * .8f)); maxSp = 120.f * sp; k = 1.1f; break; }
    case MV_WEAVE: {   // serpent: long passes across the arena on a sine path, through a point beside you
      bs.mvT -= dt; if (bs.mvT <= 0 || V3(bs.p.x - bs.mvP.x, 0, bs.p.z - bs.mvP.z).len() < 120.f) { bs.mvT = 7.f; bs.mvP = P + hd * (260.f * R) + side * ((frand() < .5f ? -1.f : 1.f) * 120.f * R); }
      V3 to = bs.mvP - bs.p; to.y = 0; V3 tn = to.len() > 1.f ? to.norm() : hd, perp = tn.cross(Y).norm(); tg = bs.p + tn * 160.f + perp * (std::sin(bs.t * 1.3f) * 90.f * R); tg.y = py + 45.f + 30.f * std::sin(bs.t * .6f); maxSp = 115.f * sp; k = 1.f; break; }
    case MV_HUNT: {   // orbits at 300 m; every 6-8 s a fast pass 60 m beside you, then climbs away
      if (bs.mvS == 0) { bs.mvA += dt * .3f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * (300.f * R); tg.y = py + 80.f; maxSp = 90.f * sp; bs.mvT += dt; if (bs.mvT > (6.f + 2.f * bsHash((int)bs.t)) / std::min(sp, 1.5f) && bs.act < 0) { bs.mvS = 1; bs.mvT = 0; bs.pull = frand() < .5f ? 1.f : -1.f; sWhoosh(); } }
      else if (bs.mvS == 1) { V3 pass = P + vel * .6f + side * (bs.pull * 60.f); seek = false; V3 d = pass - bs.p; bs.v += (d.norm() * std::min(320.f, 230.f * std::max(1.f, std::min(sp, 1.4f))) - bs.v) * std::min(1.f, dt * 3.f); bs.mvT += dt; gPs = std::max(gPs, .8f); if (d.len() < 70.f || bs.mvT > 2.4f) { bs.mvS = 2; bs.mvT = 0; } }
      else { tg = bs.p + (bs.v.len() > 1.f ? bs.v.norm() : hd) * 200.f + Y * 150.f; maxSp = 150.f * sp; bs.mvT += dt; if (bs.mvT > 1.6f) { bs.mvS = 0; bs.mvT = 0; } }
      break; }
  }
  tg.x = clampf(tg.x, -lx, lx); tg.z = clampf(tg.z, -lz, lz); tg.y = clampf(tg.y, low ? gH(tg.x, tg.z) + 38.f : std::max(110.f, gH(tg.x, tg.z) + 90.f), 470.f);
  if (seek) bsSeek(tg, maxSp, k, dt);
}

static void bossAI(float dt, V3 dir, float dist, bool live) {
  const int ph = bs.phase; gHold = false; gPc = gPo = gPs = 0.f; const BossDef& D = BOSSD[bs.id];
  int nAb = std::min(6, bs.nAb + ph), nMode = std::min(3, bs.nMode + (ph >= 1));
  if (live) {   // ability scheduler: one at a time, never while a blink or a pass is under way
    if (bs.act >= 0) { bs.actT += dt; if (bsAbility(bs.act, dt, dir, dist)) { bs.act = -1; bs.stun = false; bs.gap = clampf((2.7f - .35f * ph) / bs.rate * D.aggro, .7f, 4.f); bsAbilityEnd(); } }
    else { bs.gap -= dt; if (bs.gap <= 0 && bs.mvS == 0) {
        float lw = dist < 780.f ? D.laserW : 0.f, tot = nAb + lw; int n = nAb + (lw > 0);
        auto pick1 = [&]() { int p = (int)(frand() * tot); return p >= nAb ? 6 : p; };   // laser weight 1 = one more entry in the pool
        int pick = pick1(); if (pick == bs.last && n > 1) pick = pick1();
        bs.act = pick; bs.last = pick; bs.actT = 0; for (int i = 0; i < 5; i++) bs.st[i] = 0; bs.cnt[0] = bs.cnt[1] = bs.cnt[2] = 0; bs.aux = V3(); bs.rel = 0; if (pick == 6) bs.lasN++;
        sAbility(pick == 6 ? AK_LASER : D.ab[pick].kind, 0);
      } }
    bs.modeT -= dt; if (bs.modeT <= 0 && bs.act < 0 && bs.mvS == 0) {   // a new movement style
      bs.modeT = (9.f + frand() * 5.f) / std::min(bs.spd, 1.6f);
      if (nMode > 1) { int m = (bs.mode + 1 + (int)(frand() * (nMode - 1))) % nMode; if (m != bs.mode) { bs.mode = m; bs.mvT = 0; bs.mvS = 0; bs.fade = 1.f; bs.mvP = shipPos; addFlare(bs.p, 40.f, D.col, .25f); } }
    }
  }
  if (!gHold) { bsMove(dt, dir, dist); bsSteer(dir, 1.5f * std::min(bs.spd, 1.6f), dt); }
  bs.chg += (gPc - bs.chg) * std::min(1.f, dt * 6.f); bs.opn += (gPo - bs.opn) * std::min(1.f, dt * 5.f); bs.spinK += (gPs - bs.spinK) * std::min(1.f, dt * 3.f);
}

static void updateBoss(float dt) {
  beams.clear(); if (!bs.on) { vfxBossArena(0.f, 0); return; }
  bs.t += dt; bs.flashT = std::max(0.f, bs.flashT - dt); bs.god = std::max(0.f, bs.god - dt); bs.flinch = std::max(0.f, bs.flinch - dt); bs.mirT = std::max(0.f, bs.mirT - dt); const BossDef& D = BOSSD[bs.id];
  for (int i = 0; i < bs.nsat; i++) if (bs.nsub > 0 && bs.sub[i] <= 0) bs.satDT[i] += dt;
  if (bs.dead) {
    vfxBossArena(clampf(1.f - bs.deadT / 2.6f, 0.f, 1.f), D.col);
    bs.deadT += dt; bs.v.y -= 16.f * dt; bs.v = bs.v * (1.f - .6f * dt); bs.p += bs.v * dt; bs.bank += dt * 2.2f; bs.chg = std::max(bs.chg, .6f); bsBasis(dt, 0); bossPose(dt);
    bs.st[0] -= dt; if (bs.st[0] <= 0) { bs.st[0] = .13f; explode(bsW((frand() - .5f) * D.R, (frand() - .5f) * D.R * .6f, (frand() - .5f) * D.R * 1.2f), 1.2f + frand() * 1.5f); }
    if (bs.deadT > 2.6f || bs.p.y < gH(bs.p.x, bs.p.z) + 8.f) {
      explode(bs.p, 7.f); spawnDebris(bs.p, 20, 50); flash(0xffffff, .8f); bs.on = false; beams.clear();
      for (int k = 0; k < 3; k++) { PEmit r; r.life = .9f + k * .35f; r.s0 = 4.f; r.s1 = 170.f + k * 90.f; r.ease = true; r.c0 = plMix(D.col, 0xffffff, .7f - k * .2f); r.c1 = D.col; r.a = .8f - k * .2f; pRing.emit(bs.p, 0, 0, 0, r); }   // the boss's own colour rolls out as shockwaves
      bsTint(bs.p, D.col, 60, 40.f, 130.f); addFlare(bs.p, 120.f, plMix(D.col, 0xffffff, .6f), .35f);
      int bonus = S.hull * 250 + S.level * 100; S.score += bonus; award(bonus); S.clearT = 3; S.hull = std::min(cur().hull, S.hull + 2);
      if (S.level + 1 > SAVE.cp) { SAVE.cp = S.level + 1; } SAVE.stage = SAVE.cp; saveGame();   // checkpoint: the next run can start right after this boss (campaign replaces this with its per-stage checkpoint)
      toast("Stage " + std::to_string(S.level) + " clear", "Boss down - bonus +" + std::to_string(bonus) + " - checkpoint saved", 3.2f);
    }
    return;
  }
  vfxBossArena(clampf(bs.t / 3.f, 0.f, 1.f), D.col);
  int ph = bs.hp > bs.maxHp * .66f ? 0 : bs.hp > bs.maxHp * .33f ? 1 : 2;
  if (ph != bs.phase) { bs.phase = ph; toast(bossName(), ph == 1 ? D.ph1 : D.ph2, 2.2f); flash(D.col, .2f); sBossPhase(ph); }
  V3 toP = shipPos - bs.p; float dist = std::max(1.f, toP.len()); V3 dir = toP * (1.f / dist); V3 vOld = bs.v;
  bossAI(dt, dir, dist, bs.t > 3.2f);
  bs.p += bs.v * dt;
  // keep it in the arena and above the hills (terrain huggers a little lower)
  bs.p.y = clampf(bs.p.y, std::max(bs.lowY < 69.f ? 40.f : 60.f, gH(bs.p.x, bs.p.z) + bs.lowY), 560.f); float lx = 320.f * WK, lz = 350.f * WK;
  if (bs.p.x > lx) { bs.p.x = lx; bs.v.x = std::min(bs.v.x, 0.f); } if (bs.p.x < -lx) { bs.p.x = -lx; bs.v.x = std::max(bs.v.x, 0.f); }
  if (bs.p.z > lz) { bs.p.z = lz; bs.v.z = std::min(bs.v.z, 0.f); } if (bs.p.z < -lz) { bs.p.z = -lz; bs.v.z = std::max(bs.v.z, 0.f); }
  bsBasis(dt, (bs.v - vOld).dot(bs.rgt) / std::max(dt, .001f) * .15f); bossPose(dt);
  // ramming the boss hurts
  if (bs.fade > .5f) { BsSph w[BS_SPH]; int n = bossSpheres(w); for (int i = 0; i < n; i++) if (w[i].c.dist(shipPos) < w[i].r + plHitR() && S.invuln <= 0) { DBG_DO(gDbgSrc = 6); damagePlayer(1.f, true); knockV += (shipPos - w[i].c).norm() * 30.f; break; } }
  if (bs.hp < bs.maxHp * .5f && Q() > 0 && frand() < 5.f * dt) { PEmit sm; sm.life = 1.6f; sm.s0 = 3.f; sm.s1 = 9.f; sm.c0 = 0x4a4642; sm.c1 = 0x161412; sm.a = .55f; sm.drag = 1.f; pSmoke.emit(bsW((frand() - .5f) * D.R, (frand() - .5f) * D.R * .4f, (frand() - .5f) * D.R), 0, 5.f, 0, sm); }
}
