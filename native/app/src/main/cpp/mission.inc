// ---- mission.inc: every campaign sector is one of four missions (strike / defend / escort / race) and ends with a boss.
//   STRIKE : destroy the targets (the original sector).
//   DEFEND : a friendly base stands near the start; enemy drones dive at it and jets strafe it. Hold it until the clock runs out.
//   ESCORT : a friendly cargo plane flies a fixed route across the arena; enemies go for it. Get it to the far side alive.
//   RACE   : fly through a loop of rings before time runs out.
struct Ally { bool on = false, alive = false, done = false; int kind = 0; V3 p, fwd = V3(0, 0, 1), v; float hp = 10, maxHp = 10, R = 20, flash = 0, t = 0, speed = 0, len = 1; V3 a, b; };
static Ally ally; static float mTime = 0, mTotal = 60; static Mesh allyMesh[2];
static int missionOf(int level) { static const int cyc[5] = {MS_STRIKE, MS_DEFEND, MS_ESCORT, MS_RACE, MS_STRIKE}; return cyc[(level - 1) % 5]; }   // every fifth stage is a strike, so the boss always follows a full target sweep
static bool racing() { return S.mode == MD_RACE || (S.mode == MD_CAMPAIGN && gMission == MS_RACE); }
static int raceCount() { return S.mode == MD_RACE ? RACE_N : (int)raceRings.size(); }

