// Desktop check of the visual effects: explosions over time, cannon hits, missile + engine trails, boss laser and boss death.
//   shot_vfx <outdir> [map]      contact-sheet frames (use VW/VH env for size)
//   shot_vfx stress              many simultaneous blasts: particle caps, finite values, frame cost
//   shot_vfx boss <outdir> [map] [scene]  boss ability effects (bossvfx.inc) called directly, one scene each (or only the named one): telegraph,
//                                tornado, shock, bolt, bubble, gust, ghost, burst, arena, cue, heavy (all at once: particle / draw call / vertex budget)
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <chrono>
#if 0
#define IMPACT_HOOK (void)0
#endif
static int VW = getenv("VW") ? atoi(getenv("VW")) : 800, VH = getenv("VH") ? atoi(getenv("VH")) : 360;
static void save(const char* name) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen(name, "wb"); fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f);
  fclose(f);
}
static void aim(V3 pos, V3 dir, float spd);
// boss ability effects in isolation: each scene calls the vfx* functions itself every frame (like the boss abilities do), then saves frames and prints the
// cost of that frame: particles in the shared pools, our own motes, vertices and draw calls of the effects pass, and the CPU time of the frame.
template <class H, class SV> static int bossScenes(const char* out, std::string only, V3 p, H hold, SV save) {
  char nm[256]; int fails = 0; const V3 F = V3(0, -.08f, -1).norm();
  auto clearFx = [&]() { pFire.p.clear(); pSmoke.p.clear(); pGlow.p.clear(); pRing.p.clear(); gMotes.clear(); enemies.clear(); shots.clear(); flares.clear(); gVfxPeakMotes = 0; };
  auto ground = [&](float fwd, float side) { V3 q = p + F * fwd + V3(1, 0, 0) * side; q.y = gH(q.x, q.z); return q; };
  auto stats = [&](const char* name, double ms) {
    int parts = (int)(pFire.p.size() + pSmoke.p.size() + pGlow.p.size() + pRing.p.size());
    printf("[state %d pause %d] ", S.state, (int)S.pause); printf("%-9s particles %3d (smoke %3d glow %3d ring %2d) motes %3d (peak %3d)  fx verts %5d  draw calls %3d  frame %.1f ms\n", name, parts, (int)pSmoke.p.size(), (int)pGlow.p.size(), (int)pRing.p.size(), (int)gMotes.size(), gVfxPeakMotes, gVfxVerts, drawCalls, ms);
    for (auto& m : gMotes) if (!std::isfinite(m.p.x + m.p.y + m.p.z)) fails++;
  };
  auto run = [&](const char* name, int nf, int shotEvery, auto body) {
    if (!only.empty() && only != name) return; clearFx(); hold(4); int k = 0; double ms = 0;
    for (int f = 0; f < nf; f++) { float t = f / 30.f; enemies.clear(); body(t);
      pSmoke.p.erase(std::remove_if(pSmoke.p.begin(), pSmoke.p.end(), [&](const Particle& q) { return q.pos.dist(shipPos) < 45.f; }), pSmoke.p.end());   // the held plane's own exhaust piles up in front of the camera auto t0 = std::chrono::steady_clock::now(); hold(1); ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
      if (shotEvery > 0 && (f + 1) % shotEvery == 0) { snprintf(nm, 256, "%s/vfx_%s_%d.ppm", out, name, k++); save(nm); } }
    stats(name, ms);
  };
  run("telegraph", 30, 15, [&](float t) { for (int i = 0; i < 3; i++) vfxTelegraph(ground(170.f + i * 40.f, (i - 1) * 55.f), 26.f, 0xffd27a, std::fmod(t * .7f + i * .33f, 1.f)); vfxTelegraph(p + F * 140.f + V3(0, 30, 0), 18.f, 0x7a6aff, .5f); });
  run("tornado", 60, 20, [&](float t) { vfxTornado(ground(230.f, -40.f), 26.f, 160.f, 0xffd27a, t * 1.5f, std::min(1.f, t * 2.f)); vfxTornado(ground(300.f, 70.f), 26.f, 160.f, 0xffd27a, t * 1.5f, std::min(1.f, t * 2.f)); });
  run("shock", 45, 15, [&](float t) { vfxShockRing(ground(260.f, 0), 40.f + 90.f * t, 0xffe8a0, 1.f - t * .5f); });
  run("bolt", 24, 12, [&](float t) { (void)t; V3 P[4]; for (int i = 0; i < 4; i++) P[i] = p + F * 120.f + V3((i - 1.5f) * 40.f, -10.f + (i & 1) * 8.f, 0); for (int i = 0; i < 3; i++) vfxBolt(P[i], P[i + 1], 0xfff23a, 1.3f, 1.f); });
  run("bubble", 20, 20, [&](float t) { vfxBubble(p + F * 90.f + V3(0, 6, 0), 26.f, 0x40f0e0, std::min(1.f, t * 3.f)); });
  run("gust", 60, 20, [&](float t) { V3 a = p + F * 380.f + V3(-60, -10, 0); vfxGust(a, (p - a) * 1.15f, 120.f, 0xd8e0ff, std::min(1.f, t * 2.f)); });
  run("ghost", 30, 0, [&](float t) { for (int i = 0; i < 3; i++) vfxGhost(p + F * 110.f + V3((i - 1) * 45.f, 8, 0), 14.f, 0x40f0e0, std::min(1.f, t * 3.f)); });
  if (only.empty() || only == "ghost") { snprintf(nm, 256, "%s/vfx_ghost_0.ppm", out); save(nm); vfxGhost(p + F * 110.f + V3(-45, 8, 0), 14.f, 0x40f0e0, -1.f); for (int f = 0; f < 6; f++) { vfxGhost(p + F * 110.f + V3(0, 8, 0), 14.f, 0x40f0e0, 1.f); hold(1); } snprintf(nm, 256, "%s/vfx_ghost_1.ppm", out); save(nm); }
  if (only.empty() || only == "burst") { clearFx(); hold(2); vfxBurst(p + F * 100.f, 14.f, 0xff3cd0); hold(4); snprintf(nm, 256, "%s/vfx_burst_0.ppm", out); save(nm); stats("burst", 0); }
  if (only.empty() || only == "arena") { clearFx(); gArenaK = 0; hold(2); snprintf(nm, 256, "%s/vfx_arena_0.ppm", out); save(nm); for (int f = 0; f < 90; f++) { vfxBossArena(1.f, 0xff3cd0); hold(1); }
    snprintf(nm, 256, "%s/vfx_arena_1.ppm", out); save(nm); printf("arena lean %.2f (want 1)\n", gArenaK); if (gArenaK < .9f) fails++; hold(90); printf("arena after the boss %.2f (want 0)\n", gArenaK); if (gArenaK > .1f) fails++; }
  if (only.empty() || only == "cue") {   // intro glance toward a point off to the right: the look turns and comes back, the plane stays on screen
    clearFx(); hold(4); V3 at = p + V3(400, 60, -200); float worst = 1; camCue(CC_BOSS_INTRO, at, 1.6f);
    for (int f = 0; f < 54; f++) { hold(1); bool behind; V3 sp = projectPt(shipPos, behind); worst = std::min(worst, 1.f - std::max(std::fabs(sp.x), std::fabs(sp.y))); V3 d = (at - camPos).norm();
      if (f % 12 == 5) { snprintf(nm, 256, "%s/vfx_cue_%d.ppm", out, f / 12); save(nm); printf("cue t %.2f  view-to-target %.0f deg  plane on screen %s\n", gCamCueT, std::acos(clampf(d.dot(camFwd), -1.f, 1.f)) * 57.3f, behind ? "no" : "yes"); } }
    printf("cue: plane margin to the screen edge %.2f (ndc), cue over %s\n", worst, gCamCue == CC_NONE ? "yes" : "no"); if (worst < .05f || gCamCue != CC_NONE) fails++; }
  run("heavy", 75, 75, [&](float t) {   // the heaviest moment: two tornados, a shock ring, a gust, telegraphs, a bubble, three decoys and a chain
    vfxTornado(ground(230.f, -40.f), 26.f, 160.f, 0xffffff, t, 1.f); vfxTornado(ground(300.f, 70.f), 26.f, 160.f, 0xffffff, t, 1.f); vfxShockRing(ground(260.f, 0), 40.f + 90.f * std::fmod(t, 2.f), 0xffe8a0, 1.f);
    V3 a = p + F * 380.f; vfxGust(a, (p - a), 120.f, 0xd8e0ff, 1.f); for (int i = 0; i < 4; i++) vfxTelegraph(ground(150.f + i * 30.f, 0), 22.f, 0xffffff, .6f);
    vfxBubble(p + F * 160.f + V3(0, 20, 0), 26.f, 0xffffff, 1.f); for (int i = 0; i < 3; i++) vfxGhost(p + F * 140.f + V3((i - 1) * 50.f, 20, 0), 14.f, 0xffffff, 1.f);
    for (int i = 0; i < 4; i++) vfxBolt(p + F * 120.f + V3((i - 2) * 30.f, 0, 0), p + F * 120.f + V3((i - 1) * 30.f, 0, 0), 0xfff23a, 1.2f, 1.f); vfxBossArena(1.f, 0xffffff); });
  printf("FAILS %d\n", fails); return fails ? 1 : 0;
}
static void aim(V3 pos, V3 dir, float spd) { shipPos = pos; fwdV = dir.norm(); rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); vel = fwdV * spd; S.snap = true; }
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  std::string cmd = argc > 1 ? argv[1] : "/tmp"; bool stress = cmd == "stress", boss = cmd == "boss"; const char* out = stress ? "/tmp" : boss ? (argc > 2 ? argv[2] : "/tmp") : cmd.c_str();
  if (boss) { argc--; argv++; }   // shot_vfx boss <outdir> [map] [scene]: same argument places as the default run
  if (stress) { VW = 160; VH = 90; }
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  remove("/tmp/br_test_save5.dat"); gameSetSavePath("/tmp/br_test_save5.dat"); gameGlInit(VW, VH);
  SAVE.coins = 5000; SAVE.owned = 127; SAVE.mode = MD_CAMPAIGN; SAVE.diff = 1; SAVE.set.shadow = 0; setMap(argc > 2 ? atoi(argv[2]) : 0);
  auto frames = [&](int k, float dt = 1 / 30.f) { for (int i = 0; i < k; i++) gameFrame(dt); };
  gameFrame(1 / 30.f); gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); frames(3); S.invuln = 1e9f;
  char nm[256]; int fails = 0;
  V3 p(0, std::max(170.f, gH(0, 300) + 100.f), 300);
  auto hold = [&](int k) { for (int i = 0; i < k; i++) { aim(p, V3(0, -.08f, -1), 40); gameFrame(1 / 30.f); } };
  if (boss) return bossScenes(out, argc > 3 ? argv[3] : "", p, hold, save);
  if (stress) {
    hold(10); int worstP = 0; double worstMs = 0, sumMs = 0; int N = 240;
    for (int f = 0; f < N; f++) {
      if (f % 6 == 0) { V3 bc = shipPos + fwdV * (60.f + frand() * 120.f) + V3((frand() - .5f) * 120, (frand() - .5f) * 60, 0); explode(bc, 1.5f + frand() * 4.f); sparkBurst(bc, 0, 1, 0, 30); }
      aim(p, V3(0, -.08f, -1), 40); auto t0 = std::chrono::steady_clock::now(); gameFrame(1 / 30.f); double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); sumMs += ms; worstMs = std::max(worstMs, ms);
      worstP = std::max(worstP, (int)(pFire.p.size() + pSmoke.p.size() + pRing.p.size()));
      for (auto& q : pFire.p) if (!std::isfinite(q.pos.x + q.pos.y + q.pos.z)) fails++;
      for (auto& q : pSmoke.p) if (!std::isfinite(q.pos.x + q.pos.y + q.pos.z)) fails++;
    }
    printf("stress: max particles %d (fire %d smoke %d ring %d caps)  avg frame %.1f ms worst %.1f ms  nonfinite %d\n", worstP, pFire.cap, pSmoke.cap, pRing.cap, sumMs / N, worstMs, fails);
    printf("FAILS %d\n", fails ? 1 : 0); return fails ? 1 : 0;
  }
  // 1) one big blast over time
  hold(8); V3 bc = shipPos + fwdV * 95.f + V3(10, -6, 0); explode(bc, 4.2f);
  float times[6] = {.06f, .18f, .4f, .8f, 1.6f, 3.2f}; float tt = 0;
  for (int k = 0; k < 6; k++) { int nf = (int)std::lround((times[k] - tt) * 30.f); if (nf > 0) hold(nf); tt = times[k]; snprintf(nm, 256, "%s/blast_%d.ppm", out, k); save(nm); }
  // 2) a jet-sized blast close up
  hold(40); { V3 b2 = shipPos + fwdV * 100.f + rgtV * 30.f + V3(0, 12, 0); explode(b2, 3.1f); float t2[4] = {.1f, .3f, .7f, 1.5f}; float t0 = 0;
    for (int k = 0; k < 4; k++) { int nf = (int)std::lround((t2[k] - t0) * 30.f); if (nf > 0) hold(nf); t0 = t2[k]; snprintf(nm, 256, "%s/close_%d.ppm", out, k); save(nm); } }
  // 3) round impacts: sparks, dust and flash on a spot in front of the camera
  hold(150); p = V3(0, std::max(170.f, gH(0, 300) + 100.f), 300); hold(6); { V3 gp = camPos + camFwd * 36.f + rgtV * 9.f + V3(0, -7.f, 0);
    for (int f = 0; f < 6; f++) { impactFx(gp + V3((frand() - .5f) * 10, 0, (frand() - .5f) * 10), f & 1); hold(1); }
    snprintf(nm, 256, "%s/hit_0.ppm", out); save(nm); hold(7); snprintf(nm, 256, "%s/hit_1.ppm", out); save(nm); }
  // 4) hostile missile closing in: flame and smoke trail
  hold(40); p = V3(0, std::max(170.f, gH(0, 300) + 100.f), 300); hold(3); { EMsl m; m.p = shipPos + fwdV * 220.f + V3(40, 25, 0); m.d = (shipPos - m.p).norm(); m.life = 7.f; m.speed = 70.f; emsls.push_back(m); }
  for (int k = 0; k < 3; k++) { hold(k == 0 ? 20 : 12); snprintf(nm, 256, "%s/msl_%d.ppm", out, k); save(nm); }
  // 6) cartoon eyes: calm, then a missile flies at it
  hold(30); p = V3(0, std::max(170.f, gH(0, 300) + 100.f), 300); hold(3); enemies.clear(); pFire.p.clear(); pSmoke.p.clear(); pGlow.p.clear(); pRing.p.clear(); for (auto& d : debris) d.life = 0; flares.clear(); { Enemy e; e.type = EN_JET; e.var = 0; e.R = 6; e.hp = 99; enemies.push_back(e); Enemy d; d.type = EN_DRONE; d.R = 4; d.hp = 99; enemies.push_back(d); }
  auto place = [&]() { Enemy& e = enemies[0]; e.p = shipPos + fwdV * 24.f + rgtV * 9.f + V3(0, 5, 0); e.fwd = (shipPos - e.p).norm(); e.rgt = e.fwd.cross(V3(0, 1, 0)).norm(); e.up = e.rgt.cross(e.fwd); e.v = V3();
    Enemy& d = enemies[1]; d.p = shipPos + fwdV * 20.f - rgtV * 9.f + V3(0, 6, 0); d.fwd = (shipPos - d.p).norm(); d.rgt = d.fwd.cross(V3(0, 1, 0)).norm(); d.up = d.rgt.cross(d.fwd); d.v = V3(); };
  for (int f = 0; f < 8; f++) { place(); aim(p, V3(0, -.08f, -1), 40); gameFrame(1 / 30.f); } snprintf(nm, 256, "%s/eyes_0.ppm", out); save(nm);
  for (int f = 0; f < 12; f++) { place(); ms.on = true; ms.d = (enemies[0].p - shipPos).norm(); ms.p = enemies[0].p - ms.d * 38.f; ms.life = 5.f; aim(p, V3(0, -.08f, -1), 40); gameFrame(1 / 30.f); if (f == 4) { snprintf(nm, 256, "%s/eyes_1.ppm", out); save(nm); } }
  snprintf(nm, 256, "%s/eyes_2.ppm", out); save(nm); ms.on = false;
  killEnemy(enemies[1]); for (int f = 0; f < 4; f++) { place(); aim(p, V3(0, -.08f, -1), 40); gameFrame(1 / 30.f); } snprintf(nm, 256, "%s/eyes_3.ppm", out); save(nm);
  damagePlayer(1.f, true); hold(3); snprintf(nm, 256, "%s/eyes_4.ppm", out); save(nm); enemies.clear();
  // 7) power-ups: capsules ahead, then one picked up (shield bubble + chips)
  hold(20); enemies.clear(); clearPowerUps(); for (int i = 0; i < PU_N; i++) { PowerUp u; u.type = i; u.p = shipPos + fwdV * 70.f + rgtV * ((i - 2) * 12.f) + V3(0, 4, 0); powerUps.push_back(u); }
  hold(2); snprintf(nm, 256, "%s/pu_0.ppm", out); save(nm);
  for (int i = 0; i < PU_N; i++) if (powerUps.size()) { int before = (int)powerUps.size(); grabPowerUp(powerUps.back()); powerUps.pop_back(); (void)before; }
  hold(6); snprintf(nm, 256, "%s/pu_1.ppm", out); save(nm); if (shieldT <= 0 || tripleT <= 0 || doubleT <= 0) { printf("power-up timers not set\n"); fails++; }
  { int n0 = (int)shots.size(); btnGun = true; hold(6); btnGun = false; printf("triple gun shots %d\n", (int)shots.size() - n0); }
  clearPowerUps();
  // 5) afterburner
  hold(60); btnBoost = true; S.energy = 1.f; hold(14); snprintf(nm, 256, "%s/boost_0.ppm", out); save(nm); btnBoost = false;
  // 8) electric cannon: charge, release into a group of three
  SAVE.elec = 1; hold(10); enemies.clear(); for (int i = 0; i < 3; i++) { Enemy e; e.type = EN_DRONE; e.R = 4; e.hp = 40; enemies.push_back(e); }
  auto place3 = [&]() { for (int i = 0; i < 3; i++) { Enemy& e = enemies[i]; e.p = shipPos + fwdV * (90.f + i * 30.f) + rgtV * ((i - 1) * 35.f) + V3(0, 4, 0); e.fwd = fwdV * -1.f; e.rgt = rgtV * -1.f; e.up = V3(0, 1, 0); e.v = V3(); } };
  btnZap = true; for (int f = 0; f < 34; f++) { place3(); aim(p, V3(0, -.05f, -1), 40); gameFrame(1 / 30.f); } snprintf(nm, 256, "%s/zap_0.ppm", out); save(nm);
  { float hp0 = 0; for (auto& e : enemies) hp0 += e.hp; btnZap = false; place3(); aim(p, V3(0, -.05f, -1), 40); gameFrame(1 / 30.f); snprintf(nm, 256, "%s/zap_1.ppm", out); save(nm);
    float hp1 = 0; int hits = 0; for (auto& e : enemies) { hp1 += e.alive ? e.hp : 0; } hits = (int)bolts.size(); printf("zap: bolts %d hp %.1f -> %.1f\n", hits, hp0, hp1); if (hits < 2 || hp1 >= hp0) { printf("zap did not chain/damage\n"); fails++; } }
  for (int f = 0; f < 3; f++) { place3(); aim(p, V3(0, -.05f, -1), 40); gameFrame(1 / 30.f); } snprintf(nm, 256, "%s/zap_2.ppm", out); save(nm); enemies.clear();
  // 8b) results panel after a cleared stage
  stageStatsReset(); stShots = 60; stHits = 25; stTime = 94; S.clearT = .02f; hold(2); if (!resultsOpen) { printf("results did not open\n"); fails++; }
  snprintf(nm, 256, "%s/results.ppm", out); save(nm); { int lv = S.level; resultsNext(); hold(2); if (S.level != lv + 1 || resultsOpen) { printf("next stage failed\n"); fails++; } }
  // 9) upgrades screen
  SAVE.coins = 4200; SAVE.up[0] = 2; SAVE.up[2] = 5; S.state = 0; upgOpen = true; gameFrame(1 / 30.f); snprintf(nm, 256, "%s/upg.ppm", out); save(nm); upgOpen = false; gameFrame(1 / 30.f); snprintf(nm, 256, "%s/menu.ppm", out); save(nm);
  printf("FAILS %d\n", fails); return fails ? 1 : 0;
}
