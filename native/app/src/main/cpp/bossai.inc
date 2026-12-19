// ---- boss behaviour: movement, attack patterns, phases, death. Included from enemy.inc after boss.inc.
static void bsFire(V3 from, V3 d, float spd, int kind, float dmg, float r, uint32_t col, float life = 4.f) {
  if (shots.size() > 260) return; Shot s; s.p = from; s.v = d * spd; s.life = life; s.r = r; s.kind = kind; s.dmg = dmg; s.col = col; shots.push_back(s);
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
static void bsBeam(V3 a, V3 d, float w, float al, uint32_t col, bool hurt, float dt) {
  V3 b = a + d * 900.f; beams.push_back({a, b, w, al, col});
  if (hurt && S.state == 1 && segSphere(a, b, shipPos, plHitR() + w)) { bs.st[5] -= dt; if (bs.st[5] <= 0) { bs.st[5] = .16f; damagePlayer(.3f, false); sparkBurst(shipPos, 0, 1, 0, 4); } }
}
template <class F> static void bsBurst(int slot, float dt, float gap, F fire) { bs.st[slot] -= dt; while (bs.st[slot] <= 0 && bs.cnt[slot] > 0) { bs.st[slot] += gap; bs.cnt[slot]--; fire(); } if (bs.cnt[slot] <= 0) bs.st[slot] = 0; }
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

static void bossAI(float dt, V3 dir, float dist, bool live) {
  const int ph = bs.phase; const float rate = bs.rate * (1.f + .18f * ph);
  switch (bs.id) {
    case 0: {   // HORNET: circles you, aimed bursts, rocket fans, homing missiles
      bs.st[3] += dt * .4f; float a = bs.st[3]; V3 tg = shipPos + V3(std::cos(a), 0, std::sin(a)) * 220.f; tg.y = clampf(shipPos.y + 25.f + std::sin(bs.t * .6f) * 20.f, 85.f, 210.f);
      bsSeek(tg, 64.f, .9f, dt); bsSteer(dir, 1.3f, dt); if (!live) break;
      bs.cd[0] -= dt; if (bs.cd[0] <= 0 && bs.cnt[0] <= 0 && bs.fwd.dot(dir) > .94f) { bs.cnt[0] = 6 + 2 * ph; bs.st[0] = 0; bs.cd[0] = 2.5f / rate; }
      bsBurst(0, dt, .09f, [&] { bsShoot(bsW(0, -3, -14), EB_SPD, .01f); });
      if (ph >= 1) { bs.cd[1] -= dt; if (bs.cd[1] <= 0 && dist < 540.f) { bs.cd[1] = 6.5f / rate; for (int k = -2; k <= 2; k++) bsFire(bsW(k * 4.f, -1, -6), rotAxis(dir, V3(0, 1, 0), k * .13f), 120.f, 2, .6f, 2.2f, 0, 4.5f); sShell(); } }
      if (ph >= 2) { bs.cd[2] -= dt; if (bs.cd[2] <= 0 && dist > 140.f) { bs.cd[2] = 9.f / rate; bsMissile(bsW(-10, -1, -2), bs.fwd); bsMissile(bsW(10, -1, -2), bs.fwd); } }
      break; }
    case 1: {   // BASTION: slow fortress, four shell turrets, core guns once the turrets are gone
      float a = bs.t * .06f; V3 tg(std::cos(a) * 170.f, 150.f + std::sin(bs.t * .3f) * 12.f, std::sin(a) * 170.f); bsSeek(tg, 22.f, .5f, dt);
      V3 fd(dir.x, 0, dir.z); bsSteer(fd.norm(), .22f, dt); if (!live) break;
      int alive = 0; for (int k = 0; k < 4; k++) if (bs.sub[k] > 0) alive++; float rt = rate * (alive == 0 ? 1.6f : 1.f);
      for (int k = 0; k < 4; k++) if (bs.sub[k] > 0) { bs.cd[k] -= dt; if (bs.cd[k] <= 0 && dist < 780.f) { bs.cd[k] = 3.6f / rt; bsShoot(bsW((k & 1) ? 20.f : -20.f, 12.f, (k & 2) ? 20.f : -20.f), SHELL_SPD, .03f, 2, .8f, 2.4f); } }
      bs.cd[4] -= dt; if (bs.cd[4] <= 0 && (ph >= 1 || alive == 0) && dist < 700.f) { bs.cd[4] = 4.2f / rt; V3 mz = bsW(0, 22, 0), d = (shipPos + vel * (dist / EB_SPD * .8f) - mz).norm(); for (int k = -1; k <= 1; k++) { bsFire(mz, rotAxis(d, V3(0, 1, 0), k * .1f), EB_SPD, 1, 0, 1.3f, 0); } sEnemyGun(); }
      bs.st[4] -= dt; if (bs.st[4] <= 0 && (alive == 0 || ph >= 2)) { bs.st[4] = 5.f / rt; bsRing(bsW(0, 22, 0), V3(0, 1, 0), 28, 70.f, frand() * 6.f, true, 0x40ffe0); }
      break; }
    case 2: {   // SPECTER: cloaked ace, break turns, dodges when you lock on, homing missile pairs
      bs.cd[3] -= dt; V3 want = (shipPos + vel * .4f - bs.p).norm();
      if (bs.cnt[1] == 0) { bs.st[4] += dt; if (dist < 130.f || bs.st[4] > 7.f) { bs.cnt[1] = 1; bs.st[3] = 1.1f + frand() * .8f; bs.st[4] = 0; bs.aux = (bs.rgt * (frand() < .5f ? -1.f : 1.f) + bs.up * (frand() - .3f) + bs.fwd * .6f).norm(); } }
      else { want = bs.aux; bs.st[3] -= dt; if (bs.st[3] <= 0) bs.cnt[1] = 0; }
      bsSteer(want, 1.9f, dt); float sp = dist > 380.f ? 105.f : dist < 150.f ? 70.f : 86.f; bs.v = bs.v + (bs.fwd * sp - bs.v) * std::min(1.f, dt * 2.f);
      if (bs.st[5] > 0) { bs.st[5] -= dt; bs.v = bs.v + bs.aux * 0.f; bs.p += bs.rgt * ((bs.cnt[2] ? 1.f : -1.f) * 95.f * dt); }
      else if (lockOn && lockPos.dist(bs.p) < 50.f && bs.cd[3] <= 0 && live) { bs.st[5] = .45f; bs.cd[3] = 2.6f / rate; bs.god = .5f; bs.cnt[2] = frand() < .5f ? 1 : 0; }
      bs.cloak = (bs.st[5] > 0 ? .14f : .5f - .16f * ph) + .1f * std::sin(bs.t * 3.f); if (!live) break;
      bs.cd[0] -= dt; if (bs.cd[0] <= 0 && bs.cnt[0] <= 0 && dist < 430.f && bs.fwd.dot(dir) > .975f) { bs.cnt[0] = 3; bs.st[0] = 0; bs.cd[0] = 2.1f / rate; }
      bsBurst(0, dt, .1f, [&] { bsShoot(bsW((bs.cnt[0] & 1) ? 6.f : -6.f, 0, -5), EB_SPD, .008f); });
      if (ph >= 1) { bs.cd[1] -= dt; if (bs.cd[1] <= 0 && dist > 150.f && bs.fwd.dot(dir) > .5f) { bs.cd[1] = 8.f / rate; bsMissile(bsW(-10, 0, 2), bs.fwd); bsMissile(bsW(10, 0, 2), bs.fwd); } }
      if (ph >= 2) { bs.cd[2] -= dt; if (bs.cd[2] <= 0 && dist < 400.f) { bs.cd[2] = 3.5f / rate; V3 mz = bsW(0, 0, -12); for (int k = -2; k <= 2; k++) bsFire(mz, rotAxis(dir, V3(0, 1, 0), k * .1f), EB_SPD, 1, 0, 1.3f, 0); sEnemyGun(); } }
      break; }
    case 3: {   // HIVE: carrier that keeps its distance and launches drones, jets and spore rings
      V3 away(bs.p.x - shipPos.x, 0, bs.p.z - shipPos.z); away = away.len() > 1.f ? away.norm() : V3(0, 0, 1); away = rotAxis(away, V3(0, 1, 0), std::sin(bs.t * .2f) * .6f);
      V3 tg = shipPos + away * 380.f; tg.y = 135.f + std::sin(bs.t * .4f) * 15.f; bsSeek(tg, 28.f, .5f, dt); bsSteer(dir, .35f, dt); if (!live) break;
      bs.cd[0] -= dt; if (bs.cd[0] <= 0) { bs.cd[0] = (5.2f - ph * .6f) / bs.rate; int n = std::min(3 + ph, 8 - bsDrones()); for (int k = 0; k < n; k++) { V3 q = bsW((k & 1) ? 21.f : -21.f, -4.f, (k - 1) * 12.f); addEnemy(EN_DRONE, 0, q, dir + V3(frand() - .5f, 0, frand() - .5f)); } if (n > 0) { sWhoosh(); } }
      if (ph >= 1) { bs.cd[1] -= dt; if (bs.cd[1] <= 0) { bs.cd[1] = 15.f / bs.rate; if (liveEnemies() < 9) addEnemy(EN_JET, 0, bsW(0, -8, -20), dir); } }
      bs.cd[2] -= dt; if (bs.cd[2] <= 0 && dist < 650.f) { bs.cd[2] = 6.5f / rate; bsRing(bs.p, V3(0, 1, 0), 14, 62.f, frand() * 6.f, true, 0xa0ff40); }
      if (ph >= 2) { bs.cd[3] -= dt; if (bs.cd[3] <= 0 && dist > 160.f) { bs.cd[3] = 10.f / rate; bsMissile(bsW(-12, -2, -6), dir); bsMissile(bsW(12, -2, -6), dir); } }
      break; }
    case 4: {   // PRISM: crystal that rains rosettes of orbs and sweeps a laser you must fly over or under
      bs.st[3] += dt * .1f; float a = bs.st[3]; V3 tg(std::cos(a) * 210.f, 185.f + std::sin(bs.t * .5f) * 10.f, std::sin(a) * 210.f); bsSeek(tg, 40.f, .6f, dt);
      V3 mz = bsW(0, 0, -11);
      if (bs.cnt[0] == 0) {
        bsSteer(dir, .6f, dt); if (!live) break;
        bs.cd[0] -= dt; if (bs.cd[0] <= 0) { bs.cd[0] = .95f / rate; V3 ax(std::sin(bs.t * .7f) * .6f, 1, std::cos(bs.t * .7f) * .6f); bsRing(mz, ax, 10, 78.f, bs.t, false, 0x60f0ff); }
        bs.cd[1] -= dt; if (bs.cd[1] <= 0 && dist < 650.f) { bs.cnt[0] = 1; bs.st[4] = 1.5f; bs.cnt[1] = frand() < .5f ? 1 : -1; V3 f(dir.x, dir.y, dir.z); bs.aux = rotAxis(f, V3(0, 1, 0), -.75f * bs.cnt[1]); sAlarm(); }
      } else if (bs.cnt[0] == 1) {   // telegraph: a thin line shows where the sweep starts
        bs.st[4] -= dt; bsSteer(bs.aux, 3.f, dt); bsBeam(mz, bs.aux, .3f, .55f, 0x80f0ff, false, dt); if (ph >= 2) bsBeam(mz, rotAxis(bs.aux, V3(0, 1, 0), 1.5f * bs.cnt[1]), .3f, .55f, 0x80f0ff, false, dt);
        if (bs.st[4] <= 0) { bs.cnt[0] = 2; bs.st[4] = 0; sLaser(); }
      } else {   // sweep
        float dur = ph >= 1 ? 1.5f : 1.9f; bs.st[4] += dt; float s = clampf(bs.st[4] / dur, 0.f, 1.f); V3 d = rotAxis(bs.aux, V3(0, 1, 0), 1.5f * bs.cnt[1] * s); bsSteer(d, 9.f, dt);
        bsBeam(mz, d, 3.2f, 1.f, 0x60e8ff, true, dt); if (ph >= 2) bsBeam(mz, rotAxis(bs.aux, V3(0, 1, 0), 1.5f * bs.cnt[1] * (1.f - s)), 3.2f, 1.f, 0x60e8ff, true, dt);
        if (bs.st[4] >= dur) { bs.cnt[0] = 0; bs.cd[1] = (6.5f - ph * 1.2f) / rate; }
      }
      break; }
    case 5: {   // JUGGERNAUT: stalks you, then telegraphs and charges; after the dash it is stunned and takes extra damage
      int stt = bs.cnt[0];
      if (stt == 0) {
        V3 away(bs.p.x - shipPos.x, 0, bs.p.z - shipPos.z); away = away.len() > 1.f ? away.norm() : V3(0, 0, 1); V3 tg = shipPos + away * 230.f; tg.y = clampf(shipPos.y, 90.f, 190.f);
        bsSeek(tg, 46.f, .7f, dt); bsSteer(dir, .6f, dt); if (!live) break;
        bs.cd[0] -= dt; if (bs.cd[0] <= 0 && bs.cnt[1] <= 0 && dist < 480.f && bs.fwd.dot(dir) > .9f) { bs.cnt[1] = 3; bs.st[1] = 0; bs.cd[0] = 2.3f / rate; }
        bsBurst(1, dt, .12f, [&] { bsShoot(bsW((bs.cnt[1] & 1) ? 12.f : -12.f, 6, -9), EB_SPD, .012f); });
        bs.st[4] += dt; if (bs.st[4] > 6.5f / rate && dist < 520.f) { bs.cnt[0] = 1; bs.st[4] = 0; sAlarm(); }
      } else if (stt == 1) {   // telegraph
        bs.v = bs.v * (1.f - std::min(1.f, dt * 2.f)); bsSteer(dir, 2.4f, dt); bs.st[4] += dt; bsBeam(bsW(0, 0, -23), bs.fwd, .5f, .6f, 0xff5030, false, dt);
        if (bs.st[4] > 1.15f) { bs.cnt[0] = 2; bs.st[4] = 0; bs.aux = (shipPos + vel * .25f - bs.p).norm(); bs.fwd = bs.aux; bs.cnt[2] = 0; sBoom(2.f); }
      } else if (stt == 2) {   // charge
        bs.st[4] += dt; bs.v = bs.aux * 178.f; bs.fwd = bs.aux; bs.flashT = .05f;
        if (bs.st[4] > 1.7f) { bs.cnt[0] = 3; bs.st[4] = 0; bs.stun = true; toast("JUGGERNAUT STUNNED", "hit its rear core", 1.6f); }
      } else {   // stunned
        bs.v = bs.v * (1.f - std::min(1.f, dt * 1.6f)); bs.st[4] += dt; if (Q() > 0 && frand() < 8.f * dt) { PEmit sm; sm.life = 1.2f; sm.s0 = 3.f; sm.s1 = 9.f; sm.c0 = 0x4a4642; sm.c1 = 0x161412; sm.a = .6f; sm.drag = 1.f; V3 q = bsW((frand() - .5f) * 16.f, 2.f, 10.f + frand() * 6.f); pSmoke.emit(q, 0, 6.f, 0, sm); }
        if (bs.st[4] > 2.4f) { bs.cnt[0] = 0; bs.st[4] = 0; bs.stun = false; }
      }
      break; }
    case 6: {   // PULSAR: core behind shield satellites, expanding rings with a gap, spiral streams
      float a = bs.t * .12f; V3 tg(std::sin(a) * 220.f, 150.f + std::sin(bs.t * .4f) * 14.f, std::sin(a * 2.f) * 150.f); bsSeek(tg, 36.f, .6f, dt); bsSteer(dir, .5f, dt); if (!live) break;
      bs.cd[0] -= dt; if (bs.cd[0] <= 0 && dist < 700.f) { bs.cd[0] = 2.8f / rate; bsRing(bs.p, V3(std::sin(bs.t * .5f) * .5f, 1, std::cos(bs.t * .5f) * .5f), 30, 72.f, frand() * 6.f, true, 0xff50d0); }
      if (ph >= 1 && std::fmod(bs.t, 7.f) < 3.f) { bs.cd[1] -= dt; if (bs.cd[1] <= 0) { bs.cd[1] = .13f / rate; bs.st[3] += .55f; float an = bs.st[3]; bsOrb(bs.p, V3(std::cos(an), std::sin(an * .5f) * .35f, std::sin(an)), 85.f, 6.f, 0xff90e8); } }
      if (ph >= 2) { bs.cd[2] -= dt; if (bs.cd[2] <= 0 && dist > 150.f) { bs.cd[2] = 11.f / rate; bsMissile(bsW(-10, 0, 0), dir); bsMissile(bsW(10, 0, 0), dir); } }
      break; }
    case 7: {   // LEVIATHAN: long slow passes over the arena, drops mines behind it, dorsal shell cannon and broadsides
      if (bs.t < .1f || bs.p.dist(bs.aux) < 90.f) { bs.aux = V3((frand() * 2.f - 1.f) * 430.f, 160.f, (frand() * 2.f - 1.f) * 470.f); }
      V3 w = bs.aux - bs.p; w.y *= .3f; bsSteer(w, .24f, dt); bs.v = bs.fwd * 40.f; if (!live) break;
      bs.cd[0] -= dt; if (bs.cd[0] <= 0) { bs.cd[0] = .75f / rate; int mines = 0; for (const Shot& s : shots) if (s.kind == 3 && s.v.len2() < 64.f) mines++; if (mines < 18) bsOrb(bsW(0, -10, 8), V3(frand() - .5f, -.2f, frand() - .5f), 2.f, 14.f, 0xffa030, 3.2f, .6f); }
      bs.cd[1] -= dt; if (bs.cd[1] <= 0 && dist < 720.f) { bs.cd[1] = 3.4f / rate; bsShoot(bsW(0, 13, -12), SHELL_SPD, .02f, 2, .8f, 2.4f); }
      float side = std::fabs(dir.dot(bs.rgt)); bs.cd[2] -= dt; if (bs.cd[2] <= 0 && bs.cnt[0] <= 0 && side > .8f && dist < 420.f) { bs.cnt[0] = 6; bs.st[0] = 0; bs.cd[2] = 2.6f / rate; }
      bsBurst(0, dt, .1f, [&] { bsShoot(bsW(dir.dot(bs.rgt) > 0 ? 11.f : -11.f, 0, 0), EB_SPD, .02f); });
      if (ph >= 1) { bs.cd[3] -= dt; if (bs.cd[3] <= 0 && dist > 160.f) { bs.cd[3] = 9.f / rate; bsMissile(bsW(-30, 0, 8), dir); bsMissile(bsW(30, 0, 8), dir); } }
      break; }
    case 8: {   // TEMPEST: dashes between firing positions, then hangs and launches homing volleys
      if (bs.cnt[0] == 0) {
        if (bs.t < .1f || bs.st[4] <= 0) { float an = frand() * 6.28f; bs.aux = shipPos + V3(std::cos(an), 0, std::sin(an)) * (230.f + frand() * 100.f); bs.aux.y = clampf(shipPos.y + (frand() - .5f) * 100.f, 90.f, 210.f); bs.aux.x = clampf(bs.aux.x, -300 * WK, 300 * WK); bs.aux.z = clampf(bs.aux.z, -330 * WK, 330 * WK); bs.st[4] = 4.f; }
        bs.st[4] -= dt; V3 w = bs.aux - bs.p; bsSteer(w, 2.f, dt); bs.v = bs.v + (w.norm() * 100.f - bs.v) * std::min(1.f, dt * 2.f);
        if (w.len() < 40.f || bs.st[4] <= 0) { bs.cnt[0] = 1; bs.st[3] = 0; bs.cnt[1] = 4 + 2 * (ph > 0) + (ph > 1); bs.st[1] = 0; bs.cnt[2] = 0; bs.st[4] = 0; }
      } else {
        bs.v = bs.v * (1.f - std::min(1.f, dt * 2.5f)); bsSteer(dir, 1.6f, dt); bs.st[3] += dt; if (!live) { bs.cnt[0] = 0; break; }
        bsBurst(1, dt, .22f, [&] { bsMissile(bsW((bs.cnt[1] & 1) ? 12.f : -12.f, -1.6f, -6), bs.fwd, 60.f); });
        if (bs.st[3] > 1.2f && bs.cnt[2] == 0) { bs.cnt[2] = 1; for (int k = 0; k < 5; k++) bsShoot(bsW(0, 0, -14), EB_SPD, .03f); if (ph >= 2) { V3 mz = bsW(0, 0, -14); for (int k = -4; k <= 4; k++) bsFire(mz, rotAxis(dir, V3(0, 1, 0), k * .09f), EB_SPD, 1, 0, 1.3f, 0); } sEnemyGun(); }
        if (bs.st[3] > 2.1f / (1.f + .2f * ph) && bs.cnt[1] <= 0) bs.cnt[0] = 0;
      }
      break; }
    case 9: {   // OVERLORD: three phases that borrow from everyone else
      bs.st[3] += dt * .18f; float a = bs.st[3]; V3 tg = shipPos + V3(std::cos(a), 0, std::sin(a)) * 300.f; tg.y = 160.f + std::sin(bs.t * .4f) * 20.f; tg.x = clampf(tg.x, -300 * WK, 300 * WK); tg.z = clampf(tg.z, -330 * WK, 330 * WK);
      V3 mz = bs.p; bool sweeping = bs.cnt[0] != 0;
      if (!sweeping) { bsSeek(tg, 50.f, .7f, dt); bsSteer(dir, .7f, dt); } else bsSeek(bs.p, 0.f, 1.f, dt);
      if (!live) break;
      if (!sweeping) {
        bs.cd[0] -= dt; if (bs.cd[0] <= 0 && dist < 760.f) { bs.cd[0] = .12f / rate; bs.st[4] += .5f; for (int k = 0; k < 3; k++) { float an = bs.st[4] + k * 2.09f; bsOrb(mz, V3(std::cos(an), std::sin(bs.t * .8f) * .25f, std::sin(an)), 82.f, 6.f, 0xffd860); } }
        bs.cd[1] -= dt; if (bs.cd[1] <= 0 && bs.cnt[1] <= 0 && bs.fwd.dot(dir) > .9f) { bs.cnt[1] = 5; bs.st[1] = 0; bs.cd[1] = 3.f / rate; }
        bsBurst(1, dt, .1f, [&] { bsShoot(bsW(0, 0, -16), EB_SPD, .012f); });
        if (ph >= 1) { bs.cd[2] -= dt; if (bs.cd[2] <= 0) { bs.cd[2] = 9.f / rate; int n = std::min(3, 7 - bsDrones()); for (int k = 0; k < n; k++) addEnemy(EN_DRONE, 0, bsW((k - 1) * 14.f, -6, -10), dir); }
          bs.cd[3] -= dt; if (bs.cd[3] <= 0 && dist < 700.f) { bs.cd[3] = 8.5f / rate; bs.cnt[0] = 1; bs.st[5] = 0; bs.st[2] = 1.4f; bs.cnt[2] = frand() < .5f ? 1 : -1; bs.aux = rotAxis(dir, V3(0, 1, 0), -.75f * bs.cnt[2]); sAlarm(); } }
        if (ph >= 2) { bs.cd[4] -= dt; if (bs.cd[4] <= 0) { bs.cd[4] = 2.6f / rate; bsRing(bs.p, V3(std::sin(bs.t * .6f) * .4f, 1, std::cos(bs.t * .6f) * .4f), 34, 76.f, frand() * 6.f, true, 0xffe080); if (dist > 150.f && ((int)(bs.t / 2.6f) & 1)) { bsMissile(bsW(-20, 0, 0), dir); bsMissile(bsW(20, 0, 0), dir); } } }
      } else if (bs.cnt[0] == 1) {   // beam telegraph
        bs.st[2] -= dt; bsSteer(bs.aux, 3.f, dt); bsBeam(mz, bs.aux, .3f, .55f, 0xffe080, false, dt); if (bs.st[2] <= 0) { bs.cnt[0] = 2; bs.st[2] = 0; sLaser(); }
      } else {
        bs.st[2] += dt; float s = clampf(bs.st[2] / 1.7f, 0.f, 1.f); V3 d = rotAxis(bs.aux, V3(0, 1, 0), 1.5f * bs.cnt[2] * s); bsSteer(d, 9.f, dt); bsBeam(mz, d, 3.4f, 1.f, 0xffd050, true, dt);
        if (bs.st[2] >= 1.7f) bs.cnt[0] = 0;
      }
      break; }
  }
}

static void updateBoss(float dt) {
  beams.clear(); if (!bs.on) return;
  bs.t += dt; bs.flashT = std::max(0.f, bs.flashT - dt); bs.god = std::max(0.f, bs.god - dt); const BossDef& D = BOSSD[bs.id];
  if (bs.dead) {
    bs.deadT += dt; bs.v.y -= 16.f * dt; bs.v = bs.v * (1.f - .6f * dt); bs.p += bs.v * dt; bs.bank += dt * 2.2f; bsBasis(dt, 0);
    bs.st[0] -= dt; if (bs.st[0] <= 0) { bs.st[0] = .13f; explode(bsW((frand() - .5f) * D.R, (frand() - .5f) * D.R * .6f, (frand() - .5f) * D.R * 1.2f), 1.2f + frand() * 1.5f); }
    if (bs.deadT > 2.6f || bs.p.y < gH(bs.p.x, bs.p.z) + 8.f) {
      explode(bs.p, 7.f); spawnDebris(bs.p, 20, 50); flash(0xffffff, .8f); bs.on = false; beams.clear();
      int bonus = S.hull * 250 + S.level * 100; S.score += bonus; award(bonus); S.clearT = 3; S.hull = std::min(cur().hull, S.hull + 2);
      if (S.level + 1 > SAVE.cp) { SAVE.cp = S.level + 1; } SAVE.stage = SAVE.cp; saveGame();   // checkpoint: the next run can start right after this boss
      toast("Stage " + std::to_string(S.level) + " clear", "Boss down - bonus +" + std::to_string(bonus) + " - checkpoint saved", 3.2f);
    }
    return;
  }
  int ph = bs.hp > bs.maxHp * .66f ? 0 : bs.hp > bs.maxHp * .33f ? 1 : 2;
  if (ph != bs.phase) { bs.phase = ph; toast(bossName(), ph == 1 ? "Enraged" : "Final phase", 1.6f); flash(0xff3a1a, .25f); sAlarm(); }
  V3 toP = shipPos - bs.p; float dist = std::max(1.f, toP.len()); V3 dir = toP * (1.f / dist); V3 vOld = bs.v;
  bossAI(dt, dir, dist, bs.t > 3.2f);
  bs.p += bs.v * dt;
  // keep it in the arena and above the rooftops
  bs.p.y = clampf(bs.p.y, std::max(60.f, gH(bs.p.x, bs.p.z) + 70.f), 560.f); float lx = 320.f * WK, lz = 350.f * WK;
  if (bs.p.x > lx) { bs.p.x = lx; bs.v.x = std::min(bs.v.x, 0.f); } if (bs.p.x < -lx) { bs.p.x = -lx; bs.v.x = std::max(bs.v.x, 0.f); }
  if (bs.p.z > lz) { bs.p.z = lz; bs.v.z = std::min(bs.v.z, 0.f); } if (bs.p.z < -lz) { bs.p.z = -lz; bs.v.z = std::max(bs.v.z, 0.f); }
  bsBasis(dt, (bs.v - vOld).dot(bs.rgt) / std::max(dt, .001f) * .15f);
  // ramming the boss hurts
  { BsSph w[10]; int n = bossSpheres(w); for (int i = 0; i < n; i++) if (w[i].c.dist(shipPos) < w[i].r + plHitR() && S.invuln <= 0) { damagePlayer(1.f, true); knockV += (shipPos - w[i].c).norm() * 30.f; break; } }
  if (bs.hp < bs.maxHp * .5f && Q() > 0 && frand() < 5.f * dt) { PEmit sm; sm.life = 1.6f; sm.s0 = 3.f; sm.s1 = 9.f; sm.c0 = 0x4a4642; sm.c1 = 0x161412; sm.a = .55f; sm.drag = 1.f; pSmoke.emit(bsW((frand() - .5f) * D.R, (frand() - .5f) * D.R * .4f, (frand() - .5f) * D.R), 0, 5.f, 0, sm); }
}
