// ---- gameplay: ship, effects, damage, abilities, physics, camera, perf, scene rendering
static const float SHIP_S = 1.9f, FL0 = -5.15f;   // the plane is big
static float shipK() { return pvOn ? 1.f : std::max(.5f, std::min(2.f, SAVE.size / 100.f)); }   // player-chosen rocket size
struct Toast { std::string a, b; float t = 0, dur = 0; };
static Toast toastS; static uint32_t flashCol = 0; static float flashA = 0;
static int gMission = MS_STRIKE; static void missionTick(float dt);
static void toast(const std::string& a, const std::string& b = "", float sec = 1.8f) { toastS.a = a; toastS.b = b; toastS.t = toastS.dur = sec; }
static void flash(uint32_t c, float a) { flashCol = c; flashA = a; }
static V3 camPos, camLook, camFwd, camUp(0, 1, 0); static float camFov = 62;
static const float ZERO3[3] = {0, 0, 0};
#ifdef BR_DBG
static std::function<void()> dbgScene;   // desktop harnesses: something extra to draw with the enemies
#endif

// ---------- ship meshes
static void addPlume(const M4& m, float x, float y, float z, float r, float len, V3 col, float heat, const V3* tail = nullptr); static void jetFxReset(); static V3 fireCol(V3 c); static V3 fireTail(V3 c); static V3 engLightC(1.f, .28f, .04f); static float fovKick = 0;   // jetfx.inc
static const float CL_BASE = 312.f, CL_TOP = 505.f;   // the cloud layer (clouds.inc)
static V3 shipTip(3.9f, -2.3f, 0);   // wingtip in the plane's own frame
static Mesh shipA, shipR, msA, msR; struct ShipSurf { int type; float side; V3 o, ax; Mesh m; }; static std::vector<ShipSurf> shipSurf; static float surfRoll = 0, surfPitch = 0, surfYaw = 0, gearK = 0;   // hinged surfaces of the player's plane and where they stand (-1..1), landing gear 0 up .. 1 down
static void shipSurfFree() { for (ShipSurf& s : shipSurf) s.m.release(); shipSurf.clear(); }
static bool shipBuilt = false; static int shipLookIdx = -1;
static bool wsOpen = false;   // workshop screen open (hangar sub-screen)
static int pvCat = -1, pvId = -1; static uint32_t shipAccC = 0xe23b2e, shipFlameC = 0xffa030; static float shipFlameK = 1; static bool shipFlameOwn = true;   // workshop preview override / colours of the built ship
static int lookKeyX(int af, int oc, int oi) { uint32_t h = (uint32_t)af + 7; for (int c = 0; c < CT_N; c++) h = h * 131u + (uint32_t)(SAVE.equip[c] + 2) * (partOwned(SAVE.equip[c]) ? 1u : 0u); h = h * 131u + (uint32_t)(oc + 2) * 977u + (uint32_t)(oi + 2); return (int)(h & 0x7fffffff); }
static int lookKey(int af) { return lookKeyX(af, pvCat, pvId); }
static void emitPrism(std::vector<Vert>& o, const float poly[4][2], float depth, const M4& xf, uint32_t col, float girth) {
  auto T = [&](float x, float y, float z) { V3 p(xf.m[0] * x + xf.m[4] * y + xf.m[8] * z + xf.m[12], xf.m[1] * x + xf.m[5] * y + xf.m[9] * z + xf.m[13], xf.m[2] * x + xf.m[6] * y + xf.m[10] * z + xf.m[14]); p.x *= girth; p.z *= girth; return p; };
  for (int s = 0; s < 2; s++) {
    float z = s ? depth / 2 : -depth / 2;
    V3 a = T(poly[0][0], poly[0][1], z), b = T(poly[1][0], poly[1][1], z), c = T(poly[2][0], poly[2][1], z), d = T(poly[3][0], poly[3][1], z);
    pushTri(o, a, b, c, col); pushTri(o, a, c, d, col);
  }
  for (int i = 0; i < 4; i++) {
    int j = (i + 1) % 4; V3 a = T(poly[i][0], poly[i][1], -depth / 2), b = T(poly[j][0], poly[j][1], -depth / 2), c = T(poly[j][0], poly[j][1], depth / 2), d = T(poly[i][0], poly[i][1], depth / 2);
    pushTri(o, a, b, c, col); pushTri(o, a, c, d, col);
  }
}
static void emitSlab(std::vector<Vert>& o, const std::vector<std::pair<float, float>>& P, float z0, float z1, int mode, uint32_t col, float off) {
  // flat extruded polygon. mode 0: polygon in (x,y), thickness along z. mode 1: polygon in (y,z), thickness along x (vertical fin)
  auto M = [&](const std::pair<float, float>& p, float w) { return mode == 0 ? V3(p.first, p.second, w) : V3(w + off, p.first, p.second); };
  int n = (int)P.size();
  for (int i = 1; i + 1 < n; i++) { pushTri(o, M(P[0], z1), M(P[i], z1), M(P[i + 1], z1), col); pushTri(o, M(P[0], z0), M(P[i + 1], z0), M(P[i], z0), col); }
  for (int i = 0; i < n; i++) { int j = (i + 1) % n; V3 a0 = M(P[i], z0), b0 = M(P[j], z0), b1 = M(P[j], z1), a1 = M(P[i], z1); pushTri(o, a0, b0, b1, col); pushTri(o, a0, b1, a1, col); }
}
#include "planes.inc"
#include "vehicles.inc"
static void enemyBlast(V3 p, float r, float dmg); static bool missileHitsEnemy(V3 p, float r); static bool bossBegin(); static bool noseAssist(V3& want); static bool missileAssist(V3 p, V3 d, V3& want);   // defined in enemy.inc
static void buildShip(int ri) {
  const Look LKB = composeLook(ri, pvCat, pvId); const Rocket& R = LKB.R; shipA.release(); shipR.release(); msA.release(); msR.release(); shipLookIdx = lookKey(ri); shipAccC = R.acc; shipFlameC = LKB.flame; shipFlameK = R.flame; shipFlameOwn = LKB.flame == AF_FLAME[ri % RK_N];
  const uint32_t DK = 0x2a2d31, WH = 0xdadee2, GL = LKB.glass; const float g = R.girth;
  { // ---- missile: the classic rocket model, drawn when the player fires and steers it
    std::vector<Vert> va, vr;
    emitLathe(va, {{0, -3.2f}, {.5f, -3.2f}, {.62f, -2.9f}, {.62f, 2.4f}}, 16, R.body, 0, g, 1);
    std::vector<std::pair<float, float>> np; for (int k = 0; k <= 9; k++) { float t = k / 9.f; np.push_back({.62f * std::sqrt(1 - t * t) * (1 - .12f * t), t * 3.1f}); }
    emitLathe(vr, np, 16, R.acc, 2.4f, g, R.nose);
    auto ring = [&](std::vector<Vert>& o, float y, float h, float r, uint32_t c) { emitCyl(o, r * g, r * g, h, 16, c, true, mTrans(0, y, 0)); };
    ring(vr, 1.7f, .28f, .645f, R.acc); ring(va, 1.25f, .1f, .645f, WH); ring(va, -1.6f, .3f, .645f, DK); ring(va, -.3f, .06f, .635f, DK);
    emitLathe(va, {{.34f, -3.2f}, {.46f, -3.55f}, {.62f, -3.95f}}, 14, DK, 0, g, 1);
    static const float fin[4][2] = {{.55f, 0}, {2.1f, -1.4f}, {2.1f, -2.4f}, {.55f, -2.4f}}, can[4][2] = {{.55f, 0}, {1.25f, -.45f}, {1.25f, -.95f}, {.55f, -.95f}};
    for (int k = 0; k < 4; k++) {
      emitPrism(vr, fin, .09f, mul(mTrans(0, -.8f, 0), mRotY(k * PI_ / 2)), R.acc, g);
      emitPrism(va, can, .07f, mul(mTrans(0, 2.1f, 0), mRotY(k * PI_ / 2 + PI_ / 4)), DK, g);
    }
    plFinish(va); plFinish(vr); msA = makeMesh(va); msR = makeMesh(vr);
  }
  { // ---- the player's plane: one hand-built model per airframe (planes.inc)
    std::vector<Vert> va, vr; std::vector<PSurf> mv; buildPlaneMesh(ri % RK_N, LKB, va, vr, &mv); shipA = makeMesh(va); shipR = makeMesh(vr); shipSurfFree();
    for (PSurf& q : mv) { ShipSurf t; t.type = q.type; t.side = q.side; t.o = q.o; t.ax = q.ax; t.m = makeMesh(q.v); shipSurf.push_back(t); }
    float best = 0; for (auto* o : {&va, &vr}) for (const Vert& v : *o) if (v.x - .02f * v.y > best) { best = v.x - .02f * v.y; shipTip = V3(v.x, v.y, v.z); }   // rearmost point of the wingtip: where the vapour trail starts
  }
}

// planes parked on the airbase apron: destructible scenery that shares two meshes
static void parkedPlane(Gen& G, Rng& rnd, float x, float y, float z, float yaw) {
  if (parkEpoch != glEpoch) { parkEpoch = glEpoch; std::vector<EngPt> se = shipEng; float a0 = mntX, b0 = mntY, c0 = mntZ; for (int i = 0; i < 2; i++) { Look L; L.R = RK[i ? 2 : 0]; L.R.body = i ? 0x7c8474 : 0x8d949b; L.R.acc = i ? 0x565e4c : 0x5a646e; L.flame = 0x141414; std::vector<Vert> va, vr; std::vector<PSurf> mv; buildPlaneMesh(i ? 2 : 0, L, va, vr, &mv); for (PSurf& q : mv) va.insert(va.end(), q.v.begin(), q.v.end()); parkA[i] = makeMesh(va); parkR[i] = makeMesh(vr); parkLA[i] = makeMesh(plLod(va, .24f)); parkLR[i] = makeMesh(plLod(vr, .24f)); } shipEng = se; mntX = a0; mntY = b0; mntZ = c0; }
  const int k = (int)(rnd() * 2) & 1; Target* t = G.newTarget(x / WK, z / WK); t->nm = "Plane"; t->deco = true; t->tilt = (rnd() - .5f) * 2; const float s = 1.55f / WK; const M4 loc = mul(mTrans(0, 1.62f * s, 0), mul(mRotY(yaw), mul(mScale(s, s, s), mRotX(-PI_ / 2))));
  for (int q = 0; q < 2; q++) { Part p; p.mesh = q ? &parkR[k] : &parkA[k]; p.lo = q ? &parkLR[k] : &parkLA[k]; p.mat.vc = true; p.mat.metal = p.mat.skin = true; p.local = loc; t->parts.push_back(p); }
  t->h = 5 / WK; t->w = t->d = 14 / WK; t->hp = t->maxHp = 1; t->gy = y; t->b = {(x - 5) / WK, (x + 5) / WK, y / WK, (y + 4.5f) / WK, (z - 5) / WK, (z + 5) / WK}; t->center = V3(x / WK, (y + 2.2f) / WK, z / WK);
}
// ---------- debris + delayed actions
struct Debris { V3 pos, vel, spin, rot, sc; float life = 0; uint32_t tr = 0; };
static Debris debris[54]; static Mesh cubeMesh;
static void spawnDebris(V3 pos, int n, float spd) {
  for (int i = 0; i < n; i++) {
    Debris* d = nullptr; for (auto& x : debris) if (x.life <= 0) { d = &x; break; } if (!d) return;
    d->pos = pos; float s = .35f + frand() * .9f; d->sc = V3(s, s * (.18f + frand() * .25f), s * (.5f + frand() * .5f));   // torn plates, not boxes
    float k = spd * (.5f + frand()); d->vel = V3(frand() - .5f, frand() * .9f + .2f, frand() - .5f) * k;
    d->spin = V3(frand() * 8 - 4, frand() * 8 - 4, frand() * 8 - 4); d->rot = V3(); d->life = 1.8f + frand() * 1.2f; d->tr = 0;
  }
}
static void updateDebris(float dt) {
  for (auto& d : debris) {
    if (d.life <= 0) continue; d.life -= dt; d.vel.y -= 26 * dt; d.pos += d.vel * dt;
    { float gyd = gH(d.pos.x, d.pos.z) + .4f; if (d.pos.y < gyd) { d.pos.y = gyd; d.vel.y *= -.3f; d.vel.x *= .6f; d.vel.z *= .6f; } }
    d.rot += d.spin * dt; if (d.life < .5f) d.sc = d.sc * .95f;
    if (d.life > .9f && Q() > 0 && frand() < 14.f * dt * Q()) { if (frand() < .4f) { PEmit f; f.life = .35f; f.s0 = 1.1f; f.s1 = .3f; f.c0 = 0xffb050; f.c1 = 0xc02a08; f.a = .7f; pGlow.emit(d.pos, 0, 0, 0, f); } }
  }
}
struct Delayed { float t; int kind; Target* tg; V3 pos; float size; };
static std::vector<Delayed> delayed;
static bool targetExists(Target* t) { return std::find(targets.begin(), targets.end(), t) != targets.end(); }

static void openResults(); static void stageStatsReset();   // stage results (further down)
#include "vfx.inc"

// ---------- input state (written by ui.inc)
struct Stick { int id = -1; float ox = 0, oy = 0, x = 0, y = 0; };
static Stick stick; static bool btnBoost = false; static int orbId = -1; static float orbX = 0, orbY = 0;
static V3 AIM(0, 0, -1);
struct CtrlP { float yl, rate, vl, vb, cb; };
static const CtrlP CTRL[5] = {{3.4f, 2.5f, 2.6f, 2.0f, .5f}, {7, 2.4f, 10, 8, .2f}, {3, 3.4f, .7f, .55f, .9f}, {3.4f, 2.5f, 5, 4, .5f}, {4.5f, 2.3f, 5, 4, .3f}};
static float angDiff(float a) { while (a > PI_) a -= 2 * PI_; while (a < -PI_) a += 2 * PI_; return a; }
static V3 rotAxis(V3 v, V3 k, float a) { float c = std::cos(a), s = std::sin(a); return v * c + k.cross(v) * s + k * (k.dot(v) * (1 - c)); }   // Rodrigues rotation of v about unit axis k
static bool inShadow = false;
#include "wreck.inc"
static bool shipBasisOn = false; static float gRollV = 0, gPitchV = 0, gTurnW = 0;   // pilot flight: the plane's attitude is the basis (fwdV, rgtV, upV), not yaw/pitch angles
static M4 attBasisM() { M4 r; r.m[0] = rgtV.x; r.m[1] = rgtV.y; r.m[2] = rgtV.z; r.m[4] = upV.x; r.m[5] = upV.y; r.m[6] = upV.z; r.m[8] = -fwdV.x; r.m[9] = -fwdV.y; r.m[10] = -fwdV.z; return r; }

// ---------- missile: fired from the plane, then steered by the player until it detonates
struct Missile { bool on = false; V3 p, d; float yaw = 0, pitch = 0, yawV = 0, pitchV = 0, sx = 0, sy = 0, speed = 0, life = 0, roll = 0; int side = 0; };
static Missile ms; static uint32_t msTrail = 0; static float fireCd = 0, reloadT = 0, mountAnim[2] = {1, 1}; static bool mount[2] = {true, true};   // two missiles hang under the wings (0 = right, 1 = left)
static const float RELOAD_T = 4.f;
static int ammoLeft() { return (mount[0] ? 1 : 0) + (mount[1] ? 1 : 0); }
static const float MSL_LIFE = 7.f, MSL_CD = 3.5f, PL_SPD = 1.45f;   // PL_SPD: the plane is faster than the old rocket
static V3 focusPos() { return ms.on ? ms.p : shipPos; }
static bool planeSafe() { return pvOn || S.invuln > 0 || S.mode == MD_FREE || ms.on; }

// ---------- clones (replicator)
struct Clone { V3 p, d; float life; uint32_t tr = 0; bool ghost = false; int from = -1; };   // ghost: another player's, only for show
static bool cloneHunt(Clone& c, float dt); static void pvEvent(int type, V3 p);   // pvp.inc
static std::vector<Clone> clones;
static int livePlay() { return S.state == 1 && !S.pause && !pvDead && !pvOver; }

