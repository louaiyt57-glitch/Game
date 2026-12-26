// Engine flames from fixed views, on any version of the game (before / after).   build: g++ -std=c++17 -O2 -w -o shot_fire tools/shot_fire.cpp -lEGL -lGLESv2
//   shot_fire <outdir> [name-prefix]   K = plane 0-4, T = idle / cruise / full / boost:  play_K_T (the play camera)  close_K_T  side_K_T;  night_K_T, jets, missile, hangar_K
//   shot_fire bench                    cost of the flames alone and of the bloom pass (CPU renderer: compare versions with each other only)
#define main gfx_main
#include "shot_gfx.cpp"
#undef main
static bool want(const std::string& n) { return only.empty() || n.compare(0, only.size(), only) == 0; }
static void fin(const std::string& n) { save(n); GLenum e = glGetError(); if (e) printf("%s gl %x\n", n.c_str(), e); }
static void look(V3 p, V3 at, float fov) { camPos = p; camLook = at; camFwd = (at - p).norm(); camUp = V3(0, 1, 0); camFov = fov; prevOk = false; renderScene(); blitFbo(); }
static const char* TN[4] = {"idle", "cruise", "full", "boost"}; static const float TV[4] = {.12f, .6f, 1.f, 1.f}, SPD[4] = {30, 48, 62, 100};
static void run(int map, int k, int t, int n = 24) {
  SAVE.rocket = k; lkDirty = true; launch(map); SAVE.set.cam = 0; btnBoost = t == 3; V3 p(200, map == 8 ? 190 : over(200, 500, 110, 170), 500), d = V3(-.35f, .02f, -1).norm();
  for (int i = 0; i < n; i++) { S.throttle = TV[t]; S.energy = 1; perf.lvl = LVL; perf.warm = 9; enemies.clear(); emsls.clear(); aim(p - d * (SPD[t] * (n - 1 - i) / 30.f), d, SPD[t]); S.hull = 5; S.invuln = 0; if (!i) S.snap = true; shipVisible = true; toastS.t = 0; flashA = 0; gameFrame(1 / 30.f); } btnBoost = false; }
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0); if (argc > 1) outDir = argv[1]; if (argc > 2) only = argv[2];
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE}; EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa); EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  std::string sv = "/tmp/br_fire_" + std::to_string((long)getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(VW, VH); SAVE.owned = 127;
  auto ms_ = [](std::function<void()> f, int N) { double best = 1e9; for (int i = 0; i < N; i++) { glFinish(); auto t0 = std::chrono::steady_clock::now(); f(); glFinish(); best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); } return best; };   // the fastest of N: other work on the machine only ever adds time
  if (outDir == "bench") {
    for (int l = 0; l < 4; l += 2) for (int t = 1; t < 4; t += 2) { LVL = l; run(getenv("BMAP") ? atoi(getenv("BMAP")) : 8, 4, t, 6); double a = ms_([] { renderScene(); }, 10); std::vector<EngPt> se = shipEng; shipEng.clear(); double b = ms_([] { renderScene(); }, 10); shipEng = se; printf("lvl %d %-6s scene %6.1f ms, without own flames %6.1f, bloom+post %5.1f\n", l, TN[t], a, b, ms_([] { blitFbo(); }, 10)); }
    for (int l = 0; l < 4; l += 2) { LVL = l; SAVE.rocket = 1; lkDirty = true; launch(8); btnBoost = true; V3 d = V3(-.35f, 0, -1).norm(), p(260, gTP.wl + 6, 420); for (int i = 0; i < 40; i++) { S.throttle = S.energy = 1; perf.lvl = l; perf.warm = 9; enemies.clear(); aim(p - d * (100 * (39 - i) / 30.f), d, 100); S.hull = 5; S.invuln = 0; if (!i) S.snap = true; gameFrame(1 / 30.f); }   // a low pass over the sea at full boost
      printf("lvl %d low pass over water: scene %6.1f ms, bloom+post %5.1f\n", l, ms_([] { renderScene(); }, 10), ms_([] { blitFbo(); }, 10)); btnBoost = false; }
    remove(sv.c_str()); return 0; }
  for (int k = 0; k < 5; k++) for (int t = 0; t < 4; t++) {
    std::string e = "_" + std::to_string(k) + "_" + TN[t]; bool P = want("play" + e), C = want("close" + e), D = want("side" + e);
    if (P || C || D) { run(8, k, t); if (P) fin("play" + e); V3 a = shipPos - fwdV * 6.f; if (C) { look(a + rgtV * 4.5f + upV * 4.f - fwdV * 11.f, a, 46); fin("close" + e); } if (D) { look(a + rgtV * 19.f + upV * 2.f - fwdV * 6.f, a - fwdV * 4.f, 50); fin("side" + e); } }
    if (want("night" + e)) { run(3, k, t); fin("night" + e); } if (want("snow" + e)) { run(2, k, t); fin("snow" + e); } if (want("sunset" + e)) { run(5, k, t); fin("sunset" + e); } }
  for (int mp : {8, 3, 2}) for (int t = 0; t < 4; t++) for (int k : {0, 1}) for (int alt : {5, 12, 30}) {   // low passes over water: water_MAP_K_ALT_T (play camera) and _side
    std::string e = "water_" + std::to_string(mp) + "_" + std::to_string(k) + "_" + std::to_string(alt) + "_" + TN[t]; if (!want(e)) continue;
    SAVE.rocket = k; lkDirty = true; launch(mp); SAVE.set.cam = 0; btnBoost = t == 3; V3 best(260, 0, 420), d(-.6f, 0, -1); d = d.norm(); float bs = -1;
    for (int i = 0; i < 900; i++) { float x = (i % 30 - 15) * 36.f, z = (i / 30 - 15) * 40.f, an = (i % 7) * .9f; V3 q(std::sin(an), 0, -std::cos(an)); float w = 0; for (int s = -8; s < 6; s++) for (int l = -1; l < 2; l++) { float dp = gTP.wl - terrainH(x + q.x * s * 18 + q.z * l * 16, z + q.z * s * 18 - q.x * l * 16); if (dp > 3) w++; } if (w > bs) { bs = w; best = V3(x, 0, z); d = q; } }
    V3 p(best.x, gTP.wl + alt, best.z); const int n = 70; for (int i = 0; i < n; i++) { S.throttle = TV[t]; S.energy = 1; perf.lvl = LVL; perf.warm = 9; enemies.clear(); emsls.clear(); aim(p - d * (SPD[t] * (n - 1 - i) / 30.f), d, SPD[t]); S.hull = 5; S.invuln = 0; if (!i) S.snap = true; shipVisible = true; toastS.t = 0; flashA = 0; gameFrame(1 / 30.f); } btnBoost = false;
    fin(e); { V3 a = shipPos; look(a + rgtV * 26.f + V3(0, 7, 0) - fwdV * 20.f, a - fwdV * 8.f, 55); fin(e + "_side"); } }
  // night looked at on purpose: toward the moon, a hard turn, enemies ahead, a wide land view
  for (int k = 0; k < 4; k++) { std::string e = std::string("moon_") + "0123"[k]; if (!want(e)) continue; SAVE.rocket = k == 1 ? 1 : 0; lkDirty = true; launch(3); SAVE.set.cam = 0; V3 d = k == 0 ? V3(-.70f, .06f, -.68f) : k == 1 ? V3(-.9f, .02f, .3f) : k == 2 ? V3(.2f, 0, -1) : V3(.8f, -.05f, .6f); d = d.norm(); V3 p(60, over(60, 420, 120, 190), 420);
    for (int i = 0; i < 24; i++) { S.throttle = 1; S.energy = 1; perf.lvl = LVL; perf.warm = 9; enemies.clear(); emsls.clear(); aim(p - d * (62 * (23 - i) / 30.f), d, 62, k == 1 ? .7f : 0); S.hull = 5; S.invuln = 0; if (!i) S.snap = true; shipVisible = true; toastS.t = 0; flashA = 0;
      if (k == 2) for (int v = 0; v < 5; v++) { Enemy en; en.type = v < 3 ? EN_JET : EN_DRONE; en.var = v % 3; en.p = shipPos + d * (70.f + 22 * v) + rgtV * ((v - 2) * 26.f) + V3(0, (v % 2) * 14.f - 6, 0); en.fwd = (d + rgtV * .5f).norm(); en.up = V3(0, 1, 0); en.rgt = en.fwd.cross(en.up).norm(); en.v = en.fwd * 44.f; en.sp = 44; en.alive = true; enemies.push_back(en); } gameFrame(1 / 30.f); } fin(e); enemies.clear(); }
  SAVE.rocket = 0; lkDirty = true;
  if (want("jets")) { run(8, 0, 1); shipVisible = false; for (int v = 0; v < 3; v++) { Enemy e; e.type = EN_JET; e.var = v; e.p = shipPos + fwdV * 10.f + rgtV * (v * 12.f - 12.f); e.fwd = (fwdV + rgtV * .3f).norm(); e.up = V3(0, 1, 0); e.rgt = e.fwd.cross(e.up).norm(); e.v = e.fwd * 44.f; e.sp = 44; e.alive = true; enemies.push_back(e); } look(shipPos - fwdV * 18.f + V3(0, 6, 0), shipPos + fwdV * 8.f, 52); fin("jets"); enemies.clear(); shipVisible = true; }
  if (want("missile")) { run(0, 0, 1); mount[0] = mount[1] = true; fireCd = 0; float x = plMsl().cx, y = plMsl().cy; gameTouch(0, 7, x, y); gameTouch(2, 7, x, y); for (int i = 0; i < 14; i++) { perf.lvl = LVL; enemies.clear(); toastS.t = 0; gameFrame(1 / 30.f); } fin("missile"); }
  for (int k = 0; k < 5; k++) { std::string b = "hangar_" + std::to_string(k); if (!want(b)) continue; S.state = 0; setMap(0); openHangar(); S.hSel = k; applyLookNow(k); for (int i = 0; i < 12; i++) gameFrame(1 / 30.f); look(shipPos + V3(6, 4, 13), shipPos, 50); fin(b); closeHangar(); }
  remove(sv.c_str()); return 0;
}
