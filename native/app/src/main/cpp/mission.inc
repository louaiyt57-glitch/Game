// ---- mission.inc: every campaign stage is one mission (chapters.inc picks it); every third stage is the boss's own stage (MS_BOSS).
//   STRIKE : destroy the targets (the original sector).
//   DEFEND : a friendly base stands near the start; enemy drones dive at it and jets strafe it. Hold it until the clock runs out.
//   ESCORT : a friendly cargo plane flies a fixed route across the arena; enemies go for it. Get it to the far side alive.
//   RACE   : fly through a loop of rings before time runs out.
//   BOSS   : "Intercept": a light escort wave (2-4 drones, plus a jet from chapter 3); the boss arrives when it is down or after 25 s.
struct Ally { bool on = false, alive = false, done = false; int kind = 0; V3 p, fwd = V3(0, 0, 1), v; float hp = 10, maxHp = 10, R = 20, flash = 0, t = 0, speed = 0, len = 1; V3 a, b; };
static Ally ally; static float mTime = 0, mTotal = 60; static Mesh allyMesh[2];
static bool mBossCalled = false; static const float BOSS_CALL_T = 25.f;   // MS_BOSS: the boss has been called in / latest arrival
static void spawnBossEscort();   // enemy.inc
static float allyHull() {   // base / transport hull: grows with the effective level, more on Easy, less on Hard
  float dk = SAVE.diff == 0 ? 1.f : SAVE.diff == 2 ? -1.f : 0.f; return (12 + 3 * dk) * (1.3f + .03f * (std::min(campEff(S.level), 30.f) - 1));
}
static bool racing() { return S.mode == MD_RACE || (S.mode == MD_CAMPAIGN && gMission == MS_RACE); }
static int raceCount() { return S.mode == MD_RACE ? RACE_N : (int)raceRings.size(); }