static void award(int pts) { int c = (int)(pts / 5 * (SAVE.diff == 0 ? .8f : SAVE.diff == 2 ? 1.25f : 1.f)); SAVE.coins += c; S.runCoins += c; saveGame(); }
static bool hitTarget(Target* t, V3 p, float R) {
  if (t->tank) { float dx = p.x - t->center.x, dz = p.z - t->center.z, rr = 6.4f + R; return dx * dx + dz * dz < rr * rr && p.y < t->gy + 7 + R; }
  const AABB& b = t->b;
  if (p.x < b.x0 - R || p.x > b.x1 + R || p.y < b.y0 - R || p.y > b.y1 + R || p.z < b.z0 - R || p.z > b.z1 + R) return false;
  float dx = p.x - clampf(p.x, b.x0, b.x1), dy = p.y - clampf(p.y, b.y0, b.y1), dz = p.z - clampf(p.z, b.z0, b.z1); return dx * dx + dy * dy + dz * dz < R * R;
}
static std::string padN(int n, int w) { char b[32]; std::snprintf(b, 32, "%0*d", w, n); return b; }
static void destroyTarget(Target* t, bool viaAoe = false) {
  if (!t->alive) return;
  t->alive = false; for (auto& p : t->parts) if (p.type != PT_NORMAL) p.visible = false;
  S.combo = S.comboT > 0 ? std::min(4, S.combo + 1) : 1; S.comboT = 7; if (!t->deco) S.kills++;
  bool freeM = S.mode == MD_FREE; int pts = (t->deco ? 150 : t->tank ? 400 : t->house ? 300 : 500) * S.combo;
  if (!freeM) { S.score += pts; award(pts); }
  if (t->tank) { explode(t->center, 2.6f); spawnDebris(t->center, 12, 28); t->visible = false; }
  else {
    t->cT = 0; explode(t->center, t->house ? 2.6f : 4);
    for (int i = 1; i <= (t->house ? 2 : 3); i++) { V3 p(t->center.x + (frand() - .5f) * t->w, frand() * t->h, t->center.z + (frand() - .5f) * t->d); delayed.push_back({i * .17f, 1, nullptr, p, 2}); }
    spawnDebris(t->center, t->house ? 9 : 16, 34);
  }
  if (cur().aoe && !viaAoe) for (Target* o : targets) if (o->alive && o->center.dist(t->center) < 60) delayed.push_back({.16f, 2, o, V3(), 0});
  if (S.mode == MD_HOUSES && !t->deco) S.timeLeft = std::min(120.f, S.timeLeft + 2);
  if (S.mode == MD_ENDLESS && !t->deco && S.kills % 6 == 0) S.hull = std::min(cur().hull, S.hull + 1);
  std::string cmb = S.combo > 1 ? "  x" + std::to_string(S.combo) : "";
  std::string nmDown = t->nm.empty() ? "" : t->nm + " down";
  if (t->deco) { if (!freeM) toast(nmDown.empty() ? "Outpost down" : nmDown, "+" + std::to_string(pts) + cmb, .9f); }
  else if (S.mode == MD_CAMPAIGN && gMission != MS_STRIKE) toast(!nmDown.empty() ? nmDown : t->tank ? "Tank down" : "Target down", "+" + std::to_string(pts) + cmb, 1.f);
  else if (S.mode == MD_CAMPAIGN) {
    int left = 0; for (Target* x : targets) if (x->alive && !x->deco) left++;
    if (left > 0) toast(!nmDown.empty() ? nmDown : t->tank ? "Tank down" : "Target down", "+" + std::to_string(pts) + cmb + " - " + std::to_string(left) + " left", 1.4f);
    else if (!bossBegin()) { int bonus = S.hull * 250; S.score += bonus; award(bonus); S.clearT = 3; toast("Stage " + std::to_string(S.level) + " clear", "Hull bonus +" + std::to_string(bonus), 2.8f); }
  } else if (!freeM) toast(!nmDown.empty() ? nmDown : t->tank ? "Tank down" : t->house ? "Camp down" : "Target down", "+" + std::to_string(pts) + cmb, 1.f);
}
static void damageTarget(Target* t, int amt, V3 pos) {
  if (!t->alive) return;
  if (t->hp == 0) { t->maxHp = t->hp = t->tank ? 1 : t->house ? 3 : 4; }
  t->hp -= amt; if (t->hp <= 0) { destroyTarget(t); return; }
  if (!t->hasB0) { t->b0 = t->b; t->cy0 = t->center.y; t->hasB0 = true; }
  float frac = (float)t->hp / t->maxHp, hf = .35f + .65f * frac; t->hf = hf; t->tiltNow = (1 - frac) * .22f; t->smolder = 1 - frac;
  t->ysc = hf; t->rotZ = t->tilt * t->tiltNow; t->b.y1 = t->gy + (t->b0.y1 - t->gy) * hf; t->center.y = t->gy + (t->cy0 - t->gy) * hf;
  if (t->house && t->roofPart >= 0) t->parts[t->roofPart].visible = false;
  explode(pos, .9f); spawnDebris(pos, 7, 24);
  if (S.mode != MD_FREE) toast(!t->nm.empty() ? t->nm + " damaged" : t->deco ? "Outpost damaged" : t->house ? "Camp damaged" : "Target damaged", std::to_string(t->hp) + (t->hp > 1 ? " hits" : " hit") + " left", .75f);
}
static bool driving(); static void driveReset(); static float plHitDrive();
static void dodge() {
  if (!livePlay() || driving() || S.dodgeCd > 0 || ms.on) return;
  const Rocket& R = cur(); float ix = stick.x;
  S.dodgeDir = std::fabs(ix) > .2f ? (ix > 0 ? 1.f : -1.f) : (frand() < .5f ? -1.f : 1.f);
  S.dodgeT = .38f; S.dodgeCd = R.dcd; S.invuln = std::max(S.invuln, .55f); sWhoosh();
  vel += rgtV * (S.dodgeDir * 36);
  sparkBurst(shipPos, -rgtV.x * S.dodgeDir, 0, -rgtV.z * S.dodgeDir, 10);
}
static void special() {
  const Rocket& R = cur(); if (!livePlay() || driving() || !R.special || S.spCd > 0) return;
  S.spCd = R.cd;
  if (R.special == SP_CLONE) {
    for (float off : {-.3f, 0.f, .3f}) {
      V3 d = rotAxis(fwdV, upV, off); if (off == 0.f) d = rotAxis(d, rgtV, .06f); clones.push_back({shipPos + fwdV * 2, d, 6});
    }
    sWhoosh(); toast("Clones away", "3 homing rockets", 1.2f); pvEvent(EV_CLONES, shipPos);
  } else if (R.special == SP_NOVA) {
    addShell(shipPos, 6.f, 130.f, .85f, 0xff4fa4, .95f); for (int i = 0; i < 2; i++) { PEmit e; e.life = .6f + .25f * i; e.s0 = 6; e.s1 = 210 - 60 * i; e.ease = true; e.c0 = 0xff8ac8; e.c1 = 0xff1f80; e.a = .75f - .2f * i; e.pw = 1.3f; pRing.emit(shipPos, 0, 0, 0, e); } addWave(shipPos, 120.f, .7f, .030f); for (int i = 0; i < (int)(46 * Q()); i++) { const V3 d = vDir(); PEmit e; e.life = .45f + .5f * vr(); e.s0 = .5f; e.s1 = .15f; e.stretch = .05f; e.c0 = 0xffd0ea; e.c1 = 0xff2f8a; e.a = 1; e.drag = .8f; const float sp = 60 + 90 * vr(); pGlow.emit(shipPos + d * 6.f, d.x * sp, d.y * sp, d.z * sp, e); }
    explode(shipPos, 1.5f); flash(0xff3f9a, .35f); enemyBlast(shipPos, 150, 12);
    for (Target* t : targets) { if (!t->alive) continue; float d = t->center.dist(shipPos); if (d < (t->tank ? 170 : 130)) delayed.push_back({(40 + d * 6) / 1000.f, 0, t, t->center, 0}); }
    toast("Nova", "Shockwave", 1.f); pvEvent(EV_NOVA, shipPos);
  } else if (R.special == SP_WARP) { S.warpT = 2.5f; S.invuln = std::max(S.invuln, 2.7f); sWhoosh(); flash(0x9ad0ff, .4f); toast("Light speed", "Nothing can touch you", 1.3f); }
}
static void updateDelayed(float dt) {
  for (size_t i = delayed.size(); i-- > 0;) {
    delayed[i].t -= dt; if (delayed[i].t > 0) continue; Delayed d = delayed[i]; delayed.erase(delayed.begin() + i);
    if (d.kind == 1) { if (S.state != 0) explode(d.pos, d.size); }
    else if (d.tg && targetExists(d.tg) && d.tg->alive && S.state == 1) { if (d.kind == 0) damageTarget(d.tg, 3, d.pos); else destroyTarget(d.tg, true); }
  }
}
static void updateClones(float dt) {
  for (size_t i = clones.size(); i-- > 0;) {
    Clone& c = clones[i]; c.life -= dt; Target* best = nullptr; float bd = 420;
    for (Target* t : targets) { if (!t->alive) continue; float dd = t->center.dist(c.p); if (dd < bd) { bd = dd; best = t; } }
    const bool struck = pvOn && cloneHunt(c, dt);
    if (best) { V3 tr = (best->center - c.p).norm(); float k = 1 - std::exp(-dt * 2.4f); c.d = (c.d * (1 - k) + tr * k).norm(); }
    c.p += c.d * (72 * dt);
    if (Q() > 0) { trailFeed(c.tr, TS_CLONE, c.p - c.d * 3.f, V3()); PEmit e; e.life = .07f; e.s0 = 3.0f; e.s1 = 2.2f; e.c0 = 0xbfffd8; e.c1 = 0x2fd08a; e.a = .8f; pGlow.emit(c.p - c.d * 2.4f, 0, 0, 0, e); }
    bool dead = struck;
    for (Target* t : targets) if (t->alive && hitTarget(t, c.p, 2.4f)) { damageTarget(t, 2, c.p); dead = true; break; }
    if (!dead) for (Chunk* ch : chunks) { for (auto& b : ch->ob) if (c.p.x > b.x0 - 1 && c.p.x < b.x1 + 1 && c.p.y > b.y0 - 1 && c.p.y < b.y1 + 1 && c.p.z > b.z0 - 1 && c.p.z < b.z1 + 1) { dead = true; break; } if (dead) break; }
    if (!dead && (c.p.y < gH(c.p.x, c.p.z) + 1 || c.life <= 0)) dead = true;
    if (dead) { explode(c.p, 1.1f); clones.erase(clones.begin() + i); }
  }
}

// ---------- missile control
static void endMissile(V3 p, Target* direct) {
  ms.on = false; fireCd = .9f; S.snap = true; if (ammoLeft() == 0) { reloadT = RELOAD_T * look().mRel; toast("Reloading missiles", "", 1.2f); }
  const float bl = look().blast; explode(p, 2.8f * std::sqrt(bl)); flash(0xffd9a0, .35f);
  for (Target* t : targets) {   // blast wave hurts what is near the impact
    if (!t->alive || t == direct) continue; float d = t->center.dist(p);
    if (d < 38 * bl + (t->tank ? 6.f : std::max(t->w, t->d) * .3f)) delayed.push_back({(30 + d * 5) / 1000.f, 0, t, t->center, 0});
  }
  enemyBlast(p, 38 * bl + 14, 9.f);
}
static void fireMissile() {
  if (!livePlay() || driving()) return;
  if (ms.on) { endMissile(ms.p, nullptr); return; }   // second press detonates
  if (ammoLeft() == 0) { toast("Reloading", "", .6f); return; }
  if (fireCd > 0) return;
  int side = mount[0] ? 0 : 1; mount[side] = false; mountAnim[side] = 0; ms.side = side;
  V3 rt = rgtV, up = upV;
  ms.on = true; ms.p = shipPos + rt * ((side ? -1.f : 1.f) * mntX * SHIP_S * shipK()) + up * (mntZ * SHIP_S * shipK()) + fwdV * (mntY * SHIP_S * shipK() + 3.f); ms.yaw = std::atan2(-fwdV.x, -fwdV.z); ms.pitch = std::asin(clampf(fwdV.y, -1.f, 1.f)); ms.yawV = ms.pitchV = 0; ms.sx = ms.sy = 0; ms.roll = 0;
  ms.speed = std::max(vel.len() * 1.15f, 110.f) * look().mSpd; ms.life = MSL_LIFE; ms.d = fwdV; stick.x = stick.y = 0;
  sWhoosh(); flash(0xffffff, .15f); toast("Missile away", "Steer it - press again to detonate", 1.6f);
}
static void updateMissile(float dt) {
  float sens = SAVE.set.sens / 100.f, ix = clampf(stick.x, -1, 1), iy = clampf(stick.y, -1, 1);
  ix = (ix < 0 ? -1.f : 1.f) * std::pow(std::fabs(ix), 1.25f); iy = (iy < 0 ? -1.f : 1.f) * std::pow(std::fabs(iy), 1.25f);
  float k = std::min(1.f, dt * 9); ms.sx += (ix - ms.sx) * k; ms.sy += (iy - ms.sy) * k;
  float ka = 1 - std::exp(-dt * 7);
  ms.yawV += (-ms.sx * 2.9f * sens - ms.yawV) * ka; ms.pitchV += (-ms.sy * 2.5f * sens - ms.pitchV) * ka;
  ms.yaw += ms.yawV * dt; ms.pitch = clampf(ms.pitch + ms.pitchV * dt, -1.45f, 1.45f);
  { V3 aw; if (missileAssist(ms.p, ms.d, aw)) {   // soft homing: weaker the harder the player steers
      float steer = 1.f - std::min(1.f, (std::fabs(ms.sx) + std::fabs(ms.sy)) * 1.2f), k2 = std::min(1.f, dt * 2.6f) * (.3f + .7f * steer);
      ms.yaw += angDiff(std::atan2(-aw.x, -aw.z) - ms.yaw) * k2; ms.pitch = clampf(ms.pitch + (std::asin(clampf(aw.y, -.99f, .99f)) - ms.pitch) * k2, -1.45f, 1.45f); } }
  ms.speed += ((btnBoost ? 175.f : 118.f) - ms.speed) * std::min(1.f, dt * 2.5f);
  ms.roll += (ms.yawV * .6f - ms.roll) * std::min(1.f, dt * 6);
  ms.d = mDir(mEulerYXZ(ms.pitch, ms.yaw, 0), V3(0, 0, -1)); ms.life -= dt;
  int steps = std::max(1, (int)std::ceil(ms.speed * dt / 3)); float sdt = dt / steps; Target* hitT = nullptr; bool dead = false;
  for (int st = 0; st < steps && !dead; st++) {
    ms.p += ms.d * (ms.speed * sdt);
    for (Target* t : targets) if (t->alive && hitTarget(t, ms.p, 2.2f)) { hitT = t; dead = true; break; }
    if (!dead) for (Chunk* ch : chunks) { for (auto& b : ch->ob) if (ms.p.x > b.x0 - 1 && ms.p.x < b.x1 + 1 && ms.p.y > b.y0 - 1 && ms.p.y < b.y1 + 1 && ms.p.z > b.z0 - 1 && ms.p.z < b.z1 + 1) { dead = true; break; } if (dead) break; }
    if (!dead && missileHitsEnemy(ms.p, 2.2f)) dead = true;
    if (!dead && ms.p.y < gH(ms.p.x, ms.p.z) + 1.2f) dead = true;
  }
  if (!dead && ms.life <= 0) dead = true;
  float q = Q();
  if (q > 0) {
    V3 tp = ms.p - ms.d * 2.6f; trailFeed(msTrail, TS_MYMSL, tp - ms.d * 2.f, ms.d * -5.f);
    { PEmit g; g.life = .06f; g.s0 = 3.6f; g.s1 = 4.2f; g.c0 = 0xffe8b8; g.c1 = 0xff6a20; g.a = .8f; pGlow.emit(tp, 0, 0, 0, g); }   // glowing motor
    if (vr() < .7f * q) { PEmit sm; sm.life = .9f; sm.s0 = .7f; sm.s1 = 3.4f; sm.ease = true; sm.spin = 1.f; sm.c0 = 0xd2cec8; sm.c1 = 0xb0aca6; sm.a = .26f; sm.drag = 1.2f; pSmoke.emit(tp - ms.d * (2.f + 3.f * vr()), -ms.d.x * 5 + vr() * 2 - 1, .4f + vr(), -ms.d.z * 5 + vr() * 2 - 1, sm); }   // seen from behind, the ribbon alone would be a line
  }
  env.pl1 = ms.p; env.pi1 = 1.6f; env.pr1 = 34; engLightC = V3(1.f, .32f, .06f);
  if (dead) { if (hitT) damageTarget(hitT, 6, ms.p); endMissile(ms.p, hitT); }
}

