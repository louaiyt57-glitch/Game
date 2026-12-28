// Desktop pictures of the mountains, one view per map, for before / after comparisons.   shot_peaks <outdir> <viewfile>
//   The view file holds the camera of every map (map x y z dirx diry dirz). When it does not exist it is made here: the highest mountain within 1.8 km, seen from its open side.
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <chrono>
#include <functional>
#include <unistd.h>
extern "C" void glFinish(void);
static int VW = getenv("VW") ? atoi(getenv("VW")) : 1280, VH = getenv("VH") ? atoi(getenv("VH")) : 576;
static int LVL = getenv("LVL") ? atoi(getenv("LVL")) : 0;
static std::string outDir = "/tmp", only;
static void save(const std::string& name) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen((outDir + "/" + name + ".ppm").c_str(), "wb"); fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f);
  fclose(f);
}
static void aim(V3 pos, V3 dir, float spd, float bank = 0) { shipPos = pos; fwdV = dir.norm(); rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); if (bank) { rgtV = rotAxis(rgtV, fwdV, bank); upV = rotAxis(upV, fwdV, bank); } vel = fwdV * spd; S.speed = spd; }
static void hold(int k, V3 pos, V3 dir, float spd, float bank = 0) {   // fly straight through `pos` at the last frame, so trails and particles have a real path behind them
  dir = dir.norm(); for (int i = 0; i < k; i++) { perf.lvl = LVL; perf.warm = 9; enemies.clear(); emsls.clear(); aim(pos - dir * (spd * (k - 1 - i) / 30.f), dir, spd, bank); S.hull = 5; S.invuln = 0; if (i == 0) S.snap = true; shipVisible = true; toastS.t = 0; flashA = 0; gameFrame(1 / 30.f); }
}
static void launch(int map) {
  settingsOpen = false; S.pause = false; S.state = 0; SAVE.mode = MD_CAMPAIGN; setMap(map); gameFrame(1 / 30.f);
  gfxSeed = 777; gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); gameFrame(1 / 30.f); S.t = 20;
}
static V3 sunFlat() { V3 d = env.sunD; d.y = 0; return d.norm(); }
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0); if (argc < 3) return 1; outDir = argv[1];
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  std::string sv = "/tmp/br_gfx_" + std::to_string((long)getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(VW, VH);
  struct C { float v[6]; }; std::map<int, C> cam; if (FILE* f = fopen(argv[2], "r")) { int m; C c; while (fscanf(f, "%d %f %f %f %f %f %f", &m, &c.v[0], &c.v[1], &c.v[2], &c.v[3], &c.v[4], &c.v[5]) == 7) cam[m] = c; fclose(f); }
  if (cam.empty()) { FILE* f = fopen(argv[2], "w"); for (int m = 0; m < 9; m++) if (m != MAP_GONE) { terrainSetMap(m); V3 p(0, -1e9f, 0); for (float z = -1800; z <= 1800; z += 15) for (float x = -1800; x <= 1800; x += 15) { const float h = terrainH(x, z); if (h > p.y) p = V3(x, h, z); }
      float best = -1e9f, ba = 0; const float R = 700; for (int k = 0; k < 24; k++) { const float a = k * PI_ / 12, dx = std::cos(a), dz = std::sin(a); float hi = -1e9f; for (float r = R * .35f; r <= R; r += 20) hi = std::max(hi, terrainH(p.x + dx * r, p.z + dz * r)); const float q = -hi; if (q > best) { best = q; ba = a; } }
      const V3 e(p.x + std::cos(ba) * R, std::max(p.y * .72f, -best + 22.f), p.z + std::sin(ba) * R), d = (p - V3(0, p.y * .3f, 0) - e).norm(); fprintf(f, "%d %f %f %f %f %f %f\n", m, e.x, e.y, e.z, d.x, d.y, d.z); cam[m] = {{e.x, e.y, e.z, d.x, d.y, d.z}}; } fclose(f); }
  for (auto& q : cam) { const C& c = q.second; launch(q.first); SAVE.set.cam = 2; hold(10, V3(c.v[0], c.v[1], c.v[2]), V3(c.v[3], c.v[4], c.v[5]), 30); glFinish(); save("peak" + std::to_string(q.first)); printf("%s gl %x\n", MAPS[q.first].name, glGetError()); }
  remove(sv.c_str()); return 0; }