static void allyDamage(float d) {
  if (!ally.on || !ally.alive || ally.done) return; ally.hp -= d * (.6f + .4f * earlyK()); ally.flash = .18f;   // gentler on the first stages
  if (ally.hp <= 0) { ally.alive = false; explode(ally.p, ally.kind == 0 ? 6.f : 4.5f); spawnDebris(ally.p, 18, 40); flash(0xff3a1a, .5f); endRun(ally.kind == 0 ? "Base destroyed" : "Transport lost", "Mission Failed"); sFail(); }
}
static void buildAllyMeshes() {
  if (allyMesh[0].vbo) return; std::vector<Vert> o;
  auto bx = [&](float w, float h, float d, float x, float y, float z, uint32_t c) { emitBoxXf(o, w, h, d, mTrans(x, y, z), c); };
  bx(46, 3, 46, 0, 1.5f, 0, 0x2b4450); bx(30, 9, 20, 0, 7.5f, 0, 0x5da9c0); bx(31, 1.4f, 21, 0, 12.7f, 0, 0x8fd3e6); bx(6, 22, 6, 11, 14, -8, 0x8fd3e6); bx(8, 2, 8, 11, 26, -8, 0x38e8ff);
  bx(1.2f, 9, 1.2f, -12, 16.5f, 5, 0x9aa0a6); bx(14, 1.2f, 14, -12, 22, 5, 0xdfeef3); bx(18, .4f, 12, -4, 3.2f, 16, 0xffb21e); bx(10, .4f, 3, -4, 3.3f, 16, 0x2b4450);
  allyMesh[0] = makeMesh(o); o.clear();
  bx(6, 5, 34, 0, 0, 0, 0x7ac3d6); bx(5, 4, 5, 0, -.4f, 19.5f, 0x38e8ff); bx(48, 1, 9, 0, -.6f, 2, 0x5da9c0); bx(15, 1, 5, 0, 1.2f, -15, 0x5da9c0); bx(1, 7, 6, 0, 5, -15, 0x8fd3e6);
  for (int k = -1; k <= 1; k += 2) for (int j = 1; j <= 2; j++) bx(3.4f, 3.2f, 8, k * (j == 1 ? 10.f : 18.f), -2.4f, 4, 0x2b4450);
  bx(7, 1.4f, 14, 0, 2.9f, 6, 0xffb21e);
  allyMesh[1] = makeMesh(o);
}
static void drawAlly() {
  if (!ally.on) return; buildAllyMeshes(); Mat m; m.vc = true; if (ally.flash > 0) m.emis = rgbV(0xff4020) * .6f; setMat(m);
  float yaw = std::atan2(ally.fwd.x, ally.fwd.z); float pitch = ally.kind == 1 ? -std::asin(clampf(ally.fwd.y, -1.f, 1.f)) : 0.f;
  drawMesh(allyMesh[ally.kind], mul(mTrans(ally.p.x, ally.p.y, ally.p.z), mul(mRotY(yaw), mRotX(pitch))));
}
static void paintCampaignRings();
static void missionInit() {
  ally = Ally(); mTime = 0; mBossCalled = false; gMission = S.mode == MD_CAMPAIGN ? campMission(S.level) : MS_STRIKE; S.ringI = 0; S.hasPrev = false; if (S.mode != MD_CAMPAIGN) return;
  float dk = SAVE.diff == 0 ? 1.f : SAVE.diff == 2 ? -1.f : 0.f;   // +1 easy, -1 hard, 0 normal
  if (gMission == MS_DEFEND) {
    ally.on = ally.alive = true; ally.kind = 0; ally.R = 27; ally.maxHp = ally.hp = allyHull(); ally.p = V3(0, gH(0, 440) + 2.f, 440); ally.fwd = V3(0, 0, 1); mTotal = 65 + 12 * dk;
  } else if (gMission == MS_ESCORT) {
    ally.on = ally.alive = true; ally.kind = 1; ally.R = 15; ally.maxHp = ally.hp = allyHull(); ally.a = V3(-330, 0, 400); ally.b = V3(330, 0, -430);
    float top = 0; for (int i = 0; i <= 12; i++) { float t = i / 12.f; V3 q = ally.a + (ally.b - ally.a) * t; top = std::max(top, gH(q.x, q.z)); } ally.a.y = ally.b.y = std::max(95.f, top + 60.f);
    V3 d = ally.b - ally.a; ally.len = d.len(); ally.fwd = d.norm(); ally.speed = 26.f; ally.p = ally.a; ally.v = ally.fwd * ally.speed; mTotal = ally.len / ally.speed;
  } else if (gMission == MS_RACE) {
    raceRings.clear(); const int N = 6; mTotal = 50 + 10 * dk;
    for (int k = 0; k < N; k++) { float th = 1.5708f + k * 6.2832f / N; V3 c(std::cos(th) * 300.f, 0, 200.f + std::sin(th) * 300.f); float top = gH(c.x, c.z); for (int q = 0; q < 8; q++) top = std::max(top, gH(c.x + std::cos(q * .785f) * 30, c.z + std::sin(q * .785f) * 30)); c.y = top + 50.f + 12.f * std::sin(k * 1.7f);
      RaceRing r; r.pos = c; r.dir = V3(-std::sin(th), 0, std::cos(th)).norm(); raceRings.push_back(r); }
    S.ringI = 0; paintRings();
    { const float th = 1.5708f - .45f; V3 d(-std::sin(th), 0, std::cos(th)); shipPos = V3(std::cos(th) * 300.f, raceRings[0].pos.y + 6.f, 200.f + std::sin(th) * 300.f);   // start on the loop, lined up with the first ring
      fwdV = d; rgtV = d.cross(V3(0, 1, 0)).norm(); upV = V3(0, 1, 0); vel = d * vel.len(); S.yaw = std::atan2(-d.x, -d.z); S.snap = true; }
  } else if (gMission == MS_BOSS) mTotal = BOSS_CALL_T;
}
static void missionComplete(const char* what) {
  if (ally.done) return; ally.done = true; sWin(); int bonus = 800 + (int)std::lround(60 * campEff(S.level)); S.score += bonus; award(bonus); toast(what, "Mission bonus +" + std::to_string(bonus), 2.6f);
  for (Enemy& e : enemies) if (e.alive) killEnemy(e, false);
  if (!bossBegin()) { int hb = S.hull * 250; S.score += hb; award(hb); S.clearT = 3; toast("Stage " + campLabel(S.level) + " clear", "Hull bonus +" + std::to_string(hb), 2.8f); }
}
static void missionTick(float dt) {
  if (S.mode != MD_CAMPAIGN || gMission == MS_STRIKE || ally.done || bossActive() || S.clearT > 0) return;
  mTime += dt; ally.flash = std::max(0.f, ally.flash - dt);
  if (gMission == MS_BOSS) {   // intercept: the escort comes in first, then the boss
    if (mBossCalled) return;
    if (mTime >= 1.5f && mTime - dt < 1.5f) spawnBossEscort();
    if ((mTime > 4.f && liveEnemies() == 0) || mTime >= BOSS_CALL_T) { mBossCalled = true; if (!bossBegin()) { S.clearT = 3; } }
  } else if (gMission == MS_DEFEND) { if (mTime >= mTotal) missionComplete("Base held"); }
  else if (gMission == MS_ESCORT) {
    ally.t += ally.speed * dt / ally.len; ally.p = ally.a + (ally.b - ally.a) * std::min(1.f, ally.t); ally.v = ally.fwd * ally.speed;
    if (ally.t >= 1.f) missionComplete("Transport arrived");
  } else if (gMission == MS_RACE) {
    if (S.ringI < (int)raceRings.size()) {
      RaceRing& r = raceRings[S.ringI]; V3 d = shipPos - r.pos; float sd = d.dot(r.dir);
      if (S.hasPrev && ((S.prevS < 0) != (sd < 0))) {
        float lat = std::sqrt(std::max(0.f, d.len2() - sd * sd));
        if (lat < RING_R * 1.1f) {
          S.ringI++; S.hasPrev = false; award(100); flash(0xffb21e, .25f); sPing();
          if (S.ringI >= (int)raceRings.size()) { missionComplete("Ring run complete"); return; }
          paintRings(); char b[16]; std::snprintf(b, 16, "%.1f s", mTotal - mTime); toast("Ring " + std::to_string(S.ringI) + "/" + std::to_string(raceRings.size()), std::string(b) + " left", .9f); return;
        }
      }
      S.prevS = sd; S.hasPrev = true; r.scl = 1 + .06f * std::sin(S.t * 6);
    }
    if (mTime >= mTotal) endRun("Out of time", "Mission Failed");
  }
}
