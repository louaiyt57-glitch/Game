// Desktop check of the campaign missions: starts each mission type, takes screenshots and fast-forwards the mission logic.
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <chrono>
static int VW = 480, VH = 216;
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
  char nm[256]; SAVE.coins = 5000; SAVE.owned = 127; int map = argc > 3 ? atoi(argv[3]) : 0; SAVE.mode = MD_CAMPAIGN; SAVE.diff = 1; setMap(map);
  gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); frames(3);
  for (int L = 1; L <= 5; L++) {
    S.level = L; S.clearT = 0; buildLevel(); resetShip(); resetCombat(); missionInit(); S.state = 1; S.invuln = 1e9f; frames(2);
    printf("level %d mission %d ally %d hp %.1f total %.1f targets %zu rings %zu\n", L, gMission, (int)ally.on, ally.hp, mTotal, targets.size(), raceRings.size());
    if (gMission == MS_DEFEND) shipPos = V3(60, 150, 640), fwdV = V3(-.2f, -.15f, -1).norm(); 
    if (gMission == MS_ESCORT) { shipPos = ally.p + V3(80, 40, 120); fwdV = (ally.p - shipPos).norm(); }
    if (gMission == MS_RACE) { shipPos = raceRings[0].pos + V3(0, 10, 90); fwdV = (raceRings[0].pos - shipPos).norm(); }
    rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); vel = fwdV * 40; S.snap = true;
    int ev = 0; float t = 0; bool shot = false, doneBefore = false;
    for (int i = 0; i < 1500 && S.state == 1; i++) {
      if (gMission == MS_ESCORT || gMission == MS_DEFEND) { shipPos = ally.p + V3(60, 40, 110); fwdV = (ally.p - shipPos).norm(); rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); vel = V3(); S.snap = true; }
      if (gMission == MS_RACE && S.ringI < (int)raceRings.size() && i > 20) { RaceRing& r = raceRings[S.ringI]; shipPos = r.pos - r.dir * 12.f + (i % 2 ? r.dir * 24.f : V3()); S.snap = true; }
      gameFrame(1 / 12.f); t += 1 / 12.f;
      if (!shot && t > 6) { shot = true; snprintf(nm, 256, "%s/mission_%d.ppm", out, L); save(nm); printf("  t=%.1f ally hp %.1f enemies %d\n", t, ally.hp, liveEnemies()); }
      if (ally.done && !doneBefore) { doneBefore = true; printf("  mission complete at t=%.1f (mTime %.1f) boss %d clearT %.1f\n", t, mTime, (int)bs.on, S.clearT); break; }
    }
    if (S.state != 1) printf("  ended: %s / %s\n", S.endKick.c_str(), S.endTitle.c_str());
    else if (!doneBefore && gMission != MS_STRIKE) printf("  NOT completed, hp %.1f\n", ally.hp);
    if (S.state != 1) { S.state = 1; }
    bossReset(); bs.on = false;
  }
  return 0;
}
