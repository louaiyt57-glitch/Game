// ---- enemy.inc: hostile jets, kamikaze drones, shooting tanks, bullets / shells / homing missiles, and the player's auto-aimed cannon.
// Included from play.inc (after updateTargets). Enemies exist in Campaign and Endless only; the cannon works in every mode.

enum { EN_JET, EN_DRONE, EN_PLAYER };   // EN_PLAYER: somebody else's plane in a fight between phones (pvp.inc), var = seat
struct Enemy; static void drawRival(const Enemy& e); static void drawRivalMissiles(); static void pvPlay(float dt); static void pvForgetGl();
static bool enPre = false;
struct Enemy {
  int type = EN_JET, var = 0; bool alive = true;
  V3 p, fwd = V3(0, 0, -1), rgt = V3(1, 0, 0), up = V3(0, 1, 0), v, brkDir;
  float sp = 60, hp = 8, R = 6, t = 0, fireCd = 2, gunT = 0, missCd = 6, brkT = 0, bank = 0, spin = 0, ph = 0, flashT = 0, smk = 0;
  float eyeK = 0, eyeP = 0, eyeV = 0, blink = 1; bool shocked = false;   // cartoon eyes (fun.inc)
  int burstN = 0, state = 0, side = 0; bool tgtAlly = false; float flank = 1, evCd = 0, atkT = 0, orbR = 170; uint32_t tr = 0;   // drones: state 0 swarm, 1 wind-up (telegraph), 2 dive, 3 pull out   // tgtAlly: goes for the friendly base / transport (mission.inc) instead of the player
};
struct Shot { V3 p, v; float life = 0, r = 1; int kind = 0; float age = 0, dmg = 0; uint32_t col = 0, tr = 0; bool ghost = false;   // ghost: a round another player fired; his phone decides what it hits
#ifdef BR_DBG
  float md = 1e9f;   // closest pass to any enemy (harness)
#endif
};   // kind 0 = player cannon, 1 = enemy cannon, 2 = tank shell, 3 = boss plasma orb / mine
struct EMsl { V3 p, d; float life = 0, speed = 90; bool lost = false; uint32_t tr = 0; };   // hostile homing missile (lost: you broke its lock, it flies on straight)
struct Flare { V3 p, v; float life = .08f, max = .08f, size = 2; uint32_t col = 0xffffff; };   // muzzle flash / hit flash: a soft, hot glow
static std::vector<Enemy> enemies; static std::vector<Shot> shots; static std::vector<EMsl> emsls; static std::vector<Flare> flares;
static void addFlare(V3 p, float size, uint32_t col, float life, V3 v) { if (flares.size() < 80) { Flare f; f.p = p; f.v = v; f.life = f.max = life; f.size = size; f.col = col; flares.push_back(f); } }
static bool bossHitSeg(V3 p0, V3 p1, float r, float dmg); static void bossBlast(V3 p, float r, float dmg); static V3 bossAimPoint(); static bool bossActive(); static void bossReset(); static void bossForgetGl(); static void updateBoss(float dt);
static float waveT = 6, alarmT = 0, gunHeat = 0, gunCd = 0; static int waveN = 0, gunSide = 0, gunSnd = 0;
static bool gunHot = false, mslWarn = false; static int gunId = -1;
static bool prevLockOn = false; static V3 prevLock;
#ifdef BR_DBG   // desktop harness counters (tools/sim_*.cpp): damage taken by source, enemy crashes
struct DbgStat { float dmg[8] = {}, ally[4] = {}; int crash[2] = {}, rams[2] = {}, miss[6] = {}, why[3] = {}; }; static DbgStat gDbg; static int gDbgSrc = 0;   // src 0 jet gun, 1 tank shell, 2 boss orb, 3 jet ram, 4 drone ram, 5 homing missile, 6 boss beam/body
#define DBG_DO(x) do { x; } while (0)
#else
#define DBG_DO(x) do {} while (0)
#endif

struct JetDef { const char* name; float hp, speed, turn, R; int pts; };
static const JetDef JET[3] = {{"Raider", 7, 66, 1.75f, 6.5f, 500}, {"Phantom", 10, 60, 1.5f, 6.5f, 750}, {"Gunship", 22, 48, 1.05f, 8.5f, 1300}};
static const uint32_t JET_BODY[3] = {0x4a4f57, 0x3a3e46, 0x5a554c}, JET_ACC[3] = {0xa8362c, 0x8c3a5c, 0xb48a2a}, JET_FLAME[3] = {0xff3a18, 0xff2a70, 0xffa020}, JET_GLASS[3] = {0x802018, 0x701848, 0x805018};
static const int JET_AF[3] = {2, 3, 4};   // Viper, Wraith and Titan airframes wear the hostile skins
static const float PB_SPD = 360.f, EB_SPD = 215.f, SHELL_SPD = 140.f;

static float dK() { return SAVE.diff == 0 ? .75f : SAVE.diff == 2 ? 1.3f : 1.f; }   // difficulty: 0.75 easy / 1 normal / 1.3 hard, scales enemy numbers, fire rate and damage
static int stageN() { return S.mode == MD_CAMPAIGN ? std::max(1, S.level) : 1; }   // campaign stage (1 outside the campaign)
static bool bossStage(int lv) { return lv > 0 && lv % 5 == 0; }   // a boss waits at the end of every fifth stage
static float stageHp() { return std::min(3.6f, 1.f + .07f * (stageN() - 1)); }       // enemy hull grows every stage
static float stagePace() { return std::min(1.8f, 1.f + .03f * (stageN() - 1)); }     // enemy fire rate grows every stage
static float stageDmg() { return std::min(1.5f, 1.f + .012f * (stageN() - 1)); }     // and so does the damage they deal
static float earlyK() { return clampf((stageN() - 1) / 6.f, 0.f, 1.f); }   // 0 on stage 1, 1 from stage 7: the first stages are gentle
static bool hostileMode() { return S.mode == MD_CAMPAIGN || S.mode == MD_ENDLESS; }
static float plHitR() { return driving() ? .8f + dr.len * .30f : 3.4f * shipK(); }   // how big the plane feels to enemy fire
static M4 basisM(V3 r, V3 u, V3 f) { M4 m; m.m[0] = r.x; m.m[1] = r.y; m.m[2] = r.z; m.m[4] = u.x; m.m[5] = u.y; m.m[6] = u.z; m.m[8] = -f.x; m.m[9] = -f.y; m.m[10] = -f.z; return m; }
#include "fun.inc"
static bool segSphere(V3 a, V3 b, V3 c, float r) {
  V3 ab = b - a; float l2 = ab.len2(), t = l2 > 1e-8f ? clampf((c - a).dot(ab) / l2, 0.f, 1.f) : 0.f; V3 q = a + ab * t; return (q - c).len2() < r * r;
}
// solid geometry (static boxes and live buildings) around a point; null when clear
static const AABB* boxAt(V3 p, float pad) {
  for (Chunk* ch : chunks) for (const AABB& b : ch->ob) {
    if (p.x < b.x0 - pad || p.x > b.x1 + pad || p.y < b.y0 - pad || p.y > b.y1 + pad || p.z < b.z0 - pad || p.z > b.z1 + pad) continue; return &b; }
  for (Target* t : targets) { if (!t->alive || t->tank || !t->visible) continue; const AABB& b = t->b;
    if (p.x < b.x0 - pad || p.x > b.x1 + pad || p.y < b.y0 - pad || p.y > b.y1 + pad || p.z < b.z0 - pad || p.z > b.z1 + pad) continue; return &b; }
  return nullptr;
}
static int liveEnemies() { int n = 0; for (const Enemy& e : enemies) if (e.alive) n++; return n; }