// ---------- flow
static void recordBest() {
  int id = S.mode; if (id == MD_FREE) return;
  if (id == MD_RACE) { if (S.raceDone) { float& b = SAVE.raceBest[SAVE.map]; float tt = std::round(S.raceT * 10) / 10; if (b <= 0 || tt < b) b = tt; } }
  else { int k = id == MD_CAMPAIGN ? 0 : id == MD_ENDLESS ? 1 : 2; if (S.score > SAVE.best[k]) SAVE.best[k] = S.score; }
  saveGame();
}
static void resetShip() {
  S.orbYaw = 0; S.orbPit = .1f; AIM = V3(0, 0, -1); shipPos = S.inf ? V3(0, 45, 0) : V3(0, 40, 330 * 1.7f);
  S.yaw = 0; S.pitch = 0; S.yawV = S.pitchV = 0; S.sx = S.sy = S.roll = 0; S.speed = 36; vel = V3(0, 0, -36); S.throttle = .7f; S.grounded = false; S.dodgeT = 0; S.dodgeCd = 0; S.spCd = 0; S.warpT = 0; S.invuln = 1.2f; S.energy = 1;
  fwdV = V3(0, 0, -1); rgtV = V3(1, 0, 0); upV = V3(0, 1, 0); gRollV = gPitchV = 0; shipBasisOn = SAVE.set.ctrl == 4;
  knockV = V3(); S.snap = true; driveReset(); clones.clear(); ms.on = false; fireCd = 0; reloadT = 0; mount[0] = mount[1] = true; mountAnim[0] = mountAnim[1] = 1; S.dmgAcc = 0;
}
static bool shipVisible = false; static float shipScale = SHIP_S, shipPitch = 0, shipYaw = 0, shipBodyRoll = 0; static float nightK = 0;   // 1 on moonlit maps
static float flameLen = 1, burnK = .3f;   // burnK: how hard the engines burn, 0..1, follows throttle and boost
static int shipLook = 0;
static M4 shipRotM() { return shipBasisOn ? attBasisM() : mEulerYXZ(shipPitch, shipYaw, 0); }
static V3 shipLocal(V3 pos, float lx, float ly, float lz) {   // plane-local point -> world, with the same transform the plane is drawn with
  M4 m = mul(mTrans(pos.x, pos.y, pos.z), mul(shipRotM(), mul(mScale(shipScale, shipScale, shipScale), mul(mRotZ(shipBodyRoll), mRotX(-PI_ / 2)))));
  return V3(m.m[0] * lx + m.m[4] * ly + m.m[8] * lz + m.m[12], m.m[1] * lx + m.m[5] * ly + m.m[9] * lz + m.m[13], m.m[2] * lx + m.m[6] * ly + m.m[10] * lz + m.m[14]);
}
static void endRun(const char* kick, const char* title) {
  if (S.state != 1) return; S.state = 2; S.deadT = 1.2f; S.endKick = kick; S.endTitle = title; shipVisible = false; clones.clear(); ms.on = false; recordBest();
}
static void wreckPlayer(); static void wreckShipBuild();
static void die() { wreckPlayer(); S.state = 2; S.deadT = 1.5f; S.endKick = "Hull breached"; S.endTitle = "Run Over"; shipVisible = false; clones.clear(); ms.on = false; explode(shipPos, 3.4f); flash(0xff3a1a, .7f); recordBest(); }
static void hitObstacle(float nx, float ny, float nz) {
  if (SAVE.set.ctrl == 4) {   // free flight: slow touches just slide/bounce, only fast impacts hurt
    V3 n(nx, ny, nz); float vn = -vel.dot(n);
    if (vn > 0) vel += n * (vn * 1.35f);
    if (vn < 12) { if (vn > 4) sparkBurst(shipPos, nx, ny, nz, 4); return; }
    knockV = n * 10; sparkBurst(shipPos, nx, ny, nz, 18); if (pvOn) { pvCrash(vn); return; }
    if (planeSafe()) return;
    S.hull--; S.invuln = 1.5f; if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + .9f); flash(0xe23b2e, .55f); sThud(); if (S.hull <= 0) die(); return;
  }
  knockV = V3(nx, ny, nz) * 26; S.speed *= .5f; vel = vel * .55f; sparkBurst(shipPos, nx, ny, nz, 18); if (pvOn) { pvCrash(45); return; }
  if (planeSafe()) return;
  S.hull--; S.invuln = 1.5f; if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + .9f); flash(0xe23b2e, .55f); sThud();
  if (S.hull <= 0) die();
}
static void collideWorld(float R) {
  V3& p = shipPos;
  for (Chunk* ch : chunks) for (auto& b : ch->ob) {
    if (p.x < b.x0 - R || p.x > b.x1 + R || p.y < b.y0 - R || p.y > b.y1 + R || p.z < b.z0 - R || p.z > b.z1 + R) continue;
    float cx = clampf(p.x, b.x0, b.x1), cy = clampf(p.y, b.y0, b.y1), cz = clampf(p.z, b.z0, b.z1), dx = p.x - cx, dy = p.y - cy, dz = p.z - cz, d2 = dx * dx + dy * dy + dz * dz;
    if (d2 >= R * R) continue;
    float nx, ny, nz, push;
    if (d2 > 1e-6f) { float d = std::sqrt(d2); nx = dx / d; ny = dy / d; nz = dz / d; push = R - d + .05f; }
    else {
      float c[6][4] = {{p.x - b.x0, -1, 0, 0}, {b.x1 - p.x, 1, 0, 0}, {p.y - b.y0, 0, -1, 0}, {b.y1 - p.y, 0, 1, 0}, {p.z - b.z0, 0, 0, -1}, {b.z1 - p.z, 0, 0, 1}};
      int bi = 0; for (int i = 1; i < 6; i++) if (c[i][0] < c[bi][0]) bi = i;
      nx = c[bi][1]; ny = c[bi][2]; nz = c[bi][3]; push = c[bi][0] + R + .05f;
    }
    p.x += nx * push; p.y += ny * push; p.z += nz * push; hitObstacle(nx, ny, nz); return;
  }
}
static void collideTargets(float R) {
  V3& p = shipPos;
  for (Target* t : targets) {
    if (!t->alive || !hitTarget(t, p, R + .45f)) continue;
    if (t->tank || S.mode == MD_FREE) { destroyTarget(t); continue; }
    if (t->hitCd > 0) continue;
    float nx = p.x - t->center.x, ny = (p.y - t->center.y) * .5f, nz = p.z - t->center.z, nl = std::sqrt(nx * nx + ny * ny + nz * nz); if (nl < 1e-6f) nl = 1; nx /= nl; ny /= nl; nz /= nl;
    if (SAVE.set.ctrl == 4 && vel.len() < 14) { V3 n(nx, ny, nz); float vn = -vel.dot(n); if (vn > 0) vel += n * (vn * 1.2f); continue; }
    t->hitCd = .55f; damageTarget(t, S.boostOn ? 2 : (SAVE.set.ctrl == 4 && vel.len() > 40 ? 2 : 1), p);
    if (t->alive) { knockV = V3(nx, ny, nz) * 26; S.speed *= .5f; vel = vel * .55f; sparkBurst(p, nx, ny, nz, 14); }
  }
}
static void owChunks(bool force); static void owBegin(); static void owStart();   // openenv.inc
static void modeTick(float dt) {
  int m = S.mode;
  if (m == MD_HOUSES) { S.timeLeft -= dt; if (S.timeLeft <= 0) { S.timeLeft = 0; int b = S.kills * 50; S.score += b; award(b); endRun("Time up", "Strike Over"); } }
  else if (m == MD_RACE) {
    S.raceT += dt; if (S.ringI < (int)raceRings.size()) {
      RaceRing& r = raceRings[S.ringI]; V3 d = shipPos - r.pos; float sd = d.dot(r.dir);
      if (S.hasPrev && ((S.prevS < 0) != (sd < 0))) {
        float lat = std::sqrt(std::max(0.f, d.len2() - sd * sd));
        if (lat < RING_R * 1.1f) {
          S.ringI++; S.hasPrev = false; award(100); flash(0xffb21e, .25f);
          if (S.ringI >= RACE_N) { S.raceDone = true; award(500); endRun("Finish", "Race Done"); return; }
          paintRings(); char b[16]; std::snprintf(b, 16, "%.1f s", S.raceT); toast("Ring " + std::to_string(S.ringI) + "/" + std::to_string(RACE_N), b, .9f); return;
        }
      }
      S.prevS = sd; S.hasPrev = true; r.scl = 1 + .06f * std::sin(S.t * 6);
    }
  } else if (m == MD_FREE) S.dist += vel.len() * dt;
  else if (m == MD_CAMPAIGN) { missionTick(dt); if (S.state != 1) return; }
  if (owOn) owChunks(false); else if (S.inf) updateChunks(false);
}
// ---------- pilot flight (CONTROLS: Free): the plane is a free rigid body - roll about the nose, pitch about the wings, any attitude incl. inverted and loops.
//   stick X: up to 85% = bank angle (the plane holds the bank and carves the turn by itself), full deflection = continuous barrel roll.
//   stick Y: pitch rate (G-limited: slower at high speed, mushy near stall). Released stick = wings level. Pull + bank = hard turn.
static void flyAttitude(float dt, float vSp, const Rocket& R, float sens) {
  const float sx = S.sx, sy = S.sy, s = std::max(S.speed, 1.f), vr = s / vSp;
  float auth = clampf(vr / .6f, .3f, 1.f); if (vr > 1) auth *= std::max(.5f, std::pow(1.f / vr, .4f));
  const float rollMax = 4.6f * R.turn * sens, pitchMax = 2.0f * R.turn * sens * auth;
  const V3 F = fwdV, Rg = rgtV, U = upV;
  const float wpv = std::sqrt(std::max(0.f, 1 - F.y * F.y)), phi = std::atan2(-Rg.y, U.y);   // phi: bank angle, right wing down positive
  const bool bankMode = wpv > .45f && std::fabs(phi) < 1.75f, pulling = std::fabs(sy) > .25f; const float asx = std::fabs(sx), sg = sx < 0 ? -1.f : 1.f;
  float cmd = 0;
  if (bankMode && asx <= .85f) { if (asx > .06f || !pulling) cmd = angDiff(sx / .85f * 1.3f - phi) * 4.2f; }
  else if (bankMode) cmd = angDiff(sg * 1.3f - phi) * 4.2f + sg * ((asx - .85f) / .15f) * rollMax;
  else if (asx > .06f) cmd = sx * rollMax;
  else if (wpv > .45f && !pulling) cmd = angDiff(0 - phi) * 3.5f;
  cmd = clampf(cmd, -rollMax * 1.05f, rollMax * 1.05f);
  float pcmd = -sy * pitchMax;
  if (std::fabs(sy) < .1f && bankMode && wpv > .5f && vr > .4f) pcmd = clampf(-std::asin(clampf(F.y, -1.f, 1.f)) * .5f, -.7f, .7f) * (1 - std::fabs(sy) * 10.f);   // stick released: the nose eases back toward the horizon
  gRollV += (cmd - gRollV) * (1 - std::exp(-dt * 8.f)); gPitchV += (pcmd - gPitchV) * (1 - std::exp(-dt * 6.5f));
  float wy = 0;   // a banked wing turns the plane by itself: coordinated level turn
  if (bankMode) { float wv = clampf((wpv - .35f) / .4f, 0.f, 1.f) * clampf((1.75f - std::fabs(phi)) / .5f, 0.f, 1.f); wy = clampf(-std::tan(clampf(phi, -1.3f, 1.3f)) * 34.f / s * wv * (1 - .55f * clampf(std::fabs(sy) * 1.5f, 0.f, 1.f)) * (1 - clampf((asx - .8f) / .1f, 0.f, 1.f)), -1.7f, 1.7f); }
  gTurnW = std::hypot(gPitchV, wy);
  V3 w = F * gRollV + Rg * gPitchV + V3(0, wy, 0);
  const float st = clampf(1 - vr / .32f, 0.f, 1.f); if (st > 0) w += F.cross(V3(0, -1, 0)).norm() * (st * 1.5f);   // stall: the nose drops toward the ground
  float ang = w.len() * dt;
  if (ang > 1e-6f) { V3 ax = w.norm(); fwdV = rotAxis(F, ax, ang); upV = rotAxis(U, ax, ang); rgtV = rotAxis(Rg, ax, ang); }
}
static void nextLevel();
static float lockDist = 0; static bool btnGun = false, btnZap = false, lockOn = false; static V3 lockPos, lockVel;   // the gun's aim (enemy.inc) and the fire keys
#include "drive.inc"
static void updatePlay(float dt) {
  if (pvDead) { S.boostOn = false; return; }
  if (driving()) { drivePlay(dt); return; } if (dr.st == DV_OUT) { dr.t += dt / DV_TOUT; if (dr.t >= 1) { dr.st = DV_PLANE; dr.t = 0; } }
  const Rocket& R = cur(); float sens = SAVE.set.sens / 100.f; int ci = SAVE.set.ctrl; const CtrlP& CT = CTRL[ci]; bool aim = ci == 3;
  const float vSp = R.speed * PL_SPD * upSpeedK(), vBo = R.boost * PL_SPD * upBoostK() * upSpeedK();
  fireCd = std::max(0.f, fireCd - dt); if (ms.on) updateMissile(dt);
  for (int i = 0; i < 2; i++) mountAnim[i] = std::min(1.f, mountAnim[i] + dt * 1.6f);
  if (reloadT > 0 && !ms.on) { reloadT -= dt; if (reloadT <= 0) { mount[0] = mount[1] = true; mountAnim[0] = mountAnim[1] = 0; reloadT = 0; toast("Missiles ready", "2 on the wings", 1.2f); sWhoosh(); } }
  float ix = clampf(stick.x, -1, 1), iy = clampf(stick.y, -1, 1); if (ms.on) ix = iy = 0;   // the plane flies straight while the missile is steered
  ix = (ix < 0 ? -1.f : 1.f) * std::pow(std::fabs(ix), 1.25f); iy = (iy < 0 ? -1.f : 1.f) * std::pow(std::fabs(iy), 1.25f);
  float k = std::min(1.f, dt * 9); S.sx += (ix - S.sx) * k; S.sy += (iy - S.sy) * k;
  float ka = 1 - std::exp(-dt * CT.yl); bool warping = S.warpT > 0;
  if (aim) {
    float mag = std::hypot(S.sx, S.sy);
    if (mag > .08f) {
      V3 aF = camFwd, aR = aF.cross(V3(0, 1, 0)).norm(), aU = aR.cross(aF);
      V3 aD = (aF * .45f + aR * (S.sx * 1.1f) + aU * (-S.sy)).norm(); float kk = 1 - std::exp(-dt * 3.4f * R.turn * sens * std::min(1.f, mag * 1.3f));
      AIM = (AIM * (1 - kk) + aD * kk).norm();
    }
    { V3 aw; if (noseAssist(aw)) { float k2 = std::min(1.f, dt * 2.f); AIM = (AIM * (1 - k2) + aw * k2).norm(); } }
    if (shipPos.y < gH(shipPos.x, shipPos.z) + 2.6f && AIM.y < 0) { AIM.y = 0; AIM = AIM.norm(); }
    float ny = std::atan2(-AIM.x, -AIM.z); S.yawV = clampf(angDiff(ny - S.yaw) / std::max(dt, .001f), -3, 3); S.yaw = ny; S.pitch = clampf(std::asin(clampf(AIM.y, -.99f, .99f)), -1.25f, 1.25f);
  } else if (ci == 4) { flyAttitude(dt, vSp, R, sens);
    { V3 aw; if (noseAssist(aw)) { V3 ax = fwdV.cross(aw); float al = ax.len(); if (al > 1e-5f) { float step = std::min(std::asin(std::min(1.f, al)), .9f * dt); ax = ax * (1.f / al); fwdV = rotAxis(fwdV, ax, step); upV = rotAxis(upV, ax, step); rgtV = rotAxis(rgtV, ax, step); } } }
  } else {
    S.yawV += (-S.sx * CT.rate * R.turn * sens - S.yawV) * ka; S.pitchV += (-S.sy * (ci == 4 ? 1.9f : 2.0f) * R.turn * sens - S.pitchV) * ka;
    S.yaw += S.yawV * dt; S.pitch += S.pitchV * dt; if (ci != 4 && std::fabs(S.sy) < .08f) S.pitch *= 1 - std::min(1.f, dt * .45f); S.pitch = clampf(S.pitch, ci == 4 ? -1.5f : -1.2f, ci == 4 ? 1.5f : 1.2f);
    { V3 aw; if (noseAssist(aw)) { float k2 = std::min(1.f, dt * 2.f) * .5f; S.yaw += angDiff(std::atan2(-aw.x, -aw.z) - S.yaw) * k2; S.pitch += (std::asin(clampf(aw.y, -.99f, .99f)) - S.pitch) * k2; } }
  }
  bool wantB = btnBoost && !ms.on && S.energy > .04f && !warping; S.boostOn = wantB;
  S.energy = clampf(S.energy + (wantB ? -R.use * (1.f - .07f * SAVE.up[1]) : R.regen) * dt, 0, 1);
  if (warping) { S.warpT -= dt; S.speed += (230 - S.speed) * std::min(1.f, dt * 6); } else if (ci != 4) { S.speed += ((wantB ? vBo : vSp) - S.speed) * std::min(1.f, dt * (wantB ? 2.4f : .9f)) - 26.f * fwdV.y * dt; S.speed = clampf(S.speed, .45f * vSp, 1.6f * vBo); }   // climbing bleeds speed, diving builds it
  S.dodgeCd = std::max(0.f, S.dodgeCd - dt); S.invuln = std::max(0.f, S.invuln - dt); S.comboT = std::max(0.f, S.comboT - dt); S.spCd = std::max(0.f, S.spCd - dt);
  float spin = 0; if (S.dodgeT > 0) { S.dodgeT = std::max(0.f, S.dodgeT - dt); float q = S.dodgeT / .38f; spin = -S.dodgeDir * (1 - q) * PI_ * 2; }
  V3& p = shipPos; S.warn = false;
  if (!S.inf && (std::fabs(p.x) > 340 * WK || std::fabs(p.z) > 370 * WK)) { S.warn = true; float da = angDiff(std::atan2(p.x, p.z) - S.yaw) * std::min(1.f, dt * 2.2f); S.yaw += da;
    if (ci == 4) { const V3 Y(0, 1, 0); fwdV = rotAxis(fwdV, Y, da); rgtV = rotAxis(rgtV, Y, da); upV = rotAxis(upV, Y, da); } }
  if (ci == 4) { shipBasisOn = true; fwdV = fwdV.norm(); rgtV = fwdV.cross(upV).norm(); upV = rgtV.cross(fwdV).norm(); S.yaw = std::atan2(-fwdV.x, -fwdV.z); S.pitch = std::asin(clampf(fwdV.y, -1.f, 1.f)); }
  else { shipBasisOn = false; M4 ro = mEulerYXZ(S.pitch, S.yaw, 0); fwdV = mDir(ro, V3(0, 0, -1)); rgtV = mDir(ro, V3(1, 0, 0)); upV = mDir(ro, V3(0, 1, 0)); }
  V3 tv = fwdV * S.speed;
  if (ci == 4) {   // FREE flight: thrust along the nose, gravity, drag, inertia - the nose can point anywhere
    float vt = 1.9f * vSp, c = 28.f / (vt * vt), thr = S.throttle, vtB = 1.7f * vBo, Tb = c * vtB * vtB;   // terminal speeds: full throttle 1.55x cruise, afterburner 1.5x boost
    float T = wantB ? Tb * std::max(thr, .7f) : 28.f * thr; S.thrustNow = T;
    if (warping) vel = fwdV * 230.f;
    else {   // energy flight: thrust - drag - climb/dive; the velocity follows the nose with a short lag, so hard turns bleed speed
      float sp = S.speed, gl = sp * gTurnW; sp += (T - c * sp * sp - 15.f * fwdV.y - .0006f * gl * gl) * dt; sp = std::max(sp, 0.f);   // last term: induced drag, hard pulls bleed speed
      float kv = 1 - std::exp(-dt * 5.5f); V3 vd = vel.len2() > 1 ? vel.norm() : fwdV; vd = (vd * (1 - kv) + fwdV * kv).norm(); vel = vd * sp;
    }
    S.speed = vel.len();
  } else if (warping) vel = tv; else { float kk = 1 - std::exp(-dt * (wantB ? CT.vb : CT.vl)); vel = vel * (1 - kk) + tv * kk; }
  if (!aim) AIM = fwdV;
  S.slip = 0; { float vs = vel.len(); if (vs > 5) S.slip = std::acos(clampf(fwdV.dot(vel) / vs, -1, 1)); }
  const float sk = shipK() * 1.3f;
  { V3 dp = (vel + knockV) * dt; int ns = ci == 4 ? (int)clampf(std::ceil(dp.len() / 2.2f), 1.f, 8.f) : 1;   // fast jets move in sub-steps so thin walls cannot be skipped
    for (int i = 0; i < ns; i++) { p += dp * (1.f / ns); if (i + 1 < ns && !warping) { collideWorld(R.hit * sk); if (S.state != 1) return; } } }
  knockV = knockV * std::max(0.f, 1 - dt * 3.2f);
  auto liftNose = [&](float amt) { if (ci == 4) { fwdV = rotAxis(fwdV, rgtV, amt); upV = rotAxis(upV, rgtV, amt); } else S.pitch += amt; };
  float gnd = ci == 4 ? std::max(2.3f * sk, (.5f + 4.7f * std::sin(std::max(0.f, S.pitch))) * sk) : 2.3f * sk;   // nose-up: the tail must not sink into the ground
  const V3 tn = terrainN(p.x, p.z); { const float wr = 2.6f * sk; float th = std::max(std::max(gH(p.x, p.z), gH(p.x + wr, p.z)), std::max(gH(p.x - wr, p.z), std::max(gH(p.x, p.z + wr), gH(p.x, p.z - wr)))); gnd += th; }   // highest terrain under the wings
  if (ci == 4 && p.y < gnd) {   // landing: gentle touchdown rests on the ground, hard impact hurts
    p.y = gnd; { float pn = ci == 4 ? std::asin(clampf(fwdV.y, -1.f, 1.f)) : S.pitch; if (pn < -.1f) { liftNose(-.1f - pn); if (S.pitchV < 0) S.pitchV = 0; } }   // cannot dig the nose into the ground
    float imp = -vel.dot(tn); if (imp > 0) vel += tn * imp;   // slide along the slope; flying into a hillside hurts
    if (imp > 24 && !warping) { sparkBurst(p, 0, 1, 0, 18); if (pvOn) pvCrash(imp); if (!planeSafe()) { S.hull--; S.invuln = 1.5f; if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + .9f); flash(0xe23b2e, .55f); sThud(); if (S.hull <= 0) { die(); return; } } }
    float fr = std::exp(-(S.throttle < .3f ? 2.4f : .5f) * dt); vel.x *= fr; vel.z *= fr; S.grounded = S.throttle < .3f || vel.y <= 0;
    if (S.throttle < .12f && vel.len() < 6) liftNose(-S.pitch * std::min(1.f, dt * .6f));
    if (imp > 6) sparkBurst(p, 0, 1, 0, 3);
  } else if (p.y < gnd) { p.y = gnd; { float im2 = -vel.dot(tn); if (im2 > 0) vel += tn * im2; } if (S.pitch < 0) S.pitch += dt * 1.6f; if (S.speed > 30) sparkBurst(p, 0, 1, 0, 2); }
  { float cap = ci == 4 ? 620.f : 380.f; if (p.y > cap) { p.y = cap; if (ci == 4) { if (vel.y > 0) vel.y = 0; if (fwdV.y > 0) liftNose(-dt * 1.3f); } } }
  S.roll += ((S.yawV * (ci == 2 ? 1.1f : .85f)) - S.roll) * std::min(1.f, dt * 5); shipBodyRoll = (ci == 4 ? 0.f : S.roll) + spin;
  shipPitch = S.pitch; shipYaw = S.yaw;
  if (!warping) collideWorld(R.hit * sk);
  if (S.state != 1) return;
  collideTargets(R.hit * sk); modeTick(dt); if (S.state != 1) return;
  shipVisible = SAVE.set.cam != 2 && !(S.invuln > 0 && !warping && ((int)std::floor(S.t * 18) % 2 == 0) && S.dodgeT <= 0);
  if (ci == 2 && S.slip > .3f) {
    S.energy = std::min(1.f, S.energy + .22f * dt);
    if (Q() > 0) { V3 t3 = p + fwdV * -4; float sg = S.yawV < 0 ? -1.f : 1.f; sparkBurst(t3, rgtV.x * sg, 0, rgtV.z * sg, 1); PEmit e; e.life = .9f; e.s0 = 1.2f; e.s1 = 4.2f; e.c0 = 0x8a8480; e.c1 = 0x2a2826; e.a = .35f; e.drag = 1.2f; pSmoke.emit(t3, -vel.x * .1f, .5f, -vel.z * .1f, e); }
  }
  bool bst = S.boostOn || warping; flameLen = (ci == 4 ? .25f + S.throttle * .85f + .22f * S.throttle * std::sin(S.t * 55) : 1 + .22f * std::sin(S.t * 55)) + (S.boostOn ? .9f : 0) + (warping ? 1.8f : 0); flameLen *= R.flame;
  V3 tp = p + fwdV * (-4.7f * sk); float q = Q();
  if (q > 0 && (ci != 4 || S.throttle > .08f || bst)) {
    if (frand() < (bst ? .8f : .45f) * q) { PEmit s; s.life = 1.1f; s.s0 = .9f; s.s1 = 3.8f; s.c0 = 0xb8b4b0; s.c1 = 0x9a9896; s.a = bst ? .10f : .07f; s.drag = 1.2f; pSmoke.emit(tp, -fwdV.x * 4, -fwdV.y * 4 + .5f, -fwdV.z * 4, s); }
    if (warping) for (int i = 0; i < 6; i++) { V3 t2 = p + fwdV * (10 + frand() * 40); t2.x += (frand() - .5f) * 14; t2.y += (frand() - .5f) * 10; t2.z += (frand() - .5f) * 14; PEmit w; w.life = .24f; w.s0 = .22f; w.s1 = .10f; w.stretch = .085f; w.c0 = 0xeaf6ff; w.c1 = 0x3aa8ff; w.a = .75f; pGlow.emit(t2, -fwdV.x * 170, -fwdV.y * 170, -fwdV.z * 170, w); }
  }
  if (q > 0 && S.hull <= 1 && S.mode != MD_FREE && cur().hull > 1 && vr() < dt * 22.f * q) {   // last hull point: the right engine smokes, now and then a spark
    const V3 hp = shipLocal(shipPos, 1.0f, -4.2f, .5f); PEmit s; s.life = .9f; s.s0 = .8f; s.s1 = 4.2f; s.ease = true; s.spin = 1.2f; s.c0 = 0x2c2825; s.c1 = 0x4a4540; s.a = .42f; s.drag = 1.f; s.g = 1.5f; s.heat = .55f; s.cool = .12f; pSmoke.emit(hp, vel.x * .35f, vel.y * .35f + 1.f, vel.z * .35f, s); if (vr() < .2f) sparkBurst(hp, 0, 0, 0, 2); }
  if (!ms.on) { if (dr.st == DV_OUT) burnK *= clampf(dr.t * 1.2f, 0.f, 1.f); env.pl1 = tp - fwdV * (shipFlameK * 1.1f * burnK * sk); env.pi1 = (.25f + 2.6f * burnK) * (.92f + .16f * frand()); env.pr1 = 30.f + 14.f * burnK;
    const V3 a = fireCol(rgbV(shipFlameC)), b = shipFlameOwn ? fireCol(rgbV(0xffa030)) : fireTail(a); engLightC = warping ? V3(.6f, .8f, 1.f) : a * (.38f - .22f * nightK) + b * (.62f + .22f * nightK); }   // the fire lights the plane, the ground and the water in its own colour
  if (S.clearT > 0) { S.clearT -= dt; if (S.clearT <= 0) { if (S.mode == MD_CAMPAIGN) openResults(); else nextLevel(); } }
}