static void allyDamage(float d) {
  if (!ally.on || !ally.alive || ally.done) return; ally.hp -= d * (.6f + .4f * earlyK()); ally.flash = .18f;   // gentler on the first stages
  if (ally.hp <= 0) { ally.alive = false; explode(ally.p, ally.kind == 0 ? 6.f : 4.5f); spawnDebris(ally.p, 18, 40); flash(0xff3a1a, .5f); endRun(ally.kind == 0 ? "Base destroyed" : "Transport lost", "Mission Failed"); sFail(); }
}
static Mesh allyProp; static const float PROP_X[4] = {-15.2f, -8.2f, 8.2f, 15.2f};
static void buildAllyMeshes() {
  if (allyMesh[0].vbo) return; std::vector<Vert> o;
  {   // a forward operating base: command post, tower, radar, fuel, trucks and a helipad behind sandbags, on a concrete slab
    auto put = [&](float x, float z, float yaw, std::function<void(Bld&)> f) { Bld b(x, 0, z, yaw); f(b); size_t s0 = o.size(); b.to(o); for (size_t i = s0; i < o.size(); i++) { o[i].x *= WK; o[i].y *= WK; o[i].z *= WK; } };
    put(0, 0, 0, [&](Bld& b) { b.box(48, 3.6f, 48, 0, -3, 0, 0x7e7c75); b.box(47, .08f, 47, 0, .6f, 0, 0x918f87); for (int k = -2; k <= 2; k++) { b.box(47, .03f, .16f, 0, .68f, k * 9.4f, 0x64625c); b.box(.16f, .03f, 47, k * 9.4f, .68f, 0, 0x64625c); }
      for (int k = 0; k < 28; k++) { float a = k * 2 * PI_ / 28, x = 12 + std::sin(a) * 6.6f, z = 13 + std::cos(a) * 6.6f; b.box(1.1f, .05f, 1.1f, x, .7f, z, 0xd9d6ca); } b.box(.9f, .05f, 6, 10, .7f, 13, 0xd9d6ca); b.box(.9f, .05f, 6, 14, .7f, 13, 0xd9d6ca); b.box(4, .05f, .9f, 12, .7f, 13, 0xd9d6ca);
      for (int s = 0; s < 4; s++) for (int k = 0; k < 15; k++) for (int r = 0; r < 3; r++) { if (s == 0 && k > 5 && k < 10) continue; float t = -21.7f + k * 3.1f + (r & 1) * .7f, w = 22.8f; const uint32_t c = ((k * 7 + r * 3 + s) % 3 == 0) ? 0x8c7d5e : ((k + r) & 1) ? 0x9a8a69 : 0x82745a; if (s < 2) b.box(2.9f, .62f, 1.2f - r * .2f, t, .6f + r * .6f, s ? -w : w, c); else b.box(1.2f - r * .2f, .62f, 2.9f, s == 2 ? w : -w, .6f + r * .6f, t, c); } });
    put(-9, -9, 0, [&](Bld& b) { b.box(22, 5.6f, 13, 0, .6f, 0, 0x8e8a7c); b.box(23, .7f, 14, 0, 6.2f, 0, 0x5c5d57); b.box(9, 3.2f, 8, -4, 6.9f, 0, 0x847f72); b.box(9.6f, .5f, 8.6f, -4, 10.1f, 0, 0x55564f); for (int k = 0; k < 5; k++) { b.box(2.2f, 1.5f, .16f, -8.4f + k * 4.2f, 2.9f, 6.5f, 0x1b242b); b.box(2.6f, .2f, .5f, -8.4f + k * 4.2f, 4.5f, 6.6f, 0x6c6a60); } b.box(2.4f, 3.2f, .2f, 8.8f, .6f, 6.52f, 0x3c4038); for (int k = 0; k < 3; k++) { b.box(2.2f, 1.3f, 2.2f, 3.4f + k * 3.f, 6.9f, -3, 0x9a9c96); b.cyl(.75f, .75f, .2f, 3.4f + k * 3.f, 8.2f, -3, 0x33363a, 12); }
      b.cyl(.13f, .07f, 9, -7.5f, 10.5f, 2, 0xc8c8c0, 6); b.cyl(.1f, .06f, 6, -6, 10.5f, -2.5f, 0xc8c8c0, 6); b.box(23, .5f, .2f, 0, 5.2f, 6.62f, 0x6a5e2c); });
    put(12, -13, -.35f, [&](Bld& b) { b.cyl(2.6f, 1.7f, 7, 0, .6f, 0, 0x878a86, 12); b.cyl(1.9f, 1.9f, 1.2f, 0, 7.6f, 0, 0x4e524f, 12); std::vector<Vert> d; const int N = 22; for (int r = 0; r < 4; r++) for (int k = 0; k < N; k++) { auto P = [&](int q, int n) { float R = q * 1.6f, a = n * 2 * PI_ / N; return V3(std::sin(a) * R, std::cos(a) * R, R * R * .055f); }; pushTri(d, P(r, k), P(r + 1, k), P(r + 1, k + 1), 0xc3c5bf); pushTri(d, P(r, k), P(r + 1, k + 1), P(r, k + 1), 0xc3c5bf); } for (int k = 0; k < 3; k++) emitCyl(d, .07f, .07f, 5.6f, 6, 0x5a5d5a, true, mul(mRotZ(k * 2.1f), mul(mTrans(0, 2.2f, 2.8f), mRotX(1.05f)))); emitCyl(d, .4f, .3f, .9f, 10, 0x3a3d3b, true, mul(mTrans(0, 0, 4.6f), mRotX(PI_ / 2))); plXform(d, 0, mul(mTrans(0, 11.8f, .8f), mRotX(-.45f))); b.v.insert(b.v.end(), d.begin(), d.end()); });
    put(-17, 13, 0, [&](Bld& b) { bTank(b, 3.4f, 5); }); put(-9, 14.5f, 0, [&](Bld& b) { bTank(b, 3.4f, 5); }); put(1.5f, 12, .2f, [&](Bld& b) { bTruck(b, 0); }); put(1, 2.5f, 1.4f, [&](Bld& b) { bTruck(b, 1); }); put(20, 1, 0, [&](Bld& b) { bMast(b, 11); }); put(-20, 2, 1.57f, [&](Bld& b) { bMast(b, 11); }); for (Vert& q : o) q.a = 255;
  }
  allyMesh[0] = makeMesh(o); o.clear();
  {   // a four-engined turboprop transport, built like the jets: y forward, z up
    const uint32_t C = 0x8c949a, D = 0x747c82, L = 0xa9b0b4; { Finish f(PF_PAINT);
      plLoft(o, {{20.6f, .25f, .22f, 0, -.7f}, {19.9f, 1.1f, 1.0f, 0, -.55f}, {18.4f, 1.9f, 1.75f, 0, -.25f}, {16.2f, 2.5f, 2.45f, 0, .05f}, {13.5f, 2.75f, 2.75f, 0, .15f}, {-4, 2.75f, 2.75f, 0, .15f}, {-9, 2.5f, 2.3f, 0, .65f}, {-14, 1.75f, 1.55f, 0, 1.45f}, {-18.5f, .8f, .8f, 0, 2.2f}, {-20.4f, .2f, .3f, 0, 2.5f}}, 32, 2.25f, C);
      for (int s = -1; s <= 1; s += 2) plLoft(o, {{5.2f, .05f, .1f, s * 2.6f, -1.7f}, {4, .75f, .9f, s * 2.7f, -1.8f}, {-1.5f, .75f, .95f, s * 2.7f, -1.8f}, {-3.6f, .05f, .1f, s * 2.6f, -1.7f}}, 14, 2.5f, C);   // main-gear fairings
      auto wing = [&](float y0, float c0, float y1, float c1, float span, float z0, float z1, float th, uint32_t col, bool vert) { std::vector<Vert> w; std::vector<Sect> S; (void)S; const int N = 16, M = 6; auto P = [&](int k, int n) { float t = k / (float)M, c = lerpf(c0, c1, t), y = lerpf(y0, y1, t), a = n * 2 * PI_ / N, x = .5f + .5f * std::cos(a), yt = th * c * (1.48f * std::sqrt(x) - .63f * x - 1.76f * x * x + 1.42f * x * x * x - .51f * x * x * x * x); return V3(span * t, y - x * c, lerpf(z0, z1, t) + (a < PI_ ? yt : -yt)); }; for (int k = 0; k < M; k++) for (int n = 0; n < N; n++) { V3 a = P(k, n), b = P(k + 1, n), c = P(k + 1, n + 1), d = P(k, n + 1); pushTri(w, a, b, c, col); pushTri(w, a, c, d, col); } for (int n = 1; n + 1 < N; n++) pushTri(w, P(M, 0), P(M, n), P(M, n + 1), col);
        if (vert) for (Vert& q : w) { std::swap(q.x, q.z); std::swap(q.nx, q.nz); q.z += 0; } o.insert(o.end(), w.begin(), w.end()); };
      for (int s = -1; s <= 1; s += 2) { size_t s0 = o.size(); wing(4.6f, 6.2f, 3.4f, 3.0f, 25, 2.75f, 3.5f, .135f, C, false); wing(-14.4f, 4.4f, -15.6f, 2.4f, 9.4f, 2.6f, 2.9f, .11f, C, false); if (s < 0) for (size_t i = s0; i < o.size(); i++) { o[i].x = -o[i].x; o[i].nx = -o[i].nx; } }
      { std::vector<Vert> sv; sv.swap(o); wing(-11.6f, 7.0f, -15.4f, 3.4f, 9.6f, 0, 0, .10f, D, true); for (Vert& q : o) q.z += 2.2f; sv.insert(sv.end(), o.begin(), o.end()); o.swap(sv); }
      for (float x : PROP_X) { const float zc = 2.45f + std::fabs(x) * .03f; plLoft(o, {{9.2f, .42f, .42f, x, zc}, {8.8f, .72f, .78f, x, zc - .05f}, {7, .82f, .98f, x, zc - .1f}, {2.5f, .78f, .85f, x, zc}, {-1.6f, .3f, .3f, x, zc + .15f}}, 18, 2.2f, L); } }
    { Finish f(PF_MATT); for (float x : PROP_X) { const float zc = 2.45f + std::fabs(x) * .03f; plBox(o, x - .45f, 8.6f, zc - 1.12f, x + .45f, 9.0f, zc - .6f, 0x15171a); plBox(o, x - .84f, -.6f, zc + .1f, x - .7f, 1.4f, zc + .5f, 0x1c1a18); } }
    { Finish f(PF_GLASS); for (int k = -3; k <= 3; k++) { float a = k * .36f; emitBoxXf(o, .84f, .10f, .85f, mul(mTrans(std::sin(a) * 2.0f, 16.4f + std::cos(a) * 1.05f, 1.75f), mul(mRotZ(-a * .9f), mRotX(-.62f))), 0x121a20); } for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 4; k++) plBox(o, s * 2.74f - .05f, 10.f - k * 4.2f, .9f, s * 2.74f + .05f, 10.5f - k * 4.2f, 1.45f, 0x11171c); }
    plBox(o, -.12f, 3, 2.85f, .12f, 3.5f, 4.1f, D); for (int s = -1; s <= 1; s += 2) { plBox(o, s * 2.77f - .02f, 11.8f, -1.9f, s * 2.77f + .02f, 13.4f, .9f, plShade(C, .8f)); plBox(o, s * 2.78f - .02f, -3.2f, -.2f, s * 2.78f + .02f, -1.6f, 1.2f, 0x3f6f8c); plBox(o, s * 2.80f - .02f, -2.7f, .25f, s * 2.80f + .02f, -2.1f, .75f, 0xe6e8e6); }
    plFinish(o); for (Vert& q : o) { q.x = -q.x; q.nx = -q.nx; std::swap(q.y, q.z); std::swap(q.ny, q.nz); }
  }
  allyMesh[1] = makeMesh(o); o.clear();
  { Finish f(PF_MATT); for (int k = 0; k < 6; k++) { std::vector<Vert> b; plBox(b, -.17f, -.03f, .3f, .17f, .03f, 2.85f, 0x26282a); plBox(b, -.17f, -.035f, 2.6f, .17f, .035f, 2.87f, 0xc9a43a); plXform(b, 0, mul(mRotY(k * PI_ / 3), mRotZ(.5f))); o.insert(o.end(), b.begin(), b.end()); } emitCyl(o, .42f, .1f, .9f, 14, 0x3a3d40, true, mTrans(0, .35f, 0)); plXform(o, 0, mRotX(PI_ / 2)); }   // propeller, turning about z
  allyProp = makeMesh(o);
}
static void drawAlly() {
  if (!ally.on || (!ally.alive && ally.kind == 1)) return; buildAllyMeshes(); Mat m; m.vc = true; if (ally.kind == 1) m.metal = m.skin = true; if (ally.flash > 0) m.emis = rgbV(0xff4020) * .6f; if (!ally.alive) m.tint = V3(.22f, .20f, .19f); setMat(m);
  float yaw = std::atan2(ally.fwd.x, ally.fwd.z); float pitch = ally.kind == 1 ? -std::asin(clampf(ally.fwd.y, -1.f, 1.f)) : 0.f;
  const M4 M = mul(mTrans(ally.p.x, ally.p.y - (ally.kind ? 0.f : 1.2f), ally.p.z), mul(mRotY(yaw), mRotX(pitch))); drawMesh(allyMesh[ally.kind], M); if (ally.kind == 1) for (float x : PROP_X) drawMesh(allyProp, mul(M, mul(mTrans(x, 2.45f + std::fabs(x) * .03f, 9.2f), mRotZ(S.t * 43.f + x))));
}
static void paintCampaignRings();
static void missionInit() {
  ally = Ally(); mTime = 0; gMission = S.mode == MD_CAMPAIGN ? missionOf(S.level) : MS_STRIKE; S.ringI = 0; S.hasPrev = false; if (S.mode != MD_CAMPAIGN) return;
  float dk = SAVE.diff == 0 ? 1.f : SAVE.diff == 2 ? -1.f : 0.f;   // +1 easy, -1 hard, 0 normal
  if (gMission == MS_DEFEND) {
    ally.on = ally.alive = true; ally.kind = 0; ally.R = 27; ally.maxHp = ally.hp = (12 + 3 * dk) * (1.3f + .03f * (std::min(S.level, 30) - 1)); ally.p = V3(0, gH(0, 440) + 2.f, 440); ally.fwd = V3(0, 0, 1); mTotal = 65 + 12 * dk;
    toast("Stage " + std::to_string(S.level) + " - Defend the base" + (bossStage(S.level) ? " + BOSS" : ""), "Hold for " + std::to_string((int)mTotal) + " s - shoot the drones before they hit it", 3.2f);
  } else if (gMission == MS_ESCORT) {
    ally.on = ally.alive = true; ally.kind = 1; ally.R = 15; ally.maxHp = ally.hp = (12 + 3 * dk) * (1.3f + .03f * (std::min(S.level, 30) - 1)); ally.a = V3(-330, 0, 400); ally.b = V3(330, 0, -430);
    float top = 0; for (int i = 0; i <= 12; i++) { float t = i / 12.f; V3 q = ally.a + (ally.b - ally.a) * t; top = std::max(top, gH(q.x, q.z)); } ally.a.y = ally.b.y = std::max(95.f, top + 60.f);
    V3 d = ally.b - ally.a; ally.len = d.len(); ally.fwd = d.norm(); ally.speed = 26.f; ally.p = ally.a; ally.v = ally.fwd * ally.speed; mTotal = ally.len / ally.speed;
    toast("Stage " + std::to_string(S.level) + " - Escort the transport" + (bossStage(S.level) ? " + BOSS" : ""), "Keep the cargo plane alive to the far side", 3.2f);
  } else if (gMission == MS_RACE) {
    raceRings.clear(); const int N = 6; mTotal = 50 + 10 * dk;
    for (int k = 0; k < N; k++) { float th = 1.5708f + k * 6.2832f / N; V3 c(std::cos(th) * 300.f, 0, 200.f + std::sin(th) * 300.f); float top = gH(c.x, c.z); for (int q = 0; q < 8; q++) top = std::max(top, gH(c.x + std::cos(q * .785f) * 30, c.z + std::sin(q * .785f) * 30)); c.y = top + 50.f + 12.f * std::sin(k * 1.7f);
      RaceRing r; r.pos = c; r.dir = V3(-std::sin(th), 0, std::cos(th)).norm(); raceRings.push_back(r); }
    S.ringI = 0; paintRings();
    toast("Stage " + std::to_string(S.level) + " - Ring run" + (bossStage(S.level) ? " + BOSS" : ""), "Fly all " + std::to_string(N) + " rings in " + std::to_string((int)mTotal) + " s", 3.2f);
  }
}
static void missionComplete(const char* what) {
  if (ally.done) return; ally.done = true; sWin(); int bonus = 800 + 60 * S.level; S.score += bonus; award(bonus); toast(what, "Mission bonus +" + std::to_string(bonus), 2.6f);
  for (Enemy& e : enemies) if (e.alive) killEnemy(e, false);
  if (!bossBegin()) { int hb = S.hull * 250; S.score += hb; award(hb); S.clearT = 3; toast("Stage " + std::to_string(S.level) + " clear", "Hull bonus +" + std::to_string(hb), 2.8f); }
}
static void missionTick(float dt) {
  if (S.mode != MD_CAMPAIGN || gMission == MS_STRIKE || ally.done || bossActive() || S.clearT > 0) return;
  mTime += dt; ally.flash = std::max(0.f, ally.flash - dt);
  if (gMission == MS_DEFEND) { if (mTime >= mTotal) missionComplete("Base held"); }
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