// ---------- damage
static void damagePlayer(float dmg, bool heavy) {
  if (S.state != 1 || pvOn || planeSafe()) return;
  if (shieldT > 0) { shieldHit = 1.f; sparkBurst(shipPos, 0, 1, 0, 4); return; }
  dmg *= .6f + .4f * earlyK();   // the first stages hit softer (60% on stage 1, full from stage 7)
  DBG_DO(gDbg.dmg[gDbgSrc] += dmg * stageDmg() * (SAVE.diff == 0 ? .7f : SAVE.diff == 2 ? 1.25f : 1.f));
  S.dmgAcc += dmg * stageDmg() * (SAVE.diff == 0 ? .7f : SAVE.diff == 2 ? 1.25f : 1.f); flash(0xe23b2e, heavy ? .35f : .12f); hurtT = heavy ? .8f : .45f; if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + (heavy ? .9f : .3f)); sThud();
  while (S.dmgAcc >= .999f) { S.dmgAcc -= 1.f; S.hull--; S.invuln = 1.1f; if (S.hull <= 0) { S.dmgAcc = 0; die(); return; } }
}
static void wreckEnemy(const Enemy& e);
static void killEnemy(Enemy& e, bool byPlayer = true) {
  if (!e.alive) return; e.alive = false; bool jet = e.type == EN_JET;
  explode(e.p, jet ? (e.var == 2 ? 3.6f : 2.7f) : 1.5f); wreckEnemy(e);
  if (byPlayer) { stopTime(jet ? .07f : .04f); dropPowerUp(e.p, jet ? .38f : .2f); }
  if (jet) for (int i = 1; i <= 2; i++) delayed.push_back({.12f * i, 1, nullptr, e.p + V3(frand() * 8 - 4, frand() * 4 - 2, frand() * 8 - 4), 1.6f});
  if (!byPlayer) return;
  S.kills++; S.combo = S.comboT > 0 ? std::min(4, S.combo + 1) : 1; S.comboT = 7;
  int pts = (jet ? JET[e.var].pts : 150) * S.combo * (doubleT > 0 ? 2 : 1); if (S.mode != MD_FREE) { S.score += pts; award(pts); }
  toast(std::string(jet ? JET[e.var].name : "Drone") + " down", "+" + std::to_string(pts) + (S.combo > 1 ? "  x" + std::to_string(S.combo) : ""), 1.f);
  if (S.mode == MD_ENDLESS && S.kills % 6 == 0) S.hull = std::min(cur().hull, S.hull + 1);
}
static void damageEnemy(Enemy& e, float dmg, V3 pos) {
  if (!e.alive) return; if (e.type == EN_PLAYER) { e.flashT = .12f; pvHit(e.var, dmg); sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 3); return; } e.hp -= dmg; e.flashT = .12f;
  if (e.hp <= 0) { killEnemy(e); return; }
  sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 3);
}
static void enemyBlast(V3 p, float r, float dmg) {   // missile / nova shockwave
  for (Enemy& e : enemies) { if (!e.alive) continue; float d = e.p.dist(p), reach = r + e.R; if (d < reach) damageEnemy(e, dmg * (1.f - .5f * d / reach), e.p); }
  for (EMsl& m : emsls) if (m.life > 0 && m.p.dist(p) < r) { m.life = 0; explode(m.p, 1.2f); }
  for (Shot& s : shots) if (s.kind == 3 && s.life > 0 && s.p.dist(p) < r) { s.life = 0; addFlare(s.p, 5.f, s.col, .1f); }
  bossBlast(p, r, dmg);
}
static bool missileHitsEnemy(V3 p, float r) {   // the player's steered missile
  for (Enemy& e : enemies) if (e.alive && e.p.dist(p) < e.R + r + 3.f) { damageEnemy(e, 14.f, p); stopTime(.12f); return true; }   // a little forgiving: a near miss still counts
  if (bossHitSeg(p, p, r, 14.f)) return true;
  for (EMsl& m : emsls) if (m.life > 0 && m.p.dist(p) < 3.f + r) { m.life = 0; explode(m.p, 1.4f); return true; }
  return false;
}
// aim assist: while GUN is held with a target locked, the nose drifts gently toward the lead point (the player can still fly away)
static bool noseAssist(V3& want) {
  if (!lockOn || ms.on || !btnGun || gunHot) return false;
  V3 tp = lockPos + lockVel * (lockDist / PB_SPD); want = (tp - shipPos).norm(); return true;
}
// steered missile: bends softly toward the best target in a cone ahead of it, with lead; stick input takes priority
static bool missileAssist(V3 p, V3 d, V3& want) {
  float bestCs = .93f; bool found = false; const float spd = 118.f;
  auto consider = [&](V3 pos, V3 pv, float range) {
    V3 to = pos - p; float dist = to.len(); if (dist < 6.f || dist > range) return; float cs = to.dot(d) / dist;
    if (cs > bestCs) { bestCs = cs; V3 tp = pos + pv * (dist / spd); want = (tp - p).norm(); found = true; } };
  for (const Enemy& e : enemies) if (e.alive) consider(e.p, e.v, 360.f);
  if (bossActive()) consider(bossAimPoint(), V3(), 600.f);
  for (Target* t : targets) if (t->alive && t->tank && t->visible) { V3 tv = t->axisX ? V3(t->dir * t->sp, 0, 0) : V3(0, 0, t->dir * t->sp); consider(t->center + V3(0, 1.6f, 0), tv, 360.f); }
  return found;
}
static void gunHitTank(Target* t, V3 p) {
  t->armor -= .1f * upDmgK(); sparkBurst(p, frand() - .5f, 1, frand() - .5f, 3);
  if (t->armor <= 0) destroyTarget(t);
}

// height of a point `s` units ahead above the terrain under it
static float terrClear(V3 p, V3 f, float s) { V3 q = p + f * s; return q.y - gH(q.x, q.z); }
#include "mission.inc"
// ---------- spawning
static Enemy& addEnemy(int type, int var, V3 p, V3 face) {
  Enemy e; e.type = type; e.var = var; e.p = p; e.fwd = face.len() > .01f ? face.norm() : V3(0, 0, -1); e.ph = frand() * 6.28f; e.t = frand() * 4;
  if (type == EN_JET) { const JetDef& J = JET[var]; e.hp = J.hp * (SAVE.diff == 0 ? .8f : SAVE.diff == 2 ? 1.2f : 1.f) * stageHp(); e.R = J.R; e.sp = J.speed * (1.f + .01f * std::min(stageN() - 1, 30)); e.fireCd = (1.5f + frand() * 2) / dK() / stagePace(); e.missCd = (5 + frand() * 5) / dK() / stagePace(); }
  else { e.hp = 2 + (stageN() >= 8) + (stageN() >= 20); e.R = 3.4f; e.sp = 70 + std::min(stageN() - 1, 30); e.orbR = 135.f + frand() * 75.f; e.evCd = 1.5f + frand() * 3.f; }
  V3 r = e.fwd.cross(V3(0, 1, 0)); if (r.len() < .05f) r = V3(1, 0, 0); e.rgt = r.norm(); e.up = e.rgt.cross(e.fwd).norm();
  e.flank = frand() < .5f ? -1.f : 1.f;
  e.tgtAlly = ally.on && ally.alive && !ally.done && frand() < (type == EN_DRONE ? .65f : .4f);   // the rest come for you
  enemies.push_back(e); return enemies.back();
}
static void spawnWave() {
  int lv = S.mode == MD_ENDLESS ? 1 + S.kills / 8 : S.level;
  int room = 10 + std::min(3, stageN() / 8) - liveEnemies(); if (room <= 0) return;
  int sx = std::min(2, stageN() / 10); int nJ = (int)clampf(1.f + (lv + waveN) / 3, 1, 4 + sx), nD = (int)clampf(std::round(1.f + .6f * lv + (waveN & 1)), 2, 8 + sx);   // small waves early, full swarms later
  nJ = std::max(1, (int)std::lround(nJ * dK())); nD = std::max(1, (int)std::lround(nD * dK())); nJ = std::min(nJ, room); nD = std::min(nD, room - nJ); if (nD < 0) nD = 0;
  V3 hd(fwdV.x, 0, fwdV.z); hd = hd.len() > .1f ? hd.norm() : V3(0, 0, -1);
  bool al = ally.on && ally.alive && !ally.done; V3 ref = al ? ally.p : shipPos;
  if (al) hd = ally.kind == 1 ? ally.fwd : rotAxis(V3(0, 0, -1), V3(0, 1, 0), frand() * 6.283f);   // convoy: from ahead. base: from anywhere
  auto anchor = [&](float bearMax, float dmin, float dmax) {
    V3 c; for (int tries = 0; tries < 6; tries++) {
      V3 d = rotAxis(hd, V3(0, 1, 0), (frand() - .5f) * 2.f * bearMax); c = ref + d * (dmin + frand() * (dmax - dmin)); c.y = std::max(clampf(ref.y + (frand() - .4f) * 90.f, 70.f, 330.f), gH(c.x, c.z) + 70.f);
      if (S.inf) return c;
      c.x = clampf(c.x, -300 * WK, 300 * WK); c.z = clampf(c.z, -330 * WK, 330 * WK); if (c.dist(shipPos) > 260.f && c.dist(ref) > 260.f) return c;
    }
    return c; };
  int maxVar = lv >= 4 ? 2 : lv >= 2 ? 1 : 0;
  V3 ac = anchor(1.1f, 440, 650);
  for (int i = 0; i < nJ; i++) {
    int var = (int)(frand() * (maxVar + 1)); if (var == 2 && frand() < .4f) var = 1;
    V3 p = ac + V3((frand() - .5f) * 90, (frand() - .5f) * 30, (frand() - .5f) * 90); addEnemy(EN_JET, var, p, ref - p);
  }
  V3 ad = anchor(1.3f, 420, 620);
  for (int i = 0; i < nD; i++) { V3 p = ad + V3((frand() - .5f) * 60, (frand() - .5f) * 24, (frand() - .5f) * 60); addEnemy(EN_DRONE, 0, p, ref - p); }
  toast(nJ > 0 ? "Hostile aircraft" : "Drones inbound", std::to_string(nJ) + (nJ == 1 ? " jet" : " jets") + " - " + std::to_string(nD) + (nD == 1 ? " drone" : " drones"), 2.1f); sWhoosh(); waveN++;
}
static void updateWaves(float dt) {
  if (S.clearT > 0 || bossActive() || ally.done) return;   // sector cleared or boss fight: no extra waves
  if (S.mode == MD_CAMPAIGN && gMission == MS_RACE) return;   // the ring run is a pure race
  bool pr = ally.on && ally.alive;   // defend / escort: waves come more often
  int live = liveEnemies(); waveT -= dt; if (live == 0 && waveT > 3.5f) waveT = 3.5f;   // the sky is clear: the next wave follows after a short breather, not a long wait
  if (waveT > 0) return;
  if (live <= (pr ? 3 : 1)) { spawnWave(); waveT = (pr ? 8.f + 4.f * (1.f - earlyK()) : 13.f) + (waveN % 3) * 3.f; } else waveT = 2.f;
}
static void resetCombat() {
  clearPowerUps();
  wreckClear(); enPre = true; enemies.clear(); shots.clear(); emsls.clear(); flares.clear(); bolts.clear(); zapCharge = 0; zapCd = 0; btnZap = false; zapId = -1; waveT = 6; waveN = 0; gunHeat = 0; gunHot = false; gunCd = 0; lockOn = false; mslWarn = false; alarmT = 0; btnGun = false; gunId = -1; S.dmgAcc = 0; bossReset();
}

