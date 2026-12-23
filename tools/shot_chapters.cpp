// Desktop check of the chapter looks (chlook.inc): every map in free flight, every map with its chapter look, the chapter cards, the boss portraits.
// Build: g++ -std=c++17 -O1 -w -I tools/glstub -I native/app/src/main/cpp tools/shot_chapters.cpp -o shot_chapters /lib/x86_64-linux-gnu/libEGL.so.1 /lib/x86_64-linux-gnu/libGLESv2.so.2
// Run:   EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 ./shot_chapters <mode> <outdir> [only]
//   free       every map as free flight shows it (no chapter look), 3 views each: free_<map>_<view>.ppm
//   look       every map of every chapter with chapterLook(ch), 3 moments of a stage (start, low pass toward the light, a fight): look_<ch>_<map>_<view>.ppm
//   cards      drawChapterCard for the 4 chapters and the ending (ch == CH_N) at 16:9 and phone 19.5:9, two moments: card_<ch>_<aspect>_<t>.ppm
//   portraits  all 20 bossPortrait textures on one sheet (portraits.ppm) + build time, alive count and the 5-texture cap
//   lost       GL context loss with a chapter look and portraits alive: ids dropped, everything rebuilds, no GL error (lost_<k>.ppm)
//   time       cost: sky dome build per map, average and worst frame of a scripted flight per map with and without the look
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <chrono>
static int VW = 960, VH = 432;
static void save(const char* name) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen(name, "wb"); if (!f) return; fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f);
  fclose(f);
}
static void aim(V3 pos, V3 dir, float spd) { S.invuln = 0; S.dodgeT = 0; shipPos = pos; fwdV = dir.norm(); rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); vel = fwdV * spd; S.snap = true; }
static void frames(int k, float dt = 1 / 30.f) { for (int i = 0; i < k; i++) gameFrame(dt); }
static double msSince(std::chrono::steady_clock::time_point t0) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); }
static void launch(int map, int ch) {   // free flight on a map, then the chapter look on top (ch < 0: none)
  settingsOpen = false; S.pause = false; S.state = 0; SAVE.mode = MD_FREE; SAVE.map = map; setMap(map); frames(2);
  gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0);
  if (ch >= 0) chapterLook(ch);
  frames(6);
}
// the three moments of a stage: start (wide view ahead), a low pass toward the light, a fight with jets and drones around
static void views(const char* out, const char* tag, int nViews) {
  char nm[256]; V3 sd = env.sunD; V3 sh = V3(sd.x, 0, sd.z).norm();
  for (int v = 0; v < nViews; v++) {
    if (v == 0) { aim(V3(0, std::max(150.f, gH(0, 250) + 110), 250), V3(.15f, -.2f, -1), 60); frames(28); }
    else if (v == 1) { V3 p(120, 0, 160); p.y = std::max(gH(p.x, p.z), 0.f) + 48; aim(p, sh * 1.f + V3(0, -.1f, 0) + V3(sh.z, 0, -sh.x) * .45f, 55); frames(26); }
    else { V3 p(-150, 0, 420); p.y = std::max(170.f, gH(p.x, p.z) + 120); aim(p, V3(-sh.x, -.22f, -sh.z) + V3(.3f, 0, -.3f), 55);
      addEnemy(EN_JET, 1, shipPos + fwdV * 260 + rgtV * 40 + V3(0, 10, 0), rgtV * -1.f); addEnemy(EN_DRONE, 0, shipPos + fwdV * 160 - rgtV * 50, fwdV * -1.f); addEnemy(EN_JET, 0, shipPos + fwdV * 420 - rgtV * 120 + V3(0, 30, 0), rgtV);
      frames(14); }
    snprintf(nm, 256, "%s/%s_%d.ppm", out, tag, v); save(nm); enemies.clear();
  }
}
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  std::string mode = argc > 1 ? argv[1] : "look"; const char* out = argc > 2 ? argv[2] : "/tmp"; int only = argc > 3 ? atoi(argv[3]) : -1;
  if (mode == "cards" && only == 1) { VW = 936; VH = 432; }   // phone 19.5:9 at the same height
  if (mode == "time") { VW = 480; VH = 216; }
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  gameSetSavePath("/tmp/br_test_chapters.dat"); gameGlInit(VW, VH); SAVE.set.fx = 2; SAVE.set.shadow = 1; SAVE.set.px = 0;
  char nm[256];
  if (mode == "free") {
    for (int m = 0; m < MAPS_N; m++) { if (only >= 0 && m != only) continue; launch(m, -1); snprintf(nm, 256, "free_%d", m); views(out, nm, 3); printf("free map %d %s\n", m, MAPS[m].name); }
  } else if (mode == "look") {
    for (int ch = 0; ch < CH_N; ch++) { if (only >= 0 && ch != only) continue; int done[MAPS_N] = {0};
      for (int b = 0; b < BOSSES_PER_CH; b++) { int m = CH[ch].map[b]; if (done[m]) continue; done[m] = 1;
        launch(m, ch); snprintf(nm, 256, "look_%d_%d", ch, m); views(out, nm, 3); printf("chapter %d map %d %s\n", ch + 1, m, MAPS[m].name); } }
  } else if (mode == "cards") {
    for (int ch = 0; ch <= CH_N; ch++) for (int k = 0; k < 2; k++) {
      float t = k * 12.f; glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, VW, VH); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
      SW = VW; SH = VH; U = SH / 100.f; drawChapterCard(ch, t, 1.f);
      if (ch < CH_N) { char b[32]; snprintf(b, 32, "CHAPTER %d", ch + 1); drawText(b, SW * .5f, SH * .2f, 3.f * U, rgba(0xffffff, .9f), 1); drawText(chName(ch), SW * .5f, SH * .3f, 7.f * U, rgba(0xffffff, 1), 1); drawText(chSub(ch), SW * .5f, SH * .42f, 2.8f * U, rgba(0xeef2ff, .9f), 1); }
      else { drawText("THE SKY IS OPEN", SW * .5f, SH * .3f, 6.f * U, rgba(0xffffff, 1), 1); drawText("THANK YOU FOR PLAYING", SW * .5f, SH * .42f, 2.8f * U, rgba(0xffffff, .9f), 1); }
      uiLayer(); snprintf(nm, 256, "%s/card_%d_%d_%d.ppm", out, ch, only == 1 ? 1 : 0, k); save(nm);
    }
    printf("cards done (%dx%d)\n", VW, VH);
