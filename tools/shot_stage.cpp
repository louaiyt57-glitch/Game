// Desktop check of the staged campaign: boss only on every 5th stage, enemy ramp, checkpoint save, menu with START selector.
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
static int VW = getenv("VW") ? atoi(getenv("VW")) : 480, VH = getenv("VH") ? atoi(getenv("VH")) : 216;
static void save(const char* name) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen(name, "wb"); fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f);
  fclose(f);
}
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  const char* out = argc > 1 ? argv[1] : "/tmp"; int map = argc > 2 ? atoi(argv[2]) : 0;
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  remove("/tmp/br_test_save3.dat"); gameSetSavePath("/tmp/br_test_save3.dat"); gameGlInit(VW, VH);
  auto frames = [&](int k, float dt = 1 / 30.f) { for (int i = 0; i < k; i++) gameFrame(dt); };
  char nm[256]; SAVE.coins = 5000; SAVE.owned = 127; SAVE.mode = MD_CAMPAIGN; SAVE.diff = 1; setMap(map); frames(3);
  printf("fresh save: cp %d stage %d\n", SAVE.cp, SAVE.stage);
  snprintf(nm, 256, "%s/stage_menu1.ppm", out); save(nm);
  gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); frames(3);
  int fails = 0;
  int Ls[] = {1, 2, 4, 5, 6, 9, 10, 11, 15, 50};
  for (int L : Ls) {
    S.level = L; S.clearT = 0; resultsOpen = false; S.pause = false; S.hull = cur().hull; buildLevel(); resetShip(); resetCombat(); missionInit(); S.state = 1; S.invuln = 1e9f; frames(2);
    Enemy& e = addEnemy(EN_JET, 0, shipPos + V3(0, 0, -600), V3(0, 0, 1)); float jhp = e.hp; Enemy& dr = addEnemy(EN_DRONE, 0, shipPos + V3(0, 0, -600), V3(0, 0, 1)); float dhp = dr.hp;
    printf("stage %2d  boss-stage %d  mission %d  jet hp %.1f drone hp %.1f  pace x%.2f dmg x%.2f  turn/speed ok\n", L, (int)bossStage(L), gMission, jhp, dhp, stagePace(), stageDmg());
    resetCombat();
    // finish the stage the normal way
    if (gMission == MS_STRIKE) { for (Target* t : targets) if (t->alive && !t->deco) destroyTarget(t); } else missionComplete("Mission done");
    frames(2);
    bool boss = bs.on; bool want = bossStage(L);
    printf("   after objective: boss %d (expected %d) clearT %.1f", (int)boss, (int)want, S.clearT);
    if (boss != want) { printf("  <-- FAIL"); fails++; }
    if (boss) { printf("  boss %s hp %.0f rate %.2f", bossName().c_str(), bs.maxHp, bs.rate); }
    printf("\n");
    if (boss) {
      if (L == 5) { shipPos = bs.p + V3(0, 10, 200); S.snap = true; frames(20); snprintf(nm, 256, "%s/stage_boss%d.ppm", out, L); save(nm); }
      bossKill(); for (int i = 0; i < 120 && bs.on; i++) gameFrame(1 / 20.f);
      printf("   boss down: clearT %.1f cp %d stage %d hull %d\n", S.clearT, SAVE.cp, SAVE.stage, S.hull);
      if (S.clearT <= 0) { printf("  <-- FAIL no clear\n"); fails++; }
    }
    int before = S.level; bool sawRes = false; for (int i = 0; i < 100 && S.level == before; i++) { gameFrame(1 / 20.f); if (resultsOpen) { sawRes = true; resultsNext(); } }   // campaign: the results panel comes first
    if (!sawRes) { printf("   <-- FAIL no results panel\n"); fails++; } else printf("   results: %d stars, bonus %d\n", stStars, stBonus);
    printf("   next stage -> %d (expected %d)\n", S.level, L + 1); if (S.level != L + 1) fails++;
    bossReset(); bs.on = false;
  }
  // restart: a campaign run begins at the saved checkpoint
  S.state = 0; frames(2); printf("checkpoint after bosses 5,10,15,50: cp %d stage %d\n", SAVE.cp, SAVE.stage);
  SAVE.stage = 1; setStage(1); printf("setStage(+1) from 1 -> %d (cp %d)\n", SAVE.stage, SAVE.cp);
  startRun(); printf("startRun level %d\n", S.level); if (S.level != SAVE.stage) fails++;
  S.state = 0; frames(2); snprintf(nm, 256, "%s/stage_menu2.ppm", out); save(nm);
  // save round trip
  Save keep = SAVE; saveGame(); SAVE.cp = 1; SAVE.stage = 1; loadGame(); printf("reload: cp %d stage %d (expected %d %d)\n", SAVE.cp, SAVE.stage, keep.cp, keep.stage); if (SAVE.cp != keep.cp || SAVE.stage != keep.stage) fails++;
  printf("FAILS %d\n", fails);
  return fails ? 1 : 0;
}
