// ---- boss behaviour: movement styles, six abilities each plus the shared laser, phases, death. Included from enemy.inc after boss.inc.
// One ability runs at a time (clear telegraph, then fire). The stage decides how many abilities and movement styles a boss starts with,
// how fast and how far it moves; every lost third of its hull unlocks one more ability.
static void bsFire(V3 from, V3 d, float spd, int kind, float dmg, float r, uint32_t col, float life = 4.f) {
  if (shots.size() > 300) return; Shot s; s.p = from; s.v = d * spd; s.life = life; s.r = r; s.kind = kind; s.dmg = dmg; s.col = col; shots.push_back(s);
}
static void bsShoot(V3 from, float spd, float spread, int kind = 1, float dmg = 0, float r = 1.3f) {   // aimed shot with lead
  float t = from.dist(tgtP()) / spd; V3 d = (tgtP() + tgtV() * (t * .8f) - from).norm(); d = (d + V3(frand() - .5f, frand() - .5f, frand() - .5f) * spread).norm();
  bsFire(from, d, spd, kind, dmg, r, 0); addFlare(from + d * 1.5f, kind == 2 ? 8.f : 4.5f, kind == 2 ? 0xffc070 : 0xff9060, .08f); if (kind == 2) sShell(); else sEnemyGun();
}
static void bsOrb(V3 from, V3 d, float spd, float life, uint32_t col, float r = 2.6f, float dmg = .5f) { bsFire(from, d, spd, 3, dmg, r, col, life); }
static void bsMissile(V3 from, V3 d, float speed = 70.f) { if (emsls.size() >= 8) return; EMsl m; m.p = from; m.d = d.norm(); m.life = 7.f; m.speed = speed; emsls.push_back(m); sWhoosh(); addFlare(from, 6.f, 0xffd090, .1f); }
static void bsRing(V3 c, V3 axis, int n, float spd, float ph, bool gap, uint32_t col) {
  V3 a = axis.norm(), u = (std::fabs(a.y) < .9f ? a.cross(V3(0, 1, 0)) : a.cross(V3(1, 0, 0))).norm(), w = a.cross(u); V3 to = tgtP() - c; float ga = std::atan2(to.dot(w), to.dot(u));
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
    { PEmit g; g.life = .07f; g.s0 = w * 6.f; g.s1 = w * 7.5f; g.c0 = plMix(col, 0xffffff, .5f); g.c1 = col; g.a = .8f; pGlow.emit(a, 0, 0, 0, g); }
    if (strike) {
      { PEmit g; g.life = .12f; g.s0 = w * 8.f; g.s1 = w * 14.f; g.ease = true; g.c0 = plMix(col, 0xffffff, .6f); g.c1 = col; g.a = .85f; pGlow.emit(b + V3(0, 1.f, 0), 0, 0, 0, g); }
      bsTint(b + V3(0, 1.f, 0), col, 3, 18.f, 46.f);
      if (frand() < .5f * Q()) { if (overWater(b)) splash(b, .8f); else if (vr() < .12f) addScorch(b, w * 2.2f); PEmit e; e.life = 1.6f; e.s0 = w * 1.6f; e.s1 = w * 6.f; e.ease = true; e.spin = 1.f; e.c0 = 0x3a342e; e.c1 = 0x7a7268; e.a = .6f; e.g = 2.5f; e.drag = 1.2f; e.heat = 1.f; e.cool = .4f; pSmoke.emit(b, (frand() - .5f) * 6, 3 + frand() * 5, (frand() - .5f) * 6, e); }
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

static const char* bsAbName(int id, int k) {
  static const char* N[ORB_N][7] = {
    {"PULSE RING", "TWIN PODS", "FROST FAN", "SEEKERS", "AEGIS SHIELD", "LATTICE", "LASER"},
    {"THORN VOLLEY", "SPORE MINES", "VINE LASH", "SWARM", "SPIRAL BLOOM", "POISON RAIN", "LASER"},
    {"BLADE FAN", "METEORS", "FLAME WHEEL", "RAM", "SAW SPIN", "MAGMA BOMBS", "LASER"},
    {"SNIPER", "CRESCENTS", "HOMING BARRAGE", "GRAVITY WELL", "BLINK STRIKE", "CRIMSON CURTAIN", "LASER"},
    {"ORB SPIRAL", "CRYSTAL RAIN", "PRISM BEAMS", "VOID SHIELD", "SUMMON", "BLACK HOLE", "LASER"}};
  return N[id % ORB_N][k < 0 ? 6 : k > 6 ? 6 : k];
}
static float gPc = 0, gPo = 0, gPs = 0; static bool gHold = false;   // what the running ability asks of the pose (charge, open, spin) and of the movement (hold = it steers the boss itself)

// ---------- the abilities: returns true once the ability is over. t = bs.actT (seconds since it started)
static bool bsAbility(int k, float dt, V3 dir, float dist) {
  const uint32_t bc = BOSSD[bs.id].col; const float t = bs.actT; const int ph = bs.phase, ex = std::min(3, (bs.lvl - 1) / 8); const V3 mz = bs.p, Y(0, 1, 0);
  V3 hd(dir.x, 0, dir.z); hd = hd.len() > .1f ? hd.norm() : V3(0, 0, -1); const V3 side = hd.cross(Y).norm();
  auto tick = [&](float per) { bs.st[0] -= dt; if (bs.st[0] <= 0) { bs.st[0] += per; return true; } return false; };
  auto aimD = [&](V3 from, float spd) { float tt = from.dist(tgtP()) / spd; return (tgtP() + tgtV() * (tt * .8f) - from).norm(); };
  if (k == 6) {   // ---- shared laser: locks on, then sweeps across you. More beams as the boss gets stronger
    float wind = 1.15f - .05f * ex, burn = 1.55f + .12f * ex; int nb = bs.nAb >= 6 ? 3 : bs.nAb >= 4 ? 2 : 1; gHold = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 2.5f));
    if (t < wind) {
      gPc = 1; V3 want = aimD(mz, 200.f); bs.aux = bs.aux.len() < .1f ? want : (bs.aux + (want - bs.aux) * std::min(1.f, dt * 5.f)).norm(); bsSteer(bs.aux, 3.f, dt);
      if (bs.cnt[1] == 0) { bs.cnt[1] = 1; sAlarm(); }
      for (int i = 0; i < nb; i++) bsBeam(mz, rotAxis(bs.aux, Y, (i - (nb - 1) * .5f) * .3f), .25f, .5f, bc, false, dt);
      if (Q() > 0) for (int i = 0; i < 2; i++) if (vr() < dt * 40.f) { const V3 o = vDir(); PEmit e; e.life = .45f; e.s0 = .35f; e.s1 = .9f; e.stretch = .05f; e.c0 = bc; e.c1 = plMix(bc, 0xffffff, .6f); e.a = .9f; e.pw = .5f; const float r = BOSSD[bs.id].R * (1.1f + .6f * vr()); pGlow.emit(mz + o * r, -o.x * r / .45f + bs.v.x, -o.y * r / .45f + bs.v.y, -o.z * r / .45f + bs.v.z, e); }   // it draws light into itself before it fires
      bs.cnt[2] = frand() < .5f ? 1 : -1;
    } else if (t < wind + burn) {
      gPc = 1; gPo = .5f; if (bs.cnt[1] == 1) { bs.cnt[1] = 2; sLaser(); flash(bc, .12f); } float sw = ((t - wind) / burn - .5f) * 1.1f * bs.cnt[2];
      for (int i = 0; i < nb; i++) { V3 d = rotAxis(rotAxis(bs.aux, Y, (i - (nb - 1) * .5f) * .3f), Y, sw); bsBeam(mz, d, 3.2f, 1.f, bc, true, dt); if (i == 0) bsSteer(d, 6.f, dt); }
    } else return t > wind + burn + .25f;
    return false;
  }
  switch (bs.id * 6 + k) {
    // ================= AEGIS (blue): the patient guardian
    case 0: {   // pulse ring
      gPc = t < .8f ? 1.f : .3f; V3 ax = rotAxis(Y, side, .4f); int rings = 2 + (ex >= 2);
      if (bs.cnt[0] < rings && t >= .8f + bs.cnt[0] * .95f) { bs.cnt[0]++; bsRing(mz, ax, 22 + 2 * ex, 60.f, frand() * 6.f, true, bc); addFlare(mz, 30.f, bc, .15f); }
      return bs.cnt[0] >= rings && t > .8f + rings * .95f; }
    case 1: {   // twin pods: aimed bursts from both side pods
      gPo = 1; if (t > .5f && tick(.14f)) { bsShoot(bsPod(bs.cnt[0] & 1), EB_SPD, .012f); bs.cnt[0]++; } return bs.cnt[0] >= 10 + 2 * ex; }
    case 2: {   // frost fan: waves of orbs spread like a hand
      gPc = 1; int waves = 3 + (ex >= 1); if (bs.cnt[0] < waves && t >= .6f + bs.cnt[0] * .42f) { bs.cnt[0]++; V3 d = aimD(mz, 62.f); for (int j = -4; j <= 4; j++) bsOrb(mz, rotAxis(d, Y, j * .11f), 62.f, 6.f, bc); sShell(); }
      return t > .6f + waves * .42f + .4f; }
    case 3: {   // seekers: homing missile pairs from the pods
      gPo = 1; int pairs = 2 + (ex >= 1); if (bs.cnt[0] < pairs && t >= .5f + bs.cnt[0] * .65f) { bs.cnt[0]++; V3 f = aimD(mz, 60.f); bsMissile(bsPod(0), f); bsMissile(bsPod(1), f); }
      return t > .5f + pairs * .65f + .6f; }
    case 4: {   // aegis shield: invulnerable for a moment, then a ring bursts out
      gPc = 1; gHold = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 2.f)); if (t < 2.3f) bs.god = std::max(bs.god, .15f);
      if (bs.cnt[0] == 0 && t >= 2.3f) { bs.cnt[0] = 1; bsRing(mz, rotAxis(Y, side, .25f), 28 + 2 * ex, 64.f, frand() * 6.f, true, bc); flash(bc, .15f); }
      return t > 2.7f; }
    case 5: {   // lattice: a slow grid of orbs aimed around you
      gPc = t < .7f ? 1.f : .2f; for (int i = 0; i < 5; i++) if (bs.cnt[0] == i && t >= .7f + i * .2f) { bs.cnt[0]++; for (int j = 0; j < 3; j++) { V3 tp = tgtP() + tgtV() * .9f + side * ((i - 2) * 26.f) + Y * ((j - 1) * 22.f); bsOrb(mz, (tp - mz).norm(), 50.f, 8.f, bc); } sShell(); }
      return t > 2.1f; }
    // ================= THORN (green): the darting trickster
    case 6: {   // thorn volley
      int vol = 3 + (ex >= 2); if (bs.cnt[0] < vol && t >= .5f + bs.cnt[0] * .5f) { bs.cnt[0]++; V3 d = aimD(mz, SHELL_SPD); for (int j = -3; j <= 3; j++) bsFire(mz, rotAxis(d, Y, j * .07f), SHELL_SPD, 2, .8f, 2.4f, 0, 4.5f); addFlare(mz, 20.f, bc, .12f); sShell(); }
      gPo = 1; return t > .5f + vol * .5f + .4f; }
    case 7: {   // spore mines: orbs bloom in a ball around you and hang there
      gPc = .5f; if (t > .5f && tick(.14f)) { V3 o(frand() - .5f, (frand() - .5f) * .6f, frand() - .5f); o = o.norm() * (45.f + frand() * 95.f); V3 q = tgtP() + tgtV() * .5f + o; bsFire(q, (tgtP() - q).norm(), 7.f, 3, .5f, 3.2f, bc, 12.f); addFlare(q, 12.f, bc, .35f); bs.cnt[0]++; }
      return bs.cnt[0] >= 8 + 2 * ex; }
    case 8: {   // vine lash: three lines mark the sky, then orbs rush down them
      if (t < .95f) { gPo = 1; V3 want = aimD(mz, 100.f); bs.aux = bs.aux.len() < .1f ? want : (bs.aux + (want - bs.aux) * std::min(1.f, dt * 4.f)).norm(); for (int i = -1; i <= 1; i++) bsBeam(mz, rotAxis(bs.aux, Y, i * .3f), .25f, .45f, bc, false, dt); if (bs.cnt[1] == 0) { bs.cnt[1] = 1; sAlarm(); } return false; }
      gPo = 1; gPc = 1; if (tick(.07f)) { for (int i = -1; i <= 1; i++) bsOrb(mz, rotAxis(bs.aux, Y, i * .3f), 110.f, 4.f, bc, 2.4f); bs.cnt[0]++; if (bs.cnt[0] == 1) sLaser(); }
      return bs.cnt[0] >= 9 + ex; }
    case 9: {   // swarm: drones from the thorns, a jet when it is angry
      gPo = 1; if (bs.cnt[0] == 0 && t >= .6f) { bs.cnt[0] = 1; int n = std::min(3 + ex, 8 - bsDrones()); for (int i = 0; i < n; i++) addEnemy(EN_DRONE, 0, bs.p + side * ((i & 1) ? 22.f : -22.f) + Y * (i * 4.f), dir + V3(frand() - .5f, 0, frand() - .5f)); if (n > 0) sWhoosh(); }
      if (bs.cnt[0] == 1 && t >= 1.2f) { bs.cnt[0] = 2; if (ph >= 1 && liveEnemies() < 9) addEnemy(EN_JET, 0, bsW(0, -8, -20), dir); }
      return t > 1.7f; }
    case 10: {   // spiral bloom: two arms of orbs twirl out
      gPs = 1; if (tick(.065f)) { float an = t * 7.f; for (int a = 0; a < 2 + (ph >= 2); a++) { float aa = an + a * (PI_ * 2.f / (2 + (ph >= 2))); bsOrb(mz, V3(std::cos(aa), .1f * std::sin(t * 2.f), std::sin(aa)), 72.f, 6.f, bc); } }
      return t > 2.5f + .3f * ex; }
    case 11: {   // poison rain: spots glow above you, then orbs fall
      gPc = t < .8f ? 1.f : .3f; if (t > .8f && tick(.1f)) { float a = frand() * 6.283f, rr = std::sqrt(frand()) * 125.f; V3 q = tgtP() + tgtV() * 1.f + V3(std::cos(a) * rr, 170.f, std::sin(a) * rr); addFlare(q, 14.f, bc, .25f); bsFire(q, V3(0, -1, 0), 55.f, 3, .5f, 3.f, bc, 5.f); bs.cnt[0]++; }
      return bs.cnt[0] >= 14 + 2 * ex; }
    // ================= FORGE (orange): the brute
    case 12: {   // blade fan
      int vol = 2 + (ph >= 1) + (ex >= 2); gPo = 1; if (bs.cnt[0] < vol && t >= .5f + bs.cnt[0] * .7f) { bs.cnt[0]++; V3 d = aimD(mz, SHELL_SPD); for (int j = -2; j <= 2; j++) bsFire(mz, rotAxis(d, Y, j * .15f), SHELL_SPD, 2, 1.f, 2.6f, 0, 4.5f); bsOrb(mz, d, 80.f, 5.f, bc); addFlare(mz, 26.f, bc, .14f); sShell(); }
      return t > .5f + vol * .7f + .4f; }
    case 13: {   // meteors: shards fall in a line across your path
      gPo = 1; gPc = t < .7f ? 1.f : .2f; if (t > .7f && tick(.12f)) { V3 q = tgtP() + tgtV() * 1.5f + hd * (frand() * 160.f - 40.f) + side * ((frand() - .5f) * 120.f) + Y * 210.f; bsFire(q, V3(0, -1, 0), 88.f, 3, .5f, 2.8f, bc, 4.5f); addFlare(q, 12.f, bc, .25f); bs.cnt[0]++; }
      return bs.cnt[0] >= 12 + 2 * ex; }
    case 14: {   // flame wheel: rings of fire that roll toward you
      gPs = 1; int rings = 2 + (ex >= 1); if (bs.cnt[0] < rings && t >= .7f + bs.cnt[0] * .8f) { bs.cnt[0]++; bsRing(mz, dir, 26, 58.f, frand() * 6.f, true, bc); addFlare(mz, 30.f, bc, .15f); }
      return t > .7f + rings * .8f + .4f; }
    case 15: {   // ram: winds up, dashes straight through you, then hangs stunned and takes extra damage
      gHold = true;
      if (bs.cnt[0] == 0) { gPs = 1.4f; gPc = 1; bs.v = bs.v * (1.f - std::min(1.f, dt * 3.f)); if (t < .95f) { bs.aux = dir; bsSteer(dir, 3.f, dt); bsBeam(mz, dir, .3f, .5f, bc, false, dt); if (bs.cnt[1] == 0) { bs.cnt[1] = 1; sAlarm(); } } else { bs.cnt[0] = 1; bs.st[1] = 0; sWhoosh(); } }
      else if (bs.cnt[0] == 1) { bs.st[1] += dt; gPs = 1.f; gPo = .6f; bs.v = bs.aux * std::min(300.f, (205.f + 16.f * ex) * std::max(1.f, std::min(bs.spd, 1.3f))); bsSteer(bs.aux, 6.f, dt); if (bs.st[1] > 1.5f || (dist < 40.f && bs.st[1] > .3f)) { bs.cnt[0] = 2; bs.st[1] = 0; bs.stun = true; } }
      else { bs.st[1] += dt; bs.v = bs.v * (1.f - std::min(1.f, dt * 2.5f)); gPo = 0; if (Q() > 0 && frand() < 10.f * dt) sparkBurst(bs.p + V3(frand() - .5f, frand() - .5f, frand() - .5f) * 20.f, 0, 1, 0, 3); if (bs.st[1] > 1.8f) { bs.stun = false; return true; } }
      return false; }
    case 16: {   // saw spin: the whole boss spins and throws orbs flat out
      gPs = 1.5f; bs.v += dir * 30.f * dt; if (tick(.09f)) { float an = t * 9.f; for (int a = 0; a < 3; a++) { float aa = an + a * 2.094f; bsOrb(mz, V3(std::cos(aa), .04f, std::sin(aa)), 68.f, 5.5f, bc); } }
      return t > 2.6f + .3f * ex; }
    case 17: {   // magma bombs: big slow orbs that hit hard
      gPc = 1; gPo = .6f; int waves = 2 + (ex >= 2); if (bs.cnt[0] < waves && t >= .8f + bs.cnt[0] * .85f) { bs.cnt[0]++; V3 d = aimD(mz, 52.f); int n = 3 + (ex >= 1) * 2; for (int j = 0; j < n; j++) bsOrb(mz, rotAxis(d, Y, (j - (n - 1) * .5f) * .14f), 52.f, 4.5f, bc, 5.f, 1.f); addFlare(mz, 34.f, bc, .16f); sShell(); }
      return t > .8f + waves * .85f + .4f; }
    // ================= TYRANT (red): the sniper that blinks
    case 18: {   // sniper: a red line tracks you, then a fast bolt
      int n = 1 + (ex + 1) / 2; float lock = 1.15f; if (t < lock) { gPc = 1; V3 want = aimD(mz, 320.f); bs.aux = bs.aux.len() < .1f ? want : (bs.aux + (want - bs.aux) * std::min(1.f, dt * 7.f)).norm(); bsSteer(bs.aux, 4.f, dt); bsBeam(mz, bs.aux, .28f, .75f, bc, false, dt); if (bs.cnt[1] == 0) { bs.cnt[1] = 1; sAlarm(); } return false; }
      if (bs.cnt[0] < n && t >= lock + bs.cnt[0] * .3f) { bs.cnt[0]++; V3 d = bs.cnt[0] == 1 ? bs.aux : aimD(mz, 320.f); bsFire(mz, d, 320.f, 1, 1.f, 2.2f, 0, 3.5f); addFlare(mz + d * 8.f, 28.f, bc, .12f); sLaser(); }
      return t > lock + n * .3f + .35f; }
    case 19: {   // crescents: two sweeping arcs of orbs
      gPo = 1; int arcs = 2 + (ex >= 2); if (bs.cnt[0] < arcs && t >= .6f + bs.cnt[0] * .8f) { bs.cnt[0]++; V3 d = aimD(mz, 80.f); float off = (bs.cnt[0] & 1) ? .07f : -.07f; for (int j = -6; j <= 6; j++) bsOrb(mz, rotAxis(d, Y, j * .14f + off), 80.f, 6.f, bc); sShell(); }
      return t > .6f + arcs * .8f + .4f; }
    case 20: {   // homing barrage
      gPo = 1; int n = 4 + ex; if (t > .5f && bs.cnt[0] < n && tick(.32f)) { bsMissile(bsPod(bs.cnt[0] & 1), aimD(mz, 60.f), 68.f); bs.cnt[0]++; }
      return bs.cnt[0] >= n && t > .5f + n * .32f + .5f; }
    case 21: {   // gravity well: pulls you in, then pushes everything back out
      gPc = 1; gHold = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 2.f));
      if (t < .9f) { if (bs.cnt[1] == 0) { bs.cnt[1] = 1; sAlarm(); } }
      else if (t < 2.5f) { V3 to = bs.p - shipPos; float dd = to.len(); if (dd < 520.f && S.state == 1) knockV += to.norm() * (70.f + 10.f * ex) * dt; if (Q() > 0 && frand() < 14.f * dt) { V3 o = V3(frand() - .5f, frand() - .5f, frand() - .5f).norm() * 120.f; addFlare(shipPos + o, 6.f, bc, .25f); } }
      else if (bs.cnt[0] == 0) { bs.cnt[0] = 1; bsRing(mz, rotAxis(Y, side, .2f), 26 + 2 * ex, 66.f, frand() * 6.f, true, bc); flash(bc, .15f); }
      return t > 2.9f; }
    case 22: {   // blink strike: vanishes, reappears next to you and fires a fan
      bs.v = bs.v * (1.f - std::min(1.f, dt * 4.f)); gHold = true;
      if (t < .35f) { bs.fade = 1.f - t / .35f; bs.god = std::max(bs.god, .2f); }
      else if (bs.cnt[0] == 0) { bs.cnt[0] = 1; float b = frand() * 6.283f; V3 q = tgtP() + V3(std::cos(b), 0, std::sin(b)) * (190.f + frand() * 40.f); q.y = std::max(tgtP().y + 20.f + frand() * 40.f, gH(q.x, q.z) + 90.f); q.x = clampf(q.x, -300 * WK, 300 * WK); q.z = clampf(q.z, -330 * WK, 330 * WK); bs.p = q; bs.v = V3(); addFlare(q, 60.f, bc, .25f); }
      else if (t < .7f) bs.fade = (t - .35f) / .35f; else bs.fade = 1.f;
      bsSteer((tgtP() - bs.p).norm(), 5.f, dt);
      int fans = 2 + (ex >= 1); if (t > .8f && bs.cnt[1] < fans && t >= .8f + bs.cnt[1] * .6f) { bs.cnt[1]++; V3 d = aimD(bs.p, EB_SPD); for (int j = -4; j <= 4; j++) bsFire(bs.p, rotAxis(d, Y, j * .09f), EB_SPD, 1, 0, 1.3f, 0); addFlare(bs.p, 22.f, bc, .12f); sEnemyGun(); if (bs.cnt[1] == 2 && ph >= 1) { bsMissile(bsPod(0), d); bsMissile(bsPod(1), d); } }
      return t > .8f + fans * .6f + .5f; }
    case 23: {   // crimson curtain: a wall of orbs with a gap, then a second wall seen from the side
      gPo = 1; int walls = 2 + (ex >= 2); if (bs.cnt[0] < walls && t >= .7f + bs.cnt[0] * .95f) { int w = bs.cnt[0]++; V3 d = aimD(mz, 64.f), ax = (w & 1) ? d.cross(side).norm() : d.cross(Y).norm(); V3 pv = (tgtP() - mz); int gapI = (int)std::round(clampf(pv.dot(ax) / 14.f, -4.f, 4.f)) + (frand() < .5f ? 1 : -1);
        for (int j = -6; j <= 6; j++) { if (std::abs(j - gapI) <= 1) continue; bsOrb(mz + ax * (j * 14.f), d, 64.f, 7.f, bc); } sShell(); }
      return t > .7f + walls * .95f + .6f; }
    // ================= ORACLE (purple): the mystic
    case 24: {   // orb spiral
      gPs = 1; if (tick(.055f)) { float an = t * 6.5f; int arms = 2 + (ph >= 1); for (int a = 0; a < arms; a++) { float aa = an + a * (PI_ * 2.f / arms); bsOrb(mz, V3(std::cos(aa), .12f * std::sin(t * 2.f), std::sin(aa)), 76.f, 6.f, bc); } }
      return t > 2.7f + .3f * ex; }
    case 25: {   // crystal rain
      gPc = t < .7f ? 1.f : .3f; if (t > .7f && tick(.09f)) { float a = frand() * 6.283f, rr = std::sqrt(frand()) * 110.f; V3 q = tgtP() + tgtV() * 1.1f + V3(std::cos(a) * rr, 175.f, std::sin(a) * rr); addFlare(q, 12.f, bc, .22f); bsFire(q, V3(0, -1, 0), 105.f, 3, .5f, 2.6f, bc, 3.f); bs.cnt[0]++; }
      return bs.cnt[0] >= 13 + 2 * ex; }
    case 26: {   // prism beams: two or three beams spin around the boss
      float wind = 1.2f, burn = 1.9f; int nb = ex >= 1 ? 3 : 2; gHold = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 2.5f)); gPs = 1;
      if (t < wind) { gPc = 1; V3 want = hd; bs.aux = bs.aux.len() < .1f ? want : (bs.aux + (want - bs.aux) * std::min(1.f, dt * 3.f)).norm(); if (bs.cnt[1] == 0) { bs.cnt[1] = 1; sAlarm(); } for (int i = 0; i < nb; i++) bsBeam(mz, rotAxis(bs.aux, Y, i * (PI_ * 2.f / nb) + t * .5f), .25f, .5f, bc, false, dt); }
      else if (t < wind + burn) { gPc = 1; if (bs.cnt[1] == 1) { bs.cnt[1] = 2; sLaser(); } float rot = .6f + (t - wind) * 0.85f; for (int i = 0; i < nb; i++) bsBeam(mz, rotAxis(bs.aux, Y, i * (PI_ * 2.f / nb) + rot), 2.8f, 1.f, bc, true, dt); }
      else return t > wind + burn + .25f;
      return false; }
    case 27: {   // void shield: invulnerable while rings pulse out
      gPc = 1; gHold = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 2.f)); if (t < 2.6f) bs.god = std::max(bs.god, .15f);
      if (bs.cnt[0] < 3 && t >= .5f + bs.cnt[0] * .85f) { bs.cnt[0]++; bsRing(mz, rotAxis(Y, side, .5f * (bs.cnt[0] - 2)), 18, 54.f, frand() * 6.f, false, bc); flash(bc, .1f); }
      return t > 3.f; }
    case 28: {   // summon
      gPo = 1; gPc = .6f; if (bs.cnt[0] == 0 && t >= .7f) { bs.cnt[0] = 1; int n = std::min(3 + ex / 2, 8 - bsDrones()); for (int i = 0; i < n; i++) addEnemy(EN_DRONE, 0, bs.p + side * ((i & 1) ? 26.f : -26.f) + Y * (i * 5.f), dir + V3(frand() - .5f, 0, frand() - .5f)); if (n > 0) sWhoosh(); addFlare(mz, 50.f, bc, .25f); }
      if (bs.cnt[0] == 1 && t >= 1.3f) { bs.cnt[0] = 2; if (ph >= 1 && liveEnemies() < 9) addEnemy(EN_JET, 0, bsW(0, -8, -20), dir); }
      return t > 1.8f; }
    case 29: {   // black hole: a heavy orb drifts in and drags you toward it, then bursts into a ring
      gPc = 1; gHold = true; bs.v = bs.v * (1.f - std::min(1.f, dt * 2.f)); const float spd = 34.f, tOut = .8f, tEnd = 4.2f;
      if (t < tOut) { if (bs.cnt[1] == 0) { bs.cnt[1] = 1; sAlarm(); } }
      else {
        if (bs.cnt[0] == 0) { bs.cnt[0] = 1; V3 d = aimD(mz, spd); bs.aux = d; bs.st[1] = mz.x; bs.st[2] = mz.y; bs.st[3] = mz.z; bsOrb(mz, d, spd, tEnd - tOut, bc, 6.5f, 1.f); }
        V3 hp = V3(bs.st[1], bs.st[2], bs.st[3]) + bs.aux * (spd * (t - tOut)); V3 to = hp - shipPos; float dd = to.len();
        if (t < tEnd) { if (dd < 330.f && S.state == 1) knockV += to.norm() * (32.f + 5.f * ex) * dt; addFlare(hp, 22.f, bc, .05f); }
        else if (bs.cnt[0] == 1) { bs.cnt[0] = 2; bsRing(hp, V3(.3f, 1, .2f), 24, 62.f, frand() * 6.f, true, bc); explode(hp, 1.4f); }
      }
      return t > tEnd + .3f; }
  }
  return true;
}

