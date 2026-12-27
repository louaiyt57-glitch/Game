// Every visual effect of the game from fixed viewpoints with a fixed random seed, for before / after comparisons, plus what each one costs.
//   shot_effects shots <outdir> [name]   one or more frames per scene (VW / VH: size, LVL: resolution step, FOG: 0-2)
//   shot_effects bench                   average frame of the busiest scenes at every resolution step, with and without the effects on screen
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <chrono>
#include <functional>
#include <unistd.h>
extern "C" void glFinish(void);
static int VW = getenv("VW") ? atoi(getenv("VW")) : 1280, VH = getenv("VH") ? atoi(getenv("VH")) : 576, LVL = getenv("LVL") ? atoi(getenv("LVL")) : 0;
static std::string outDir = "/tmp", only;
static void save(const std::string& name) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  FILE* f = fopen((outDir + "/" + name + ".ppm").c_str(), "wb"); fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f);
  fclose(f);
}
static V3 P0, D0(0, -.06f, -1); static float SP = 40; static bool HIDE = false;
static std::function<void()> each;   // runs before every frame: keeps staged things where the scene wants them
static void aim(V3 pos, V3 dir, float spd) { shipPos = pos; fwdV = dir.norm(); rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); vel = fwdV * spd; S.speed = spd; }
static void step(int k) { for (int i = 0; i < k; i++) { perf.lvl = LVL; perf.warm = 9; if (dr.st == DV_PLANE) aim(P0, D0, SP); S.hull = 5; S.invuln = 0; toastS.t = 0; flashA = std::min(flashA, .0f); hitStop = 0; if (each) each(); gameFrame(1 / 30.f); if (HIDE) shipVisible = false; } }
static void clearFx() { pFire.p.clear(); pSmoke.p.clear(); pGlow.p.clear(); pRing.p.clear(); pDust.p.clear(); flares.clear(); for (auto& d : debris) d.life = 0; wreckClear(); enemies.clear(); shots.clear(); emsls.clear(); delayed.clear(); }
static void launch(int map, V3 pos, V3 dir, float sp = 40) {
  each = nullptr; settingsOpen = false; S.pause = false; S.state = 0; SAVE.mode = MD_CAMPAIGN; SAVE.elec = 1; setMap(map); gameFrame(1 / 30.f);
  gfxSeed = 777; gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); gameFrame(1 / 30.f); S.t = 20; P0 = pos; D0 = dir; SP = sp; S.snap = true; waveT = 1e9f; HIDE = false; clearFx(); step(14); gfxSeed = 4321; clearFx();
}
static V3 hi(float x, float z, float h, float lo = 0) { return V3(x, std::max(lo, gH(x, z) + h), z); }
static V3 ahead(float d, float r = 0, float u = 0) { const V3 f = D0.norm(), rt = f.cross(V3(0, 1, 0)).norm(), up = rt.cross(f); return P0 + f * d + rt * r + up * u; }
static V3 onGround(V3 p) { p.y = std::max(gH(p.x, p.z), gTP.wl > -1e3f ? gTP.wl : -1e9f); return p; }
static void series(const char* nm, std::initializer_list<int> fr) { int at = 0, i = 0; for (int f : fr) { step(f - at); at = f; save(std::string(nm) + "_" + std::to_string(i++)); } }
static bool findDry(V3& out, float lo, float hiH) { for (int i = 0; i < 4000; i++) { float x = (std::fmod(i * 37.7f, 900.f) - 450), z = (std::fmod(i * 91.3f, 900.f) - 450); float h = terrainH(x, z); if (h > gTP.wl + lo && h < gTP.wl + hiH && std::fabs(terrainH(x, z - 40) - h) < 3 && std::fabs(terrainH(x + 20, z - 20) - h) < 3 && terrainH(x, z - 80) > gTP.wl + 1) { out = V3(x, h, z); return true; } } return false; }
static bool findFlat(V3& out) { float best = 1e9f; for (int i = 0; i < 4000; i++) { const float x = std::fmod(i * 37.7f, 900.f) - 450, z = std::fmod(i * 91.3f, 900.f) - 450, h = terrainH(x, z); if (h < gTP.wl + 3) continue; float v = 0; for (int k = 0; k < 6; k++) v += std::fabs(terrainH(x + (k & 1 ? 9 : -9), z + k * 13.f) - h); for (Chunk* c : chunks) for (const TreeCell& q : c->trees) for (const TInst& t : q.t) if (std::fabs(t.pos.x - x) < 16 && t.pos.z > z - 14 && t.pos.z < z + 80) v += 30; for (Chunk* c : chunks) for (const AABB& b : c->ob) if (x > b.x0 - 20 && x < b.x1 + 20 && z > b.z0 - 80 && z < b.z1 + 20) v += 50; if (v < best) { best = v; out = V3(x, h, z); } } return best < 1e8f; }
static bool findWet(V3& out) { for (int i = 0; i < 4000; i++) { float x = (std::fmod(i * 37.7f, 1000.f) - 500), z = (std::fmod(i * 91.3f, 1000.f) - 500); bool ok = true; for (int k = 0; k < 6 && ok; k++) ok = terrainH(x, z - k * 30.f) < gTP.wl - 3; if (ok) { out = V3(x, gTP.wl, z); return true; } } return false; }
struct Scene { const char* name; std::function<void()> run; };
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0); const std::string cmd = argc > 1 ? argv[1] : "shots"; if (argc > 2) outDir = argv[2]; if (argc > 3) only = argv[3];
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n); EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  const std::string sv = "/tmp/br_eff_" + std::to_string((long)getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(VW, VH); int fails = 0;
#ifdef BR_FOG
  if (getenv("FOG")) SAVE.set.fog = atoi(getenv("FOG"));
#endif
  auto blastAir = [&](int map, const char* nm) { launch(map, hi(0, 300, 100, 170), V3(0, -.08f, -1), 1); explode(ahead(75, 8, 0), 3.1f); series(nm, {2, 6, 14, 30, 70}); };
  auto jet = [&](float dist, float r, float u) { Enemy e; e.type = EN_JET; e.var = 1; e.R = 6; e.hp = 99; e.p = ahead(dist, r, u); e.fwd = D0.norm().cross(V3(0, 1, 0)).norm(); e.rgt = e.fwd.cross(V3(0, 1, 0)).norm(); e.up = e.rgt.cross(e.fwd); e.v = e.fwd * 40.f; e.sp = 40; return e; };
  auto boss = [&](int stage, int act, const char* nm, std::initializer_list<int> fr, int map) { launch(map, hi(0, 300, 110, 190), V3(0, -.02f, -1), 1); S.level = stage; bossBegin(); const V3 bp = ahead(150, 0, 18);
    each = [bp, act] { bs.t = std::max(bs.t, 10.f); bs.p = bp; bs.v = V3(); bs.fwd = (shipPos - bp).norm(); bs.fade = 1; bs.hp = bs.maxHp; if (bs.act != act) { bs.act = act; bs.actT = 0; for (int& q : bs.cnt) q = 0; } }; step(6); clearFx(); if (act < 0) { each = nullptr; bossKill(); } series(nm, fr); each = nullptr; bossReset(); };
  std::vector<Scene> sc = {
    {"blast_day", [&] { blastAir(0, "blast_day"); }},
    {"blast_night", [&] { blastAir(3, "blast_night"); }},
    {"blast_ground", [&] { launch(0, V3(0, 200, 0), V3(0, 0, -1), 1); V3 g; findFlat(g); P0 = g + V3(0, 30, 74); P0.y = std::max(P0.y, gH(P0.x, P0.z) + 14); D0 = (g + V3(-6, 0, 0) - P0).norm(); S.snap = true; step(12); clearFx(); explode(g + V3(0, 2, 0), 2.6f); series("blast_ground", {2, 7, 18, 40}); }},
    {"blast_water", [&] { launch(8, V3(), V3(0, 0, -1), 1); V3 w; findWet(w); P0 = w + V3(0, 26, 60); D0 = V3(0, -.22f, -1); S.snap = true; step(12); clearFx(); explode(w + V3(6, 2, -30), 2.4f); series("blast_water", {2, 8, 18, 36}); }},
    {"kill", [&] { launch(0, hi(0, 300, 90, 170), V3(0, -.02f, -1), 1); Enemy e = jet(60, 10, 4); enemies.push_back(e); step(1); killEnemy(enemies[0]); series("kill", {3, 10, 24, 45}); }},
    {"guns", [&] { launch(0, V3(0, 200, 0), V3(0, 0, -1), 1); V3 g; findFlat(g); P0 = g + V3(10, 16, 46); P0.y = std::max(P0.y, gH(P0.x, P0.z) + 10); D0 = (g + V3(8, 6, 0) - P0).norm(); S.snap = true; step(12); clearFx(); int k = 0; each = [&, g, k]() mutable { k++; Shot a; a.p = ahead(26 + (k % 3) * 9, 6, 3); a.v = D0.norm() * 260.f; a.life = .06f; a.kind = 0; a.age = 1; shots.push_back(a); if (k % 6 == 0) { Shot b; b.p = ahead(70, 18, 12); b.v = (P0 - b.p + V3(-20, 0, 0)).norm() * 120.f; b.life = .5f; b.kind = 1; b.age = 1; shots.push_back(b); Shot t; t.p = ahead(75, 30, 4); t.v = (P0 - t.p + V3(10, 6, 0)).norm() * 90.f; t.life = .5f; t.kind = 2; t.age = 1; shots.push_back(t); } if (k % 3 == 0) impactFx(g + V3((frand() - .5f) * 12, 0, (frand() - .5f) * 12), k % 2); if (k % 4 == 0) sparkBurst(ahead(40, -10, 6), 0, .5f, .5f, 8); }; series("guns", {8, 26}); }},
    {"hit_water", [&] { launch(8, V3(), V3(0, 0, -1), 1); V3 w; findWet(w); P0 = w + V3(0, 14, 40); D0 = V3(0, -.2f, -1); S.snap = true; step(12); clearFx(); int k = 0; each = [&, w, k]() mutable { if (k++ % 3 == 0) impactFx(w + V3((frand() - .5f) * 18, 0, -14 + (frand() - .5f) * 14), k & 1); }; series("hit_water", {18}); }},
    {"missiles", [&] { launch(0, hi(0, 300, 90, 170), V3(0, -.02f, -1), 1); EMsl m; m.p = ahead(75, 60, 14); m.d = V3(-1, -.05f, .1f).norm(); m.life = 7; m.speed = 60; emsls.push_back(m); each = [&] { for (EMsl& q : emsls) { q.d = V3(-1, -.05f, .1f).norm(); } }; series("missiles", {20, 40}); }},
    {"mymissile", [&] { launch(0, hi(0, 300, 90, 170), V3(0, -.02f, -1), 30); step(4); fireMissile(); series("mymissile", {8, 22}); ms.on = false; }},
    {"zap", [&] { launch(0, hi(0, 300, 90, 170), V3(0, -.03f, -1), 1); for (int i = 0; i < 3; i++) enemies.push_back(jet(60 + i * 26, (i - 1) * 26, 6)); std::vector<Enemy> keep = enemies; each = [keep] { enemies = keep; }; btnZap = true; step(32); save("zap_0"); btnZap = false; step(1); save("zap_1"); step(3); save("zap_2"); step(8); save("zap_3"); }},
    {"laser", [&] { boss(5, 6, "laser", {40, 62}, 0); }},
    {"laser_night", [&] { boss(20, 6, "laser_night", {62}, 3); }},
    {"orbs", [&] { boss(5, 0, "orbs", {45, 66}, 0); }},
    {"bossdie", [&] { boss(15, -1, "bossdie", {20, 66, 78, 100}, 0); }},
    {"nova", [&] { launch(0, hi(0, 300, 90, 170), V3(0, -.03f, -1), 30); SAVE.rocket = 0; int r = -1; for (int i = 0; i < RK_N; i++) if (RK[i].special == SP_NOVA) r = i; if (r < 0) { printf("no nova plane\n"); return; } SAVE.rocket = r; lkDirty = true; S.spCd = 0; special(); series("nova", {3, 9, 16}); SAVE.rocket = 0; lkDirty = true; }},
    {"warp", [&] { launch(0, hi(0, 300, 90, 170), V3(0, -.03f, -1), 100); each = [] { S.warpT = 1.5f; }; series("warp", {16}); S.warpT = 0; }},
    {"clones", [&] { launch(0, hi(0, 300, 60, 120), V3(0, -.03f, -1), 1); for (float off : {-.25f, 0.f, .25f}) clones.push_back({shipPos + fwdV * 2, rotAxis(fwdV, upV, off), 6}); series("clones", {14, 26}); clones.clear(); }},
    {"shield", [&] { launch(0, hi(0, 300, 90, 170), V3(0, -.02f, -1), 30); each = [] { shieldT = 5; }; step(10); damagePlayer(1, false); series("shield", {2, 8}); shieldT = 0; }},
    {"damaged", [&] { launch(0, hi(0, 300, 90, 170), V3(0, -.02f, -1), 1); Enemy e = jet(60, 40, 5); e.hp = .2f; enemies.push_back(e); each = [&] { if (!enemies.empty()) { enemies[0].hp = .2f; enemies[0].fwd = V3(-1, 0, 0); enemies[0].v = V3(-40, 0, 0); enemies[0].p = enemies[0].p + V3(-40 / 30.f, 0, 0); } }; series("damaged", {14, 40}); }},
    {"smolder", [&] { launch(0, hi(0, 300, 90, 170), V3(0, -.1f, -1), 1); Target* t = nullptr; for (Target* q : targets) if (q->alive && !q->tank && !q->deco) { t = q; break; } if (!t) { printf("no target\n"); return; } P0 = t->center + V3(0, 22, 60); P0.y = std::max(P0.y, gH(P0.x, P0.z) + 12); D0 = (t->center - P0).norm(); S.snap = true; each = [t] { t->smolder = .9f; }; step(60); save("smolder_0"); each = nullptr; destroyTarget(t); step(10); save("smolder_1"); step(24); save("smolder_2"); }},
  };
  auto weather = [&](int map, const char* nm) { sc.push_back({nm, [=] { launch(map, hi(0, 250, 60, 90), V3(.2f, -.08f, -1), 40); step(70); save(nm); }}); };
  weather(1, "wx_sand"); weather(2, "wx_snow"); weather(4, "wx_ember"); weather(0, "wx_hills"); weather(3, "wx_night"); weather(5, "wx_sunset"); weather(6, "wx_gauntlet"); weather(7, "wx_badlands"); weather(8, "wx_sea");
  auto drive = [&](int map, int plane, const char* nm, float gas) { sc.push_back({nm, [=] { SAVE.owned = 127; SAVE.rocket = plane; lkDirty = true; launch(map, V3(0, 200, 0), V3(0, 0, -1), 30); V3 q; if (!findDry(q, 1.5f, 40)) { printf("no dry land\n"); return; } P0 = q + V3(0, 9, 0); aim(P0, V3(0, 0, -1), 25); S.snap = true; perf.lvl = LVL; gameFrame(1 / 30.f); driveButton(); step(12); save(std::string(nm) + "_0"); for (int i = 0; i < 50; i++) { btnGas = true; step(1); } save(std::string(nm) + "_1"); stick.id = 4; stick.x = gas; stick.y = 0; for (int i = 0; i < 26; i++) { btnGas = true; step(1); } stick = Stick(); save(std::string(nm) + "_2"); btnGas = false; SAVE.rocket = 0; lkDirty = true; driveReset(); }}); };
  drive(0, 0, "drive_hills", .9f); drive(1, 4, "drive_sand", -.9f);
  if (cmd == "fxcost") {   // cost of the effects alone: one frozen frame drawn with and without them, best of many (steady even on a busy computer)
    struct B { const char* nm; int map; int k; }; const B b[] = {{"calm", 0, 0}, {"1 blast", 0, 1}, {"4 blasts", 0, 2}, {"sea blast", 8, 1}, {"night 4 blasts", 3, 2}, {"snow", 2, 0}};
    auto best = [] { double m = 1e9; for (int i = 0; i < 9; i++) { glFinish(); auto t0 = std::chrono::steady_clock::now(); perf.lvl = LVL; perf.warm = 9; gameFrame(0); glFinish(); m = std::min(m, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); } return m; };
    for (const B& q : b) { if (!only.empty() && std::string(q.nm) != only) continue; launch(q.map, hi(0, 300, 90, 170), V3(0, -.08f, -1), 1);
      for (int f = 0; f < 40; f++) { if ((q.k == 1 && f == 15) || (q.k == 2 && f % 9 == 0)) explode(ahead(60 + (f % 24) * 1.5f, (f % 36) - 18.f, 0), 2.6f); step(1); }
      const double with = best(); SAVE.set.fx = 0; pFire.p.clear(); pSmoke.p.clear(); pGlow.p.clear(); pRing.p.clear(); const double wo = best(); SAVE.set.fx = 2;
      printf("%-15s frame %7.2f ms   effects %6.2f ms\n", q.nm, with, with - wo); }
    remove(sv.c_str()); return 0;
  }
  if (cmd == "bench") {
    struct B { const char* nm; int map; int k; }; const B b[] = {{"calm", 0, 0}, {"blasts", 0, 1}, {"laser", 0, 2}, {"sea blasts", 8, 1}, {"snow calm", 2, 0}, {"night blasts", 3, 1}};
    const std::string only = getenv("STEPS") ? getenv("STEPS") : "0245"; const int reps = getenv("REPS") ? atoi(getenv("REPS")) : 3;
    for (int l : {0, 2, 4, 5}) for (const B& q : b) { if (only.find((char)(48 + l)) == std::string::npos) continue; LVL = l; double best = 1e9; size_t np = 0; for (int r = 0; r < reps; r++) { launch(q.map, hi(0, 300, 90, 170), V3(0, -.08f, -1), 1); V3 a = ahead(1), bp = ahead(150, 0, 12); (void)a; if (q.k == 2) { S.level = 5; bossBegin(); each = [bp] { bs.p = bp; bs.v = V3(); bs.fwd = (shipPos - bp).norm(); bs.hp = bs.maxHp; if (bs.act != 6) { bs.act = 6; bs.actT = 0; for (int& c : bs.cnt) c = 0; } }; step(48); }
        glFinish(); double sum = 0; const int N = 40; for (int f = 0; f < N; f++) { if (q.k == 1 && f % 12 == 0) explode(ahead(70 + (f % 24) * 1.5f, (f % 36) - 18.f, 0), 2.6f); auto t0 = std::chrono::steady_clock::now(); step(1); glFinish(); sum += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); np = std::max(np, pFire.p.size() + pSmoke.p.size() + pGlow.p.size()); } best = std::min(best, sum / N); each = nullptr; bossReset(); }
      printf("step %d  %-13s %7.2f ms   particles %d\n", l, q.nm, best, (int)np); }
    remove(sv.c_str()); return 0;
  }
  for (auto& q : sc) { if (!only.empty() && std::string(q.name).find(only) == std::string::npos) continue; q.run(); GLenum e = glGetError(); if (e) { printf("%s: gl error %x\n", q.name, e); fails++; } }
  remove(sv.c_str()); printf("FAILS %d\n", fails); return fails ? 1 : 0;
}
