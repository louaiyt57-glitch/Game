// Desktop check of the five orb bosses: screenshots of every boss in several poses, every ability played out, every movement style flown.
//   shot_boss shots <outdir>        pictures (use VW/VH env for the size)
//   shot_boss abil  [id]            plays all 7 abilities of each boss, prints what they spawned
//   shot_boss move  [id]            flies every movement style while the player circles, prints range / speed / altitude
//   shot_boss fire  <outdir>        the shared laser and two other abilities of every boss, captured mid-attack
//   shot_boss death <outdir>        (BOSS=id) the death sequence captured over time
//   shot_boss kill  [id]            hits the boss with shots at core and armour, checks damage multipliers and the death flow
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
static int VW = getenv("VW") ? atoi(getenv("VW")) : 160, VH = getenv("VH") ? atoi(getenv("VH")) : 90;
static void save(const char* name) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen(name, "wb"); fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f);
  fclose(f);
}
static void startBoss(int id, int tier = 0, int level = -1) {
  S.mode = MD_CAMPAIGN; S.level = level > 0 ? level : STAGES_PER_BOSS * (id + 1) + CAMP_STAGES * tier; S.clearT = 0; S.hull = cur().hull; buildLevel(); resetShip(); resetCombat(); missionInit(); S.state = 1; S.invuln = 1e9f;   // level: the boss stage of that boss's block (chapters.inc)
  for (Target* t : targets) t->alive = false;
  bossReset(); if (!bossBegin()) { printf("bossBegin failed\n"); exit(2); }
  bs.id = id; bs.tier = tier; buildBossMesh(id); bossPose(0.f); bs.t = 5.f; bs.gap = 1e9f;   // (the stage picks the boss; the harness can force any boss at any stage)
}
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  std::string cmd = argc > 1 ? argv[1] : "shots"; const char* out = argc > 2 ? argv[2] : "/tmp"; int only = argc > 2 && isdigit(argv[2][0]) ? atoi(argv[2]) : -1;
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  remove("/tmp/br_test_save4.dat"); gameSetSavePath("/tmp/br_test_save4.dat"); gameGlInit(VW, VH);
  SAVE.coins = 5000; SAVE.owned = 127; SAVE.mode = MD_CAMPAIGN; SAVE.diff = 1; SAVE.set.shadow = 0; setMap(argc > 3 ? atoi(argv[3]) : 0);
  auto frames = [&](int k, float dt = 1 / 30.f) { for (int i = 0; i < k; i++) gameFrame(dt); };
  gameFrame(1 / 30.f); gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); frames(3);
  int fails = 0;
  if (cmd == "shots") {
    char nm[256];
    for (int id = 0; id < BOSS_N; id++) {
      startBoss(id); bs.p = V3(0, 220, 0); bs.v = V3(); bs.fwd = V3(0, 0, 1); bsBasis(0, 0);
      const char* pose[4] = {"idle", "charge", "open", "spin"};
      for (int ps = 0; ps < 4; ps++) {
        gPc = gPo = gPs = 0; bs.chg = ps == 1 ? 1.f : 0.f; bs.opn = ps == 2 ? 1.f : 0.f; bs.spinK = ps == 3 ? 1.f : 0.f;
        for (int i = 0; i < 6; i++) { shipPos = V3(0, 222, 112); vel = V3(); S.snap = true; bs.p = V3(0, 220, 0); bs.v = V3(); bs.fwd = V3(0, 0, 1); bs.act = -1; bs.gap = 1e9f; bs.chg = ps == 1 ? 1.f : 0.f; bs.opn = ps == 2 ? 1.f : 0.f; bs.spinK = ps == 3 ? 1.f : 0.f; gameFrame(1 / 30.f); }
        snprintf(nm, 256, "%s/boss%d_%s.ppm", out, id, pose[ps]); save(nm);
      }
      printf("boss %d %s ok\n", id, bossName().c_str());
    }
    return 0;
  }
  if (cmd == "death") {   // death sequence captured: chain blasts, bones flying apart, the finale and its shockwaves
    char nm[256]; int bid = getenv("BOSS") ? atoi(getenv("BOSS")) : 0;
    startBoss(bid, 0); bs.p = V3(0, 230, 0); bs.v = V3(); bs.fwd = V3(0, 0, 1); bsBasis(0, 0); bs.hp = 1.f; bossHitSeg(bs.p + V3(0, 0, 80), bs.p, .5f, 50.f);
    float caps[6] = {.4f, 1.2f, 2.0f, 2.65f, 2.85f, 3.5f}; int shot = 0;
    for (int f = 0; f < 20 * 5 && shot < 6; f++) { shipPos = V3(0, 232, 150); vel = V3(0, 0, -30); S.snap = true; gameFrame(1 / 20.f); if (f / 20.f >= caps[shot]) { snprintf(nm, 256, "%s/death%d_%d.ppm", out, bid, shot); save(nm); shot++; } }
    printf("death captured %d\n", shot); return 0;
  }
  if (cmd == "fire") {   // the shared laser and two other abilities of every boss, captured mid-attack
    char nm[256];
    for (int id = 0; id < BOSS_N; id++) {
      if (getenv("BOSS") && atoi(getenv("BOSS")) != id) continue;
      for (int k : {6, 5, 3}) {
        startBoss(id, 0); bs.p = V3(0, 230, 0); bs.v = V3(); bs.nAb = 6; bs.phase = 1; bs.act = k; bs.actT = 0; bs.last = k; for (int i = 0; i < 5; i++) bs.st[i] = 0; bs.cnt[0] = bs.cnt[1] = bs.cnt[2] = 0; bs.aux = V3(); bs.gap = 1e9f; bs.modeT = 1e9f;
        int shot = 0; float caps[2] = {k == 6 ? 1.9f : 1.1f, k == 6 ? 2.6f : 1.9f};
        for (int f = 0; f < 20 * 5 && bs.act == k; f++) {
          shipPos = V3(0, 232, 135); vel = V3(0, 0, -30); S.snap = true; gameFrame(1 / 20.f);
          if (shot < 2 && f / 20.f >= caps[shot]) { snprintf(nm, 256, "%s/fire%d_a%d_%d.ppm", out, id, k, shot); save(nm); shot++; }
        }
        printf("boss %d ability %d (%s) captured %d\n", id, k, bsAbName(id, k), shot);
      }
    }
    return 0;
  }
  for (int id = 0; id < BOSS_N; id++) {
    if (only >= 0 && id != only) continue;
    if (cmd == "abil") {
      for (int tier = 0; tier < 2; tier++) for (int k = 0; k <= 6; k++) {
        startBoss(id, tier); bs.p = V3(0, 230, 0); bs.v = V3(); size_t maxShots = 0, maxBeams = 0, maxMsl = 0; int maxDr = 0; float dur = 0, minD = 1e9f, hurtT = 0; bool bad = false; int hull0 = S.hull; (void)hull0;
        bs.nAb = 6; bs.phase = tier ? 2 : 0; bs.act = k; bs.actT = 0; bs.last = k; for (int i = 0; i < 5; i++) bs.st[i] = 0; bs.cnt[0] = bs.cnt[1] = bs.cnt[2] = 0; bs.aux = V3(); bs.gap = 1e9f; bs.modeT = 1e9f;
        float sumAng = 0;
        for (int f = 0; f < 20 * 12 && bs.act == k; f++) {
          shipPos = V3(0, 230, 330) + V3(std::sin(f * .05f) * 60.f, 0, 0); vel = V3(0, 0, -60);
          gameFrame(1 / 20.f); dur = f / 20.f; maxShots = std::max(maxShots, shots.size()); maxBeams = std::max(maxBeams, beams.size()); maxMsl = std::max(maxMsl, emsls.size()); maxDr = std::max(maxDr, bsDrones());
          if (!std::isfinite(bs.p.x + bs.p.y + bs.p.z) || !std::isfinite(bs.chg)) bad = true; minD = std::min(minD, bs.p.dist(shipPos));
          for (const Shot& sh : shots) if (!std::isfinite(sh.p.x + sh.p.y + sh.p.z)) bad = true;
        }
        printf("boss %d tier %d ability %d %-16s dur %.1fs maxShots %zu beams %zu missiles %zu drones %d  pos(%.0f,%.0f,%.0f) %s%s\n", id, tier, k, bsAbName(id, k), dur, maxShots, maxBeams, maxMsl, maxDr, bs.p.x, bs.p.y, bs.p.z, bad ? "NAN " : "", bs.act == k ? "NEVER ENDED" : "");
        if (bad || bs.act == k) fails++;
      }
    } else if (cmd == "move") {
      for (int tier = 0; tier < 2; tier++) for (int md = 0; md < 3; md++) {
        startBoss(id, tier, tier ? 45 : 5 * (id + 1)); bs.p = V3(0, 230, 0); bs.v = V3(); bs.mode = md; bs.nMode = 3; bs.modeT = 1e9f; bs.gap = 1e9f; bs.mvS = 0; bs.mvT = 0; bs.mvP = shipPos;
        float sumD = 0, maxV = 0, minY = 1e9f, maxY = -1e9f, maxX = 0, travel = 0; int N = 20 * 24; V3 last = bs.p; bool bad = false;
        for (int f = 0; f < N; f++) {
          float a = f * .05f * .45f; shipPos = V3(std::cos(a) * 170.f, 210.f + std::sin(a * 1.7f) * 40.f, std::sin(a) * 170.f); vel = V3(-std::sin(a), 0, std::cos(a)) * 80.f; S.snap = true;
          gameFrame(1 / 20.f); sumD += bs.p.dist(shipPos); maxV = std::max(maxV, bs.v.len()); minY = std::min(minY, bs.p.y); maxY = std::max(maxY, bs.p.y); maxX = std::max(maxX, std::max(std::fabs(bs.p.x), std::fabs(bs.p.z))); travel += bs.p.dist(last); last = bs.p;
          if (!std::isfinite(bs.p.x + bs.p.y + bs.p.z)) bad = true;
        }
        printf("boss %d tier %d mode %d: mean dist %.0f  max speed %.0f  avg speed %.0f  y %.0f..%.0f  max |xz| %.0f %s\n", id, tier, md, sumD / N, maxV, travel / (N / 20.f), minY, maxY, maxX, bad ? "NAN" : "");
        if (bad) fails++;
      }
    } else if (cmd == "kill") {
      startBoss(id); bs.p = V3(0, 230, 0); bs.v = V3(); float hp0 = bs.hp; int sphn = 0; BsSph w[10]; sphn = bossSpheres(w);
      printf("boss %d %s hp %.0f spheres %d:", id, bossName().c_str(), hp0, sphn); for (int i = 0; i < sphn; i++) printf(" [r%.1f x%.2f]", w[i].r, w[i].mul); printf("\n");
      V3 tgt = bs.p; bool h1 = bossHitSeg(tgt + V3(0, 0, 80), tgt, .5f, 1.f); float d1 = hp0 - bs.hp; hp0 = bs.hp;
      bool h2 = bossHitSeg(tgt + V3(.1f, bsS() * .17f, 80), tgt + V3(.1f, bsS() * .17f, 0), .5f, 1.f); float d2 = hp0 - bs.hp; hp0 = bs.hp;
      float hpB = bs.hp; bool h3 = bossHitSeg(tgt + V3(0, bsS() * .42f, 80), tgt + V3(0, bsS() * .42f, 0), .5f, 1.f); float d3 = hpB - bs.hp;
      printf("  heart hit %d dmg %.2f | core hit %d dmg %.2f | armour hit %d dmg %.2f\n", h1, d1, h2, d2, h3, d3);
      bs.hp = 3.f; bossHitSeg(tgt + V3(0, 0, 80), tgt, .5f, 5.f); printf("  killed: dead=%d  ", (int)bs.dead);
      int before = S.level; for (int f = 0; f < 20 * 8 && bs.on; f++) { shipPos = V3(0, 230, 330); gameFrame(1 / 20.f); } printf("boss gone %d clearT %.1f cp %d stage %d\n", (int)!bs.on, S.clearT, SAVE.cp, SAVE.stage); (void)before;
      if (!bs.dead && bs.on) fails++;
    }
  }
  printf("FAILS %d\n", fails); return fails ? 1 : 0;
}