// ---------- movement styles. Each boss has three; the stage unlocks them one by one
static void bsBlink(float dt, V3 dir, float period, bool ring) {   // fades out, reappears somewhere else around you
  const uint32_t bc = BOSSD[bs.id].col;
  if (bs.mvS == 0) { bs.mvT += dt; bs.v = bs.v * (1.f - std::min(1.f, dt * 1.5f)); if (bs.mvT > period && bs.act < 0) { bs.mvS = 1; } }
  else if (bs.mvS == 1) { bs.fade -= dt * 4.5f; bs.god = std::max(bs.god, .2f); bs.v = bs.v * .9f;
    if (bs.fade <= .04f) { bs.fade = .04f; float b = frand() * 6.283f, dd = (220.f + frand() * 120.f) * bs.range; V3 q = tgtP() + V3(std::cos(b), 0, std::sin(b)) * dd; q.x = clampf(q.x, -300 * WK, 300 * WK); q.z = clampf(q.z, -330 * WK, 330 * WK); q.y = std::max(tgtP().y + 30.f + frand() * 70.f, gH(q.x, q.z) + 90.f); bs.p = q; bs.v = V3(); bs.mvS = 2; addFlare(q, 70.f, bc, .3f); if (ring) bsRing(q, V3(0, 1, 0), 16, 54.f, frand() * 6.f, true, bc); } }
  else { bs.fade = std::min(1.f, bs.fade + dt * 4.5f); if (bs.fade >= 1.f) { bs.mvS = 0; bs.mvT = 0; } }
}
static void bsMove(float dt, V3 dir, float dist) {
  const float sp = bs.spd, R = bs.range; const V3 P = tgtP(), Y(0, 1, 0); V3 hd(dir.x, 0, dir.z); hd = hd.len() > .1f ? hd.norm() : V3(0, 0, -1); V3 away = hd * -1.f, side = hd.cross(Y).norm();   // away: from you toward the boss
  V3 tg = bs.p; float maxSp = 50.f, k = .8f; float py = P.y; bool seek = true;
  const float lx = 300.f * WK, lz = 330.f * WK;
  switch (bs.id * 3 + bs.mode) {
    case 0: bs.mvA += dt * .22f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * (240.f * R); tg.y = py + 55.f + 25.f * std::sin(bs.t * .5f); maxSp = 56.f * sp; break;                       // AEGIS: slow circle around you
    case 1: { bs.mvA += dt * .45f * sp; float sw = std::sin(bs.mvA); tg = P + away * (270.f * R) + side * (sw * 190.f * R); tg.y = py + 70.f + 15.f * std::sin(bs.t * .7f); maxSp = 80.f * sp; break; }  // AEGIS: lateral slides at a fixed range
    case 2: { bs.mvA += dt * sp; tg = V3(std::sin(bs.mvA * .13f) * lx * .8f * R, 200.f + 30.f * std::sin(bs.t * .4f), std::cos(bs.mvA * .1f) * lz * .8f * R); maxSp = 48.f * sp; break; }   // AEGIS: wide, high sweep over the arena
    case 3: bs.mvA += dt * .9f * sp; tg = P + V3(std::sin(bs.mvA), 0, std::sin(bs.mvA * 2.f) * .7f) * (250.f * R); tg.y = py + 40.f + 40.f * std::sin(bs.mvA * 1.3f); maxSp = 105.f * sp; k = 1.1f; break;   // THORN: figure eight
    case 4: bs.mvT -= dt; if (bs.mvT <= 0) { bs.mvT = 1.5f / sp; float a = frand() * 6.283f, dd = (170.f + frand() * 170.f) * R; bs.mvP = P + V3(std::cos(a), 0, std::sin(a)) * dd; bs.mvP.y = py + (frand() - .3f) * 100.f; } tg = bs.mvP; maxSp = 220.f * sp; k = 2.2f; break;   // THORN: darts
    case 5: bs.mvA += dt * 1.3f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * ((160.f + 100.f * std::sin(bs.t * .4f)) * R); tg.y = py + 70.f * std::sin(bs.t * .9f) + 30.f; maxSp = 130.f * sp; break;   // THORN: corkscrew
    case 6: tg = P + rotAxis(away, Y, std::sin(bs.t * .5f) * .5f) * (175.f * R); tg.y = py + 15.f; maxSp = 88.f * sp; break;                                                                    // FORGE: stalks you
    case 7: {   // FORGE: hammer, back off, wind up, run straight through you
      V3 aw = away * (340.f * R) + P;
      if (bs.mvS == 0) { tg = aw; tg.y = py + 60.f; maxSp = 120.f * sp; bs.mvT += dt; if (dist > 300.f * R || bs.mvT > 3.2f) { bs.mvS = 1; bs.mvT = 0; } }
      else if (bs.mvS == 1) { bs.v = bs.v * (1.f - std::min(1.f, dt * 4.f)); seek = false; gPs = 1.2f; bs.mvT += dt; bs.mvP = P + tgtV() * .35f; if (bs.mvT > .7f / std::min(sp, 1.4f)) { bs.mvS = 2; bs.mvT = 0; sWhoosh(); } }
      else { V3 dd = (bs.mvP - bs.p); tg = bs.mvP; seek = false; bs.v = dd.norm() * std::min(300.f, 215.f * std::max(1.f, std::min(sp, 1.4f))); bs.mvT += dt; if (dd.len() < 50.f || bs.mvT > 1.7f) { bs.mvS = 0; bs.mvT = 0; } }
      break; }
    case 8: bs.mvA += dt * .7f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * (150.f * R); tg.y = std::max(py - 10.f, gH(tg.x, tg.z) + 80.f); maxSp = 125.f * sp; break;   // FORGE: fast low orbit
    case 9: tg = P + rotAxis(away, Y, std::sin(bs.t * .25f) * .8f) * (340.f * R); tg.y = py + 85.f; maxSp = 52.f * sp; break;                                                                   // TYRANT: far hover
    case 10: bsBlink(dt, dir, 3.4f / sp, false); seek = false; break;                                                                                                                         // TYRANT: blinks
    case 11: bs.mvT -= dt; if (bs.pull == 0.f) bs.pull = 1.f; if (bs.mvT <= 0) { bs.mvT = 1.3f / sp; bs.pull = -bs.pull; } tg = P + away * (250.f * R) + side * (bs.pull * 230.f * R); tg.y = py + 50.f; maxSp = 160.f * sp; k = 1.5f; break;   // TYRANT: predator strafes
    case 12: { bs.mvA += dt * sp; tg = P * .35f + V3(std::sin(bs.mvA * .21f) * lx * .85f * R, 0, std::sin(bs.mvA * .17f + 1.f) * lz * .85f * R); tg.y = 175.f + 60.f * std::sin(bs.mvA * .33f); maxSp = 52.f * sp; break; }   // ORACLE: lissajous glide
    case 13: bsBlink(dt, dir, 4.6f / sp, true); seek = false; break;                                                                                                                         // ORACLE: phase hops with a ring on arrival
    case 14: bs.mvA += dt * .8f * sp; tg = P + V3(std::cos(bs.mvA), 0, std::sin(bs.mvA)) * ((140.f + 120.f * (.5f + .5f * std::sin(bs.t * .3f))) * R); tg.y = py + 20.f + 100.f * std::sin(bs.t * .7f); maxSp = 115.f * sp; break;   // ORACLE: spiral dive
  }
  tg.x = clampf(tg.x, -lx, lx); tg.z = clampf(tg.z, -lz, lz); tg.y = clampf(tg.y, std::max(110.f, gH(tg.x, tg.z) + 90.f), 470.f);
  if (seek) bsSeek(tg, maxSp, k, dt);
}

