// Desktop check of the cinematic graphics pass: the same fixed viewpoints on any version of the game, for before / after comparisons, plus a cost benchmark.
//   shot_gfx shots <outdir> [name]   one frame per viewpoint (VW / VH env: size; LVL env: adaptive quality level 0-3)
//   shot_gfx bench                   average frame time of three views at every quality level (CPU renderer: compare numbers with each other only)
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
struct View { const char* name; int map; std::function<void()> run; };
static float over(float x, float z, float h, float lo) { return std::max(lo, gH(x, z) + h); }
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0); std::string cmd = argc > 1 ? argv[1] : "shots"; if (argc > 2) outDir = argv[2]; if (argc > 3) only = argv[3];
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  std::string sv = "/tmp/br_gfx_" + std::to_string((long)getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(VW, VH);
  if (getenv("MS")) {   // exercise the multisample path on a renderer without the extension: 1 = accepted (plain storage underneath), 2 = the driver refuses
    static bool refuse = atoi(getenv("MS")) == 2; pRbMs = [](GLenum a, GLsizei, GLenum f, GLsizei w, GLsizei h) { if (!refuse) glRenderbufferStorage(a, f, w, h); }; pFbMs = [](GLenum a, GLenum b, GLenum c, GLuint t, GLint l, GLsizei) { if (!refuse) glFramebufferTexture2D(a, b, c, t, l); }; }
  if (getenv("LITE")) SAVE.set.lite = 1;
  if (getenv("SHADOW")) SAVE.set.shadow = atoi(getenv("SHADOW"));
  int fails = 0;
  std::vector<View> views = {
    {"menu", 0, [] { S.state = 0; shipVisible = false; for (int i = 0; i < 6; i++) gameFrame(1 / 30.f); }},
    {"hills", 0, [] { hold(24, V3(0, over(0, 250, 110, 150), 250), V3(.15f, -.14f, -1), 48); }},
    {"hills_low", 0, [] { hold(24, V3(40, gH(40, 250) + 24, 250), V3(.1f, -.03f, -1), 48); }},
    {"clouds", 0, [] { hold(24, V3(-100, 330, 420), V3(.25f, -.03f, -1), 48); }},
    {"sky", 8, [] { hold(24, V3(200, 190, 500), V3(-.5f, .16f, -1), 48); }},
    {"over", 8, [] { hold(24, V3(200, 585, 500), V3(-.35f, -.12f, -1), 48); }},
    {"sea_sun", 8, [] { V3 f = sunFlat(), best(0, 60, 0); float bs = -1; for (int i = 0; i < 400; i++) { float x = (i % 20 - 10) * 50.f, z = (i / 20 - 10) * 52.f; int w = 0; for (int k = 0; k < 14; k++) if (terrainH(x + f.x * k * 40, z + f.z * k * 40) < gTP.wl - 3) w++; if (w > bs) { bs = w; best = V3(x, 42, z); } } hold(24, best, f + V3(0, -.10f, 0), 48); }},
    {"sea_high", 8, [] { hold(24, V3(200, 210, 500), V3(-.35f, -.22f, -1), 48); }},
    {"sea_low", 8, [] { hold(24, V3(260, 14, 420), V3(-.6f, -.0f, -1), 48); }},
    {"snow", 2, [] { hold(24, V3(0, over(0, 250, 110, 150), 250), V3(.3f, -.12f, -1), 48); }},
    {"desert", 1, [] { hold(24, V3(0, over(0, 250, 90, 120), 250), V3(-.35f, -.12f, -1), 48); }},
    {"sunset", 5, [] { V3 f = env.sunD; f.y = -.03f; hold(24, V3(0, over(0, 250, 90, 120), 250), f, 48); }},
    {"night", 3, [] { hold(24, V3(0, over(0, 250, 110, 150), 250), V3(.15f, -.12f, -1), 48); }},
    {"lava", 4, [] { hold(24, V3(0, over(0, 250, 110, 150), 250), V3(.15f, -.14f, -1), 48); }},
    {"boost", 0, [] { btnBoost = true; S.energy = 1; V3 p(0, over(0, 250, 110, 190), 250), v(.15f, -.05f, -1); for (int i = 0; i < 26; i++) S.energy = 1; hold(26, p, v, 100); btnBoost = false; }},
    {"turn", 8, [] { hold(26, V3(200, 160, 500), V3(-.35f, .02f, -1), 70, 1.05f); }},
    {"pull", 8, [] { aim(V3(200, 170, 520), V3(-.35f, 0, -1), 95, .9f); S.snap = true; stick.id = 5; stick.x = .75f; stick.y = 1.f; for (int i = 0; i < 40; i++) { perf.lvl = LVL; perf.warm = 9; enemies.clear(); emsls.clear(); toastS.t = 0; S.invuln = 0; if (vel.len() < 85) { vel = vel.norm() * 85.f; S.speed = 85; } gameFrame(1 / 30.f); } stick = Stick(); }},   // a real hard turn on the stick
    {"supersonic", 8, [] { btnBoost = true; S.energy = 1; hold(26, V3(200, 120, 500), V3(-.35f, -.02f, -1), 135); btnBoost = false; }},
  };
  auto blast = [&](int map, const char* nm) {
    launch(map); V3 p(0, over(0, 300, 100, 170), 300), v(0, -.08f, -1); hold(12, p, v, 1); V3 bc = p + v.norm() * 95.f + V3(10, -6, 0); explode(bc, 4.2f);
    float t[5] = {.07f, .2f, .5f, 1.2f, 2.6f}; float t0 = 0; for (int k = 0; k < 5; k++) { int nf = std::max(1, (int)std::lround((t[k] - t0) * 30.f)); for (int i = 0; i < nf; i++) { perf.lvl = LVL; enemies.clear(); aim(p, v, 1); toastS.t = 0; flashA = 0; hitStop = 0; gameFrame(1 / 30.f); } t0 = t[k]; save(std::string(nm) + "_" + std::to_string(k)); }
  };
  if (cmd == "bench") {
    const char* bv[4] = {"hills", "sea_high", "clouds", "boost"};
    for (int l = 0; l < 4; l++) { LVL = l; for (const char* nm : bv) for (auto& v : views) if (!strcmp(v.name, nm)) { launch(v.map); v.run(); glFinish();
      V3 p = shipPos, f = fwdV; auto t0 = std::chrono::steady_clock::now(); const int N = 14; for (int i = 0; i < N; i++) { perf.lvl = LVL; enemies.clear(); btnBoost = !strcmp(nm, "boost"); S.energy = 1; aim(p, f, btnBoost ? 100 : 48); gameFrame(1 / 30.f); glFinish(); } btnBoost = false;
      printf("lvl %d %-9s %6.1f ms  scene %dx%d  draws %d\n", l, nm, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / N, fbW, fbH, drawCalls); } }
    LVL = 0; for (auto& v : views) if (!strcmp(v.name, "sky")) { launch(v.map); v.run(); }   // the extra passes on their own, full quality
    auto pass = [&](const char* nm, std::function<void()> f) { glFinish(); auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 12; i++) { f(); glFinish(); } printf("pass %-14s %6.2f ms\n", nm, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 12); };
    pass("whole frame", [] { gameFrame(1 / 30.f); }); pass("sun shadows", [] { shadowPass(); }); pass("clouds", [] { cloudPass(); }); pass("bloom", [] { bloomPass(); }); pass("bloom + post", [] { blitFbo(); });
    remove(sv.c_str()); return 0;
  }
  for (auto& v : views) { if (!only.empty() && only != v.name) continue; launch(v.map); v.run(); save(v.name); GLenum e = glGetError(); if (e) { printf("%s: gl error %x\n", v.name, e); fails++; } }
  if (only.empty() || only == "blast") blast(0, "blast");
  if (getenv("MS")) printf("samples %d\n", fbSamples);
  remove(sv.c_str()); printf("FAILS %d\n", fails); return fails ? 1 : 0;
}
