#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
static void save(const char* name, int w, int h) {
  std::vector<unsigned char> px(w * h * 4); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen(name, "wb"); fprintf(f, "P6\n%d %d\n255\n", w, h); for (int y = h - 1; y >= 0; y--) for (int x = 0; x < w; x++) fwrite(&px[(y * w + x) * 4], 1, 3, f); fclose(f);
}
int main(int argc, char** argv) {
  int W = 960, H = 432; const char* out = argv[1];
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n); EGLint pa[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  gameSetSavePath("/tmp/br_test2.dat"); gameGlInit(W, H); SAVE.owned = 127; SAVE.coins = 3000;
  auto frames = [&](int k) { for (int i = 0; i < k; i++) gameFrame(1 / 30.f); }; char nm[256];
  // 1. downtown campaign: hit a building repeatedly (damage stages) then destroy
  SAVE.map = 7; SAVE.mode = 0; SAVE.rocket = 0; setMap(7); startRun();
  Target* tg = nullptr; for (Target* t : targets) if (t->house && !t->deco) { tg = t; break; } if (!tg) for (Target* t : targets) if (!t->tank) { tg = t; break; }
  auto place = [&]() { shipPos = tg->center + V3(0, 10, tg->d * .5f + 70); S.yaw = 0; S.pitch = 0; S.snap = true; vel = V3(0, 0, -36); S.speed = 36; S.invuln = 5; };
  place(); frames(5);
  for (int hit = 0; hit < 3 && tg->alive; hit++) { tg->hitCd = 0; damageTarget(tg, 1, tg->center); place(); frames(25); snprintf(nm, 256, "%s/dmg_%d.ppm", out, hit); save(nm, W, H); }
  if (tg->alive) damageTarget(tg, 5, tg->center); frames(18); snprintf(nm, 256, "%s/dmg_boom.ppm", out, 0); save(nm, W, H);
  frames(40); snprintf(nm, 256, "%s/dmg_after.ppm", out); save(nm, W, H);
  // 2. race mode
  SAVE.map = 3; SAVE.mode = MD_RACE; S.state = 0; setMap(3); startRun(); frames(50); btnBoost = true; frames(40); snprintf(nm, 256, "%s/race.ppm", out); save(nm, W, H); btnBoost = false;
  // 3. special: nova + clones
  SAVE.map = 6; SAVE.mode = MD_ENDLESS; SAVE.rocket = 4; S.state = 0; setMap(6); startRun(); frames(60); special(); frames(12); snprintf(nm, 256, "%s/clones.ppm", out); save(nm, W, H);
  SAVE.rocket = 5; S.state = 0; startRun(); frames(40); special(); frames(8); snprintf(nm, 256, "%s/nova.ppm", out); save(nm, W, H);
  SAVE.rocket = 6; S.state = 0; startRun(); frames(40); special(); frames(20); snprintf(nm, 256, "%s/warp.ppm", out); save(nm, W, H);
  // 4. death screen
  SAVE.rocket = 0; SAVE.mode = MD_CAMPAIGN; S.state = 0; setMap(0); startRun(); S.score = 4200; S.hull = 1; S.invuln = 0; hitObstacle(0, 1, 0); frames(60); snprintf(nm, 256, "%s/dead.ppm", out); save(nm, W, H);
  printf("state=%d\n", S.state);
  return 0;
}