static void bossAI(float dt, V3 dir, float dist, bool live) {
  const int ph = bs.phase; gHold = false; gPc = gPo = gPs = 0.f;
  int nAb = std::min(6, bs.nAb + ph), nMode = std::min(3, bs.nMode + (ph >= 1));
  if (live) {   // ability scheduler: one at a time, never while a blink is under way
    if (bs.act >= 0) { bs.actT += dt; if (bsAbility(bs.act, dt, dir, dist)) { bs.act = -1; bs.stun = false; bs.gap = clampf((2.7f - .35f * ph) / bs.rate, .7f, 4.f); } }
    else { bs.gap -= dt; if (bs.gap <= 0 && bs.mvS == 0) {
        int pool[8], n = 0; for (int k = 0; k < nAb; k++) pool[n++] = k; if (dist < 780.f) pool[n++] = 6; int pick = pool[(int)(frand() * n) % n]; if (pick == bs.last && n > 1) pick = pool[(int)(frand() * n) % n];
        bs.act = pick; bs.last = pick; bs.actT = 0; for (int i = 0; i < 5; i++) bs.st[i] = 0; bs.cnt[0] = bs.cnt[1] = bs.cnt[2] = 0; bs.aux = V3(); sBossWarn();
      } }
    bs.modeT -= dt; if (bs.modeT <= 0 && bs.act < 0 && bs.mvS == 0) {   // a new movement style
      bs.modeT = (9.f + frand() * 5.f) / std::min(bs.spd, 1.6f);
      if (nMode > 1) { int m = (bs.mode + 1 + (int)(frand() * (nMode - 1))) % nMode; if (m != bs.mode) { bs.mode = m; bs.mvT = 0; bs.mvS = 0; bs.fade = 1.f; bs.mvP = tgtP(); addFlare(bs.p, 40.f, BOSSD[bs.id].col, .25f); } }
    }
  }
  if (!gHold) { bsMove(dt, dir, dist); bsSteer(dir, 1.5f * std::min(bs.spd, 1.6f), dt); }
  bs.chg += (gPc - bs.chg) * std::min(1.f, dt * 6.f); bs.opn += (gPo - bs.opn) * std::min(1.f, dt * 5.f); bs.spinK += (gPs - bs.spinK) * std::min(1.f, dt * 3.f);
}