// ---------- jets
static void orient(Enemy& e, float dt, float bankGain, float wantLat) {   // rebuild the basis from the heading, with a bank into the turn
  float bt = clampf(wantLat * bankGain, -1.15f, 1.15f); e.bank += (bt - e.bank) * std::min(1.f, dt * 4.f);
  V3 r0 = e.fwd.cross(V3(0, 1, 0)); if (r0.len() < .05f) r0 = V3(1, 0, 0); r0 = r0.norm(); V3 u0 = r0.cross(e.fwd).norm();
  e.rgt = rotAxis(r0, e.fwd, e.bank); e.up = rotAxis(u0, e.fwd, e.bank);
}
static void steer(Enemy& e, V3 want, float turnMax, float dt) {
  float ang = std::acos(clampf(e.fwd.dot(want), -1.f, 1.f)), step = std::min(ang, turnMax * dt);
  if (ang > 1e-4f) { V3 ax = e.fwd.cross(want); float al = ax.len(); V3 k = al > 1e-5f ? ax * (1.f / al) : V3(0, 1, 0); e.fwd = rotAxis(e.fwd, k, step).norm(); }
  if (e.fwd.y > .85f) { e.fwd.y = .85f; e.fwd = e.fwd.norm(); } else if (e.fwd.y < -.85f) { e.fwd.y = -.85f; e.fwd = e.fwd.norm(); }
}
static void updateJet(Enemy& e, float dt) {
  const JetDef& J = JET[e.var]; e.t += dt; e.flashT = std::max(0.f, e.flashT - dt);
  bool atk = e.tgtAlly && ally.on && ally.alive; V3 tP = atk ? ally.p + V3(0, ally.kind == 0 ? 10.f : 0.f, 0) : tgtP(), tV = atk ? ally.v : tgtV();   // what this jet is after
  V3 to = tP - e.p; float d = std::max(to.len(), 1.f); V3 dir = to * (1.f / d);
  float tgo = d / (e.sp + 150.f); V3 aimP = tP + tV * (tgo * .7f);
  if (d > 220.f) aimP += dir.cross(V3(0, 1, 0)).norm() * (e.flank * std::min(140.f, d * .28f));   // flank: wingmen come in from opposite sides instead of in a line
  V3 want = (aimP - e.p).norm(); e.evCd -= dt;
  if (!atk && e.state == 0 && e.evCd <= 0 && ms.on && ms.p.dist(e.p) < 230.f && (e.p - ms.p).norm().dot(ms.d) > .6f && frand() < dt * 2.2f * dK()) {   // the player's missile is closing: hard break across its line
    e.state = 1; e.brkT = .9f + frand() * .5f; e.evCd = 4.f; V3 sd = ms.d.cross(V3(0, 1, 0)).norm() * (frand() < .5f ? -1.f : 1.f); e.brkDir = (sd + V3(0, frand() < .5f ? .8f : -.5f, 0)).norm();
    if (e.var >= 1) addFlare(e.p - e.fwd * 5.f, 6.f, 0xffe8a0, .7f, e.v * .4f);   // decoy flash
  }
  if (e.state == 0) {   // break away when close (a strafing run on the base / transport pulls up early instead of ramming it)
    if (d < (atk ? 160.f : 85.f) || (d < 150.f && dir.dot(e.fwd) < -.1f)) { e.state = 1; e.brkT = 1.3f + frand() * 1.3f; V3 sd = e.fwd.cross(V3(0, 1, 0)).norm() * (frand() < .5f ? -1.f : 1.f); e.brkDir = (sd + V3(0, .3f + frand() * .5f, 0) + e.fwd * .7f).norm(); }
  } else { e.brkT -= dt; want = e.brkDir; if (e.brkT <= 0) e.state = 0; }
  // keep clear of the ground, the ceiling, the arena edge and anything solid straight ahead
  float clr = std::min(terrClear(e.p, e.fwd, 45.f), std::min(terrClear(e.p, e.fwd, 100.f) + 12.f, terrClear(e.p, e.fwd, 170.f) + 30.f));   // height above the ground ahead (hills and mountains)
  float gd = clampf((70.f - clr) / 55.f, 0.f, 1.f); want = (want + V3(0, 1, 0) * (gd * 2.8f)).norm();
  if (e.p.y + e.fwd.y * 70.f > 460.f) want = (want + V3(0, -1, 0) * .9f).norm();
  if (!S.inf && (std::fabs(e.p.x) > 300 * WK || std::fabs(e.p.z) > 330 * WK)) want = (want + V3(-e.p.x, 0, -e.p.z).norm() * 1.6f).norm();
  { float look = e.sp * 1.15f + 18.f; const AABB* hit = boxAt(e.p + e.fwd * look, e.R + 6.f); if (!hit) hit = boxAt(e.p + e.fwd * look * .5f, e.R + 4.f);
    if (hit) { V3 away = V3(e.p.x - (hit->x0 + hit->x1) * .5f, 0, e.p.z - (hit->z0 + hit->z1) * .5f).norm(); want = (V3(0, 1.8f, 0) + away * .8f + want * .2f).norm(); } }
  steer(e, want, J.turn * (1.f + .03f * std::min(S.level, 10)), dt);
  float cruise = J.speed * (d > 380.f ? 1.22f : d < 130.f ? .9f : 1.f) - e.fwd.y * 14.f; e.sp += (cruise - e.sp) * std::min(1.f, dt * 1.1f);
  e.p += e.fwd * (e.sp * dt); e.v = e.fwd * e.sp;
  orient(e, dt, 3.2f, want.dot(e.rgt));
  // guns: short aimed bursts, only when the nose is on you
  e.fireCd -= dt;
  if (e.state == 0 && d < 400.f && d > 55.f && e.fwd.dot(dir) > .982f && (atk || foeSees(e.p, 170.f))) {
    if (e.burstN <= 0 && e.fireCd <= 0) { e.burstN = e.var == 2 ? (atk ? 8 : 12) : 6; e.gunT = 0; }
  } else if (e.burstN > 0 && e.fwd.dot(dir) < .93f) { e.burstN = 0; e.fireCd = .8f; }
  if (e.burstN > 0) {
    e.gunT -= dt;
    while (e.gunT <= 0 && e.burstN > 0) {
      e.gunT += e.var == 2 ? .11f : .085f; e.burstN--; e.side ^= 1;
      V3 mz = e.p + e.fwd * (7.5f) + e.rgt * ((e.side ? -1.f : 1.f) * 2.2f), tp = tP + tV * (mz.dist(tP) / EB_SPD);
      float spr = clampf(.05f - S.level * .004f, .022f, .05f) / dK(); V3 dv = (tp - mz).norm(); dv = (dv + V3(frand() - .5f, frand() - .5f, frand() - .5f) * spr).norm();
      shots.push_back({mz, dv * EB_SPD + e.v * .2f, 2.4f, 1.3f, 1}); addFlare(mz + dv * 1.2f, 3.2f, 0xff9a60, .06f, e.v); if (frand() < .5f) sEnemyGun();
      if (e.burstN == 0) e.fireCd = ((e.var == 2 ? 1.6f : 2.1f) + frand() * 1.5f) * (atk ? 1.5f : 1.f) / dK() / stagePace();
    }
  }
  // homing missiles (Phantom and Gunship)
  e.missCd -= dt;
  if (!atk && e.var >= 1 && e.missCd <= 0 && d > 170.f && d < 700.f && e.fwd.dot(dir) > .8f && (int)emsls.size() < 3 && foeSees(e.p, 95.f)) {
    e.missCd = ((e.var == 1 ? 9.f : 6.f) + frand() * 4.f) / dK() / stagePace(); EMsl m; m.p = e.p + e.fwd * 8.f - e.up * 2.f; m.d = e.fwd; m.life = 7.f; m.speed = std::max(e.sp + 20.f, 85.f); emsls.push_back(m); sWhoosh();
  }
  if (e.hp < J.hp * .5f && Q() > 0) { e.smk -= dt; if (e.smk <= 0) { e.smk = .05f; if (e.hp < J.hp * .25f) { PEmit s; s.life = .06f; s.s0 = 2.6f; s.s1 = 2.f; s.c0 = 0xffb050; s.c1 = 0xff5a18; s.a = .6f + .4f * vr(); pGlow.emit(e.p - e.fwd * 5.f, 0, 0, 0, s); } } trailFeed(e.tr, e.hp < J.hp * .25f ? TS_BURNING : TS_HURT, e.p - e.fwd * 6.f, e.v * .06f); }   // hurt: a thin grey ribbon; nearly down: black smoke and fire
  // crash into something, or ram the player
  if (e.p.y < gH(e.p.x, e.p.z) + 4.f || boxAt(e.p, e.R * .7f)) { DBG_DO(gDbg.crash[0]++); killEnemy(e, false); return; }
  if (atk) { if (d < ally.R + e.R * .8f) { DBG_DO(gDbg.ally[3] += 2.f); allyDamage(2.f); killEnemy(e, false); } }
  else if (e.p.dist(shipPos) < plHitR() + e.R * .8f) { DBG_DO(gDbgSrc = 3; gDbg.rams[0]++); damagePlayer(1.f, true); knockV += (shipPos - e.p).norm() * 20.f; killEnemy(e, false); }
}