// ---------- targets
static void updateTargets(float dt) {
  for (Target* t : targets) {
    if (t->hitCd > 0) t->hitCd -= dt;
    if (t->tank) {
      if (!t->alive) continue;
      t->u += t->dir * t->sp * dt; if (t->u > t->b2) { t->u = t->b2; t->dir = -1; } else if (t->u < t->a) { t->u = t->a; t->dir = 1; }
      Gen::placeTank(*t); if (!t->visible) continue; t->turAng = std::sin(S.t * .8f + t->ph) * .6f;
      t->puff -= dt;
      if (t->puff <= 0 && Q() > 0) { t->puff = .14f / Q(); V3 p(t->center.x - (t->axisX ? t->dir * 5.f : 0.f), t->gy + 1, t->center.z - (t->axisX ? 0.f : t->dir * 5.f));
        PEmit e; e.life = 1.1f; e.s0 = 1.2f; e.s1 = 3.6f; e.c0 = 0x7a6f63; e.c1 = 0x2a2623; e.a = .4f; e.drag = 1; pSmoke.emit(p, (frand() - .5f) * 2, 1.5f, (frand() - .5f) * 2, e); }
      continue;
    }
    if (t->alive) {
      if (!t->visible) continue;
      if (t->smolder > 0 && Q() > 0) { t->sm -= dt; if (t->sm <= 0) { t->sm = .1f / Q();
        V3 p(t->center.x + (frand() - .5f) * t->w, t->b.y1, t->center.z + (frand() - .5f) * t->d);
        PEmit e; e.life = 2.6f; e.s0 = 2.2f; e.s1 = 9.5f; e.ease = true; e.spin = .7f; e.c0 = 0x2e2925; e.c1 = 0x5c5650; e.a = .62f; e.g = 1.6f; e.drag = .8f; e.heat = t->smolder > .45f ? .75f : 0.f; e.cool = .45f; pSmoke.emit(p, (frand() - .5f) * 2, 4 + frand() * 3, (frand() - .5f) * 2, e);
        if (t->smolder > .45f && frand() < .5f) { PEmit f; f.life = .9f; f.s0 = .34f; f.s1 = .12f; f.c0 = 0xffc060; f.c1 = 0xff3a08; f.a = 1; f.g = 2; f.drag = 1; pGlow.emit(p, vr() * 6 - 3, 6 + 4 * vr(), vr() * 6 - 3, f); } } }
      for (auto& p : t->parts) if (p.type == PT_RING) p.spin += dt * .9f;
    } else if (t->cT >= 0 && t->cT < 1) {
      t->cT = std::min(1.f, t->cT + dt / 1.5f); float e = t->cT * t->cT;
      t->ysc = t->hf * std::max(.02f, 1 - e); t->rotZ = t->tilt * std::max(e * .1f, t->tiltNow);
      t->dust -= dt;
      if (t->dust <= 0 && Q() > 0) { t->dust = .07f / Q(); V3 p(t->center.x + (frand() - .5f) * t->w, 1 + frand() * 3, t->center.z + (frand() - .5f) * t->d);
        PEmit s; s.life = 2.4f; s.s0 = 4; s.s1 = 14; s.ease = true; s.spin = .6f; s.c0 = 0x8a8074; s.c1 = 0x9c948a; s.a = .5f; s.drag = 1.3f; pSmoke.emit(V3(p.x, t->gy + 1 + 3 * vr(), p.z), (frand() - .5f) * 16, 2 + frand() * 4, (frand() - .5f) * 16, s); }
      if (t->cT >= 1) t->visible = false;
    }
  }
}

#include "enemy.inc"
#include "pvp.inc"

