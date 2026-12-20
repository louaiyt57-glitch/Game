// ---------- power-ups: shot-down enemies sometimes drop a bobbing cartoon capsule. Fly through it (it is pulled towards you when close).
//   REPAIR +1 hull | SHIELD bubble 8 s | TRIPLE cannon spread 10 s | MISSILES reloaded at once | x2 SCORE 12 s
enum { PU_REPAIR, PU_SHIELD, PU_TRIPLE, PU_MISSILE, PU_DOUBLE, PU_N };
struct PowerUp { V3 p, v; int type = 0; float t = 0, life = 14.f; };
static std::vector<PowerUp> powerUps;
static const uint32_t PU_COL[PU_N] = {0x52e05a, 0x4ab4ff, 0xffd23a, 0xff7a2a, 0xc070ff};
static const char* const PU_NAME[PU_N] = {"REPAIR!", "SHIELD!", "TRIPLE GUN!", "MISSILES!", "DOUBLE SCORE!"};
static const char* const PU_TAG[PU_N] = {"+1", "S", "3", "M", "x2"};
static void clearPowerUps() { powerUps.clear(); shieldT = tripleT = doubleT = 0; pops.clear(); }
static void dropPowerUp(V3 p, float chance) {
  if (S.mode == MD_FREE || powerUps.size() >= 6 || frand() > chance) return;
  PowerUp u; u.p = p; u.v = V3(0, 6.f, 0);
  float w[PU_N] = {S.hull < cur().hull ? 2.2f : .4f, 1.2f, 1.6f, ammoLeft() < 2 ? 1.6f : .5f, 1.f}, sum = 0; for (float x : w) sum += x;   // repairs come more often when you are damaged
  float r = frand() * sum; for (int i = 0; i < PU_N; i++) { r -= w[i]; if (r <= 0) { u.type = i; break; } }
  powerUps.push_back(u);
}
static void grabPowerUp(const PowerUp& u) {
  switch (u.type) {
    case PU_REPAIR: S.hull = std::min(cur().hull, S.hull + 1); break;
    case PU_SHIELD: shieldT = 8.f; break;
    case PU_TRIPLE: tripleT = 10.f; break;
    case PU_MISSILE: mount[0] = mount[1] = true; mountAnim[0] = mountAnim[1] = 1; reloadT = 0; break;
    case PU_DOUBLE: doubleT = 12.f; break;
  }
  popScreen(PU_NAME[u.type], PU_COL[u.type], 1.f); sPing(); addFlare(u.p, 14.f, PU_COL[u.type], .2f);
  PEmit e; e.life = .5f; e.s0 = 2.f; e.s1 = 22.f; e.ease = true; e.c0 = 0xffffff; e.c1 = PU_COL[u.type]; e.a = .8f; pRing.emit(u.p, 0, 0, 0, e);
}
static void updatePowerUps(float dt) {
  shieldT = std::max(0.f, shieldT - dt); tripleT = std::max(0.f, tripleT - dt); doubleT = std::max(0.f, doubleT - dt);
  for (auto& u : powerUps) {
    u.t += dt; u.life -= dt; u.v = u.v * std::max(0.f, 1.f - 2.f * dt); u.p += u.v * dt;
    float g = gH(u.p.x, u.p.z) + 6.f; if (u.p.y < g) u.p.y = g;
    V3 d = shipPos - u.p; float dl = d.len();
    if (dl < 55.f && S.state == 1) u.p += d * (std::min(1.f, dt * (2.5f + 60.f / std::max(dl, 4.f))));   // magnet
    if (dl < 9.f + SHIP_S * 2.f && S.state == 1) { grabPowerUp(u); u.life = 0; }
  }
  powerUps.erase(std::remove_if(powerUps.begin(), powerUps.end(), [](const PowerUp& u) { return u.life <= 0; }), powerUps.end());
}
static void drawPowerUps() {
  if (powerUps.empty() && shieldT <= 0) return; buildEyeMesh();
  for (const PowerUp& u : powerUps) {
    float blink = u.life < 3.f && std::fmod(u.t, .25f) < .1f ? 0.f : 1.f; if (blink <= 0) continue;
    float bob = std::sin(u.t * 3.f) * .8f, sq = 1.f + .12f * std::sin(u.t * 9.f), r = 2.6f; V3 c = u.p + V3(0, bob, 0);   // jelly wobble
    Mat m; m.vc = true; m.tint = rgbV(PU_COL[u.type]); m.emis = rgbV(PU_COL[u.type]) * .35f; setMat(m); drawMesh(eyeMesh, mul(mTrans(c.x, c.y, c.z), mScale(r * sq, r / sq, r * sq)));
    Mat h; h.vc = true; h.unlit = true; h.tint = V3(1, 1, 1); setMat(h); V3 hp = c + V3(-.8f, 1.2f, 0); drawMesh(eyeMesh, mul(mTrans(hp.x, hp.y, hp.z), mScale(.6f, .45f, .6f)));   // shine
    Mat rg; rg.unlit = true; rg.tint = V3(1, 1, 1); rg.alpha = .8f; rg.blend = true; setMat(rg); drawMesh(ringMesh, mul(mTrans(c.x, c.y, c.z), mul(mRotY(u.t * 2.f), mul(mRotX(.5f), mScale(.42f, .42f, .42f)))));
    addFlare(c, 7.f, PU_COL[u.type], .05f);
  }
  if (shieldT > 0) {   // shield bubble around your plane
    float a = .22f + .1f * std::sin(S.t * 8.f); if (shieldT < 2.f && std::fmod(shieldT, .3f) < .12f) a *= .3f; float r = SHIP_S * 6.f;
    Mat b; b.vc = true; b.unlit = true; b.tint = rgbV(0x6ac8ff); b.alpha = a; b.blendAdd = true; b.depthWrite = false; setMat(b); drawMesh(eyeMesh, mul(mTrans(shipPos.x, shipPos.y, shipPos.z), mScale(r, r * .7f, r)));
  }
}
