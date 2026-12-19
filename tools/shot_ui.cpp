// Desktop check of the menu, settings and mission screens (renders a few frames of each UI state to PPM files).
#define BR_DBG 1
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
  setvbuf(stdout, nullptr, _IONBF, 0);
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
  const char* out2 = out;
  S.state = 0; SAVE.mode = MD_CAMPAIGN; SAVE.diff = 1; setMap(0); frames(3); snprintf(nm, 256, "%s/ui_menu.ppm", out2); save(nm);
  SAVE.mode = MD_FREE; SAVE.diff = 2; setMap(3); frames(2); snprintf(nm, 256, "%s/ui_menu2.ppm", out2); save(nm);
  toggleSettings(true); frames(2); snprintf(nm, 256, "%s/ui_settings.ppm", out2); save(nm); toggleSettings(false);
  return 0;
}