// ---------- drones: a swarm that circles its target; only a few at a time wind up (they flash and slow down) and then dive straight in.
//   A diving drone turns slowly, so a hard turn or a roll dodges it; one that misses pulls out and rejoins the swarm.
static int droneSlots() { return std::max(1, 1 + (stageN() >= 6) + (stageN() >= 14) + (SAVE.diff == 2) - (SAVE.diff == 0 && stageN() >= 6)); }   // how many drones may attack at once
static void updateDrone(Enemy& e, float dt) {
  e.t += dt; e.spin += dt * 40.f; e.flashT = std::max(0.f, e.flashT - dt); e.evCd -= dt;
  bool atk = e.tgtAlly && ally.on && ally.alive; V3 tP = atk ? ally.p + V3(0, ally.kind == 0 ? 8.f : 0.f, 0) : tgtP(), tV = atk ? ally.v : tgtV();
  V3 to = tP - e.p; float d = std::max(to.len(), .5f); V3 dir = to * (1.f / d), want = e.fwd; float tgt = 80.f, turn = 2.5f;
  const float tSp = tV.len(), ek = earlyK();
  if (e.state == 0) {   // swarm: circle the target at its own radius, a little above it; close in if it runs away
    int busy = 0; for (const Enemy& o : enemies) if (o.alive && o.type == EN_DRONE && (o.state == 1 || o.state == 2) && o.tgtAlly == e.tgtAlly) busy++;
    if (d > e.orbR * 1.9f) { V3 aimP = tP + tV * (std::min(1.5f, d / 110.f) * .6f); want = (aimP - e.p).norm(); tgt = std::max(92.f, tSp * 1.12f + 8.f); }
    else {
      V3 rad(e.p.x - tP.x, 0, e.p.z - tP.z); float rl = rad.len(); rad = rl > 1.f ? rad * (1.f / rl) : V3(1, 0, 0); V3 tan = V3(0, 1, 0).cross(rad) * e.flank;
      float hy = tP.y + 22.f + 14.f * std::sin(e.t * .9f + e.ph) - e.p.y;
      want = (tan + rad * clampf((e.orbR - rl) / e.orbR * 2.f, -1.2f, 1.2f) + V3(0, clampf(hy / 40.f, -.6f, .6f), 0) + tV * (.6f / std::max(60.f, tSp + 40.f))).norm();
      tgt = clampf(tSp * 1.05f + 12.f, 78.f, 125.f);
      if (busy < droneSlots() && e.evCd <= 0 && d < e.orbR * 1.6f && (atk || (S.invuln <= 0 && foeSees(e.p, 125.f)))) { e.state = 1; e.atkT = (1.f - .4f * ek) / std::sqrt(dK()); }
    }
  } else if (e.state == 1) {   // wind-up: slow down, swing the nose onto the target, flash red (telegraph)
    e.atkT -= dt; V3 aimP = tP + tV * (d / 125.f * .5f); want = (aimP - e.p).norm(); tgt = 50.f; turn = 3.2f;
    if (Q() > 0) { float pu = std::fmod(e.t, .2f) < .1f ? 1.f : .45f; PEmit g; g.life = .12f; g.s0 = 7.f * pu + 2.5f; g.s1 = g.s0 * 1.1f; g.c0 = 0xff6a48; g.c1 = 0xff2a18; g.a = .95f * pu; pGlow.emit(e.p, 0, 0, 0, g); }   // pulsing red halo: easy to spot from afar
    if (e.atkT <= 0) { e.state = 2; e.atkT = 3.2f; e.sp = std::max(e.sp, 70.f); e.brkDir = tP + tV * (d / 125.f); }   // commits to where you are heading now (brkDir holds that point)
  } else if (e.state == 2) {   // dive: fast and committed to the point it picked - change course after the flash and it misses
    e.atkT -= dt; V3 lk = e.brkDir - e.p; want = lk.norm(); tgt = 118.f + 12.f * ek + std::min(stageN() - 1, 20) * .6f; turn = 1.1f + .4f * ek;
    if ((lk.dot(e.fwd) < 0.f && dir.dot(e.fwd) < .3f) || e.atkT <= 0) { e.state = 3; e.atkT = 1.1f; }   // went past: pull out
  } else {   // pull out: climb away, then rejoin the swarm
    e.atkT -= dt; want = (e.fwd + V3(0, .9f, 0)).norm(); tgt = 95.f; turn = 2.f;
    if (e.atkT <= 0) { e.state = 0; e.evCd = (2.4f + frand() * 2.6f) * (e.tgtAlly ? 1.8f - .5f * ek : 1.f) / dK() / stagePace(); }
  }
  if (e.state != 2) {   // keep apart from the other drones
    for (const Enemy& o : enemies) if (&o != &e && o.alive && o.type == EN_DRONE) { V3 dd = e.p - o.p; float l = dd.len(); if (l < 26.f && l > .1f) want = (want + dd * (1.f / l) * ((26.f - l) / 26.f) * .8f).norm(); } }
  bool diveAlly = (atk || driving()) && e.state == 2 && d < 140.f;   // a drone diving at the base is meant to reach the ground
  if (!diveAlly) { float gd = clampf((45.f - std::min(terrClear(e.p, e.fwd, 25.f), terrClear(e.p, e.fwd, 60.f) + 10.f)) / 40.f, 0.f, 1.f); want = (want + V3(0, 1, 0) * (gd * 2.f)).norm(); if (gd > .5f) turn = std::max(turn, 2.2f); }
  if (boxAt(e.p + e.fwd * 30.f, 5.f)) { want = (V3(0, 1.6f, 0) + e.rgt * e.flank + want * .3f).norm(); turn = std::max(turn, 2.5f); }
  if (!S.inf && (std::fabs(e.p.x) > 320 * WK || std::fabs(e.p.z) > 350 * WK)) want = (want + V3(-e.p.x, 0, -e.p.z).norm() * 1.4f).norm();
  steer(e, want, turn, dt);
  e.sp += (tgt - e.sp) * std::min(1.f, dt * (e.state == 2 ? 2.2f : 1.6f)); e.p += e.fwd * (e.sp * dt); e.v = e.fwd * e.sp;
  orient(e, dt, 2.4f, want.dot(e.rgt));
  e.smk -= dt; if (e.smk <= 0 && Q() > 0) { e.smk = e.state == 2 ? .035f : .07f; PEmit f; f.life = .30f; f.s0 = e.state == 2 ? 2.0f : 1.3f; f.s1 = .3f; f.c0 = 0xff7040; f.c1 = 0xa01c08; f.a = .7f; f.drag = 2; pGlow.emit(e.p - e.fwd * 2.f, -e.fwd.x * 6, -e.fwd.y * 6, -e.fwd.z * 6, f); }
  if (atk) { if (d < ally.R + e.R + 1.f) { explode(e.p, 2.2f); DBG_DO(gDbg.ally[0] += 1.5f); allyDamage(1.5f); e.alive = false; return; } }
  else if (e.p.dist(shipPos) < plHitR() + e.R + 1.f) { explode(e.p, 2.2f); DBG_DO(gDbgSrc = 4; gDbg.rams[1]++); damagePlayer(1.f, true); knockV += (shipPos - e.p).norm() * 16.f; e.alive = false; return; }
  if (e.p.y < gH(e.p.x, e.p.z) + 2.f || boxAt(e.p, 2.f)) { DBG_DO(gDbg.crash[1]++); killEnemy(e, false); }
}

// ---------- tank guns (the tanks are ordinary Targets: they now turn and shoot)
static void updateTankGuns(float dt) {
  for (Target* t : targets) {
    if (!t->tank || !t->alive || !t->visible) continue;
    V3 c = t->center; float dx = shipPos.x - c.x, dz = shipPos.z - c.z, dh = std::sqrt(dx * dx + dz * dz); if (dh > 400.f) { t->aimInit = false; continue; }
    if (!t->aimInit) { t->aimA = t->rotY + t->turAng; t->aimInit = true; }
    float want = std::atan2(dx, dz), diff = angDiff(want - t->aimA); if (t->chg <= 0) t->aimA += clampf(diff, -1.5f * dt, 1.5f * dt); t->turAng = angDiff(t->aimA - t->rotY);
    t->gunCd -= dt; V3 mz = c + V3(std::sin(t->aimA) * 5.6f, 3.9f, std::cos(t->aimA) * 5.6f);
    if (t->chg <= 0 && t->gunCd <= 0 && std::fabs(diff) < .1f && dh > 50.f && (driving() ? foeSees(c, 130.f) : shipPos.y > gH(shipPos.x, shipPos.z) + 6.f)) {   // wind-up: the muzzle glows, then it fires at where you were heading
      t->chg = (.85f - .3f * earlyK()) / std::sqrt(dK()); t->chgP = shipPos + vel * (t->chg + mz.dist(shipPos) / SHELL_SPD); }
    if (t->chg > 0) {
      t->chg -= dt; if (Q() > 0 && frand() < dt * 20.f) { PEmit g; g.life = .12f; g.s0 = 2.5f + 5.f * (1.f - clampf(t->chg / .8f, 0.f, 1.f)); g.s1 = g.s0 * 1.2f; g.c0 = 0xffd890; g.c1 = 0xff6a20; g.a = .85f; pGlow.emit(mz, 0, 0, 0, g); }
      if (t->chg <= 0) {
        V3 dv = (t->chgP - mz).norm();
        dv = (dv + V3(frand() - .5f, frand() - .5f, frand() - .5f) * .05f).norm(); shots.push_back({mz, dv * SHELL_SPD, 3.8f, 2.4f, 2}); sShell();
        addFlare(mz + dv * 2.f, 11.f, 0xffd8a0, .12f);
        if (Q() > 0) {
          PEmit s; s.life = 1.5f; s.s0 = 1.5f; s.s1 = 7; s.ease = true; s.spin = .8f; s.c0 = 0x8a847c; s.c1 = 0xa8a298; s.a = .5f; s.drag = 2.4f; pSmoke.emit(mz + dv * (3.f * vr()), dv.x * 14 * vr(), 2 + dv.y * 14, dv.z * 14 * vr(), s); }
        t->gunCd = (std::max(1.9f, 3.7f - S.level * .15f) + frand() * 1.4f) / dK() / stagePace();
      }
    }
  }
}

