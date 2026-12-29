// Stress/smoke test: every map x mode, random input, specials, context loss. Run with ASan/UBSan.   usage: smoke [frames] [first map] [end map]
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
int main(int argc, char** argv) {
  int W = 192, H = 108, frames = argc > 1 ? atoi(argv[1]) : 600;
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  gameSetSavePath(("/tmp/br_smoke_save" + std::string(argc > 2 ? argv[2] : "") + ".dat").c_str()); gameGlInit(W, H);
  SAVE.owned = 127; SAVE.coins = 99999; uint32_t rs = 99; auto R = [&]() { return (mulberry(rs) % 10000) / 10000.f; };
  int shifts = 0; double ox = 0; int drives = 0, flights = 0, drove = 0, inWall = 0, total = 0, kills = 0, deaths = 0;
  for (int map = argc > 2 ? atoi(argv[2]) : 0; map < (argc > 3 ? atoi(argv[3]) : MAPS_N); map++) for (int mode = getenv("MODE") ? atoi(getenv("MODE")) : 0; mode < MODES_N; mode++) {
    SAVE.map = map; SAVE.mode = mode; SAVE.set.fog = (map + mode) % 3; SAVE.rocket = (map + mode) % RK_N; S.state = 0; settingsOpen = false; S.pause = false; setMap(map);
    startRun();
    for (int f = 0; f < frames; f++) {
      if (S.state == 1) {
        if (f % 40 == 0) { stick.id = 3; stick.ox = 100; stick.oy = 100; stick.x = R() * 2 - 1; stick.y = R() * 2 - 1; }
        if (R() < .03f || (dr.st == DV_PLANE && f % 150 == 100)) { if (dr.st == DV_PLANE && R() < .7f && terrainH(shipPos.x, shipPos.z) > gTP.wl + 1) shipPos.y = gH(shipPos.x, shipPos.z) + 12; const int a = dr.st; driveButton(); drives += a == DV_PLANE && dr.st == DV_IN; flights += a == DV_ON && dr.st == DV_OUT; } if (f % 25 == 0) { btnGas = R() < .8f; btnBrk = R() < .15f; btnGun = R() < .4f; } drove += driving();
        btnBoost = R() < .5f; if (R() < .02f) dodge(); if (R() < .02f) special();
        if (owOn && f % 70 == 69) { shipPos.x += (R() - .3f) * 16000; shipPos.z += (R() - .5f) * 16000; shipPos.y = gH(shipPos.x, shipPos.z) + 60; if (dr.st != DV_PLANE) driveReset(); }   // open world: far jumps, so the origin moves often
        if (f % 90 == 0 && !targets.empty()) { Target* t = targets[(int)(R() * targets.size()) % targets.size()]; if (t->alive) shipPos = t->center + V3(0, 15, 40); }
      } else if (S.state == 2) { S.deadT = 0; deaths++; startRun(); }
      gameFrame(1 / 30.f); total++; if (owOn && gOX + gOZ != ox) { ox = gOX + gOZ; shifts++; }
      // camera inside an obstacle?
      for (Chunk* ch : chunks) { bool hit = false; for (auto& b : ch->ob) if (camPos.x > b.x0 && camPos.x < b.x1 && camPos.y > b.y0 && camPos.y < b.y1 && camPos.z > b.z0 && camPos.z < b.z1) { hit = true; break; } if (hit) { inWall++; break; } }
    }
    for (Target* t : targets) if (!t->alive) kills++;
  }
  // context loss + restore mid-run
  startRun(); for (int i = 0; i < 20; i++) gameFrame(1 / 30.f); for (int k = 0; k < 400 && !canDrive(); k++) { shipPos.x = (R() - .5f) * 500 * WK; shipPos.z = (R() - .5f) * 500 * WK; shipPos.y = gH(shipPos.x, shipPos.z) + 10; } driveButton(); for (int i = 0; i < 20; i++) gameFrame(1 / 30.f); gameGlLost(); gameGlInit(W, H); for (int i = 0; i < 20; i++) gameFrame(1 / 30.f);
  gameBack(); gameBack(); for (int i = 0; i < 5; i++) gameFrame(1 / 30.f);
  short buf[1024]; gameAudioMix(buf, 1024);
  printf("open world: origin set or moved %d times\n", shifts); printf("folded into a vehicle %d times, back into a plane %d times, %d frames on wheels\n", drives, flights, drove);
  printf("frames=%d cameraInsideWall=%d deaths=%d destroyedSeen=%d chunks=%d glerr=%d\n", total, inWall, deaths, kills, (int)chunks.size(), (int)glGetError());
  return 0;
}
