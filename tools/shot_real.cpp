// Close and fixed camera views for judging realism, usable on any version of the game (before / after): shot_real <outdir> [name-prefix]
//   plane_K_rear / _side / _top / _low   the five planes from close by    hangar_K   the hangar turntable
//   forest, forest_low, snowwood, base, road, ridge, rocks, far_K        land    boss_K   the five bosses    map_K   every map from the same spot    bank   a hard turn
#define main gfx_main
#include "shot_gfx.cpp"
#undef main
static void look(V3 p, V3 at, float fov = 50) { camPos = p; camLook = at; camFwd = (at - p).norm(); camUp = V3(0, 1, 0); camFov = fov; prevOk = false; for (int i = 0; i < 40; i++) terrainUpdate(camPos, V3()); renderScene(); blitFbo(); }
static bool want(const std::string& n) { return only.empty() || n.compare(0, only.size(), only) == 0; }
static void fin(const std::string& n) { save(n); GLenum e = glGetError(); if (e) printf("%s gl %x\n", n.c_str(), e); }
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0); if (argc > 1) outDir = argv[1]; if (argc > 2) only = argv[2];
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  std::string sv = "/tmp/br_real_" + std::to_string((long)getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(VW, VH); SAVE.owned = 127;
  for (int k = 0; k < 5; k++) {
    std::string b = "plane_" + std::to_string(k); if (!want(b) && !(only.size() > b.size() && only.compare(0, b.size(), b) == 0)) continue;
    SAVE.rocket = k; lkDirty = true; launch(8); hold(10, V3(200, 190, 500), V3(-.35f, 0, -1), 48);
    auto cam = [&](const char* nm, float x, float y, float z, float f) { std::string q = b + nm; if (!want(q)) return; V3 a = shipPos; look(a + rgtV * x + upV * y + fwdV * z, a, f); fin(q); };
    cam("_rear", 5, 4.5f, -13, 42); cam("_side", 13, 3, 7, 42); cam("_top", 2, 15, -2, 42); cam("_low", -8, -6, 8, 42);
  }
  SAVE.rocket = 0; lkDirty = true;
  for (int k = 0; k < 5; k++) { std::string b = "hangar_" + std::to_string(k); if (!want(b)) continue; S.state = 0; setMap(0); openHangar(); S.hSel = k; applyLookNow(k); for (int i = 0; i < 12; i++) gameFrame(1 / 30.f); fin(b); closeHangar(); }
  for (int k = 0; k < 12; k++) { std::string b = "parts_" + std::to_string(k); if (!want(b)) continue; S.state = 0; setMap(k % 9); srand(77 + k); for (int c = 0; c < CT_N; c++) { int id = CAT_FIRST[c] + rand() % std::max(1, CAT_COUNT[c]); if (c == CT_WING) id = CAT_FIRST[c] + (k % 6) * 5; SAVE.equip[c] = id; SAVE.own[id] = 1; } openHangar(); S.hSel = k % 5; applyLookNow(k % 5); for (int i = 0; i < 6; i++) gameFrame(1 / 30.f); V3 a = shipPos; look(a + V3(9, 7, 12), a, 46); fin(b); closeHangar(); for (int c = 0; c < CT_N; c++) SAVE.equip[c] = -1; }
  auto land = [&](const char* nm, int map, V3 o, V3 dir, float h, float f = 60) { if (!want(nm)) return; launch(map); hold(4, V3(0, 400, 900), V3(0, 0, -1), 48); shipVisible = false; V3 p(o.x, gH(o.x, o.z) + h, o.z); for (int i = 0; i < 6; i++) { shipPos = p; updateChunks(false); } look(p, p + dir.norm() * 50.f, f); fin(nm); shipVisible = true; };
  land("forest", 0, V3(-60, 0, 330), V3(.3f, -.28f, -1), 60); land("forest_low", 0, V3(-20, 0, 300), V3(-.2f, -.05f, -1), 9); land("snowwood", 2, V3(-60, 0, 330), V3(.3f, -.25f, -1), 50);
  land("isle", 8, V3(-60, 0, 640), V3(.3f, -.25f, -1), 45); land("ridge", 0, V3(0, 0, 100), V3(-1, -.04f, -.4f), 130); land("rocks", 1, V3(60, 0, 380), V3(-.4f, -.12f, -1), 14);
  for (int k = 0; k < 9; k++) { std::string b = "map_" + std::to_string(k); land(b.c_str(), k, V3(0, 0, 600), V3(.12f, -.13f, -1), 95); }
  for (int k = 0; k < 9; k++) { std::string b = "far_" + std::to_string(k); land(b.c_str(), k, V3(0, 0, 300), V3(-1, .03f, .25f), 210, 40); }
  for (int k = 0; k < 5; k++) { std::string b = "boss_" + std::to_string(k); if (!want(b)) continue; launch(k); S.level = 5 * (k + 1); S.mode = MD_CAMPAIGN; hold(3, V3(0, 260, 500), V3(0, 0, -1), 48); bossReset(); bossBegin(); shipVisible = false; for (int i = 0; i < 6; i++) bossPose(.03f); look(bs.p + bs.fwd * 92.f + bs.rgt * 30.f + V3(0, 14, 0), bs.p, 50); fin(b); bossReset(); shipVisible = true; }
  if (want("bank")) { launch(8); hold(26, V3(200, 160, 500), V3(-.35f, .02f, -1), 70, .8f); fin("bank"); }
  for (int k = 0; k < 4; k++) for (int w = 0; w < 2; w++) { std::string b = "wreck_" + std::to_string(k) + "_" + std::to_string(w); if (!want(b)) continue; srand(5 + k + w * 9); launch(k == 1 ? 1 : k == 2 ? 8 : 0); S.mode = MD_CAMPAIGN; hold(6, V3(200, k == 2 ? 120 : gH(200, 300) + 70, 400), V3(-.35f, 0, -1), 48); enemies.clear(); shipVisible = false;
    Enemy e; e.type = k < 3 ? EN_JET : EN_DRONE; e.var = k % 3; e.p = shipPos + fwdV * 60.f + rgtV * -22.f; e.fwd = (rgtV + fwdV * .3f).norm(); e.up = V3(0, 1, 0); e.rgt = e.fwd.cross(e.up).norm(); e.v = e.fwd * 44.f; e.sp = 44; enemies.push_back(e); V3 cp = shipPos + V3(0, 8, 0); drawEnemies(); enemies.back().alive = true; V3 at = e.p; killEnemy(enemies.back(), false);
    const float cap[3] = {.25f, .8f, 1.7f}; int q = 0; float t = 0; while (q < 3) { t += 1 / 40.f; pFire.update(1 / 40.f); pSmoke.update(1 / 40.f); pRing.update(1 / 40.f); pGlow.update(1 / 40.f); updateDebris(1 / 40.f);
#ifdef REAL_NEW
      updateWreck(1 / 40.f); { V3 c; int n = 0; for (auto& x : wreck) if (x.life > 0) { c += x.pos; n++; } if (n) at = c * (1.f / n); }
#else
      at += V3(0, -13 * t / 40, 0);
#endif
      for (auto& f : flares) f.life -= 1 / 40.f; if (t >= cap[q]) { look(cp, at, 40 - 8 * q); fin(b + "_t" + std::to_string(q)); q++; } } shipVisible = true; }
  for (int k = 0; k < 2; k++) { std::string b = "ally_" + std::to_string(k); if (!want(b)) continue; launch(k ? 8 : 0); S.mode = MD_CAMPAIGN; S.level = k ? 3 : 2; missionInit(); hold(3, V3(0, 260, 500), V3(0, 0, -1), 48); shipVisible = false; enemies.clear(); V3 c = ally.p; look(c + (k ? V3(-46, 12, -40) : V3(-52, 26, 62)), c + V3(0, k ? 0 : 7, 0), 50); fin(b); shipVisible = true; }
#ifdef REAL_NEW   // views that need the airbase (build with -DREAL_NEW on versions that have it)
  for (int k = 0; k < 9; k++) { std::string b = "base_" + std::to_string(k); if (!want(b) && !(only.size() > b.size() && only.compare(0, b.size(), b) == 0)) continue; launch(k); shipVisible = false; const AirBase& B = gBase; printf("map %d base %d at %.0f %.0f h %.0f\n", k, (int)B.on, B.x, B.z, B.h);
    auto P = [&](float u, float v, float h) { return V3(B.wx(u, v), B.h + h, B.wz(u, v)); };
    if (want(b + "_air")) { look(P(-330, -190, 150), P(0, 30, 0), 50); fin(b + "_air"); } if (want(b + "_final")) { look(P(-260, 0, 22), P(0, 0, 0), 50); fin(b + "_final"); } if (want(b + "_apron")) { look(P(-95, 24, 9), P(-20, 74, 3), 55); fin(b + "_apron"); }
    if (want(b + "_road") && gRoadD.size()) { V3 best; float bd = 1e9f; for (int j = 0; j < RD_N; j += 4) for (int i = 0; i < RD_N; i += 4) if (gRoadD[j * RD_N + i] < 12) { float x = RD_X0 + i * RD_S / RD_N, z = RD_Z0 + j * RD_S / RD_N, d = std::fabs(std::hypot(x - B.x, z - B.z) - 260); if (d < bd) { bd = d; best = V3(x, gH(x, z), z); } } look(best + V3(-60, 42, 60), best, 55); fin(b + "_road"); } shipVisible = true; }
#endif
  remove(sv.c_str()); return 0;
}