// ---------- the player's cannon: hold GUN, it leans toward whatever sits in a narrow cone ahead and leads moving targets
static void updateGun(float dt) {
  gunHeat = std::max(0.f, gunHeat - dt * (btnGun && !gunHot ? .12f : .5f));
  if (gunHot && gunHeat < .4f) gunHot = false;
  const bool car = driving(); lockOn = false; if (pvDead || pvOver || ms.on || dr.st == DV_IN || dr.sinkT > 0) { prevLockOn = false; gunCd = std::min(gunCd, 0.f); return; }
  V3 from = car ? vehGunAt() : shipPos + fwdV * 5.f; float best = 1e9f;
  auto consider = [&](V3 pos, V3 pv, float range) {   // wide cone, and the current target is kept until it leaves a wider one (no flicker between targets)
    V3 d = pos - from; float dist = d.len(); if (dist < 12.f || dist > range) return; float cs = d.dot(fwdV) / dist;
    { V3 dl = pos + (pv - vel * .3f) * (dist / PB_SPD) - from; float ll = dl.len(); if (ll > 1.f) cs = std::max(cs, dl.dot(fwdV) / ll); }   // pointing at the lead point counts as much as pointing at the target
    bool keep = prevLockOn && pos.dist(prevLock) < 40.f; if (cs < (car ? (keep ? .20f : .42f) : keep ? .90f : .945f)) return;   // on wheels the gun sits on a turret and looks up by itself
    float score = (1.f - cs) * (car ? 6.f : 40.f) + dist * (car ? .006f : .0012f) - (keep ? 1.2f : 0.f); if (score < best) { best = score; lockOn = true; lockPos = pos; lockVel = pv; lockDist = dist; } };
  for (const Enemy& e : enemies) if (e.alive) consider(e.p, e.v, 450.f);
  for (const EMsl& m : emsls) if (m.life > 0) consider(m.p, m.d * m.speed, 380.f);
  if (bossActive()) consider(bossAimPoint(), V3(), 900.f);
  for (Target* t : targets) if (t->alive && t->tank && t->visible) { V3 tv = t->axisX ? V3(t->dir * t->sp, 0, 0) : V3(0, 0, t->dir * t->sp); consider(t->center + V3(0, 1.6f, 0), tv, 420.f); }
  { static V3 lkPrevV, lkAcc; bool same = lockOn && prevLockOn && lockPos.dist(prevLock) < 40.f;   // lead: solve the intercept with the target's turn (acceleration) and the speed the rounds inherit from the plane
    if (lockOn) {
      if (same && dt > 1e-4f) { V3 a = (lockVel - lkPrevV) * (1.f / dt); float al = a.len(); if (al > 140.f) a = a * (140.f / al); lkAcc = lkAcc + (a - lkAcc) * std::min(1.f, dt * 6.f); } else lkAcc = V3();
      lkPrevV = lockVel; V3 rv = lockVel - vel * .3f; float t = lockDist / PB_SPD; V3 pred = lockPos;
      for (int it = 0; it < 3; it++) { pred = lockPos + rv * t + lkAcc * (.5f * t * t); t = (pred - from).len() / PB_SPD; }
      lockVel = (pred - lockPos) * (PB_SPD / std::max(lockDist, 1.f));   // effective lead velocity: lockPos + lockVel * (dist / PB_SPD) is the aim point (gun, nose assist and HUD marker agree)
    } else lkAcc = V3(); }
  prevLockOn = lockOn; prevLock = lockPos;
  if (btnGun && !gunHot) {
    gunCd -= dt; int guard = 0;
    while (gunCd <= 0 && guard++ < 4) {
      gunCd += 1.f / (17.f * upRateK()); gunHeat += .034f;
      V3 o = shipPos + rgtV * ((gunSide ? -1.f : 1.f) * 1.9f * shipK()) + fwdV * (5.f * shipK()) - upV * .25f; gunSide ^= 1; if (car) o = from + (lockOn ? (lockPos - from).norm() : fwdV) * (vm.muzzle * vm.s);
      V3 d = fwdV; if (lockOn) { V3 tp = lockPos + lockVel * (o.dist(lockPos) / PB_SPD); d = (tp - o).norm(); }
      d = (d + V3(frand() - .5f, frand() - .5f, frand() - .5f) * .006f).norm();
      shots.push_back({o, d * PB_SPD + vel * .3f, 1.3f, 1.2f, 0}); stShots++;
      if (tripleT > 0) for (int k = -1; k <= 1; k += 2) { V3 dk = (d + rgtV * (k * .07f)).norm(); shots.push_back({o, dk * PB_SPD + vel * .3f, 1.3f, 1.2f, 0}); }   // triple gun power-up
      if ((gunSnd++ % 3) == 0) sGun();
      addFlare(o + d * 1.4f, 2.6f + frand() * 1.2f, 0xfff0b0, .055f, vel);
      if (gunHeat >= 1.f) { gunHeat = 1.f; gunHot = true; toast("Cannon overheated", "", .9f); break; }
    }
  } else gunCd = std::min(gunCd, 0.f);
}