#ifndef SHOT_BASE   // SHOT_BASE: build against an older tree (no portraits there) to compare the free-flight look
  } else if (mode == "portraits") {
    // like a menu: ask for every portrait each frame; at most one is built per frame and at most 5 live at once (the rest show a disc)
    S.state = 0; frames(2);
    auto sheet = [&](int first, int count, const char* file) {
      int built = 0; double worst = 0, total = 0;
      for (int f = 0; f < 12; f++) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, VW, VH); glClearColor(.16f, .2f, .3f, 1); glClear(GL_COLOR_BUFFER_BIT);
        S.t += 1 / 30.f; float cell = VH / 4.4f;
        for (int i = 0; i < count; i++) { int id = first + i; float x = 20 + (i % 5) * cell * 1.25f, y = 30 + (i / 5) * cell;
          int before = chlookAlive(); auto t0 = std::chrono::steady_clock::now(); unsigned tx = bossPortrait(id); double ms = msSince(t0);
          if (chlookAlive() > before || ms > 2) { built++; worst = std::max(worst, ms); total += ms; }
          fillRect(x, y, cell * .9f, cell * .9f, rgba(bossColOf(id), .18f));
          if (tx) drawTexRect(tx, x, y, cell * .9f, cell * .9f); else { fillRect(x + cell * .3f, y + cell * .3f, cell * .3f, cell * .3f, rgba(bossColOf(id), .8f)); }
          drawText(bossNameOf(id), x + cell * .45f, y + cell * .9f, 1.8f * U, 0xffffffff, 1); }
        uiLayer();
      }
      snprintf(nm, 256, "%s/%s.ppm", out, file); save(nm);
      printf("%s: builds %d, avg %.1f ms, worst %.1f ms, alive %d (cap %d)\n", file, built, built ? total / built : 0, worst, chlookAlive(), PORTRAIT_MAX);
    };
    for (int g = 0; g < 4; g++) { char fn[64]; snprintf(fn, 64, "portraits_ch%d", g + 1); sheet(g * 5, 5, fn); }
    sheet(0, 20, "portraits_all20");   // what a screen asking for all 20 at once gets: 5 portraits, discs for the rest, no thrashing
    chlookForgetGl(); printf("after forgetGl alive %d\n", chlookAlive());
  } else if (mode == "lost") {
    launch(3, 3); frames(4); S.state = 0; for (int f = 0; f < 6; f++) { S.t += .04f; for (int id = 15; id < 20; id++) bossPortrait(id); }
    printf("before loss: alive %d, look key %d, glerr %d\n", chlookAlive(), gLookKey, (int)glGetError());
    gameGlLost(); printf("after gameGlLost: alive %d\n", chlookAlive()); gameGlInit(VW, VH); frames(3);
    for (int f = 0; f < 6; f++) { S.t += .04f; for (int id = 15; id < 20; id++) bossPortrait(id); }
    printf("after gameGlInit: alive %d (portraits rebuilt), glerr %d\n", chlookAlive(), (int)glGetError());
    launch(6, 3); views(out, "lost", 1); printf("chapter 4 look again on map 6: key %d, glerr %d\n", gLookKey, (int)glGetError());
#endif
  } else if (mode == "time") {
    for (int m = 0; m < MAPS_N; m++) { if (only >= 0 && m != only) continue;
      launch(m, -1); auto t0 = std::chrono::steady_clock::now(); GLuint tx = texSkyDome(MAPS[m], MAPFX[m], env.sat); double sky = msSince(t0); freeTex(tx);
      for (int pass = 0; pass < 2; pass++) {
        int lookCh = -1; for (int ch = 0; ch < CH_N && pass; ch++) for (int b = 0; b < BOSSES_PER_CH; b++) if (CH[ch].map[b] == m && lookCh < 0) lookCh = ch;
        if (pass && lookCh < 0) continue; launch(m, pass ? lookCh : -1); frames(30);
        srand(m * 7 + 1); double worst = 0, total = 0; const int N = 240; btnBoost = false; aim(V3(0, std::max(150.f, gH(0, 250) + 110), 250), V3(.15f, -.2f, -1), 60);
        for (int i = 0; i < N; i++) { if (i % 60 == 0) { stick.id = 5; stick.x = (rand() / (float)RAND_MAX - .5f) * 1.2f; stick.y = (rand() / (float)RAND_MAX - .5f) * .8f; }
          auto t1 = std::chrono::steady_clock::now(); gameFrame(1 / 30.f); { unsigned char px4[4]; glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px4); } double ms = msSince(t1); worst = std::max(worst, ms); total += ms; }
        stick = Stick(); printf("map %d %-16s %s: sky dome bake %.0f ms, avg %.1f ms, worst %.1f ms, draws %d\n", m, MAPS[m].name, pass ? "chapter look" : "plain      ", sky, total / N, worst, drawCalls);
      } }
  }
  printf("glerr=%d\n", (int)glGetError());
  return 0;
}