// ---------- camera
static float menuT = 0;
static float menuCloudLift(V3 p, V3 dir);   // ui.inc: lowest height that keeps the menu camera clear above nearby clouds
// the camera hangs on something heavy: buffeting and blasts move it along smooth curves (three uneven waves per axis), mostly turning it, never jumping from frame to frame
static float rumK = 0, rumT = 0, camAcc = 0, camSp = 0;
static void cameraRumble(float dt, float want) {
  rumK += ((SAVE.set.shake ? want : 0.f) - rumK) * std::min(1.f, dt * 3.5f); const float hit = std::min(1.8f, S.shake), k = rumK * .0052f + hit * .021f; if (k < 1e-5f) return; rumT = std::fmod(rumT + dt * (1.f + .35f * rumK), 1000.f);
  auto w = [&](float a, float b, float c) { return .5f * std::sin(rumT * a) + .32f * std::sin(rumT * b + 1.3f) + .18f * std::sin(rumT * c + 4.1f); };
  const float yaw = k * w(41.3f, 67.9f, 13.1f), pit = k * w(47.7f, 73.3f, 17.9f), rol = k * 1.1f * w(29.1f, 53.7f, 9.7f); V3 f = camLook - camPos; const float L = std::max(f.len(), .01f); f = f * (1 / L); const V3 r = f.cross(camUp).norm(), u = r.cross(f);
  camLook = camPos + (f + r * yaw + u * pit) * L; camUp = (camUp + r * rol).norm(); camPos += u * (hit * .16f * w(37.f, 59.f, 11.f)) + r * (hit * .12f * w(31.f, 61.f, 15.f));
}
static V3 chF(0, 0, -1), chU(0, 1, 0), chP, chL; static void driveCamera(float dt);   // chase camera: smoothed axes and place
static void updateCamera(float dt, int mode) {   // 0 menu, 1 hangar, 2 play/dead
  camUp = V3(0, 1, 0);
  if (mode == 0) {   // menu: a slow, high glide round the edge of the play area, looking in across the clouds and hills to the far mountains (never into a slope or a cloud)
    static float mh = -1e9f; float a = S.t * .03f; V3 out(std::sin(a), 0, std::cos(a)), tg(-std::cos(a), 0, std::sin(a)), pos = out * 1080.f, dir = (tg * .8f - out * .6f).norm();
    float g = std::max(gH(pos.x, pos.z), gTP.wl) + 30.f, lift = -1e9f;
    for (int r = -1; r <= 1; r++) { float ca = std::cos(r * .7f), sa = std::sin(r * .7f); V3 rd(dir.x * ca - dir.z * sa, 0, dir.x * sa + dir.z * ca);   // the middle and both sides of the wide view
      for (int i = 1; i <= 10; i++) { float d = i * 90.f; V3 q = pos + rd * d; g = std::max(g, std::max(gH(q.x, q.z), gTP.wl) + d * .09f); } lift = std::max(lift, menuCloudLift(pos, rd)); }   // the view line dips ~5 deg: clear every hill along it
    (void)lift; float want = std::min(g + 95.f, CL_BASE - 45.f); if (mh < -1e8f || std::fabs(want - mh) > 500.f) mh = want; else mh += (want - mh) * std::min(1.f, dt * (want > mh ? 2.5f : .5f));
    pos.y = std::max(mh, gH(pos.x, pos.z) + 70.f); camPos = pos; camLook = pos + dir * 900.f + V3(0, -80.f, 0); camFov = 60; camFwd = (camLook - camPos).norm(); return; }
  if (mode == 1) {   // hangar / workshop: the plane turns against open sky. The hangar keeps it in the free middle between its text panels.
    V3 off = wsOpen ? V3(0, 0, 0) : V3(-3.0f, -1.7f, 0);
    camPos = shipPos + V3(off.x, 3.0f + off.y, 17.5f); camLook = shipPos + V3(off.x, .2f + off.y, 0); camFov = 46; camFwd = (camLook - camPos).norm(); return; }
  if (ms.on && S.state == 1) {   // missile cam: rigid chase behind the warhead
    V3 want = ms.p - ms.d * 13.f + V3(0, 3.2f, 0); static V3 mcp; if (S.snap || (mcp - want).len() > 60) { mcp = want; S.snap = false; }
    mcp = mcp * (1 - (1 - std::exp(-dt * 16.f))) + want * (1 - std::exp(-dt * 16.f)); camPos = mcp; { float gc = gH(camPos.x, camPos.z) + 2.5f; if (camPos.y < gc) camPos.y = gc; } camLook = ms.p + ms.d * 30.f;
    cameraRumble(dt, clampf((ms.speed - 90.f) / 120.f, 0.f, 1.f) * .55f);
    camFwd = (camLook - camPos).norm(); camFov = lerpf(camFov, 78 + (ms.speed - 118) * .25f, std::min(1.f, dt * 5)); return;
  }
  if (driving() && S.state == 1) { driveCamera(dt); return; }
  V3& p = shipPos; int cm = S.state == 1 ? SAVE.set.cam : 0; const CtrlP& CT = CTRL[SAVE.set.ctrl];
  const bool pilot = SAVE.set.ctrl == 4 && S.state == 1; V3 &cF = chF, &cU = chU;   // pilot flight: the camera follows the plane's attitude, its up-vector lags a little so rolls and loops read well
  if (pilot) { if (S.snap) { cF = fwdV; cU = upV; } float kF = 1 - std::exp(-dt * 7.5f), kU = 1 - std::exp(-dt * 3.4f); cF = (cF * (1 - kF) + fwdV * kF).norm();
    V3 uT = upV; { V3 yP = V3(0, 1, 0) - cF * cF.y; float yl = yP.len();   // readable turns: in a normal bank the camera rolls only part of the way (about half at 45 deg), so the horizon stays easy to read;
      float w = .45f * clampf(upV.y / .7f, 0.f, 1.f) * clampf((.95f - std::fabs(cF.y)) / .25f, 0.f, 1.f);   // past ~75 deg of bank, inverted, in loops and steep climbs it follows the plane fully
      if (yl > .05f && w > 0) uT = (upV * (1 - w) + yP * (w / yl)).norm(); }
    cU = cU * (1 - kU) + uT * kU; cU = (cU - cF * cU.dot(cF)).norm(); }
  camUp = V3(0, 1, 0);
  V3 camDir = fwdV; if (vel.len2() > 4 && !pilot) camDir = (fwdV * (1 - CT.cb) + vel.norm() * CT.cb).norm();
  V3 lf = fwdV; if (pilot) { camDir = cF; lf = cF; if (cm <= 1) camUp = cU; }
  float back = 15 + (S.boostOn ? 2.5f : 0) + (S.warpT > 0 ? 4 : 0), up = 4.4f, look = 14, fovBase = 62; V3 tmp;
  if (cm == 1) { back = 27 + (S.boostOn ? 3 : 0); up = 9; }
  { const float v = vel.len(); if (S.snap) { camSp = v; camAcc = 0; } camAcc += (clampf((v - camSp) / std::max(dt, .004f), -60.f, 60.f) - camAcc) * std::min(1.f, dt * 3.f); camSp = v; back += clampf(camAcc * .055f, -1.6f, 2.4f); }   // the plane pulls ahead when it accelerates and comes back when it brakes
  { float kc = (.55f + .45f * shipK()) * 1.35f; back *= kc; up *= kc; }
  if (cm == 0 || cm == 1) { tmp = p + camDir * -back; if (pilot) tmp += cU * up; else tmp.y += up; }
  else if (cm == 2) { tmp = p + fwdV * 3.2f; if (pilot) { tmp += upV * 1.1f; camUp = upV; lf = fwdV; } else tmp.y += 1.1f; look = 60; fovBase = 76; }
  else if (cm == 3) { tmp = p + camDir * -14; tmp.y += 46; look = 2; }
  else { float ang = S.yaw + S.orbYaw, pt = .22f + S.orbPit; tmp = V3(p.x + std::sin(ang) * std::cos(pt) * 22, p.y + std::sin(pt) * 22, p.z + std::cos(ang) * std::cos(pt) * 22); look = 6; }
  V3 &cp = chP, &cl = chL;
  if (S.snap) { cp = tmp; cl = p + lf * look; S.snap = false; }
  float k = cm == 2 ? 1.f : 1 - std::exp(-dt * (cm == 4 ? 7.f : 5.5f)); cp = cp * (1 - k) + tmp * k;
  V3 t2 = p + lf * look; float k2 = cm == 2 ? 1.f : 1 - std::exp(-dt * 9.f); cl = cl * (1 - k2) + t2 * k2;
  camPos = cp; camLook = cl; { float gc = gH(camPos.x, camPos.z) + 2.5f; if (camPos.y < gc) camPos.y = gc; }
  if (S.state == 1 || S.state == 2) { float lift = 0; for (int k = 1; k <= 3; k++) { float f = k * .25f; V3 q = camPos + (p - camPos) * f; float def = gH(q.x, q.z) + 3.f - q.y; if (def > 0) lift = std::max(lift, def / (1 - f)); } camPos.y += lift; }   // a ridge between camera and plane: rise above it
  if (S.state == 1) for (int it = 0; it < 6; it++) {   // keep the camera out of buildings: slide it back toward the ship
    bool in = false; for (Chunk* ch : chunks) { for (auto& b : ch->ob) if (camPos.x > b.x0 - .6f && camPos.x < b.x1 + .6f && camPos.y > b.y0 - .6f && camPos.y < b.y1 + .6f && camPos.z > b.z0 - .6f && camPos.z < b.z1 + .6f) { in = true; break; } if (in) break; }
    if (!in) break; camPos = p + (camPos - p) * .6f; }
  if (S.state == 1 && !S.pause) {   // speed is felt: buffeting grows with airspeed, burner, hard turns and rushing low over the ground
    const float v = vel.len(), low = 1.f - clampf((p.y - gH(p.x, p.z) - 8.f) / 70.f, 0.f, 1.f), sp = clampf((v - 24.f) / 95.f, 0.f, 1.f);
    cameraRumble(dt, .10f * std::min(1.f, v / 30.f) + .55f * sp * sp + (S.boostOn ? .22f : 0.f) + low * sp * .5f + .35f * clampf((gTurnW * v - 45.f) / 80.f, 0.f, 1.f) + (S.warpT > 0 ? .5f : 0.f));
  } else cameraRumble(dt, 0);
  camFwd = (camLook - camPos).norm();
  float fov = clampf(fovBase - 3.f * clampf((46.f - vel.len()) / 30.f, 0.f, 1.f) + std::max(0.f, vel.len() - 50) * .24f + fovKick, 40.f, 105.f);   // tighter when slow, wide and rushing when fast
  if (std::fabs(fov - camFov) > .05f) camFov = lerpf(camFov, fov, std::min(1.f, dt * 4));
}

// ---------- adaptive quality / culling
static int lastCull = 1;
static void distCull() {
  V3 cp = camPos;
  for (Target* t : targets) if (t->isCity) { bool lo = cp.dist(t->center) > LODD; if (lo != t->lo) { t->lo = lo; t->parts[0].mesh = &cityMesh[t->ty][lo ? 1 : 0]; } }
  const int lvl = SAVE.set.cull;   // the player's own choice: the adaptive quality never takes anything out of the world
  { float dens = env.fogD, fb = 3.f / dens, fh = 2.4f / dens;
    for (Target* t : targets) { if (!t->alive && !(t->cT >= 0 && t->cT < 1)) continue; if (!t->deco && !t->isCity && !t->house) continue; t->visible = cp.dist(t->center) < (t->isCity ? fb : fh); } }
  if (lvl != 2) {
    if (lastCull == 2) { for (Chunk* c : chunks) for (auto& m : c->meshes) m.vis = true; for (Target* t : targets) if (t->alive || (t->cT >= 0 && t->cT < 1)) t->visible = true; }
    lastCull = lvl; return;
  }
  lastCull = 2; float far = std::min(2.6f / env.fogD, 2600.f);
  for (Chunk* c : chunks) for (auto& m : c->meshes) m.vis = cp.dist(m.m.c) - m.m.r < far;
  for (Target* t : targets) { if (!t->alive && !(t->cT >= 0 && t->cT < 1)) continue; t->visible = cp.dist(t->center) < far; }
}
static void resizeFbo();
// Adaptive quality: only the resolution of the 3D picture moves (the interface is always drawn at full resolution). Shadows, effects, trees, mountains and
// view distance stay as they are at every step. The step is kept in the save file, so a phone settles once and starts there the next time.
//   step 0..5: 100, 90, 82, 74, 67, 67% render scale (never below what the game used before); multisampling 4x, from step 3 on 2x, at the last step the post pass smooths edges alone
static const int PERF_N = 6; static const float PERF_K[PERF_N] = {1.f, .90f, .82f, .74f, .67f, .67f};
#ifdef BR_DBG
static bool perfAdaptive = false;   // desktop harnesses feed made-up frame times (1/30, 1/20 s): keep full quality there unless a test switches this on
#else
static bool perfAdaptive = true;
#endif
static void perfTick(float raw) {   // looks at windows of 0.7 s; the two slowest frames of a window are left out, so a single hitch does not cost resolution
  if (!perfAdaptive || raw > .25f) return;
  if (perf.warm > 0) { perf.warm -= raw; perf.sum = perf.top = 0; perf.n = 0; return; }
  static float top2 = 0; const float msr = raw * 1000.f; perf.sum += msr; perf.n++; perf.sinceUp += raw; if (msr > perf.top) { top2 = perf.n > 1 ? perf.top : 0; perf.top = msr; } else top2 = std::max(top2, msr);
  if (perf.sum < 700.f || perf.n < 6) return;
  const float ms = (perf.sum - perf.top - top2) / (perf.n - 2); perf.sum = perf.top = top2 = 0; perf.n = 0; perf.best = std::min(perf.best, ms);
  if (ms > 19.5f && perf.lvl < PERF_N - 1) {
    if (perf.lvl >= 3 && ms < 24.f) return;   // above 40 fps the last steps are not worth their softness
    if (perf.sinceUp < 12.f) perf.upWait = std::min(600.f, perf.upWait * 3.f);   // the step up did not hold: try again much later
    const float want = PERF_K[perf.lvl] * std::sqrt(18.f / ms); int to = perf.lvl + 1; while (to < std::min(PERF_N - 2, perf.lvl + 2) && PERF_K[to] > want) to++;
    perf.lvl = to; perf.warm = .5f; perf.good = 0; perf.sinceUp = 1e9f; return; }
  // Above 60 the slack can be seen, so a sharper picture is taken only when the frame rate stays over 60 with it. Nothing is ever taken away to get beyond 60: steps
  // down start at the same 19.5 ms on every screen. PERFORMANCE is there for speed: it wants to stay over 80, tries a step when the screen is the limit, and takes it back if that costs too much.
  const bool fast = SAVE.set.rate && perf.best < 15.2f, quick = fast && SAVE.set.lite; const float cap = 1000.f / (scrNow > 61 ? scrNow : 90.f) + .4f;
  if (quick && ms > 12.4f && perf.sinceUp < 12.f && perf.lvl < PERF_N - 1) { perf.upWait = std::min(600.f, perf.upWait * 3.f); perf.lvl++; perf.warm = .5f; perf.good = 0; perf.sinceUp = 1e9f; return; }
  const float up = !fast || perf.lvl <= 0 ? 17.4f : quick && ms < cap ? cap : (quick ? 12.2f : 16.2f) * (PERF_K[perf.lvl] * PERF_K[perf.lvl]) / (PERF_K[perf.lvl - 1] * PERF_K[perf.lvl - 1]);
  if (ms < up && perf.lvl > 0) { perf.good += .7f; if (perf.good > perf.upWait) { perf.lvl--; perf.good = 0; perf.sinceUp = 0; perf.warm = .5f; } } else perf.good = 0;
}
static int msaaWant() { return perf.lvl < 3 ? 4 : perf.lvl < 5 ? 2 : 0; }
static float renderScale() { return PERF_K[std::max(0, std::min(PERF_N - 1, perf.lvl))] * (SAVE.set.lite ? .8f : 1.f); }   // PERFORMANCE: a third fewer pixels in the 3D picture
static int blockSize() {   // Auto: SH / 720 rounded, i.e. 540 lines on a 1080p phone, 720 on a 1440p one; smoothed + edge anti-aliasing
  int b = SAVE.set.px ? std::max(1, (int)std::lround(SAVE.set.px * SH / 400.0)) : std::max(1, (int)std::lround(SH / 720.0));
  bool smooth = SAVE.set.px == 0 || b <= 2; return b + (perf.lvl >= 4 && !smooth ? 1 : 0);   // chunky pixel sizes keep whole-pixel steps
}
static void resizeFbo() { int b = blockSize(); fbLinear = SAVE.set.px == 0 || b <= 2; const float k = fbLinear ? renderScale() / b : 1.f / b;
  setupFbo(std::max(2, (int)std::ceil(SW * k - .01f)), std::max(2, (int)std::ceil(SH * k - .01f)), msaaWant()); }