// ---------- projectiles
static void updateShots(float dt) {
  const float pr = plHitR();
  for (size_t i = shots.size(); i-- > 0;) {
    Shot& s = shots[i]; V3 p0 = s.p; s.p += s.v * dt; s.life -= dt; s.age += dt; bool dead = s.life <= 0;
#ifdef BR_DBG
    if (s.kind == 0) for (const Enemy& e : enemies) if (e.alive) { V3 ab = s.p - p0; float l2 = ab.len2(), tt = l2 > 1e-8f ? clampf((e.p - p0).dot(ab) / l2, 0.f, 1.f) : 0.f; s.md = std::min(s.md, (p0 + ab * tt - e.p).len()); }
#endif
    if (!dead && s.ghost && !pvDead && segSphere(p0, s.p, shipPos, pr + s.r)) { addFlare(s.p, 4.4f, 0xff7a50, .1f); dead = true; }
    if (!dead && s.p.y < gH(s.p.x, s.p.z) + .6f) { impactFx(s.p, s.kind); dead = true; }
    if (!dead) { V3 dd = s.p - p0; for (int k = 1; k <= 3 && !dead; k++) { V3 q = p0 + dd * (k / 3.f); if (boxAt(q, 0.f)) { sparkBurst(q, 0, 1, 0, 3); addFlare(q, 2.4f, s.kind == 0 ? 0xbfefff : 0xffb070, .06f); dead = true; } } }   // buildings stop rounds: use them as cover
    if (!dead && s.kind == 0) {
      for (Enemy& e : enemies) if (e.alive && segSphere(p0, s.p, e.p, e.R + s.r + 2.f)) { addFlare(s.p, 3.4f, 0xffefc0, .07f, e.v); damageEnemy(e, upDmgK(), s.p); stHits++; hitMarkT = .14f; hitMarkP = s.p; dead = true; break; }
      if (!dead) for (EMsl& m : emsls) if (m.life > 0 && segSphere(p0, s.p, m.p, 3.2f)) { m.life = 0; explode(m.p, 1.3f); dead = true; break; }
      if (!dead) for (Target* t : targets) if (t->alive && t->tank && t->visible && segSphere(p0, s.p, t->center + V3(0, 1.8f, 0), 5.8f)) { addFlare(s.p, 3.4f, 0xffefc0, .07f); gunHitTank(t, s.p); stHits++; dead = true; break; }
      if (!dead && bossHitSeg(p0, s.p, s.r, s.kind == 0 ? upDmgK() : 1.f)) { if (s.kind == 0) stHits++; addFlare(s.p, 3.4f, 0xffefc0, .07f); dead = true; }
      if (!dead) for (Shot& o : shots) if (o.kind == 3 && o.life > 0 && segSphere(p0, s.p, o.p, o.r + 1.f)) { o.life = 0; addFlare(o.p, 6.f, o.col, .09f); sparkBurst(o.p, 0, 1, 0, 4); dead = true; break; }
    } else if (!dead && s.kind != 0 && ally.on && ally.alive && segSphere(p0, s.p, ally.p, ally.R + s.r)) {
      addFlare(s.p, s.kind == 2 ? 9.f : 4.4f, s.kind == 2 ? 0xffc070 : 0xff7a50, .1f); DBG_DO(gDbg.ally[s.kind == 2 ? 2 : 1] += s.kind == 2 ? 1.f : .12f); allyDamage(s.kind == 2 ? 1.f : .12f); sparkBurst(s.p, -s.v.x, -s.v.y, -s.v.z, 4); dead = true;
    } else if (!dead && s.kind != 0 && !s.ghost) {
      if (segSphere(p0, s.p, shipPos, pr + s.r)) { float dm = s.dmg > 0 ? s.dmg : (s.kind == 2 ? 1.f : .2f); addFlare(s.p, s.kind == 3 ? 7.f : s.kind == 2 ? 9.f : 4.4f, s.kind == 3 ? s.col : s.kind == 2 ? 0xffc070 : 0xff7a50, .1f); DBG_DO(gDbgSrc = s.kind == 2 ? 1 : s.kind == 3 ? 2 : 0); damagePlayer(dm, dm >= .9f); sparkBurst(s.p, -s.v.x, -s.v.y, -s.v.z, 6); dead = true; }
      else if (s.kind == 2 && Q() > 0) { trailFeed(s.tr, TS_SHELL, s.p - s.v.norm() * 2.f, V3()); }
    }
#ifdef BR_DBG
    if (dead && s.kind == 0) { float m = s.md; gDbg.miss[m < 7 ? 0 : m < 10 ? 1 : m < 15 ? 2 : m < 25 ? 3 : m < 50 ? 4 : 5]++; if (m >= 25) gDbg.why[s.life <= 0 ? 0 : s.p.y < gH(s.p.x, s.p.z) + 1.f ? 1 : 2]++; }
#endif
    if (dead) shots.erase(shots.begin() + i);
    if (S.state != 1) return;
  }
}
static void updateEMsls(float dt) {
  if (pvOn) return; mslWarn = false; const float pr = plHitR();
  for (size_t i = emsls.size(); i-- > 0;) {
    EMsl& m = emsls[i]; bool boom = m.life <= 0, hit = false;
    if (!boom) {
      m.life -= dt; V3 to = shipPos - m.p; float d = std::max(to.len(), .1f); V3 want = to * (1.f / d);
      if (!m.lost && driving() && !foeSees(m.p, 90.f)) { m.lost = true; m.life = std::min(m.life, 2.f); }   // it was after a hot jet engine; a car on the ground gives it nothing to follow
      float ang = std::acos(clampf(m.d.dot(want), -1.f, 1.f)), step = std::min(ang, (1.05f + .2f * earlyK()) * dt);
      if (!m.lost && ang > 1.05f && d < 260.f) { m.lost = true; m.life = std::min(m.life, 2.f); }   // a hard break turn beats the seeker: it loses you and flies on
      if (!m.lost && ang > 1e-4f) { V3 ax = m.d.cross(want); float al = ax.len(); if (al > 1e-5f) m.d = rotAxis(m.d, ax * (1.f / al), step).norm(); }
      m.speed += (112.f - m.speed) * std::min(1.f, dt * 1.2f);
      V3 p0 = m.p; m.p += m.d * (m.speed * dt);
      if (segSphere(p0, m.p, shipPos, pr + 2.f)) { boom = true; hit = true; } else if (m.p.y < gH(m.p.x, m.p.z) + 1.f || boxAt(m.p, .8f) || m.life <= 0) boom = true;
      if (d < 700.f && !m.lost) mslWarn = true;
      if (Q() > 0) { trailFeed(m.tr, TS_MSL, m.p - m.d * 4.6f, m.d * -5.f);
        { PEmit g; g.life = .06f; g.s0 = 3.4f; g.s1 = 4.f; g.c0 = 0xffc090; g.c1 = 0xff3a10; g.a = .75f; pGlow.emit(m.p - m.d * 2.4f, 0, 0, 0, g); } }
    }
    if (boom) { V3 mp = m.p; emsls.erase(emsls.begin() + i); explode(mp, hit ? 2.4f : 1.5f); if (hit) { DBG_DO(gDbgSrc = 5); damagePlayer(1.f, true); knockV += (shipPos - mp).norm() * 14.f; } if (S.state != 1) return; }
  }
}

#include "boss.inc"
#include "bossai.inc"
#include "powerup.inc"
#include "zap.inc"
static void updateCombat(float dt) {
  if (S.state != 1 || S.pause) return;
  updateGun(dt); if (pvOn) pvPlay(dt); if (S.state != 1) return;
  if (hostileMode()) { updateWaves(dt); updateTankGuns(dt); }
  for (size_t i = 0; i < enemies.size(); i++) {
    Enemy& e = enemies[i]; if (!e.alive || e.type == EN_PLAYER) continue;
    if (e.type == EN_JET) updateJet(e, dt); else updateDrone(e, dt);
    if (S.state != 1) return;
  }
  updateEyes(dt); updatePowerUps(dt);
  if (S.state == 1 && !S.pause && S.clearT <= 0) stTime += dt;
  updateClouds(dt);
  beams.clear(); updateBoss(dt); updateZap(dt); if (S.state != 1) return;
  updateShots(dt); if (S.state != 1) return;
  updateEMsls(dt); if (S.state != 1) return;
  { size_t w = 0; for (size_t i = 0; i < flares.size(); i++) { Flare f = flares[i]; f.life -= dt; if (f.life <= 0) continue; f.p += f.v * dt; flares[w++] = f; } flares.resize(w); }
  enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return !e.alive; }), enemies.end());
  if (mslWarn) { alarmT -= dt; if (alarmT <= 0) { sAlarm(); alarmT = .5f; } } else alarmT = 0;
}

// ---------- meshes
struct EnMesh { Mesh a, r, la, lr; std::vector<EngPt> eng; };
static EnMesh enJet[3]; static Mesh enDroneBody, enDroneGlow, enRotor; static bool enBuilt = false; static GLuint shotVbo = 0;
static void buildEnemyMeshes() {
  if (enBuilt) return; enBuilt = true;
  std::vector<EngPt> se = shipEng; float a0 = mntX, b0 = mntY, c0 = mntZ;   // the player's loaded plane must not be disturbed
  for (int i = 0; i < 3; i++) {
    Look L; L.R = RK[JET_AF[i]]; L.R.body = JET_BODY[i]; L.R.acc = JET_ACC[i]; L.flame = JET_FLAME[i]; L.glass = JET_GLASS[i]; L.wing = 0; L.decal = 0;
    std::vector<Vert> va, vr; buildPlaneMesh(JET_AF[i], L, va, vr); enJet[i].a = makeMesh(va); enJet[i].r = makeMesh(vr); enJet[i].eng = shipEng; enJet[i].la = makeMesh(plLod(va, .17f)); enJet[i].lr = makeMesh(plLod(vr, .17f)); va.insert(va.end(), vr.begin(), vr.end()); wreckTear(wreckJet[i], va);
  }
  shipEng = se; mntX = a0; mntY = b0; mntZ = c0;
  // drone: local frame x right, y up, nose toward -z
  const uint32_t DK = 0x2b2f36, MD = 0x4a505b, RD = 0xff2a22, OR = 0xffa020, SK = 0x16181c;
  std::vector<Vert> vb, vg, vt;
  emitCol(vb, V3(-1.1f, -.45f, -1.5f), V3(1.1f, .45f, 1.5f), DK); emitCol(vb, V3(-.8f, .45f, -.9f), V3(.8f, .85f, .9f), MD); emitCol(vb, V3(-.7f, -.3f, -2.1f), V3(.7f, .3f, -1.5f), MD);
  emitCol(vb, V3(-.3f, -.5f, 1.5f), V3(.3f, .5f, 2.3f), SK);   // tail boom
  for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) {
    emitBoxXf(vb, .38f, .26f, 3.4f, mul(mTrans(sx * 1.2f, .15f, sz * 1.2f), mRotY(std::atan2((float)sx, (float)sz))), MD);
    emitCyl(vb, .34f, .34f, .5f, 8, SK, true, mTrans(sx * 2.4f, .4f, sz * 2.4f)); emitCol(vg, V3(sx * 2.4f - .1f, .62f, sz * 2.4f - .1f), V3(sx * 2.4f + .1f, .74f, sz * 2.4f + .1f), RD);
  }
  emitCol(vg, V3(-.5f, -.15f, -2.12f), V3(.5f, .22f, -2.0f), RD); emitCyl(vg, .34f, .3f, 1.f, 8, OR, true, mul(mTrans(0, -.85f, 0), mRotX(PI_ / 2)));
  emitCol(vt, V3(-1.9f, -.03f, -.18f), V3(1.9f, .03f, .18f), 0x20242a); emitCol(vt, V3(-.18f, -.03f, -1.9f), V3(.18f, .03f, 1.9f), 0x20242a);
  { WreckSet& W = wreckDrone; W.epoch = glEpoch; auto turn = [](std::vector<Vert> v) { for (Vert& q : v) { float y = q.y, n = q.ny; q.y = -q.z; q.z = y; q.ny = -q.nz; q.nz = n; q.r /= 2; q.g /= 2; q.b /= 2; } return v; };   // the drone's frame as a plane's: y forward, z up
    W.m[WP_MID] = makeMesh(turn(vb)); W.c[WP_MID] = V3(); static const int id[4] = {WP_NOSE, WP_TAIL, WP_WL, WP_WR}; for (int k = 0; k < 4; k++) { const float sx = (k & 1) ? 2.4f : -2.4f, sz = (k & 2) ? 2.4f : -2.4f; std::vector<Vert> v; for (Vert q : vt) { q.x += sx; q.y += .68f; q.z += sz; v.push_back(q); } emitCyl(v, .34f, .34f, .5f, 8, SK, true, mTrans(sx, .4f, sz)); emitBoxXf(v, .38f, .26f, 1.5f, mul(mTrans(sx * .72f, .15f, sz * .72f), mRotY(std::atan2(sx, sz))), MD); W.m[id[k]] = makeMesh(turn(v)); W.c[id[k]] = V3(sx, -sz, .5f); } }
  enDroneBody = makeMesh(vb); enDroneGlow = makeMesh(vg); enRotor = makeMesh(vt);
}
static void enemyForgetGl() { pvForgetGl(); wreckForgetGl(); for (int i = 0; i < 3; i++) enJet[i] = EnMesh(); enDroneBody = enDroneGlow = enRotor = Mesh(); enBuilt = false; eyeMesh = Mesh(); eyeBuilt = false; shotVbo = 0; bossForgetGl(); enemies.clear(); shots.clear(); emsls.clear(); flares.clear(); }

