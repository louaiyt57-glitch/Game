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
  gameSetSavePath("/tmp/br_free.dat"); gameGlInit(W, H); SAVE.set.ctrl = 4; SAVE.map = 0; SAVE.mode = MD_FREE; SAVE.rocket = 0; setMap(0); startRun();
  auto fr = [&](int k, float dt = 1 / 30.f) { for (int i = 0; i < k; i++) gameFrame(dt); }; char nm[256];
  printf("default ctrl=%d throttle=%.2f\n", SAVE.set.ctrl, S.throttle);
  // 1. hover: nose straight up, throttle .5, zero velocity
  shipPos = V3(0, 120, 0); vel = V3(); S.pitch = 1.5f; S.throttle = .5f; S.invuln = 99; fr(2);
  float y0 = shipPos.y; fr(90); printf("hover: y %.1f -> %.1f  vy=%.2f  (throttle .5, nose up)\n", y0, shipPos.y, vel.y);
  // 2. climb at full thrust
  S.throttle = 1; fr(60); printf("climb full thrust: y=%.1f vy=%.1f\n", shipPos.y, vel.y);
  // 3. cut thrust -> falls, then pitch up & landing
  S.throttle = 0; fr(30); printf("coast: vy=%.1f\n", vel.y);
  S.throttle = .5f; fr(90); printf("recover: vy=%.1f y=%.1f\n", vel.y, shipPos.y);
  // landing: descend slowly with throttle .45 nose up till ground
  S.throttle = .46f; S.invuln = 0; S.hull = 3; S.mode = MD_CAMPAIGN; int h0 = S.hull;
  for (int i = 0; i < 900 && shipPos.y > 2.4f; i++) fr(1);
  fr(60); printf("landed: y=%.2f speed=%.2f hull %d->%d state=%d\n", shipPos.y, vel.len(), h0, S.hull, S.state);
  snprintf(nm, 256, "%s/landed.ppm", out); save(nm, W, H);
  // 4. takeoff again: nose up, throttle 1
  S.throttle = 1; fr(45); printf("takeoff: y=%.1f vy=%.1f\n", shipPos.y, vel.y);
  // 5. crash test: nose down full dive into ground
  S.pitch = -1.4f; S.pitchV = 0; S.throttle = 1; S.invuln = 0; S.hull = 3; shipPos.y = 150; fr(150); printf("dive: hull=%d state=%d y=%.1f\n", S.hull, S.state, shipPos.y);
  // 6. hover screenshot over city
  if (S.state != 1) { startRun(); }
  shipPos = V3(0, 70, 330 * 1.7f); S.pitch = 1.3f; S.throttle = .5f; vel = V3(); S.invuln = 99; S.snap = true; fr(40); snprintf(nm, 256, "%s/hover.ppm", out); save(nm, W, H);
  // 7. maneuver: fly forward then pitch up and slow into a stop
  S.pitch = 0; S.throttle = 1; vel = fwdV * 40; fr(30); S.pitch = 1.3f; S.throttle = .3f; fr(60); printf("stop maneuver: speed=%.1f vy=%.1f\n", vel.len(), vel.y);
  return 0;
}
