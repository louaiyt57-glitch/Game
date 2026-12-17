// Desktop verification for the terrain worlds: scenic shots per map (plane placed over the arena, then looking at a target) and a random-flight stress run.
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <chrono>
static int VW = 960, VH = 432;
static void save(const char* name) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen(name, "wb"); fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f);
  fclose(f);
}
static void aim(V3 pos, V3 dir, float spd) { shipPos = pos; fwdV = dir.norm(); rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); vel = fwdV * spd; S.snap = true; }
int main(int argc, char** argv) {
  bool stress = argc > 1 && std::string(argv[1]) == "stress"; const char* out = argc > 2 ? argv[2] : "/tmp";
  if (stress) { VW = 160; VH = 90; }
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  gameSetSavePath("/tmp/br_test_save2.dat"); gameGlInit(VW, VH);
  auto frames = [&](int k, float dt = 1 / 30.f) { for (int i = 0; i < k; i++) gameFrame(dt); };
  char nm[256]; SAVE.coins = 5000; SAVE.owned = 127;
  int only = argc > 3 ? atoi(argv[3]) : -1; int stressMode = argc > 4 ? atoi(argv[4]) : MD_ENDLESS;
  for (int m = 0; m < MAPS_N; m++) {
    if (only >= 0 && m != only) continue;
    settingsOpen = false; S.pause = false; S.state = 0; SAVE.map = m; SAVE.mode = stress ? stressMode : MD_CAMPAIGN; setMap(m); frames(2);
    gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); frames(20);
    if (!stress) {
      int nt = 0, nk = 0, nd = 0; for (Target* t : targets) { if (t->deco) nd++; else nt++; if (t->tank) nk++; }
      printf("map %d %s: %d targets (%d tanks), %d deco, %zu chunks\n", m, MAPS[m].name, nt, nk, nd, (size_t)chunks.size());
      aim(V3(0, std::max(150.f, gH(0, 250) + 110), 250), V3(.15f, -.2f, -1), 60); frames(30);
      snprintf(nm, 256, "%s/land_%d_a.ppm", out, m); save(nm);
      Target* best = nullptr; for (Target* t : targets) if (!t->deco && !t->tank && t->alive) { best = t; break; }
      if (best) { V3 tc = best->center; V3 from = tc + V3(60, 0, 200); from.y = std::max(tc.y + 90, gH(from.x, from.z) + 60); aim(from, tc - from, 60); frames(25);
        snprintf(nm, 256, "%s/land_%d_b.ppm", out, m); save(nm); }
      Target* tk = nullptr; for (Target* t : targets) if (t->tank) { tk = t; break; }
      if (tk) { V3 tc = tk->center; V3 from = tc + V3(-40, 0, 150); from.y = std::max(tc.y + 45, gH(from.x, from.z) + 35); aim(from, tc - from, 50); frames(20);
        snprintf(nm, 256, "%s/land_%d_c.ppm", out, m); save(nm); }
    } else {
      // random flight: count frames below the terrain, camera below the terrain, NaNs, and the slowest frame
      srand(m * 7 + 1); int under = 0, camUnder = 0, nan = 0, N = 2400; double worst = 0, total = 0; btnBoost = false;
      for (int i = 0; i < N; i++) {
        if (i % 90 == 0) { stick.id = 5; stick.x = (rand() / (float)RAND_MAX - .5f) * 1.6f; stick.y = (rand() / (float)RAND_MAX - .5f) * 1.6f; }
        auto t0 = std::chrono::steady_clock::now(); gameFrame(1 / 30.f); double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); worst = std::max(worst, ms); total += ms;
        if (S.state != 1) { gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); continue; }
        if (!(shipPos.x == shipPos.x) || !(shipPos.y == shipPos.y)) nan++;
        if (shipPos.y < gH(shipPos.x, shipPos.z) + .5f) under++;
        if (camPos.y < gH(camPos.x, camPos.z) + 1.f) camUnder++;
      }
      printf("stress map %d %s: under-ground %d, camera under %d, NaN %d, avg frame %.1f ms, worst %.1f ms, chunks %zu targets %zu enemies %zu\n", m, MAPS[m].name, under, camUnder, nan, total / N, worst, chunks.size(), targets.size(), enemies.size());
    }
  }
  return 0;
}