static void wreckEnemy(const Enemy& e) {
  buildEnemyMeshes(); const bool jet = e.type == EN_JET; const float sc = jet ? SHIP_S * (e.var == 2 ? 1.2f : .95f) : 1.15f; const M4 m = mul(mul(mTrans(e.p.x, e.p.y, e.p.z), basisM(e.rgt, e.up, e.fwd)), mul(mScale(sc, sc, sc), mRotX(-PI_ / 2)));
  wreckSpawn(jet ? wreckJet[e.var] : wreckDrone, m, e.v.len2() > 1 ? e.v : e.fwd * e.sp, jet && frand() < .45f && e.p.y - gH(e.p.x, e.p.z) > 25.f, jet ? 1.f : .7f);
}
// ---------- drawing
static void drawEnemies() {
#ifdef BR_DBG
  if (dbgScene) dbgScene();
#endif
  if (enPre && S.state == 1) { enPre = false; wreckShipBuild(); if (!pvOn) vehPrepare(SAVE.rocket % RK_N); if (hostileMode()) buildEnemyMeshes(); }   // on the first frame of a run, not in the middle of the first fight
  drawBoss(); if (S.state == 1) drawPowerUps();
  if ((S.state != 1 && S.state != 2) || enemies.empty()) return; if (!pvOn) buildEnemyMeshes();
  for (Enemy& e : enemies) {
    if (!e.alive || !clipVisible(e.p, 16.f)) continue; if (e.type == EN_PLAYER) { drawRival(e); continue; }
    M4 B = mul(mTrans(e.p.x, e.p.y, e.p.z), basisM(e.rgt, e.up, e.fwd));
    if (e.type == EN_JET) {
      const float sc = SHIP_S * (e.var == 2 ? 1.2f : .95f); M4 m = mul(B, mul(mScale(sc, sc, sc), mRotX(-PI_ / 2)));
      const bool lo = inShadow || e.p.dist(camPos) > 95.f; Mat a; a.vc = true; a.metal = a.skin = true; a.emis = V3(.6f, .12f, .08f) * (e.flashT * 5.f); setMat(a); drawMesh(lo ? enJet[e.var].la : enJet[e.var].a, m);
      Mat r; r.vc = true; r.metal = r.skin = true; r.emis = rgbV(JET_ACC[e.var]) * (.08f + e.flashT * 3.f); setMat(r); drawMesh(lo ? enJet[e.var].lr : enJet[e.var].r, m);
      if (inShadow) continue;
      float fl = .95f + .25f * std::sin(S.t * 50.f + e.ph); V3 c = rgbV(JET_FLAME[e.var]), hot = c * .45f + V3(.55f, .55f, .55f);
      for (const EngPt& en : enJet[e.var].eng) {
        float s = en.r / .5f * .85f, len = fl * (.55f + .4f * s), cy = en.y - 1.2f * len + .06f;
        addPlume(m, en.x, en.y - .05f, en.z, en.r * .62f, len * 1.7f, c, .25f); (void)cy; (void)hot; (void)s;
      }
    } else {
      M4 m = mul(B, mScale(1.15f, 1.15f, 1.15f)); bool blinkOn = e.state == 1 && std::fmod(e.t, .2f) < .1f;   // winding up: the whole drone blinks red
      Mat a; a.vc = true; a.metal = true; a.emis = V3(.6f, .12f, .08f) * (e.flashT * 5.f) + (blinkOn ? V3(.95f, .16f, .1f) : V3()); setMat(a); drawMesh(enDroneBody, m);
      float warnK = e.state == 1 ? (blinkOn ? 3.5f : .6f) : e.state == 2 ? 1.8f : .7f;   // winding up: fast red blinking, diving: bright
      Mat g; g.vc = true; g.emis = V3(1, .25f, .15f) * (warnK + e.flashT * 3.f); setMat(g); drawMesh(enDroneGlow, m);
      Mat rt; rt.vc = true; setMat(rt);
      for (int k = 0; k < 4; k++) { float sx = (k & 1) ? 1.f : -1.f, sz = (k & 2) ? 1.f : -1.f; drawMesh(enRotor, mul(m, mul(mTrans(sx * 2.4f, .68f, sz * 2.4f), mRotY(e.spin * ((k == 0 || k == 3) ? 1.f : -1.f) + k)))); }
    }
  }
}
static void enemyShadows(float kx, float kz, Mat& sh) {
  bossShadow(kx, kz, sh);
  for (Enemy& e : enemies) {
    if (!e.alive || e.type != EN_JET || !clipVisible(e.p, 20.f)) continue;
    float al = .4f * clampf(1.f - (e.p.y - 6.f) / 260.f, 0.f, 1.f); if (al < .03f) continue;
    sh.alpha = al; setMat(sh); M4 SM; SM.m[4] = -kx; SM.m[5] = 0; SM.m[6] = -kz; SM.m[13] = .05f;
    const float sc = SHIP_S * (e.var == 2 ? 1.2f : .95f); M4 m = mul(SM, mul(mTrans(e.p.x, e.p.y, e.p.z), mul(basisM(e.rgt, e.up, e.fwd), mul(mScale(sc, sc, sc), mRotX(-PI_ / 2)))));
    drawMesh(enJet[e.var].la, m); drawMesh(enJet[e.var].lr, m);
  }
}
// tracers, shells, lasers, lightning and flashes. Drawn inside the billboard pass with the round glow picture: across a strip it gives a soft edge, over a square a soft light.
// First a body in the full colour that covers what is behind it (so it reads on a bright sky), then hot layers that add light, which the bloom turns into a glow.
static void drawShots(V3 right, V3 up) {
  if (shots.empty() && flares.empty() && beams.empty() && bolts.empty() && zapCharge <= 0) return;
  static std::vector<PVert> body, add; body.clear(); add.clear();
  auto pv = [&](std::vector<PVert>& o, V3 q, float u, float v, uint32_t col, float a) { o.push_back({q.x, q.y, q.z, u, v, (uint8_t)((col >> 16) & 255), (uint8_t)((col >> 8) & 255), (uint8_t)(col & 255), (uint8_t)(clampf(a, 0.f, 1.f) * 255.f)}); };
  auto strip = [&](std::vector<PVert>& o, V3 a, V3 b, float wa, float wb, uint32_t col, float aa, float ab) {   // soft across, open at both ends
    V3 ax = b - a, sd = ax.cross(camPos - (a + b) * .5f); const float sl = sd.len(); if (sl < 1e-5f) return; sd = sd * (1.f / sl); const V3 a0 = a - sd * wa, a1 = a + sd * wa, b0 = b - sd * wb, b1 = b + sd * wb;
    pv(o, a0, 0, .5f, col, aa); pv(o, a1, 1, .5f, col, aa); pv(o, b1, 1, .5f, col, ab); pv(o, a0, 0, .5f, col, aa); pv(o, b1, 1, .5f, col, ab); pv(o, b0, 0, .5f, col, ab); };
  auto dash = [&](std::vector<PVert>& o, V3 tail, V3 head, float w, uint32_t col, float a) { const V3 m = tail + (head - tail) * .72f; strip(o, tail, m, w * .35f, w, col, 0, a); strip(o, m, head, w, w * .7f, col, a, a); const V3 dn = (head - tail).norm(); strip(o, head, head + dn * (w * 1.2f), w * .7f, w * .15f, col, a, 0); };
  auto glow = [&](std::vector<PVert>& o, V3 c, float r, uint32_t col, float a) { const V3 x = right * r, y = up * r; pv(o, c - x - y, 0, 0, col, a); pv(o, c + x - y, 1, 0, col, a); pv(o, c + x + y, 1, 1, col, a); pv(o, c - x - y, 0, 0, col, a); pv(o, c + x + y, 1, 1, col, a); pv(o, c - x + y, 0, 1, col, a); };
  for (const Shot& s : shots) {
    const V3 dn = s.v.norm(), head = s.p; const float k = clampf(s.p.dist(camPos) / 140.f, 1.f, 3.f), flown = s.age * s.v.len() + .4f;   // thicker with distance so far tracers do not vanish; flown = never trail back past the muzzle
    if (s.kind == 0) {          // player cannon: electric blue, white-hot core
      const V3 tail = head - dn * std::min(12.f, flown); dash(body, tail, head, .85f * k, 0x1a9cff, .95f); dash(add, tail + (head - tail) * .15f, head, .62f * k, 0x8ee6ff, .9f); dash(add, tail + (head - tail) * .35f, head, .28f * k, 0xffffff, 1.f); glow(add, head, 1.5f * k, 0x58c4ff, .8f);
    } else if (s.kind == 1) {   // enemy cannon: hot red-orange, a touch fatter so it can be seen and dodged
      const V3 tail = head - dn * std::min(10.f, flown); dash(body, tail, head, 1.05f * k, 0xff3a14, .95f); dash(add, tail + (head - tail) * .15f, head, .74f * k, 0xff9040, .9f); dash(add, tail + (head - tail) * .35f, head, .34f * k, 0xfff0d0, 1.f); glow(add, head, 2.1f * k, 0xff7030, .9f);
    } else if (s.kind == 3) {   // boss plasma: a restless ball, dense colour outside, white heat inside
      const uint32_t cc = s.col ? s.col : 0xff60d0; const float pu = 1.f + .10f * std::sin(S.t * 17.f + s.p.x * .3f), rr = s.r * 1.9f * k * pu; glow(body, s.p, rr * 1.25f, cc, 1.f); glow(body, s.p, rr * .9f, cc, 1.f); glow(add, s.p, rr * 1.8f, cc, .30f); glow(add, s.p + right * (rr * .10f * std::sin(S.t * 23.f + s.p.z)) + up * (rr * .10f * std::cos(S.t * 19.f + s.p.x)), rr * .50f, 0xffffff, 1.f);
      if (s.v.len2() > 100.f) strip(add, s.p - dn * std::min(rr * 4.5f, flown), s.p, rr * .2f, rr * .8f, cc, 0, .6f);
    } else {                    // tank shell: a glowing slug at the head of its smoke
      const V3 tail = head - dn * std::min(15.f, flown); dash(body, tail, head, 1.5f * k, 0xff6a10, .9f); dash(add, tail + (head - tail) * .2f, head, 1.1f * k, 0xffb050, .95f); dash(add, tail + (head - tail) * .5f, head, .5f * k, 0xfff0c8, 1.f); glow(add, head, 3.4f * k, 0xff7a24, .7f); glow(add, head, 1.3f * k, 0xffd890, 1.f);
    }
  }
  for (const BsBeam& bm : beams) {   // lasers: a dense shaft in the boss's colour, white inside, with knots of light racing out along it
    const V3 ax = bm.b - bm.a; const float len = ax.len(); if (len < 1.f) continue; const int n = bm.w > 1.f ? 14 : 3; const float fl = bm.w > 1.f ? .92f + .08f * std::sin(S.t * 61.f) + .05f * std::sin(S.t * 97.f) : 1.f; V3 pr = bm.a; float ap = 1;
    for (int i = 1; i <= n; i++) { const float t = std::pow(i / (float)n, 1.6f), d = t * len; const V3 q = bm.a + ax * t; const float w = bm.w * fl, a = 1.f - .35f * t, kn = bm.w > 1.f ? .72f + .28f * std::sin(d * .11f - S.t * 44.f) : 1.f, kp = bm.w > 1.f ? .72f + .28f * std::sin(std::pow((i - 1) / (float)n, 1.6f) * len * .11f - S.t * 44.f) : 1.f;
      strip(body, pr, q, w * 1.9f, w * 1.9f, bm.col, bm.al * ap, bm.al * a); strip(add, pr, q, w * 3.6f, w * 3.6f, bm.col, bm.al * ap * .42f, bm.al * a * .42f); strip(add, pr, q, w * 1.25f, w * 1.25f, bm.col, bm.al * ap * kp, bm.al * a * kn); strip(add, pr, q, w * .62f, w * .62f, 0xffffff, bm.al * ap * kp, bm.al * a * kn); pr = q; ap = a; }
  }
  auto bolt = [&](V3 a, V3 b, uint32_t seed, float w, float al, int lv) {   // lightning: the line between two points broken in half again and again, each break pushed aside half as far as the last
    static std::vector<V3> P, N; Rng r(seed); V3 d = b - a; const float L = d.len(); if (L < .5f) return; const V3 dn = d * (1 / L); V3 s1 = dn.cross(V3(0, 1, 0)); if (s1.len2() < 1e-4f) s1 = V3(1, 0, 0); s1 = s1.norm(); const V3 s2 = dn.cross(s1); P.assign({a, b}); float am = std::min(13.f, L * .12f);
    for (int it = 0; it < lv; it++) { N.clear(); for (size_t i = 0; i + 1 < P.size(); i++) { N.push_back(P[i]); N.push_back((P[i] + P[i + 1]) * .5f + s1 * ((r() - .5f) * am) + s2 * ((r() - .5f) * am)); } N.push_back(P.back()); P.swap(N); am *= .52f; }
    const size_t n = P.size(); for (size_t i = 0; i + 1 < n; i++) { const float k = clampf(((P[i] + P[i + 1]) * .5f).dist(camPos) / 110.f, 1.f, 3.f) * w; strip(body, P[i], P[i + 1], k * .60f, k * .60f, 0x3a86ff, al, al); strip(add, P[i], P[i + 1], k * 2.6f, k * 2.6f, 0x3a7aff, al * .26f, al * .26f); strip(add, P[i], P[i + 1], k * .5f, k * .5f, 0xb4dcff, al, al); strip(add, P[i], P[i + 1], k * .22f, k * .22f, 0xffffff, al, al); }
    if (lv >= 4) for (int j = 0; j < 4; j++) { const size_t i = 1 + (size_t)(r() * (n - 3)); V3 c = P[i]; V3 g = (dn * (.6f + .5f * r()) + s1 * (r() * 2 - 1) + s2 * (r() * 2 - 1)).norm() * (L * (.03f + .04f * r())); for (int q = 0; q < 4; q++) { const V3 e = c + g + s1 * ((r() - .5f) * L * .03f) + s2 * ((r() - .5f) * L * .03f); const float a0 = al * (1.f - q * .25f), a1 = al * (.75f - q * .25f), k = clampf(c.dist(camPos) / 110.f, 1.f, 3.f) * w; strip(body, c, e, k * .4f, k * .35f, 0x3a86ff, a0 * .8f, a1 * .8f); strip(add, c, e, k * 1.4f, k * 1.2f, 0x3a7aff, a0 * .2f, a1 * .2f); strip(add, c, e, k * .30f, k * .24f, 0xc4e4ff, a0, a1); c = e; } }
  };
  for (const Bolt& b : bolts) { const float k = b.t / BOLT_T; const int strike = (int)(b.t / .055f); const float fr = std::fmod(b.t, .055f) / .055f; bolt(b.a, b.b, b.seed + strike * 7919u, .42f * (1.f - .5f * k), clampf((1.f - k) * (1.25f - .75f * fr), 0.f, 1.f), 5); }   // it strikes several times along a slightly different path, each time fading
  if (zapCharge > 0 && S.state == 1) {   // charging: small arcs crawl round the nose
    const V3 n = shipPos + fwdV * (5.f * shipK()); const uint32_t fs = (uint32_t)(S.t * 26.f); Rng r(fs * 131u + 7u); glow(add, n, (1.4f + 3.4f * zapCharge) * shipK(), 0x4a9aff, .5f + .4f * zapCharge); glow(add, n, (.4f + 1.f * zapCharge) * shipK(), 0xffffff, .9f);
    for (int i = 0; i < 2 + (int)(3 * zapCharge); i++) { const float a = r() * 6.283f, l = (1.2f + 2.6f * r()) * shipK(); bolt(n, n + (rgtV * std::cos(a) + upV * std::sin(a)) * l - fwdV * (l * (1.6f * r() - .3f)), fs * 77u + i, .13f + .08f * zapCharge, .5f + .5f * zapCharge, 3); }
  }
  for (const Flare& f : flares) { const float q = clampf(f.life / f.max, 0.f, 1.f), sz = (f.size > 11.f ? 11.f + (f.size - 11.f) * .35f : f.size) * (.74f - .22f * q); glow(add, f.p, sz, f.col, q); glow(add, f.p, sz * .42f, plMix(f.col, 0xffffff, .55f), q); }
  if (!shotVbo) glGenBuffers(1, &shotVbo); glBindBuffer(GL_ARRAY_BUFFER, shotVbo); glBindTexture(GL_TEXTURE_2D, tGlow);
  for (std::vector<PVert>* o : {&body, &add}) { if (o->empty()) continue; glBufferData(GL_ARRAY_BUFFER, o->size() * sizeof(PVert), o->data(), GL_STREAM_DRAW); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PVert), (void*)20);
    sceneBlend(o == &add); glDrawArrays(GL_TRIANGLES, 0, (int)o->size()); drawCalls++; }
}
static void drawEnemyMissiles() {
  if (emsls.empty()) return;
  for (const EMsl& m : emsls) {
    if (m.life <= 0 || !clipVisible(m.p, 8.f)) continue; V3 d = m.d; float yaw = std::atan2(-d.x, -d.z), pitch = std::asin(clampf(d.y, -1.f, 1.f));
    M4 mm = mul(mul(mTrans(m.p.x, m.p.y, m.p.z), mul(mEulerYXZ(pitch, yaw, 0), mScale(.95f, .95f, .95f))), mRotX(-PI_ / 2));
    Mat a; a.vc = true; a.metal = a.skin = true; a.tint = V3(1.f, .6f, .55f); setMat(a); drawMesh(msA, mm); Mat r; r.vc = true; r.metal = r.skin = true; r.emis = V3(.45f, .08f, .05f); setMat(r); drawMesh(msR, mm);
    addPlume(mm, 0, -3.7f, 0, .42f, 3.8f, rgbV(0xff7040), .8f);
  }
}