static void updateBoss(float dt) {
  beams.clear(); if (!bs.on) return;
  bs.t += dt; bs.flashT = std::max(0.f, bs.flashT - dt); bs.god = std::max(0.f, bs.god - dt); const BossDef& D = BOSSD[bs.id];
  if (bs.dead) {
    bs.deadT += dt; bs.v.y -= 16.f * dt; bs.v = bs.v * (1.f - .6f * dt); bs.p += bs.v * dt; bs.bank += dt * 2.2f; bs.chg = std::max(bs.chg, .6f); bsBasis(dt, 0); bossPose(dt);
    bs.st[0] -= dt; if (bs.st[0] <= 0) { bs.st[0] = .13f; explode(bsW((frand() - .5f) * D.R, (frand() - .5f) * D.R * .6f, (frand() - .5f) * D.R * 1.2f), 1.2f + frand() * 1.5f); }
    if (bs.deadT > 2.6f || bs.p.y < gH(bs.p.x, bs.p.z) + 8.f) {
      explode(bs.p, 7.f); spawnDebris(bs.p, 20, 50); flash(0xffffff, .8f); bs.on = false; beams.clear();
      addShell(bs.p, 10.f, 210.f, 1.3f, D.col, .9f); addShell(bs.p, 4.f, 120.f, 1.7f, plMix(D.col, 0xffffff, .4f), .7f); addWave(bs.p, 190.f, .9f, .034f); throwFrags(bs.p, 8, 62.f, 3.2f, V3(0, 12, 0));   // the boss's own colour rolls out as shockwaves
      bsTint(bs.p, D.col, 60, 40.f, 130.f); addFlare(bs.p, 70.f, plMix(D.col, 0xffffff, .6f), .35f);
      int bonus = S.hull * 250 + S.level * 100; S.score += bonus; award(bonus); S.clearT = 3; S.hull = std::min(cur().hull, S.hull + 2);
      if (S.level + 1 > SAVE.cp) { SAVE.cp = S.level + 1; } SAVE.stage = SAVE.cp; saveGame();   // checkpoint: the next run can start right after this boss
      toast("Stage " + std::to_string(S.level) + " clear", "Boss down - bonus +" + std::to_string(bonus) + " - checkpoint saved", 3.2f);
    }
    return;
  }
  int ph = bs.hp > bs.maxHp * .66f ? 0 : bs.hp > bs.maxHp * .33f ? 1 : 2;
  if (ph != bs.phase) { bs.phase = ph; bool more = bs.nAb + ph <= 6; toast(bossName(), more ? "New ability unlocked" : ph == 1 ? "Enraged" : "Final phase", 1.8f); flash(0xff3a1a, .25f); sAlarm(); }
  if (driving()) foeSees(bs.p, 260.f);   // the boss loses a vehicle it cannot make out
  V3 toP = tgtP() - bs.p; float dist = std::max(1.f, toP.len()); V3 dir = toP * (1.f / dist); V3 vOld = bs.v;
  bossAI(dt, dir, dist, bs.t > 3.2f);
  bs.p += bs.v * dt;
  // keep it in the arena and above the rooftops
  bs.p.y = clampf(bs.p.y, std::max(60.f, gH(bs.p.x, bs.p.z) + 70.f), 560.f); float lx = 320.f * WK, lz = 350.f * WK;
  if (bs.p.x > lx) { bs.p.x = lx; bs.v.x = std::min(bs.v.x, 0.f); } if (bs.p.x < -lx) { bs.p.x = -lx; bs.v.x = std::max(bs.v.x, 0.f); }
  if (bs.p.z > lz) { bs.p.z = lz; bs.v.z = std::min(bs.v.z, 0.f); } if (bs.p.z < -lz) { bs.p.z = -lz; bs.v.z = std::max(bs.v.z, 0.f); }
  bsBasis(dt, (bs.v - vOld).dot(bs.rgt) / std::max(dt, .001f) * .15f); bossPose(dt);
  // ramming the boss hurts
  if (bs.fade > .5f) { BsSph w[10]; int n = bossSpheres(w); for (int i = 0; i < n; i++) if (w[i].c.dist(shipPos) < w[i].r + plHitR() && S.invuln <= 0) { DBG_DO(gDbgSrc = 6); damagePlayer(1.f, true); knockV += (shipPos - w[i].c).norm() * 30.f; break; } }
  if (bs.hp < bs.maxHp * .5f && Q() > 0 && frand() < (bs.hp < bs.maxHp * .25f ? 14.f : 7.f) * dt) { PEmit sm; sm.life = 2.4f; sm.s0 = 2.6f; sm.s1 = 10.f; sm.ease = true; sm.spin = .7f; sm.c0 = 0x2c2824; sm.c1 = 0x5c5650; sm.a = .6f; sm.drag = 1.f; sm.g = 1.5f; sm.heat = .85f; sm.cool = .35f; pSmoke.emit(bsW((frand() - .5f) * D.R, (frand() - .5f) * D.R * .4f, (frand() - .5f) * D.R), 0, 5.f, 0, sm); }
}