// ---------- game flow
static void applyLookNow(int ri) { if (shipLookIdx != lookKey(ri)) buildShip(ri); shipLook = ri; }
static const char* modeToastA[5] = {nullptr, "Endless", "Free flight", "House strike", "Race"};
static const char* modeToastB[5] = {nullptr, "Infinite map - blast targets - survive", "No goal - no damage - just fly", "90 s - every house adds 2 s", "Fly through all 10 rings - beat the clock"};
static void startRun() {
  const Rocket& R = cur(); applyLookNow(SAVE.rocket);
  const bool open = SAVE.mode == MD_OPEN; S.mode = open ? MD_FREE : SAVE.mode; S.inf = MODES[SAVE.mode].inf; S.score = 0; S.runCoins = 0; S.hull = R.hull; S.level = SAVE.mode == MD_CAMPAIGN ? std::max(1, SAVE.stage) : 1; S.combo = 1; S.comboT = 0; S.clearT = 0; S.shake = 0; S.pause = false;
  jetFxReset(); vfxReset(); S.kills = 0; S.dist = 0; S.timeLeft = 90; S.raceT = 0; S.raceDone = false; S.ringI = 0; S.hasPrev = false; S.endKick.clear(); S.endTitle.clear();
  { const int keep = perf.lvl; perf = Perf(); perf.lvl = keep; perf.warm = 2; }   // start where the phone settled last time
  resizeFbo(); delayed.clear();
  applyMap(open ? 0 : SAVE.map); resetShip(); resetCombat(); if (open) owBegin(); else if (S.inf) initInfinite(); else buildLevel(); missionInit();
  S.state = 1; shipVisible = true; shipScale = SHIP_S * shipK(); shipBodyRoll = 0; resultsOpen = false; stageStatsReset();
  if (open) owStart();
  else if (S.mode != MD_CAMPAIGN) toast(modeToastA[S.mode], modeToastB[S.mode], 2.6f);
  else if (gMission == MS_STRIKE) { int n = 0, k = 0; for (Target* t : targets) { if (!t->deco) n++; if (t->tank) k++; } toast("Stage " + std::to_string(S.level) + (bossStage(S.level) ? " - BOSS AT THE END" : ""), "Destroy " + std::to_string(n) + " targets - " + std::to_string(k) + " are tanks", 2.8f); }
}
// ---------- results after each campaign stage: 1 star for clearing, +1 for 30% accuracy, +1 for losing at most one hull point
static int stAccuracy() { return stShots > 0 ? (int)std::lround(100.f * std::min(1.f, stHits / (float)stShots)) : 100; }
static void openResults() {
  int lost = std::max(0, stHull0 - S.hull); stStars = 1 + (stAccuracy() >= 30 ? 1 : 0) + (lost <= 1 ? 1 : 0);
  stBonus = stStars * (40 + 12 * S.level); SAVE.coins += stBonus; S.runCoins += stBonus; saveGame();
  resultsOpen = true; S.pause = true; btnGun = false; btnBoost = false; btnZap = false; if (stStars == 3) sWin(); else sPing();
}
static void nextLevel();
static void resultsNext() { resultsOpen = false; S.pause = false; nextLevel(); }
static void stageStatsReset() { stShots = stHits = 0; stTime = 0; stHull0 = S.hull; stCoins0 = S.runCoins; }
static void nextLevel() {
  S.level++; S.hull = std::min(cur().hull, S.hull + 1); S.clearT = 0; delayed.clear(); buildLevel(); resetShip(); resetCombat(); flash(0xffffff, .5f); missionInit();
  stageStatsReset();
  if (gMission == MS_STRIKE) { int n = 0; for (Target* t : targets) if (!t->deco) n++; toast("Stage " + std::to_string(S.level) + (bossStage(S.level) ? " - BOSS AT THE END" : ""), "Destroy " + std::to_string(n) + " targets - hull +1", 2.8f); }
}
static void previewLevel() { applyMap(SAVE.map); S.level = 1; delayed.clear(); resetCombat(); buildLevel(); ally = Ally(); gMission = MS_STRIKE; }
static void ensurePreview() { if (infActive) previewLevel(); }

