// Desktop check of the explosions and smoke: fires a few blasts in front of the plane and saves frames.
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
  char nm[256]; int map = argc > 3 ? atoi(argv[3]) : 0; SAVE.mode = MD_CAMPAIGN; SAVE.diff = 1; setMap(map);
  gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); frames(3); S.invuln = 1e9f;
  V3 p(0, std::max(160.f, gH(0, 300) + 90.f), 300); aim(p, V3(.05f, -.12f, -1), 40); frames(10);
  V3 bc = shipPos + fwdV * 120.f + V3(0, -10, 0);
  explode(bc, 4.2f); explode(bc + V3(40, 20, -30), 3.1f); explode(bc + V3(-50, -15, 20), 2.4f); spawnDebris(bc, 16, 34);
  for (int k = 0; k < 4; k++) { frames(3 + k * 3); aim(p, V3(.05f, -.12f, -1), 40); snprintf(nm, 256, "%s/fx_%d.ppm", out, k); save(nm); }
  { // audio sanity: engine + music + a boom + tones must stay finite and inside the range
    static short buf[44100 * 3]; aEngOn = 1; aEngFreq = 90; aWind = .05f; aMusic = 1; aMusicBpm = 120; aMuted = false; sBoom(4); sPing(); sWin(); sFail();
    audioMix(buf, 44100 * 3); double rms = 0; int pk = 0, nzero = 0; for (int i = 0; i < 44100 * 3; i++) { rms += (double)buf[i] * buf[i]; pk = std::max(pk, (int)std::abs(buf[i])); if (!buf[i]) nzero++; }
    printf("audio: rms %.0f peak %d zeros %d\n", std::sqrt(rms / (44100 * 3)), pk, nzero); }
  return 0;
}
