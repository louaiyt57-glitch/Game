// Desktop verification harness: renders real frames of the game with Mesa software GLES2 into PPM files.
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
static void save(const char* name, int w, int h) {
  std::vector<unsigned char> px(w * h * 4); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen(name, "wb"); fprintf(f, "P6\n%d %d\n255\n", w, h);
  for (int y = h - 1; y >= 0; y--) for (int x = 0; x < w; x++) fwrite(&px[(y * w + x) * 4], 1, 3, f);
  fclose(f);
}
int main(int argc, char** argv) {
  int W = 960, H = 432; const char* out = argc > 1 ? argv[1] : "/tmp";
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  gameSetSavePath("/tmp/br_test_save.dat");
  gameGlInit(W, H);
  auto frames = [&](int k, float dt = 1 / 30.f) { for (int i = 0; i < k; i++) gameFrame(dt); };
  char nm[256];
  SAVE.coins = 5000; SAVE.owned = 127;
  int mapsToShoot = argc > 2 ? atoi(argv[2]) : MAPS_N;
  for (int m = 0; m < mapsToShoot; m++) {
    settingsOpen = false; S.pause = false; S.state = 0; SAVE.map = m; SAVE.mode = 0; setMap(m); frames(2);
    if (m == 0 || m == 7) { frames(1); snprintf(nm, 256, "%s/menu_%d.ppm", out, m); save(nm, W, H); }
    gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0);
    frames(40);
    snprintf(nm, 256, "%s/play_%d_a.ppm", out, m); save(nm, W, H);
    // steer + boost
    btnBoost = true; stick.id = 5; stick.x = .6f; stick.y = -.2f; frames(60); stick.x = 0; frames(30);
    snprintf(nm, 256, "%s/play_%d_b.ppm", out, m); save(nm, W, H);
    btnBoost = false; stick = Stick();
  }
  // hangar
  settingsOpen = false; S.pause = false; S.state = 0; SAVE.map = 7; setMap(7); openHangar(); S.hSel = 4; applyLookNow(4); frames(10); snprintf(nm, 256, "%s/hangar.ppm", out); save(nm, W, H);
  closeHangar(); toggleSettings(true); frames(2); snprintf(nm, 256, "%s/settings.ppm", out); save(nm, W, H); toggleSettings(false);
  printf("ok glerr=%d drawcalls=%d\n", (int)glGetError(), drawCalls);
  return 0;
}
