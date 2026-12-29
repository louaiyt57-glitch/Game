// A fight between several copies of the game on one computer, each with a bot at the controls, talking over real UDP sockets.
// build: g++ -std=c++17 -O1 -w -o sim_net tools/sim_net.cpp -lEGL -lGLESv2 -lpthread     run with EGL_PLATFORM=surfaceless, one process per player:
//   sim_net host NAME SECONDS PLAYERS     waits for PLAYERS seats, starts, prints the table at the end
//   sim_net join NAME SECONDS             searches, joins the first match found, fights
//   sim_net fuzz X COUNT                  throws broken packets at a host and at a client (build with -fsanitize=address,undefined)
// environment: LOSS=0.1 LAG=0.05 JIT=0.03 (each packet sent)  LAN=1 real interfaces instead of this machine only  NOCALL=1 broadcasts never arrive  TWIN=ifname the second socket  ADDR=1.2.3.4 join by address  MAP LIMIT ROCKET  SHOTS=dir pictures  QUITAT=s KILLAT=s SLEEPAT=s,for  ROUNDS=n  SEED
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
static int VW = 1200, VH = 540;
static void save(const std::string& n) { std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); FILE* f = fopen(n.c_str(), "wb"); if (!f) return; fprintf(f, "P6\n%d %d\n255\n", VW, VH); for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f); fclose(f); }
static void quietFrame(float dt) {   // gameFrame without the picture
  netTick(dt); dt = std::min(.05f, dt); S.t += dt; if (S.pause) return; if (S.state == 1) { throttleTick(dt); updatePlay(dt); updateClones(dt); } if (S.state == 1) updateCombat(dt); updateDelayed(dt); updateWreck(dt); S.shake = 0; hurtT = std::max(0.f, hurtT - dt); if (toastS.t > 0) toastS.t -= dt; if (S.state == 1) updateCamera(dt, 2); beams.clear(); flares.clear();
}
static float mean = 0; static int nMiss = 0, nZap = 0, nHurt = 0;
static void bot(float dt) {
  if (S.state != 1 || pvDead || pvOver) { btnGun = btnZap = false; stick.x = stick.y = 0; return; } if (ms.on) { stick.x = stick.y = 0; return; }
  const Enemy* b = nullptr; float bd = 1e9f; for (const Enemy& e : enemies) if (e.alive && e.p.dist(shipPos) < bd) { bd = e.p.dist(shipPos); b = &e; } V3 want = b ? (b->p + b->v * (bd / PB_SPD) - shipPos).norm() : V3(-shipPos.x, 0, -shipPos.z).norm();
  if (b && bd < 60) want = (want * -1.f + V3(0, .6f, 0)).norm(); for (float s : {40.f, 90.f, 150.f}) if (terrClear(shipPos, fwdV, s) < 35.f) want = (want + V3(0, 1.6f, 0)).norm(); if (shipPos.y > 420) want.y = std::min(want.y, -.1f); if (std::hypot(shipPos.x, shipPos.z) > 520) want = (want + V3(-shipPos.x, 0, -shipPos.z).norm() * 1.5f).norm();
  const float rx = want.dot(rgtV), uy = want.dot(upV), fz = want.dot(fwdV); stick.x = clampf(rx * 2.4f + (fz < 0 ? (rx < 0 ? -.8f : .8f) : 0), -.84f, .84f); stick.y = clampf(-uy * 2.6f, -1, 1); S.throttle = .85f; btnBoost = bd > 350;
  btnGun = b && bd < 420 && fz > .93f; const float r = frand(); if (b && bd < 300 && bd > 90 && fz > .97f && r < dt * .25f && ammoLeft()) { fireMissile(); nMiss++; } btnZap = b && fz > .9f && bd < 400 ? zapCharge < .6f : false; if (r > 1 - dt * .1f) special(); if (hurtT > .4f && frand() < dt) dodge();
}
static void table() { for (int i : pvRank()) printf("  %-12s kills %2d lost %2d%s\n", ST[i].name.c_str(), ST[i].kills, ST[i].deaths, ST[i].gone ? " (gone)" : ""); }
// Broken and hostile packets: real ones, kept as they were sent, with bytes changed, cut short, doubled or made up, thrown at a host and at a client in every phase.
static std::vector<std::vector<uint8_t>> kept; static bool fakeWifi(int, char* n, int cap) { const char* w = getenv("TWIN"); snprintf(n, cap, "%s", w); return true; }
static int fuzz(int rounds) {
  uint32_t rs = 7; auto R = [&](uint32_t n) { return mulberry(rs) % n; }; NAddr peer; peer.ip = htonl(0x7f000001); peer.port = htons(9); long n = 0;
  for (int side = 0; side < 2; side++) for (int k = 0; k < rounds; k++) {
    if (k % 4000 == 0) { if (pvConn) pvLeave(nullptr); if (side == 0) { pvStartHost(); pvPhase = PH_LOBBY; } else { pvStartSearch(); pvHostA = peer; pvConn = 2; } pvScr = 2; }
    WBuf w; const int type = 1 + R(9); netHead(w, type); if (type == PK_FIND) w.u32(R(99)); else if (type == PK_HERE) { w.u32(nNonce); w.u32(R(9)); w.str("ABC"); w.u8(R(12)); w.u8(2); w.u8(6); w.u8(R(5)); } else if (type == PK_HELLO) { w.u32(R(2) ? pvSes : 0); w.u32(77 + R(9)); Seat q; myLook(q); q.af = R(6); putLook(w, q); } else if (type == PK_WELCOME) { w.u32(pvSes ? pvSes : 5); w.u32(pvCid); w.u8(R(7)); } else if (type == PK_DENY) w.u8(R(40) ? 9999 & 0 : R(4));
    else if (type == PK_STATE) { w.u32(pvSes); w.u32(77 + R(9)); w.u8(pvRound); w.u8(R(2)); for (int i = 0; i < 8; i++) w.u16(pvCks[i]); w.u16(R(999)); w.u32(pvSeq - R(70)); Mot m; m.ms = k * 30; m.life = R(3); m.fl = R(16); m.aim = R(9); m.evType = R(4); m.p = V3(R(900), 100, 5); putMot(w, m); w.u8(3); for (int i = 0; i < 3; i++) { w.u16(R(65536)); w.u8(R(8)); w.u8(R(256)); } }
    else if (type == PK_SNAP) { w.u32(pvSes); w.u32(pvSeqIn + 1 + R(3)); w.u8(R(5)); w.u8(R(4)); w.u8(R(10)); w.u8(R(20)); w.u16(R(3000)); w.u16(R(65536)); w.u32(0); w.u8(R(256)); for (int i = 0; i < 8; i++) w.u8(R(7) ? R(6) : R(256)); w.u8(R(64) | 1 << std::max(0, pvMe)); const int msk = w.b[w.n - 1]; for (int i = 0; i < NP; i++) if (msk >> i & 1) { const int f = R(32); w.u8(f); w.u8(R(100)); w.u8(1 + R(90)); w.u8(R(20)); w.u8(R(20)); w.u8(1 + R(3)); w.u8(R(8)); w.u8(R(256)); w.u8(R(4)); if (f & 4) { Mot m; m.ms = k * 30; m.life = 1 + R(3); m.fl = R(16); m.aim = R(256); m.evId = R(9); m.evType = R(4); m.p = V3(R(900), 100, 5); putMot(w, m); } } }
    else if (type == PK_INFO) { w.u32(pvSes); const int m = R(64); w.u8(m); for (int i = 0; i < NP; i++) if (m >> i & 1) { Seat q; myLook(q); q.af = R(6); q.wing = R(9); putLook(w, q); } } else w.u32(pvSes);
    std::vector<uint8_t> b(w.b, w.b + w.n); const int how = R(4); if (how == 1) for (int i = 0, c = 1 + R(6); i < c; i++) b[R((uint32_t)b.size())] = (uint8_t)R(256); else if (how == 2) b.resize(R((uint32_t)b.size() + 1)); else if (how == 3 && !R(4)) for (size_t i = 4; i < b.size(); i++) b[i] = (uint8_t)R(256);
    if (type == PK_BYE && R(50)) continue; std::unique_ptr<uint8_t[]> x(new uint8_t[b.size() + 1]); std::memcpy(x.get(), b.data(), b.size()); std::unique_ptr<uint8_t[]> y(new uint8_t[std::max<size_t>(1, b.size())]); std::memcpy(y.get(), b.data(), b.size()); peer.port = htons(9 + (side ? 0 : R(3))); netPacket(peer, y.get(), (int)b.size()); n++;
    if (side == 0 && !R(3000) && pvPhase == PH_LOBBY) pvRoundStart(); if (pvConn == 0 || pvConn == 1) { if (side == 0) pvStartHost(); else { pvStartSearch(); pvHostA = peer; pvConn = 2; } } if (k % 40 == 0) { if (k % 10000 == 0) gameFrame(1 / 30.f); else quietFrame(1 / 30.f); }
    for (const Seat& q : ST) if (q.used && (q.af < 0 || q.af >= RK_N || q.kills > 255)) { puts("bad seat"); return 1; } if (!std::isfinite(shipPos.x + shipPos.y + vel.x)) { puts("bad position"); return 1; }
  }
  printf("fuzz: %ld packets, still flying\n", n); return 0;
}
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0); if (argc < 4) return 2; const bool host = !strcmp(argv[1], "host"); const std::string nm = argv[2]; const float secs = atof(argv[3]); const int want = argc > 4 ? atoi(argv[4]) : 2; auto ev = [](const char* k, float d) { return getenv(k) ? (float)atof(getenv(k)) : d; }; const char* shots = getenv("SHOTS"); if (!shots) { VW = 64; VH = 36; }
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API); EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE}; EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa); EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  const std::string sv = "/tmp/br_net_" + nm + "_" + std::to_string(getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(VW, VH); SAVE.pname = nm; SAVE.rocket = (int)ev("ROCKET", 0); SAVE.map = 2; gfxSeed = 1000 + (uint32_t)ev("SEED", getpid());
  dbgLoss = ev("LOSS", 0); dbgLag = ev("LAG", 0); dbgJit = ev("JIT", 0); dbgLocal = ev("LAN", 0) == 0; dbgNoCall = ev("NOCALL", 0) != 0; const int keepMap = SAVE.map;
  if (getenv("TWIN")) { GamePlatform g; g.bindWifi = fakeWifi; gameSetPlatform(g); }
  if (host) { if (!pvStartHost()) { puts("no socket"); return 1; } pvMap = (int)ev("MAP", 0); pvLimit = (int)ev("LIMIT", 10); pvScr = 2; } else { if (!pvStartSearch()) return 1; pvScr = 3; if (getenv("ADDR")) { NAddr a; a.port = htons(NET_PORT); parseIp(getenv("ADDR"), a.ip); pvJoin(a); } }
  if (!strcmp(argv[1], "fuzz")) return fuzz(atoi(argv[3]));
  const double t0 = netNow(); double last = t0, over = 0; int rounds = 0, shot = 0; float shotT = 0; bool shown = false; std::vector<float> jump, dly; float sleepAt = -1, sleepFor = 0; if (getenv("SLEEPAT")) sscanf(getenv("SLEEPAT"), "%f,%f", &sleepAt, &sleepFor); double fight0 = 0; V3 pv0[NP]; bool was[NP] = {}; std::vector<double> cost;
  while (netNow() - t0 < secs + 25) {
    const double t = netNow(); float dt = (float)(t - last); last = t; if (dt <= 0) dt = .001f;
    if (host && pvPhase == PH_LOBBY && pvCount(true) >= want) { printf("[%s] %d seats, start at %.1f s\n", nm.c_str(), pvCount(true), t - t0); if (shots) { gameFrame(.016f); save(std::string(shots) + "/" + nm + "_lobby.ppm"); } pvRoundStart(); }
    if (!host && pvConn == 1 && !pvFound.empty()) { printf("[%s] found %s after %.2f s\n", nm.c_str(), pvFound[0].name.c_str(), t - t0); if (shots) { gameFrame(.016f); save(std::string(shots) + "/" + nm + "_list.ppm"); } pvJoin(pvFound[0].a); }
    if (!host && shots && !shown && pvConn == 3 && pvPhase == PH_LOBBY && pvCount(false) > 1) { shown = true; gameFrame(.016f); save(std::string(shots) + "/" + nm + "_room.ppm"); }
    bot(std::min(.05f, dt)); shotT += dt; const bool pic = shots && pvOn && shotT > 3.f && shot < 6; const double c0 = netNow(); if (pic) { shotT = 0; gameFrame(dt); save(std::string(shots) + "/" + nm + "_" + std::to_string(shot++) + ".ppm"); } else quietFrame(dt); if (pvOn && !pic) cost.push_back(netNow() - c0);
    if (pvPhase == PH_PLAY && !fight0) fight0 = t; for (int i = 0; i < NP; i++) { const Seat& q = ST[i]; if (i == pvMe || !q.shown) { was[i] = false; continue; } if (was[i] && dt < .04f) jump.push_back((q.seenP - pv0[i] - q.seenV * dt).len()); pv0[i] = q.seenP; was[i] = true; dly.push_back(q.tr.delay); }
    if (pvPhase == PH_OVER && pvOver) { if (!over) { over = t; rounds++; printf("[%s] round %d over after %.1f s\n", nm.c_str(), pvRound, t - fight0); table(); if (shots) { pvOverT = 2; gameFrame(.016f); save(std::string(shots) + "/" + nm + "_end.ppm"); } } if (t - over > 2.5) { if (rounds >= (int)ev("ROUNDS", 1)) break; if (host) pvRoundStart(); } } else over = 0;
    const double ft = fight0 ? t - fight0 : -1; if (fight0 && ft > ev("QUITAT", 1e9)) { printf("[%s] leaves\n", nm.c_str()); pvLeave(nullptr); break; } if (fight0 && ft > ev("KILLAT", 1e9)) { printf("[%s] killed\n", nm.c_str()); _exit(0); } if (sleepAt >= 0 && fight0 && ft > sleepAt) { printf("[%s] away for %.0f s\n", nm.c_str(), sleepFor); if (getenv("GLLOST")) gameGlLost(); usleep((int)(sleepFor * 1e6)); if (getenv("GLLOST")) gameGlInit(VW, VH); sleepAt = -1; printf("[%s] back\n", nm.c_str()); }
    if (fight0 && ft > secs) { printf("[%s] stopped after %.0f s, round %d\n", nm.c_str(), secs, pvRound); table(); break; } if (fight0 && pvConn == 0) { printf("[%s] out: %s (map kept %d, screen %d, state %d)\n", nm.c_str(), pvNote.c_str(), SAVE.map == keepMap, pvScr, S.state); break; }
    const double used = netNow() - t; if (used < 1 / 60.0) usleep((int)((1 / 60.0 - used) * 1e6));
  }
  auto pc = [](std::vector<float>& v, float p) { if (v.empty()) return 0.f; std::sort(v.begin(), v.end()); return v[(size_t)((v.size() - 1) * p)]; }; std::sort(cost.begin(), cost.end()); const double T = netNow() - t0;
  printf("[%s] others' planes: step error median %.3f m, 99%% %.2f m, worst %.1f m; shown %.0f ms late; ping %d; sent %.0f packets/s %.1f KB/s; frame without picture median %.2f ms 99%% %.2f ms\n", nm.c_str(), pc(jump, .5f), pc(jump, .99f), pc(jump, 1.f), pc(dly, .5f) * 1000, pvMe >= 0 ? ST[pvMe].ping : 0, dbgSent / T, dbgBytes / T / 1024, cost.empty() ? 0 : cost[cost.size() / 2] * 1000, cost.empty() ? 0 : cost[cost.size() * 99 / 100] * 1000);
  remove(sv.c_str()); return 0;
}
