// Desktop check of every menu screen: main menu (campaign / free flight), Chapters, Stages, chapter card, results, chapter clear, ending,
// credits, HUD, death screen and settings, with a faked campaign progress. Also drives the taps (menu -> chapters -> stages -> launch, back)
// and prints what each tap did. Usage: shot_ui [outdir] [width height]   (e.g. 902 400 = a 2436x1080 phone scaled, 768 432 = 16:9)
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
static int VW = 902, VH = 400;
static void save(const char* name) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen(name, "wb"); fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f);
  fclose(f);
}
// faked progress: stages below TOP cleared with 1-3 stars
static int TOP = 23;
static int fakeStars(int g) { return g < TOP ? 1 + (g * 7 + g / 4) % 3 : 0; }
static float fakeTime(int g) { return g < TOP ? 95.f + (g * 37) % 140 : 0.f; }
static GLuint fakeTex[BOSS_N];
static unsigned fakePortrait(int id) {   // stand-in portraits for chapter 1 (chlook.inc makes the real ones): tests the textured path
  if (id >= 5) return 0;
  if (!fakeTex[id]) {
    const int N = 64; std::vector<unsigned char> p(N * N * 4); uint32_t c = bossColOf(id);
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
      float dx = (x - 31.5f) / 32, dy = (y - 31.5f) / 32, r = std::sqrt(dx * dx + dy * dy); unsigned char* q = &p[(y * N + x) * 4];
      float sh = .55f + .45f * (-dx * .5f - dy * .7f); bool eye = (dx * dx) / .09f + ((dy + .05f) * (dy + .05f)) / .05f < 1, pup = dx * dx + (dy + .05f) * (dy + .05f) < .012f;
      for (int k = 0; k < 3; k++) { float v = ((c >> (16 - 8 * k)) & 255) * sh; if (eye) v = pup ? 20 : 245; q[k] = (unsigned char)std::min(255.f, v); }
      q[3] = r < .78f ? 255 : r < .82f ? 40 : 0; if (r >= .78f && r < .82f) q[0] = q[1] = q[2] = 10;
    }
    glGenTextures(1, &fakeTex[id]); glBindTexture(GL_TEXTURE_2D, fakeTex[id]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, N, N, 0, GL_RGBA, GL_UNSIGNED_BYTE, p.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  }
  return fakeTex[id];
}
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  const char* out = argc > 1 ? argv[1] : "/tmp"; if (argc > 3) { VW = atoi(argv[2]); VH = atoi(argv[3]); }
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  remove("/tmp/br_test_ui.dat"); gameSetSavePath("/tmp/br_test_ui.dat"); gameGlInit(VW, VH);
  auto frames = [&](int k, float dt = 1 / 30.f) { for (int i = 0; i < k; i++) gameFrame(dt); };
  auto tap = [&](Rect r) { gameTouch(0, 1, r.x + r.w * .5f, r.y + r.h * .5f); gameTouch(2, 1, r.x + r.w * .5f, r.y + r.h * .5f); frames(1); };
  auto tapL = [&](Rect r) { gameTouch(0, 1, r.x + r.w * .2f, r.y + r.h * .5f); gameTouch(2, 1, r.x + r.w * .2f, r.y + r.h * .5f); frames(1); };
  auto shot = [&](const char* nm) { char b[256]; snprintf(b, 256, "%s/%s_%dx%d.ppm", out, nm, VW, VH); save(b); };
  int fails = 0; auto expect = [&](bool ok, const char* what) { printf("%-50s %s\n", what, ok ? "ok" : "FAIL"); if (!ok) fails++; };
  SAVE.coins = 5000; SAVE.owned = 127; SAVE.mode = MD_CAMPAIGN; SAVE.diff = 1; SAVE.set.shadow = 0; SAVE.stage = TOP; setMap(0);
  gUiDbgStars = fakeStars; gUiDbgTime = fakeTime; gUiDbgPortrait = fakePortrait;
  // main menu
  frames(3); shot("menu_campaign"); expect(uiSelG() == TOP, "menu: LAUNCH continues at the highest stage");
  tapL(rSel(2)); expect(uiSelG() == TOP - 1, "menu: STAGE < steps back");
  for (int i = 0; i < 4 && !campIsBoss(uiSelG()); i++) setStage(-1); frames(1); shot("menu_boss");
  tapL(rSel(1)); expect(campCh(uiSelG()) == 0, "menu: CHAPTER < goes to chapter 1");
  SAVE.mode = MD_FREE; frames(2); shot("menu_free"); SAVE.mode = MD_CAMPAIGN; uiSel = 0;
  // chapters -> stages -> back
  tap(rChaptersB()); expect(campScreen() == CS_CHAPTERS, "menu: CHAPTERS opens the chapter list"); frames(2); shot("chapters");
  tap(rChCard(3)); expect(campScreen() == CS_CHAPTERS, "chapters: locked chapter 4 stays shut");
  tap(rChCard(0)); expect(campScreen() == CS_STAGES && campSelChapter() == 0, "chapters: chapter 1 opens its stages"); frames(2); shot("stages_ch1");
  tap(rChNext()); expect(campSelChapter() == 1, "stages: > goes to chapter 2");
  tap(rStChip(5)); expect(uiSelG() == 21, "stages: tap stage 2-6 selects it"); frames(2); shot("stages_ch2");
  tap(rStChip(11)); expect(uiSelG() == 21, "stages: a locked stage is not selected");
  tap(rBack()); expect(campScreen() == CS_CHAPTERS, "stages: BACK -> chapters");
  tap(rBack()); expect(campScreen() == CS_NONE, "chapters: BACK -> menu");
  // chapter card, chapter clear, ending, credits (curChapter() follows SAVE.stage in the contract stand-ins)
  campOpen(CS_CARD); frames(1); uiCsT0 = S.t - 1.6f; frames(1); shot("card");
  uiCsT0 = S.t - 4.1f; frames(1); expect(campScreen() == CS_NONE, "card: goes on by itself after 4 s");
  { int st0 = SAVE.stage, t0 = TOP; SAVE.stage = 7; TOP = 7; campOpen(CS_CARD); frames(1); uiCsT0 = S.t - 2.f; frames(1); shot("card_ch1"); campOpen(CS_NONE); SAVE.stage = st0; TOP = t0; }   // portraits: two lit, three silhouettes
  SAVE.stage = 15; TOP = 16; campOpen(CS_CLEAR); frames(1); uiCsT0 = S.t - 2.5f; frames(1); shot("clear");
  SAVE.stage = 60; TOP = 61; campOpen(CS_ENDING); frames(1); uiCsT0 = S.t - 9.f; frames(1); shot("ending");
  campOpen(CS_CREDITS); frames(3); uiCredY = 34 * U; frames(1); shot("credits"); uiCredY = 1e5f; frames(1); shot("credits_end");
  uiCredHold = S.t - 4.f; frames(1); expect(campScreen() == CS_NONE, "credits: finish after the last line");
  campOpen(CS_CHAPTERS); frames(2); shot("chapters_all"); campOpen(CS_NONE);
  // a run: HUD stage label, results (normal and boss), death
  SAVE.stage = 21; TOP = 22; uiSel = 0; frames(1); tap(rLaunch()); expect(S.state == 1 && S.level == 21, "menu: LAUNCH starts stage 21");
  S.invuln = 1e9f; frames(20); shot("hud");
  stageStatsReset(); stShots = 60; stHits = 25; stTime = 94; S.clearT = .02f; frames(2); expect(resultsOpen, "results open"); shot("results");
  resultsOpen = false; S.pause = false; S.level = 24; uiBossId = campBoss(24); uiBossLv = 24; uiBossT = 112; stageStatsReset(); stShots = 80; stHits = 50; stTime = 151; S.clearT = .02f; frames(2); shot("results_boss");
  tap(rResMenu()); expect(S.state == 0, "results: MENU -> menu");
  frames(2); tap(rLaunch()); S.invuln = 0; S.hull = 0; endRun("Shot down", "Run Over"); S.deadT = 0; frames(2); shot("dead");
  tap(rToMenu()); toggleSettings(true); frames(2); shot("settings"); toggleSettings(false);
  printf("%s: %d failed\n", fails ? "FAIL" : "PASS", fails);
  return fails ? 1 : 0;
}