// light of the current map in linear units, set once per frame. The palettes were picked by eye on screen, so they are squared to get back to light.
static void fogScale(float k) { glUniform2f(wU[U_FG], fogS, fogK * k); if (curW == WV_OBJECT || curW == WV_METAL) { const int c = curW; useW(c == WV_OBJECT ? WV_METAL : WV_OBJECT); glUniform2f(wU[U_FG], fogS, fogK * k); useW(c); } }
static void owSky();   // openenv.inc
static void lightSetup() {
  if (owOn) owSky();
  linSun = sq3(env.sunC) * 1.85f; linHemi = sq3(env.hemiS) * 1.12f + sq3(env.fogC) * .12f; linHemiG = sq3(env.hemiG) * .8f + linSun * (.035f * std::max(env.sunD.y, .2f)); linFogD = env.fogD * .30f; fogSetup(); nightK = 1.f - tsm(.25f, .32f, linHemi.y);
}
static V3 projectPt(V3 p, bool& behind);
static GLuint skyProgBase() { return progS; }
static uint32_t frameNo = 0;   // counts rendered frames
#include "clouds.inc"
#include "jetfx.inc"
// ---------- scene rendering
static const Mat* tankMat() { static Mat m; m.vc = true; return &m; }
// ---------- sun shadow map: one orthographic map along the sun direction, centred ahead of the camera. Terrain, trees, outposts, tanks and aircraft all cast
// into it, and the world shader reads it with 4-tap PCF. Planes of the shadow box are snapped to whole texels so the shadows do not crawl.
static bool gShadowOn = false; static M4 gShVP;
static int shadowQuality() { return SAVE.set.shadow; }
static M4 gSsVP, gDsVP; static bool gDynSh = false; static float gShipSh = 0;   // the plane's own shadow map: matrix and strength on things far below
static void setSceneUniforms(const M4& vp) {
  const V3 fc = sq3(env.fogC), c0 = sq3(rgbV(0xff8a30)) * (env.pi0 * 1.5f), c1 = engLightC * env.pi1, w = cloudWind(); terrTime = S.t;
  for (int v = 0; v < WV_N; v++) { useW(v);
    glUniformMatrix4fv(wU[U_VP], 1, GL_FALSE, vp.m); glUniform1i(wU[U_TEX], 0);
    glUniform3f(wU[U_HEMIS], linHemi.x, linHemi.y, linHemi.z); glUniform3f(wU[U_HEMIG], linHemiG.x, linHemiG.y, linHemiG.z);
    glUniform3f(wU[U_SUNC], linSun.x, linSun.y, linSun.z); glUniform3f(wU[U_SUND], env.sunD.x, env.sunD.y, env.sunD.z);
    glUniform4f(wU[U_PL0], env.pl0.x, env.pl0.y, env.pl0.z, env.pr0); glUniform3f(wU[U_PLC0], c0.x, c0.y, c0.z);
    glUniform4f(wU[U_PL1], env.pl1.x, env.pl1.y, env.pl1.z, env.pr1); glUniform3f(wU[U_PLC1], c1.x, c1.y, c1.z);
    glUniform3f(wU[U_FOGC], fc.x, fc.y, fc.z); glUniform1f(wU[U_FOGD], linFogD); fogScale(1.f);
    glUniform3f(wU[U_CAM], camPos.x, camPos.y, camPos.z); glUniform3f(wU[U_CAMF], camFwd.x, camFwd.y, camFwd.z);
    glUniform1f(wU[U_TIME], S.t); glUniform1f(wU[U_MACRO], 0); glUniform1f(wU[U_UNLIT], 0); glUniform3f(wU[U_VX], S.t, -1e5f, 0.f);
    glUniformMatrix4fv(wU[U_SHVP], 1, GL_FALSE, gShVP.m); glUniformMatrix4fv(wU[U_SSVP], 1, GL_FALSE, gSsVP.m); glUniform4f(wU[U_SHI], (float)std::max(1, shMap.n), gShipSh, gShadowOn ? 1.f : 0.f, gTP.wl);
    glUniform4f(wU[U_WXP], std::fmod(w.x, CL_TILE), std::fmod(w.z, CL_TILE), CL_BASE, S.state == 3 ? 0.f : .50f);
    glUniform1i(wU[U_SH], 1); glUniform1i(wU[U_DET], 2); glUniform1i(wU[U_DETN], 3); glUniform1i(wU[U_WAV], 3); glUniform1i(wU[U_WX], 4); glUniform1i(wU[U_ENV], 5); glUniform1i(wU[U_SSH], 6); glUniform1i(wU[U_HUL], 7);
    glUniform4f(wU[U_LM], lmCur < 0 ? 0.f : lmap[lmCur].x, lmCur < 0 ? 0.f : lmap[lmCur].z, lmCur < 0 ? 0.f : lmap[lmCur].k, 0.f); glUniform1i(wU[U_LMAP], v == WV_WATER || v == WV_WAT0 || v == WV_WAT1 ? 1 : 5); glUniform1i(wU[U_DSH], 7); glUniformMatrix4fv(wU[U_DSVP], 1, GL_FALSE, gDsVP.m); glUniform1f(wU[U_DSN], gDynSh ? (float)shDyn.n : 0.f); }
  const GLuint tx[7] = {gShadowOn ? shMap.t : tWhite, tDet, tDetN, tCloudMap, tEnv, gShipSh > 0 ? shShip.t : tWhite, tHull}; for (int i = 0; i < 7; i++) { glActiveTexture(GL_TEXTURE1 + i); glBindTexture(GL_TEXTURE_2D, tx[i]); } glActiveTexture(GL_TEXTURE0);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3);
}
static M4 targetBase(const Target* t) {
  M4 m = mTrans(t->px, t->gy, t->pz);
  if (t->tank) return mul(m, mul(mRotY(t->rotY), mRotX(-t->pitch)));
  return mul(m, mul(mRotZ(t->rotZ), mScale(t->sc, t->sc * t->ysc, t->sc)));
}
static void updateSurfaces(float dt) {   // what the hinged surfaces do: they follow the turn the plane is making, with a little lag; wheels come out near the ground at low speed
  const bool fly = S.state == 1; const float wr = fly ? clampf(-gRollV / 2.6f - S.sx * .25f, -1.f, 1.f) : S.state == 3 ? .5f * std::sin(S.t * .9f) : 0.f, wp = fly ? clampf(gPitchV / 1.5f, -1.f, 1.f) : S.state == 3 ? .45f * std::sin(S.t * .7f + 1.f) : 0.f, wy = fly ? clampf(S.sx * .55f, -1.f, 1.f) : S.state == 3 ? .5f * std::sin(S.t * .6f) : 0.f, k = 1 - std::exp(-dt * 11.f);
  surfRoll += (wr - surfRoll) * k; surfPitch += (wp - surfPitch) * k; surfYaw += (wy - surfYaw) * k;
  const bool down = S.state == 3 || (fly && (S.grounded || (shipPos.y - gH(shipPos.x, shipPos.z) < 14.f && vel.len() < 24.f && S.throttle < .4f))); gearK = S.state == 3 ? 1.f : clampf(gearK + (down ? dt : -dt) * .8f, 0.f, 1.f);
}
static void drawShipModel(const M4& base, float flameL, bool flameOn) {
  M4 m = mul(base, mul(mRotZ(shipBodyRoll), mRotX(-PI_ / 2)));
  Mat a; a.vc = true; a.metal = a.skin = true; setMat(a); drawMesh(shipA, m);
  for (const ShipSurf& s : shipSurf) {   // ailerons, elevators, rudders and canards turn on their hinges; the gear folds back into the belly
    float an = 0; if (s.type == SF_GLASS) continue; if (s.type == SF_GEAR) { if (gearK < .02f) continue; an = (1.f - gearK) * -1.62f; }
    else if (s.type == SF_WING) an = clampf(surfRoll * s.side * .42f - surfPitch * .20f, -.5f, .5f); else if (s.type == SF_TAIL) an = clampf(-surfPitch * .42f + surfRoll * s.side * .12f, -.5f, .5f);
    else if (s.type == SF_CANARD) an = surfPitch * .38f; else if (s.type == SF_RUDDER) an = surfYaw * .45f;
    drawMesh(s.m, std::fabs(an) < .002f ? m : mul(m, plHinge(s.ax, an, s.o)));
  }
  Mat r; r.vc = true; r.metal = r.skin = true; r.emis = rgbV(shipAccC) * .05f; setMat(r); drawMesh(shipR, m);
  if (flameOn) for (const ShipSurf& s : shipSurf) if (s.type == SF_GLASS) { Mat gl; gl.vc = true; gl.metal = gl.skin = true; gl.alpha = .30f; gl.blend = true; gl.cullBack = true; setMat(gl); glEnable(GL_CULL_FACE); glCullFace(GL_BACK); drawMesh(s.m, m); glDisable(GL_CULL_FACE); setMat(r); }   // tinted canopy over the cockpit
  if (flameOn) {   // every engine burns: the plane's own colour at the root, cooling to orange fire at the tip (a flame colour bought in the workshop keeps its hue all the way)
    const bool ab = S.boostOn || S.warpT > 0, own = shipFlameOwn; const float th = S.state == 1 && SAVE.set.ctrl == 4 ? S.throttle : .6f; const V3 c = S.warpT > 0 ? V3(.62f, .78f, 1.f) : rgbV(shipFlameC), orange = rgbV(0xffa030);
    burnK += ((ab ? 1.f : .12f + .50f * th) - burnK) * (1.f - std::exp(-frameDt * 10.f)); const float flick = 1.f + .05f * std::sin(S.t * 37.f) + .04f * std::sin(S.t * 23.f + 1.f);
    for (const EngPt& e : shipEng) addPlume(m, e.x, e.y - .02f, e.z, e.r * .84f, shipFlameK * flick * (.8f + 1.5f * std::min(1.f, burnK / .62f) + 4.2f * std::max(0.f, burnK - .62f) + (S.warpT > 0 ? 2.5f : 0.f)) * (.55f + .45f * e.r / .5f), c, burnK, own && S.warpT <= 0 ? &orange : nullptr);   // jetfx.inc draws them after the opaque scene
  }
}
static V3 projectPt(V3 p, bool& behind) {   // returns ndc-like x,y (behind points keep their screen side), z=depth sign
  const float* m = gVP.m; float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13], w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
  behind = w <= 0; float aw = std::max(1e-4f, std::fabs(w)); return V3(x / aw, y / aw, 0);
}
// forests: near cells get their detailed mesh (at most one new one per frame), far cells the baked pictures
static const float TREE_R = 210.f;
struct NearJob : BgJob { uint32_t gen = 0; Chunk* c = nullptr; size_t k = 0; std::vector<TInst> t; std::vector<Vert> v; MeshData d; };
static NearJob nearJob; static bool nearJobOn = false;
static void treesUpdate(bool all) {   // the background thread makes the detailed cells a little before they are needed; they are swapped in complete
  static std::vector<Vert> v; float bd = 1e9f; Chunk* bc = nullptr; size_t bk = 0;
  if (nearJobOn && nearJob.done.load(std::memory_order_acquire)) { nearJobOn = false; if (nearJob.gen == worldGen) { TreeCell& q = nearJob.c->trees[nearJob.k]; if (!q.near.vbo) { q.near = uploadMesh(nearJob.d.v, nearJob.d.i); q.nx = q.nz = 0; } } }
  for (Chunk* c : chunks) for (size_t k = 0; k < c->trees.size(); k++) { TreeCell& q = c->trees[k]; const float d = std::max(0.f, q.c.dist(camPos) - q.r);
    if (q.near.vbo) { if (d > TREE_R + 130.f) q.near.release(); }
    else if (d < TREE_R + 80.f) { if (all) { v.clear(); for (const TInst& T : q.t) stampTree(v, T); q.near = makeMesh(v); q.nx = q.nz = 0; } else if (d < bd) { bd = d; bc = c; bk = k; } } }
  if (bc && !nearJobOn && !owWantShift) { NearJob& j = nearJob; j.gen = worldGen; j.c = bc; j.k = bk; j.t = bc->trees[bk].t; nearJobOn = true; j.run = [&j] { j.v.clear(); for (const TInst& T : j.t) stampTree(j.v, T); weldMesh(j.v, j.d); }; bgStart(j); }
}
static void owDrawTree(const TreeCell& q, bool near);   // openenv.inc
static void drawTrees(bool shadow) {
  struct Ref { float d; TreeCell* q; }; static std::vector<Ref> ord; ord.clear(); const float R = TREE_R + 20.f, far = std::min(3200.f, fogFar);
  for (Chunk* c : chunks) for (TreeCell& q : c->trees) { float d = q.c.dist(camPos) - q.r; if (d > far || !clipVisible(q.c, q.r) || (!shadow && horizonHides(q.c, q.r, q.c.y + q.r))) continue; ord.push_back({d, &q}); }
  if (ord.empty()) return; if (!shadow) std::sort(ord.begin(), ord.end(), [](const Ref& a, const Ref& b) { return a.d < b.d; });   // perf: nearest first, what stands behind is rejected before it is shaded
  int cur = -1; Mat m; m.vc = true; m.tex = tFlora; if (!owOn) { m.tint = rgbV(LSTYLE[SAVE.map].trunk); m.emis = V3(LSTYLE[SAVE.map].snow, 0, 0); } if (shadow) setMat(m);
  for (const Ref& o : ord) { if (!shadow) { const int v = o.d < 420.f && litSpot(o.q->c, V3(o.q->r, 0, o.q->r)) ? WV_FOLIAGE : WV_FOL0; if (v != cur) { cur = v; useW(v); setMat(m); } }
    const bool near = !shadow && o.q->near.vbo && o.d < R; if (owOn) owDrawTree(*o.q, near); else drawMesh(near ? o.q->near : o.q->far, M4()); }
}
static void drawPlayer(const M4& base, float flameL, bool on); static void drawRamp();
static void drawStaticCasters() {   // everything that stands still: land, props, trees, outposts
  { Mat tm; tm.vc = true; setMat(tm); drawTerrain(camPos, 2); }
  { M4 sm = mScale(WK, WK, WK); int cur = -1;
    for (int key = 0; key < K_N; key++) for (Chunk* c : chunks) for (auto& m : c->meshes) { if (m.key != key || !clipVisible(m.m.c, m.m.r)) continue; if (cur != key) { setMat(matK[key]); cur = key; } drawMesh(m.m, c->ox != 0 || c->oz != 0 ? mul(mTrans(c->ox, 0, c->oz), sm) : sm); } }
  { drawSolid = false; std::memcpy(wU, wUSh[1], sizeof(GLint) * U_N); curW = -1; glUseProgram(progShF); glUniformMatrix4fv(wU[U_VP], 1, GL_FALSE, gVP.m); glUniform1i(wU[U_TEX], 0); { V3 L = camPos + env.sunD * 9000.f; glUniform3f(wU[U_CAM], L.x, L.y, L.z); } drawTrees(true); std::memcpy(wU, wUSh[0], sizeof(GLint) * U_N); glUseProgram(progSh); drawSolid = true; }
  for (Target* t : targets) {
    if (t->tank || (!t->alive && !(t->cT >= 0 && t->cT < 1)) || !clipVisible(t->center, std::max(t->h, std::max(t->w, t->d)))) continue; M4 base = targetBase(t);
    for (auto& p : t->parts) { if (!p.visible || p.type == PT_BEACON || p.type == PT_RING) continue; const Mesh& ms = p.owns ? p.own : p.lo ? *p.lo : *p.mesh; setMat(p.mat); drawMesh(ms, mul(base, p.local)); }
  }
}
static void drawMovingCasters(bool shipOwn) {   // shipOwn: the plane has a map of its own
  for (Target* t : targets) { if (!t->tank || !t->visible || !clipVisible(t->center, 12)) continue; Mat tm; tm.vc = true; tm.metal = true; setMat(tm); M4 b2 = mul(targetBase(t), mScale(1.35f, 1.35f, 1.35f)); drawMesh(tankBody, b2); drawMesh(tankTurret, mul(b2, mul(mTrans(0, 1.65f, 0), mRotY(t->turAng)))); }
  inShadow = true; drawEnemies(); drawWreck(); inShadow = false;
  if (!shipOwn && shipVisible && (S.state == 1 || S.state == 2)) drawPlayer(mul(mTrans(shipPos.x, shipPos.y, shipPos.z), mul(shipRotM(), mScale(shipScale, shipScale, shipScale))), flameLen, false);
}
static void drawIntoShadow(ShRt& rt, const M4& vp, const std::function<void()>& draw) {
  glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0); glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, 0); glActiveTexture(GL_TEXTURE0);
  glBindFramebuffer(GL_FRAMEBUFFER, rt.f); glViewport(0, 0, rt.n, rt.n); glClearColor(1, 1, 1, 1); glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDisable(GL_CULL_FACE);
  M4 keep = gVP; gVP = vp; const bool hz = hzOn; hzOn = false; std::memcpy(wU, wUSh[0], sizeof(GLint) * U_N);
  curW = -1; glUseProgram(progSh); glUniformMatrix4fv(wU[U_VP], 1, GL_FALSE, vp.m); glUniform3f(wU[U_VX], S.t, -1e5f, 0.f);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3);
  drawSolid = true; draw(); drawSolid = false; discardDepth();   // perf: the shadow depth buffer is not needed after the pass
  useW(WV_OBJECT); gVP = keep; hzOn = hz;
}
static M4 shipModelM();
#include "vehdraw.inc"
static void wreckShipBuild() {   // the player's own plane, with its parts and colours, ready to be torn apart: made when a run starts, so losing it costs nothing
  static int key = -1; if (wreckShip.epoch == glEpoch && key == shipLookIdx) return; key = shipLookIdx; for (WreckBit& b : wreck) if (b.set == &wreckShip) b.life = 0;
  std::vector<EngPt> se = shipEng; const float a0 = mntX, b0 = mntY, c0 = mntZ; std::vector<Vert> va, vr; buildPlaneMesh(SAVE.rocket % RK_N, composeLook(SAVE.rocket, -1, -1), va, vr); va.insert(va.end(), vr.begin(), vr.end()); shipEng = se; mntX = a0; mntY = b0; mntZ = c0; wreckTear(wreckShip, va);
}
static void wreckPlayer() { if (driving()) { wreckVehicle(); dr.st = DV_PLANE; ramp.on = false; return; } wreckShipBuild(); wreckSpawn(wreckShip, mul(shipModelM(), mul(mRotZ(shipBodyRoll), mRotX(-PI_ / 2))), vel, false, 1.f); }
static M4 shipModelM() { return mul(mTrans(shipPos.x, shipPos.y, shipPos.z), mul(shipRotM(), mScale(shipScale, shipScale, shipScale))); }
static V3 shAt;   // middle of the stored shadow picture
static void shadowPass() {
  const bool had = gShadowOn; gShadowOn = false; gShipSh = 0; const int q = shadowQuality(); const V3 L = env.sunD.norm();
  if (!SAVE.set.shadow || env.sunD.y < .12f || !terrBuilt) return;
  if (shipVisible && (S.state == 1 || S.state == 2 || S.state == 3)) {   // your plane: a tight 512 px map (a few centimetres per pixel), so fins, wings and missiles shade each other. Cheap enough for every quality level.
    shShip.setup(512); const float E = 5.6f * shipScale; const M4 V = mLookAt(shipPos + L * 60.f, shipPos, V3(0, 1, 0)); gSsVP = mul(mOrtho(-E, E, -E, E, 60.f - E, 60.f + E), V);
    drawIntoShadow(shShip, gSsVP, [&] { drawPlayer(shipModelM(), flameLen, false); }); gShipSh = S.state == 3 ? 0.f : clampf(1.f - (shipPos.y - gH(shipPos.x, shipPos.z)) / 520.f, .25f, .9f);
    if (S.state == 3) gShipSh = .011f;
  }
  gLitSpots.clear(); gDynSh = false; if (S.state == 1 && env.pi1 > .02f) gLitSpots.push_back({env.pl1.x, env.pl1.z, env.pr1 + 2.f, 112.f}); if (expLightI > .001f) gLitSpots.push_back({expLightPos.x, expLightPos.z, env.pr0, env.pr0});
  auto fall = [&](V3 p, float r) {   // where its shadow lands: down the sun ray to the ground
    float t = 0; for (int i = 0; i < 4; i++) t = std::max(0.f, (p.y - gH(p.x - L.x * t, p.z - L.z * t)) / L.y); if (t > 900.f) return false; const V3 g = p - L * t; const float R = r / L.y + 9.f; gLitSpots.push_back({g.x, g.z, R, R}); if (g.y < gTP.wl - 1.f && p.y > gTP.wl) { const float tw = (p.y - gTP.wl) / L.y; gLitSpots.push_back({p.x - L.x * tw, p.z - L.z * tw, R, R}); } return g.dist(camPos) < 480.f + r; };
  if (gShipSh > 0 && S.state != 3) fall(shipPos, 7.f * shipScale);
  if (!q || S.state == 3) return;
  // Shadows of everything that stands still. The sun of a map does not move, so they are drawn once for the land around you, painted into a map of the ground seen from
  // (In the open world it does move: there the picture is made anew, spread over five frames, each third of a degree, and more often when long evening shadows move fast.)
  // above (one look-up when the land is drawn), and kept until you leave the middle of it, something in it is destroyed, or the sun or the world changes.
  const int N = q == 2 ? 2048 : 1536; const float E = q == 2 ? 520.f : 450.f, DIST = 1300.f; static uint32_t gen = 0, sig = 0; static int ep = -1, step = 0; V3& at = shAt; static V3 sun; const uint32_t wg = owOn ? 0x80000000u + ow.gen : worldGen;   // plants of the open world come and go far outside this map: no reason to draw it again
  static uint32_t when = 0, ver = 0; static bool rough = false; const bool settled = terrainSettled(camPos);
  uint32_t sg = 7; bool falling = false; for (const Target* t : targets) if (!t->tank) { sg = sg * 31u + (t->alive ? 1u : t->cT >= 1 ? 2u : 3u); falling |= !t->alive && t->cT >= 0 && t->cT < 1 && t->center.dist(camPos) < E * 1.3f; }
  V3 fl(camFwd.x, 0, camFwd.z); fl = fl.len2() > .01f ? fl.norm() : V3(0, 0, -1); V3 C = camPos + fl * (E * .36f); C.y = gH(C.x, C.z);
  const bool lost = !had || shMap.n != N || gen != wg || ep != glEpoch || lmCur < 0 || sun.dot(L) < (owOn ? .996f : .9998f), turn = owOn && step <= 0 && (sun - L).len() > .0061f * clampf(L.y * 1.7f, .3f, 1.f), far = std::hypot(C.x - at.x, C.z - at.z) > E * .24f, jump = lost || std::hypot(C.x - at.x, C.z - at.z) > E * .75f;
  auto paint = [&](int part) {   // a quarter of the ground map per frame, so no frame pays for all of it
    LmRt& M = lmap[lmCur == 0 ? 1 : 0]; const M4 keep = gVP; const bool hz = hzOn; hzOn = false; const float k = 1.f / E; if (part <= 0) { M.setup(N); M.x = at.x; M.z = at.z; M.k = .5f / E; }
    glActiveTexture(GL_TEXTURE0 + 5); glBindTexture(GL_TEXTURE_2D, 0); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, shMap.t); glActiveTexture(GL_TEXTURE0); glBindFramebuffer(GL_FRAMEBUFFER, M.f); glViewport(0, 0, N, N); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); useW(WV_BAKE);
    for (int i = 0; i < 4; i++) { if (part >= 0 && i != part) continue; const int h = N / 2; glEnable(GL_SCISSOR_TEST); glScissor(i & 1 ? h : 0, i & 2 ? h : 0, h, h); const float cx = at.x + (i & 1 ? E * .5f : -E * .5f), cz = at.z + (i & 2 ? E * .5f : -E * .5f);
      M4 V; for (float& f : V.m) f = 0; V.m[0] = 2.f * k; V.m[9] = 2.f * k; V.m[12] = -cx * 2.f * k; V.m[13] = -cz * 2.f * k; V.m[15] = 1.f; gVP = V;   // only used to leave out the blocks outside this quarter
      glUniformMatrix4fv(wU[U_SHVP], 1, GL_FALSE, gShVP.m); glUniform4f(wU[U_LM], M.x, M.z, M.k, 0); glUniform4f(wU[U_SHI], (float)N, 0, 0, 0); glUniform1i(wU[U_SH], 1); glUniform2f(uLoc(progW[WV_BAKE], "u_bk"), (float)N, 1.f / N);
      glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3); drawTerrain(camPos, 2, 1e9f, true); }
    glDisable(GL_SCISSOR_TEST); glEnable(GL_DEPTH_TEST); gVP = keep; hzOn = hz; if (part < 0 || part == 3) lmCur = lmCur == 0 ? 1 : 0; useW(WV_OBJECT); };
  if (step && ver != terrVer) step = -1;   // a ring moved on in between: land and shadow would not fit together, start over
  if (!lost && step > 0) { paint(4 - step); step--; }
  else if (jump || far || turn || step < 0 || (rough && settled) || sg != sig || (falling && frameNo - when > 6)) {
    gen = wg; ep = glEpoch; sig = sg; sun = L; when = frameNo; ver = terrVer; rough = !settled; shMap.setup(N); at = C;
    M4 V = mLookAt(C + L * DIST, C, V3(0, 1, 0)); V3 rt(V.m[0], V.m[4], V.m[8]), up(V.m[1], V.m[5], V.m[9]); const float tx = 2.f * E / N, cx = C.dot(rt), cy = C.dot(up); C = C + rt * (std::round(cx / tx) * tx - cx) + up * (std::round(cy / tx) * tx - cy);   // snapped to whole texels, so nothing crawls when the map moves on
    V = mLookAt(C + L * DIST, C, V3(0, 1, 0)); gShVP = mul(mOrtho(-E, E, -E, E, DIST - 1000.f, DIST + 600.f), V); at.x = std::round(at.x / tx) * tx; at.z = std::round(at.z / tx) * tx;
    drawIntoShadow(shMap, gShVP, [&] { drawStaticCasters(); }); if (jump) { paint(-1); step = 0; } else step = 4; }
  gShadowOn = true;
  // moving things: a map of their own, every second frame, and only when there is one whose shadow you could see
  { static int de = -1; bool any = gShipSh <= 0 && shipVisible && S.state != 0; if (any) any = fall(shipPos, 7.f * shipScale);
    for (const Enemy& e : enemies) if (e.alive) any |= fall(e.p, 9.f); if (bs.on) any |= fall(bs.p, BOSSD[bs.id].R * 1.4f); for (const WreckBit& b : wreck) if (b.life > 0) any |= fall(b.pos, 8.f); for (const Target* t : targets) if (t->tank && t->visible) any |= fall(t->center, 6.f);
    static bool was = false; if (any && (!was || de != glEpoch || S.snap || !(frameNo & 1))) { de = glEpoch; shDyn.setup(1024); const float D = 250.f; V3 c = camPos + fl * (D * .8f); c.y = gH(c.x, c.z);
      M4 V = mLookAt(c + L * DIST, c, V3(0, 1, 0)); V3 rt(V.m[0], V.m[4], V.m[8]), up(V.m[1], V.m[5], V.m[9]); const float tx = 2.f * D / 1024.f, cx = c.dot(rt), cy = c.dot(up); c = c + rt * (std::round(cx / tx) * tx - cx) + up * (std::round(cy / tx) * tx - cy);
      V = mLookAt(c + L * DIST, c, V3(0, 1, 0)); gDsVP = mul(mOrtho(-D, D, -D, D, DIST - 1000.f, DIST + 600.f), V); const bool own = gShipSh > 0; drawIntoShadow(shDyn, gDsVP, [&] { drawMovingCasters(own); }); }
    was = any; gDynSh = any; }
}
// perf: drivers finish compiling a shader the first time it is drawn with a given blend state, which showed as a stutter at the first explosion, the first flame or the
// first water of a run. Every program is drawn once into a corner nobody sees, right after start-up.
static bool warmAgain = false;   // set when the open world has just made its own
static void warmShaders() {
  static int ep = -1; if ((ep == glEpoch && !warmAgain) || !fbo) return; ep = glEpoch; warmAgain = false;
  glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, 2, 2); glDepthMask(GL_FALSE); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tWhite);
  static const float z[36] = {0}; GLuint vb; glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, sizeof z, z, GL_STREAM_DRAW); for (int i = 0; i < 4; i++) { glVertexAttribPointer(i, 2, GL_FLOAT, GL_FALSE, 0, (void*)0); glEnableVertexAttribArray(i); }
  auto go = [&](GLuint p, int blend) { glUseProgram(p); if (blend) { glEnable(GL_BLEND); if (blend == 1) sceneBlend(false); else if (blend == 2) sceneBlend(true); else glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); } else glDisable(GL_BLEND); glDrawArrays(GL_TRIANGLES, 0, 3); };
  for (int v = 0; v < WV_N; v++) if (v != WV_BAKE) go(progW[v], v == WV_WATER || v == WV_WAT0 || v == WV_WAT1 ? 1 : 0); go(progW[WV_OBJECT], 1); go(progW[WV_METAL], 1); go(progF, 0); go(progF2, 0); go(progF3, 0); go(progS, 0); go(progP, 1); go(progP, 2); go(progV, 3); go(progJ, 3); go(progK, 1); go(progQ, 3); go(progWk, 1); go(progT, 3); go(progR, 1); go(progX, 3);
  glDisable(GL_BLEND); glDepthMask(GL_TRUE); glDeleteBuffers(1, &vb); glUseProgram(0);
}
#include "openenv.inc"
static void renderScene() {
  owProgs(); resizeFbo(); warmShaders(); lightSetup(); plumes.clear(); postHangar = S.state == 3; postLite = SAVE.set.lite != 0;
  M4 proj = mPersp(camFov, (float)SW / SH, 1.5f, 9500), view = mLookAt(camPos, camLook, camUp); gVP = mul(proj, view);
  frameNo++; { static V3 last; V3 cv = (camPos - last) * (1.f / std::max(.004f, frameDt)); last = camPos; if (cv.len() > 400.f) cv = V3(); terrainUpdate(camPos, cv); } horizonStart(camPos); setupPostCam(gVP); treesUpdate(treesFresh); treesFresh = false; shadowPass();
  const bool clouds = S.state != 3; if (clouds) cloudPass(); else if (cloudEpoch != glEpoch || cloudMap != cloudKey()) buildClouds(cloudKey());
  glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, fbW, fbH);
  glClearColor(env.fogC.x, env.fogC.y, env.fogC.z, 1); glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  drawCalls = 0; glDisable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL);
  env.pl0 = expLightPos; env.pi0 = expLightI; if (S.state != 1) env.pi1 = 0;
  setSceneUniforms(gVP);
  // ground
  roadPrepare(); auto useLand = [](int v) { useW(v); glUniform4f(wU[U_MOR], 0, 0, 0, 0); Mat tm; tm.vc = true; tm.tint = rgbV(gTPal.rock); setMat(tm); if (v == WV_GROUND || v == WV_G5 || v == WV_G6) roadUniforms(v); if (owOn) owGroundUniforms(v); };
  auto landTex = [](bool on) { glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, on ? (gShadowOn && lmCur >= 0 ? lmap[lmCur].t : tWhite) : tEnv); glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, on ? (gDynSh ? shDyn.t : tWhite) : tHull); glActiveTexture(GL_TEXTURE0); };
  landTex(true); drawLand(camPos, fogFar, useLand); landTex(false); if (owOn) owUnbind(); useW(WV_OBJECT);
  // static world meshes grouped by material
  { M4 sm = mScale(WK, WK, WK);
    for (int key = 0; key < K_N; key++) { bool bound = false;
      for (Chunk* c : chunks) for (auto& m : c->meshes) { if (m.key != key || !m.vis) continue; const V3 mc = m.m.c; const float mr = m.m.r; if (!clipVisible(mc, mr) || horizonHides(mc, mr, mc.y + mr) || (fogK > 0 && mc.dist(camPos) - mr > fogFar)) continue;
        if (!bound) { bound = true; setMat(matK[key]); } drawMesh(m.m, c->ox != 0 || c->oz != 0 ? mul(mTrans(c->ox, 0, c->oz), sm) : sm); } } }
  drawTrees(false); useW(WV_OBJECT);
  if (fogK > 0) fogScale(.45f);
  // targets (opaque parts)
  for (Target* t : targets) {
    if (!t->visible) continue; if (t->alive == false && t->cT < 0 && !t->tank) continue;
    M4 base = targetBase(t);
    if (t->tank) {
      if (!clipVisible(t->center, 12)) continue;
      Mat tm; tm.vc = true; tm.metal = true; setMat(tm); M4 b2 = mul(base, mScale(1.35f, 1.35f, 1.35f)); drawMesh(tankBody, b2); drawMesh(tankTurret, mul(b2, mul(mTrans(0, 1.65f, 0), mRotY(t->turAng))));
      continue;
    }
    if (!clipVisible(t->center, std::max(t->h, std::max(t->w, t->d)) * .9f) || horizonHides(t->center, std::max(t->h, std::max(t->w, t->d)) * .9f, t->center.y + t->h)) continue;
    for (auto& p : t->parts) { if (!p.visible || p.type == PT_BEACON) continue; const Mesh& ms = p.owns ? p.own : p.lo && t->center.dist(camPos) > 110.f ? *p.lo : *p.mesh; M4 loc = p.local;
      if (p.type == PT_RING) { float pl = 1 + .05f * std::sin(S.t * 4 + t->h); loc = mul(mTrans(0, p.ringY, 0), mul(mRotX(PI_ / 2), mul(mRotZ(p.spin), mScale(pl, pl, 1)))); }
      setMat(p.mat); drawMesh(ms, mul(base, loc)); }
  }
  if (fogK > 0) fogScale(1.f);
  // sky (rotation-only view). perf: drawn after everything solid, on the far plane, so it is only shaded where it shows; the water comes after it because it lets things through
  { M4 vr = view; vr.m[12] = vr.m[13] = vr.m[14] = 0; M4 svp = mul(proj, vr);
    const GLuint progS = owOn ? owSkyProg() : skyProgBase(); glUseProgram(progS); glUniformMatrix4fv(uLoc(progS, "u_vp"), 1, GL_FALSE, svp.m); glUniform1i(uLoc(progS, "u_tex"), 0);
    const V3 sk = linSun * (MAPS[curMapIdx].sunI > 0 ? 1.f : 0.f); glUniform1f(uLoc(progS, "u_star"), nightK); glUniform3f(uLoc(progS, "u_sunD"), env.sunD.x, env.sunD.y, env.sunD.z); glUniform3f(uLoc(progS, "u_sunC"), sk.x, sk.y, sk.z); glUniform4f(uLoc(progS, "u_fk"), sq3(env.fogC).x, sq3(env.fogC).y, sq3(env.fogC).z, fogEff() * 150.f); glUniform1f(uLoc(progS, "u_disc"), std::cos(MAPFX[curMapIdx].discR * .42f)); if (owOn) owSkyUniforms(progS);
    glDepthMask(GL_FALSE); glDisable(GL_BLEND); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, owOn ? owSkyTex() : tSky); glBindBuffer(GL_ARRAY_BUFFER, skyMesh.vbo);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)24);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, skyMesh.ibo); glDrawElements(GL_TRIANGLES, skyMesh.n, GL_UNSIGNED_SHORT, (void*)0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glDepthMask(GL_TRUE); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3); useW(WV_OBJECT); }
  if (vehShown() || (ramp.on && S.state == 1)) drawRamp();
  { const GLuint lm = gShadowOn && lmCur >= 0 ? lmap[lmCur].t : tWhite; glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, lm); drawWater(camPos, fogFar); if (owOn) owUnbind(); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, gShadowOn ? shMap.t : tWhite); glActiveTexture(GL_TEXTURE0); }
  if (fogK > 0) fogScale(.30f); drawEnemies(); drawEnemyMissiles(); if (pvOn && S.state == 1) drawRivalMissiles(); if (fogK > 0) { useW(WV_OBJECT); fogScale(1.f); }
  // ship, clones, debris
  if (shipVisible && (S.state == 1 || S.state == 3 || S.state == 2)) {
    M4 sb = shipModelM();
    drawPlayer(sb, flameLen, true);
    if ((S.state == 1 && dr.st == DV_PLANE) || S.state == 3) {   // missiles hanging under the wings (same local frame as the plane mesh)
      M4 pm = mul(sb, mul(mRotZ(shipBodyRoll), mRotX(-PI_ / 2)));
      for (int i = 0; i < 2; i++) { if (!mount[i]) continue; float k = .42f * (.3f + .7f * mountAnim[i]);
        M4 m = mul(pm, mul(mTrans((i ? -1.f : 1.f) * mntX, mntY - 1.2f * (1 - mountAnim[i]), mntZ), mScale(k, k, k)));
        Mat a; a.vc = true; a.metal = a.skin = true; setMat(a); drawMesh(msA, m); Mat r; r.vc = true; r.metal = r.skin = true; r.emis = rgbV(shipAccC) * .05f; setMat(r); drawMesh(msR, m); }
    }
  }
  if (ms.on) {
    M4 mb = mul(mTrans(ms.p.x, ms.p.y, ms.p.z), mul(mEulerYXZ(ms.pitch, ms.yaw, 0), mScale(.85f, .85f, .85f))), m = mul(mb, mul(mRotZ(ms.roll), mRotX(-PI_ / 2)));
    Mat a; a.vc = true; a.metal = a.skin = true; setMat(a); drawMesh(msA, m); Mat r; r.vc = true; r.metal = r.skin = true; r.emis = rgbV(shipAccC) * .05f; setMat(r); drawMesh(msR, m);
    addPlume(m, 0, -3.7f, 0, .46f, btnBoost ? 5.8f : 4.2f, rgbV(0xffb060), 1.f);
  }
  for (auto& c : clones) {
    V3 d = c.d, z(0, 0, -1), ax = z.cross(d); float s = ax.len(), cs = z.dot(d); M4 rot;
    if (s > 1e-5f) { ax = ax * (1 / s); float x = ax.x, y = ax.y, zz = ax.z, t = 1 - cs; // axis-angle
      rot.m[0] = t * x * x + cs; rot.m[1] = t * x * y + s * zz; rot.m[2] = t * x * zz - s * y; rot.m[4] = t * x * y - s * zz; rot.m[5] = t * y * y + cs; rot.m[6] = t * y * zz + s * x; rot.m[8] = t * x * zz + s * y; rot.m[9] = t * y * zz - s * x; rot.m[10] = t * zz * zz + cs; }
    drawShipModel(mul(mTrans(c.p.x, c.p.y, c.p.z), mul(rot, mScale(.8f * shipK(), .8f * shipK(), .8f * shipK()))), 1, false);
  }
  drawWreck();
  if (clouds) { drawClouds(proj); useW(WV_OBJECT); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3); }   // after everything solid, before everything that glows
  // race rings
  for (auto& r : raceRings) { if (!r.vis) continue; Mat m; m.unlit = true; m.tint = rgbV(r.col); m.alpha = r.alpha; m.blend = true; setMat(m);
    drawMesh(ringMesh, mul(mTrans(r.pos.x, r.pos.y, r.pos.z), mul(mRotY(std::atan2(r.dir.x, r.dir.z)), mScale(r.scl, r.scl, 1)))); }
  drawAlly();
  // (the tall light pillars over targets are gone: the HUD marker, the edge arrows and the radar show where they are)
  // shadows: everything is flattened along the sun ray onto the ground; drawn late with a depth bias so they never z-fight
  if (env.sunD.y > .12f && S.state != 3 && S.state != 0 && MAPS[curMapIdx].kind != MK_LAND) {
    const V3 sd = env.sunD; const float sy = std::max(sd.y, .34f), kx = sd.x / sy, kz = sd.z / sy; const bool island = MAPS[curMapIdx].kind == MK_ISLAND;
    static GLuint shVbo = 0; if (!shVbo) glGenBuffers(1, &shVbo);
    Mat sh; sh.unlit = true; sh.tint = rgbV(0x03050c); sh.blend = true; sh.depthWrite = false;
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-2.f, -8.f);
    if (shipVisible && S.state == 1) {   // the plane's own shadow: it grows sharper as you drop toward the ground
      float al = .44f * clampf(1.f - (shipPos.y - 6.f) / 260.f, 0.f, 1.f);
      if (al > .02f) { sh.alpha = al; setMat(sh); M4 SM; SM.m[4] = -kx; SM.m[5] = 0; SM.m[6] = -kz; SM.m[13] = .05f;
        M4 sb = mul(mTrans(shipPos.x, shipPos.y, shipPos.z), mul(shipRotM(), mScale(shipScale, shipScale, shipScale)));
        M4 m = mul(SM, mul(sb, mul(mRotZ(shipBodyRoll), mRotX(-PI_ / 2)))); drawMesh(shipA, m); drawMesh(shipR, m); }
    }
    if (S.state == 1 || S.state == 2) enemyShadows(kx, kz, sh);
    if (!island) {   // buildings and other solids near the camera
      static std::vector<Vert> shV; shV.clear();
      struct P2 { float x, y; };
      auto addBox = [&](const AABB& b) {
        P2 pt[8]; int n = 0; const float ys[2] = {std::max(b.y0, 0.f), b.y1};
        for (int a = 0; a < 2; a++) for (int c = 0; c < 2; c++) for (int d = 0; d < 2; d++) pt[n++] = {(c ? b.x1 : b.x0) - ys[a] * kx, (d ? b.z1 : b.z0) - ys[a] * kz};
        std::sort(pt, pt + 8, [](const P2& p, const P2& q) { return p.x < q.x || (p.x == q.x && p.y < q.y); });
        P2 h[16]; int k = 0; auto cr = [](const P2& o, const P2& a, const P2& b2) { return (a.x - o.x) * (b2.y - o.y) - (a.y - o.y) * (b2.x - o.x); };
        for (int i = 0; i < 8; i++) { while (k >= 2 && cr(h[k - 2], h[k - 1], pt[i]) <= 0) k--; h[k++] = pt[i]; }
        for (int i = 6, t = k + 1; i >= 0; i--) { while (k >= t && cr(h[k - 2], h[k - 1], pt[i]) <= 0) k--; h[k++] = pt[i]; }
        k--; if (k < 3) return; P2 c0{0, 0}; for (int i = 0; i < k; i++) { c0.x += h[i].x; c0.y += h[i].y; } c0.x /= k; c0.y /= k;
        for (int i = 0; i < k; i++) { P2 a = h[i], b2 = h[(i + 1) % k];
          shV.push_back({c0.x, .05f, c0.y, 0, 1, 0, 0, 0, 255, 255, 255, 255}); shV.push_back({a.x, .05f, a.y, 0, 1, 0, 0, 0, 255, 255, 255, 255}); shV.push_back({b2.x, .05f, b2.y, 0, 1, 0, 0, 0, 255, 255, 255, 255}); }
      };
      for (Chunk* c : chunks) for (auto& b : c->ob) {
        if (b.y1 < 5 || b.y0 > 6 || shV.size() > 5400) continue; if (b.x1 - b.x0 < 1.f && b.z1 - b.z0 < 1.f) continue;
        float dx = (b.x0 + b.x1) * .5f - camPos.x, dz = (b.z0 + b.z1) * .5f - camPos.z; if (dx * dx + dz * dz > 380.f * 380.f) continue; addBox(b); }
      for (Target* t : targets) { if (!t->alive || !t->visible || t->tank || t->b.y1 < 5 || shV.size() > 5400) continue;
        float dx = (t->b.x0 + t->b.x1) * .5f - camPos.x, dz = (t->b.z0 + t->b.z1) * .5f - camPos.z; if (dx * dx + dz * dz > 380.f * 380.f) continue; addBox(t->b); }
      if (!shV.empty()) { sh.alpha = .3f; setMat(sh); glBindBuffer(GL_ARRAY_BUFFER, shVbo); glBufferData(GL_ARRAY_BUFFER, shV.size() * sizeof(Vert), shV.data(), GL_STREAM_DRAW);
        Mesh dm; dm.vbo = shVbo; dm.n = (int)shV.size(); drawMesh(dm, M4()); }
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
  }
  // smoke and fire (sorted), then plumes and vapour, then glows
  { glEnable(GL_BLEND); glDepthMask(GL_FALSE); V3 right(view.m[0], view.m[4], view.m[8]), up(view.m[1], view.m[5], view.m[9]); pCam = camPos; const V3 fc = sq3(env.fogC); glActiveTexture(GL_TEXTURE0);
    drawWake(); drawScorchPass(); auto smokeU = [&](GLuint p) { glUseProgram(p); glUniformMatrix4fv(uLoc(p, "u_vp"), 1, GL_FALSE, gVP.m); glUniform1i(uLoc(p, "u_tex"), 0); glUniform1i(uLoc(p, "u_det"), 0); glUniform3f(uLoc(p, "u_cam"), camPos.x, camPos.y, camPos.z); glUniform3f(uLoc(p, "u_fogC"), fc.x, fc.y, fc.z); glUniform1f(uLoc(p, "u_fogD"), linFogD); glUniform2f(uLoc(p, "u_fg"), fogS, fogEff());
      glUniform3f(uLoc(p, "u_sunC"), linSun.x, linSun.y, linSun.z); glUniform3f(uLoc(p, "u_hemiS"), linHemi.x, linHemi.y, linHemi.z); glUniform3f(uLoc(p, "u_hemiG"), linHemiG.x, linHemiG.y, linHemiG.z);
      glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3); };
    smokeU(progT); drawTrailRibbons(env.sunD, fc); smokeU(progV); drawVolumePuffs(right, up, env.sunD);
    drawVaporCone(); drawPlumes(); drawShells(); if (gShieldA > 0 && S.state == 1) { const float r = SHIP_S * 6.4f; drawShellAt(shipPos, V3(r, r * .7f, r), sq3(rgbV(0x5ac0ff)) * 1.7f, gShieldA * (1.f + shieldHit), 2.2f, shieldHit); } drawWeather(gVP);
    glUseProgram(progP); glUniformMatrix4fv(uLoc(progP, "u_vp"), 1, GL_FALSE, gVP.m); glUniform1i(uLoc(progP, "u_tex"), 0); glUniform3f(uLoc(progP, "u_cam"), camPos.x, camPos.y, camPos.z); glUniform1f(uLoc(progP, "u_fogD"), linFogD); glUniform2f(uLoc(progP, "u_fg"), fogS, fogEff()); glUniform1f(uLoc(progP, "u_gain"), 1.4f);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3); glEnable(GL_BLEND); glDepthMask(GL_FALSE);
    drawFireGlow(); if (S.state == 1 || S.state == 2) drawTrails(); drawTracks(); pDust.draw(right, up); glUniform1f(uLoc(progP, "u_gain"), 1.4f); drawShots(right, up); pGlow.draw(right, up); pRing.draw(right, up); glDepthMask(GL_TRUE); }
  discardDepth();   // perf: keep only the colour (+ distance in alpha) of the scene buffer
  glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, SW, SH); glDisable(GL_DEPTH_TEST);
  blitFbo();
}
