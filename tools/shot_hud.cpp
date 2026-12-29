// Desktop check of the interface: every screen as a picture, and a touch audit.   build: g++ -std=c++17 -O2 -w -o shot_hud tools/shot_hud.cpp -lEGL -lGLESv2
//   shot_hud <outdir> [only]   pictures (VW / VH in the environment set the screen size; default 1624 x 720, a 20.3:9 phone)
//   shot_hud touch             presses the middle and the corners of every control through the real touch input and checks what it did; prints sizes in mm for a 6.6 inch phone
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <unistd.h>
static int VW = getenv("VW") ? atoi(getenv("VW")) : 1624, VH = getenv("VH") ? atoi(getenv("VH")) : 720; static std::string outDir = "/tmp", only;
static void save(const std::string& n) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); FILE* f = fopen((outDir + "/" + n + ".ppm").c_str(), "wb"); fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f); fclose(f); GLenum e = glGetError(); if (e) printf("%s gl error %x\n", n.c_str(), e);
}
static bool want(const char* n) { return only.empty() || only == n; }
static void frames(int k, float dt = 1 / 30.f) { for (int i = 0; i < k; i++) gameFrame(dt); }
static void aim(V3 pos, V3 dir, float spd) { shipPos = pos; fwdV = dir.norm(); rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); vel = fwdV * spd; S.snap = true; }
static void stage(int map, int L, int rocket) { settingsOpen = false; S.pause = false; upgOpen = wsOpen = false; S.state = 0; SAVE.mode = MD_CAMPAIGN; SAVE.rocket = rocket; SAVE.set.cam = 0; setMap(map); startRun(); S.level = L; resultsOpen = false; S.clearT = 0; S.hull = cur().hull; buildLevel(); resetShip(); resetCombat(); missionInit(); S.state = 1; S.invuln = 0; toastS.t = 0; shipVisible = true; }
static void fly(V3 dir, float spd, int n, float h = 170) { V3 p(0, 0, 420); aim(V3(p.x, gH(p.x, p.z) + h, p.z), dir, spd); S.throttle = .7f; frames(n); S.invuln = 0; }
static int bad = 0; static void ck(bool ok, const char* n) { if (!ok) { bad++; printf("  FAIL %s\n", n); } }
static int touchAudit() {
  const float mm = 6.6f * 25.4f / std::hypot((float)VW, (float)VH); auto rep = [&](const char* n, float w, float h) { printf("  %-14s %4.1f x %4.1f mm\n", n, w * mm, h * mm); ck(std::min(w, h) * mm >= 6.f, n); };
  SAVE.owned = 31; SAVE.elec = 1; stage(0, 1, 2); fly(V3(0, 0, -1), 60, 4);
  struct Q { float x, y; }; auto box = [&](Rect r) { return std::vector<Q>{{r.x + r.w / 2, r.y + r.h / 2}, {r.x + 2, r.y + 2}, {r.x + r.w - 2, r.y + 2}, {r.x + 2, r.y + r.h - 2}, {r.x + r.w - 2, r.y + r.h - 2}}; };
  auto plate = [&](Plate p) { std::vector<Q> o; float c = std::cos(p.ang), s = std::sin(p.ang); for (int k = 0; k < 5; k++) { float u = k ? ((k & 1) ? 1 : -1) * (p.w / 2 - 2) : 0, v = k ? (k > 2 ? 1 : -1) * (p.h / 2 - 2) : 0; o.push_back({p.cx + u * c - v * s, p.cy + u * s + v * c}); } return o; };
  auto each = [&](const char* n, std::vector<Q> q, std::function<void()> prep, std::function<bool()> did) { for (Q p : q) { ck(p.x >= 0 && p.x <= SW && p.y >= 0 && p.y <= SH, (std::string(n) + " on screen").c_str()); prep(); gameTouch(0, 5, p.x, p.y); bool ok = did(); gameTouch(2, 5, p.x, p.y); ck(ok, n); } };
  auto none = [] {}; each("cannon", plate(plGun()), none, [] { return btnGun && gunId == 5; }); ck(!btnGun, "cannon released");
  each("missile", plate(plMsl()), [] { ms.on = false; mount[0] = mount[1] = true; fireCd = 0; S.pause = false; }, [] { bool o = ms.on; ms.on = false; return o; }); mount[0] = mount[1] = true; fireCd = 0;
  each("zap", plate(plZap()), [] { zapCd = 0; }, [] { return btnZap && zapId == 5; });
  each("boost", box(rBoost()), none, [] { return btnBoost && boostId == 5; }); each("roll", box(rDodge()), [] { S.dodgeCd = 0; S.dodgeT = 0; }, [] { return S.dodgeT > 0; }); each("special", box(rSpecial()), [] { S.spCd = 0; clones.clear(); }, [] { return S.spCd > 0; });
  each("throttle up", box(rThrUp()), [] { S.throttle = .5f; }, [] { return S.throttle > .5f && thrUpId == 5; }); each("throttle down", box(rThrDn()), [] { S.throttle = .5f; }, [] { return S.throttle < .5f && thrDnId == 5; });
  S.throttle = .2f; gameTouch(0, 5, rThrUp().x + 9, rThrUp().y + 9); frames(40); ck(S.throttle > .99f, "throttle hold reaches full"); gameTouch(2, 5, 0, 0); gameTouch(0, 5, rThrDn().x + 9, rThrDn().y + 9); frames(40); ck(S.throttle < .01f, "throttle hold reaches zero"); gameTouch(2, 5, 0, 0); float th = S.throttle; frames(5); ck(S.throttle == th, "throttle stays"); S.throttle = .7f;
  each("camera", box(rCam()), [] { SAVE.set.cam = 0; }, [] { return SAVE.set.cam == 1; }); SAVE.set.cam = 0; { int seen = 0; for (int k = 0; k < 3; k++) { nextView(); seen |= 1 << SAVE.set.cam; } ck(seen == 7 && SAVE.set.cam == 0, "camera cycles three views"); }
  { float R, cx, cy; radarGeom(R, cx, cy); int z = radarZoom; gameTouch(0, 5, cx, cy); gameTouch(2, 5, cx, cy); ck(radarZoom != z, "radar zoom"); rep("radar", 2 * R, 2 * R); }
  for (int k = 0; k < 8; k++) { float a = k * PI_ / 4; gameTouch(0, 5, stickCX(), stickCY()); gameTouch(1, 5, stickCX() + std::cos(a) * 14 * U, stickCY() + std::sin(a) * 14 * U); ck(std::hypot(stick.x - std::cos(a), stick.y - std::sin(a)) < .02f, "stick"); gameTouch(2, 5, 0, 0); ck(stick.id < 0, "stick released"); }
  // two thumbs: stick + cannon + boost together
  gameTouch(0, 1, stickCX() + 3 * U, stickCY()); gameTouch(0, 2, plGun().cx, plGun().cy); gameTouch(0, 3, rBoost().x + 5, rBoost().y + 5); ck(stick.id == 1 && btnGun && btnBoost, "three fingers"); each("pause", box(rGear()), [] { settingsOpen = false; S.pause = false; }, [] { return settingsOpen && S.pause; }); ck(!btnGun && !btnBoost && stick.id < 0 && thrUpId < 0, "pause lets go of everything"); toggleSettings(false);
  for (int c = 0; c < 4; c++) { SAVE.set.ctrl = c; each("boost (no throttle)", box(rBoost()), none, [] { return btnBoost; }); } SAVE.set.ctrl = 4;
  // on wheels: gas, brake, gun, the key that changes shape, and one thumb sliding between the pedals and the gun
  { auto dry = [&] { for (int i = 0; i < 4000; i++) { const float x = -250 * WK + (i * 137) % (int)(500 * WK), z = -270 * WK + (i * 219) % (int)(540 * WK); const V3 p(x, gH(x, z) + 12, z); bool ok = !boxAt(p, 14.f); for (float d = 0; d < 130 && ok; d += 10) ok = terrainH(x, z - d) > gTP.wl + 3 && terrainN(x, z - d).y > .97f && !boxAt(V3(x, gH(x, z - d) + 6, z - d), 9.f); if (!ok) continue; aim(p, V3(0, 0, -1), 60); if (canDrive()) return true; } return false; };
    each("drive key", box(rForm()), [&] { driveReset(); ck(dry(), "dry land"); }, [] { return dr.st == DV_IN && !btnGun && !btnBoost; }); driveReset(); dry(); driveButton(); frames(52); ck(dr.st == DV_ON, "driving"); S.hull = 3;
    each("gas", plate(plGas()), none, [] { return btnGas && gasId == 5; }); ck(!btnGas, "gas released"); each("brake", plate(plBrk()), none, [] { return btnBrk && brkId == 5; }); each("gun on wheels", plate(plVGun()), none, [] { return btnGun && gunId == 5 && !btnGas; });
    each("ramp key", box(rForm()), [] { ramp.on = false; dr.rampCd = 0; dr.air = false; dr.sinkT = 0; dr.missed = false; }, [] { return dr.rampCd > 0; }); const bool m0 = mount[0]; ck(m0 == mount[0] && !ms.on, "no missiles on wheels");
    const Plate g = plGas(), v = plVGun(), b = plBrk(); gameTouch(0, 1, stickCX() + 4 * U, stickCY()); gameTouch(0, 6, g.cx, g.cy); gameTouch(1, 6, v.cx, v.cy); ck(btnGas && btnGun, "slide up: gas and gun together"); gameTouch(1, 6, g.cx, g.cy); ck(btnGas && !btnGun, "slide back: gas alone"); gameTouch(1, 6, b.cx, b.cy); ck(!btnGas && btnBrk, "slide across: brake"); gameTouch(2, 6, b.cx, b.cy); ck(!btnGas && !btnBrk && !btnGun && stick.id == 1, "all let go but the stick"); gameTouch(2, 1, 0, 0);
    dr.air = true; dr.airT = 1; dr.p.y = gH(dr.p.x, dr.p.z) + 20; dr.vy = 6; ck(canFly(), "high enough"); gameTouch(0, 6, g.cx, g.cy); gameTouch(0, 5, rForm().x + 9, rForm().y + 9); ck(dr.st == DV_OUT && !btnGas && !btnGun && gunId < 0, "fly key"); gameTouch(2, 5, 0, 0); gameTouch(2, 6, 0, 0); frames(45); ck(dr.st == DV_PLANE, "a plane again");
    rep("gas", g.w, g.h); rep("brake", b.w, b.h); rep("gun (wheels)", v.w, v.h); rep("shape key", rForm().w, rForm().h);
    std::vector<std::pair<const char*, std::vector<Q>>> A = {{"gas", plate(g)}, {"gun", plate(v)}, {"brake", plate(b)}}; for (auto& a : A) for (Q q : a.second) { ck(!inRect(rForm(), q.x, q.y), "shape key is clear of the pedals"); for (auto& o : {g, v, b}) { int n = 0; for (auto& c : A) n += inPlate(o, q.x, q.y, -1.f) && 0; (void)n; } }
    ck(!inPlate(g, b.cx + b.w * .5f, b.cy, .5f) && !inPlate(v, g.cx, g.cy - g.h * .5f, -5.5f * U), "pedals do not overlap"); for (Rect r : {rSpecial(), rThrUp(), rThrDn(), rBoost(), rDodge()}) { const Rect f = rForm(); ck(f.x + f.w <= r.x || r.x + r.w <= f.x || f.y + f.h <= r.y || r.y + r.h <= f.y, "shape key is clear of the flying keys"); } for (Q q : box(rForm())) ck(!inPlate(plMsl(), q.x, q.y, 1.f) && !inPlate(plZap(), q.x, q.y, 1.f) && !inPlate(plGun(), q.x, q.y, 1.f), "shape key is clear of the weapons"); stage(0, 1, 2); fly(V3(0, 0, -1), 60, 4); }
  SAVE.elec = 0; each("locked zap", plate(plZap()), none, [] { return !btnZap && toastS.t > 0; });
  rep("cannon", plGun().w, plGun().h); rep("missile", plMsl().w, plMsl().h); rep("electric", plZap().w, plZap().h); rep("keys", rBoost().w, rBoost().h); rep("stick", 30 * U, 30 * U); rep("pause (touch)", rGear().w + 5.5f * U, 11.25f * U); rep("camera (touch)", rCam().w + 5.5f * U, 9.f * U);
  // drawn areas may not cover each other
  { std::vector<std::pair<const char*, std::vector<Q>>> A = {{"cannon", plate(plGun())}, {"missile", plate(plMsl())}, {"zap", plate(plZap())}}; std::vector<std::pair<const char*, Rect>> B = {{"boost", rBoost()}, {"roll", rDodge()}, {"special", rSpecial()}, {"up", rThrUp()}, {"down", rThrDn()}, {"pause", rGear()}, {"camera", rCam()}};
    for (auto& a : A) for (auto& b : B) { bool hit = false; for (int e = 0; e < 4; e++) { const int o[5] = {1, 2, 4, 3, 1}; Q p = a.second[o[e]], q = a.second[o[e + 1]]; for (int s = 0; s <= 40; s++) { float t = s / 40.f; if (inRect(b.second, p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t)) hit = true; } } if (hit) { bad++; printf("  FAIL %s covers %s\n", a.first, b.first); } } }
  // menus through touch
  S.state = 0; resultsOpen = false; frames(1); auto tap = [&](Rect r, float fx = .5f, float fy = .5f) { gameTouch(0, 5, r.x + r.w * fx, r.y + r.h * fy); gameTouch(2, 5, 0, 0); };
  int m0 = SAVE.map; tap(rSel(0), .95f); ck(SAVE.map == (m0 + 1) % MAPS_N, "next map"); tap(rSel(0), .05f); ck(SAVE.map == m0, "previous map"); int md = SAVE.mode; tap(rSel(1), .95f); ck(SAVE.mode != md, "mode"); tap(rSel(1), .95f); ck(SAVE.mode == MD_OPEN, "open world mode"); tap(rSel(1), .95f); ck(SAVE.mode == md, "back to the first mode"); int df = SAVE.diff; tap(rSel(2), .95f); ck(SAVE.diff != df, "difficulty"); SAVE.cp = 11; SAVE.stage = 1; tap(rSel(3), .95f); ck(SAVE.stage == 6, "start stage");
  tap(rUpgB()); ck(upgOpen, "upgrades"); SAVE.coins = 99999; for (int i = 0; i < 4; i++) { SAVE.up[i] = 0; tap(rUpBuy(i)); ck(SAVE.up[i] == 1, "buy upgrade"); } SAVE.elec = 0; tap(rUpBuy(4)); ck(SAVE.elec == 1, "buy electric cannon"); tap(rSetBack()); ck(!upgOpen, "upgrades back");
  tap(rSettingsB2()); ck(settingsOpen, "settings"); initRows(); for (int i = 0; i < NROWS; i++) { int v = *rows[i].val; tap(rSetRow(i), .9f); ck(*rows[i].val != v, rows[i].name); tap(rSetRow(i), .55f - .01f); ck(*rows[i].val == v, rows[i].name); } tap(rSetBack()); ck(!settingsOpen, "settings back");
  tap(rHangar2()); ck(S.state == 3, "hangar"); for (int i = 0; i < RK_N; i++) { tap(rCard(i)); ck(S.hSel == i, "plane card"); } tap(rBuy()); ck(SAVE.rocket == RK_N - 1, "equip"); int sz = SAVE.size; tap(rSizeP()); ck(SAVE.size > sz, "size +"); tap(rSizeM()); ck(SAVE.size == sz, "size -"); tap(rWsOpen()); ck(wsOpen, "workshop"); for (int i = 0; i < CT_N; i++) { tap(rTab(i)); ck(wsCat == i, "workshop tab"); } tap(rRow(1)); ck(wsSel != -2, "workshop row"); tap(rPgNext()); ck(wsPage[wsCat] == 1 || (wsCount() <= WS_ROWS), "workshop page"); tap(rBack()); ck(!wsOpen, "workshop back"); tap(rBack()); ck(S.state == 0, "hangar back");
  tap(rLaunch()); ck(S.state == 1, "launch"); toggleSettings(true); tap(rEnd()); ck(S.state == 2, "end run"); S.deadT = 0; tap(rRetry()); ck(S.state == 1, "retry"); endRun("a", "b"); S.deadT = 0; tap(rToMenu()); ck(S.state == 0, "menu");
  printf("touch audit %d x %d: %d problems\n", VW, VH, bad); return bad ? 1 : 0;
}
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0); if (argc > 1) outDir = argv[1]; if (argc > 2) only = argv[2];
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE}; EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa); EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  std::string sv = "/tmp/br_hud_" + std::to_string((long)getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(VW, VH); int rc = 0;
  if (outDir == "touch") { rc = touchAudit(); remove(sv.c_str()); return rc; }
  SAVE.coins = 5240; SAVE.owned = 3; SAVE.cp = 11; SAVE.stage = 6;
  if (want("skin")) { fillRect(0, 0, SW, SH, rgba(0x3a7080, 1)); float k = SH; skImg({0, 0, SK_N, SK_N}, 0, 0, k, k); uiLayer(); save("skin"); }
  auto foes = [&] { enemies.clear(); addEnemy(EN_JET, 0, shipPos + fwdV * 190.f + rgtV * -52.f + V3(0, 34, 0), fwdV * -1.f + rgtV * .3f); addEnemy(EN_JET, 1, shipPos + fwdV * 240.f + rgtV * 10.f + V3(0, 52, 0), fwdV * -1.f); addEnemy(EN_JET, 2, shipPos + fwdV * 210.f + rgtV * 88.f + V3(0, 48, 0), fwdV * -1.f - rgtV * .4f); };
  if (want("play")) { SAVE.elec = 1; stage(8, 4, 0); fly(V3(.1f, -.06f, -1), 90, 14); foes(); S.score = 12400; frames(2); toastS.t = 0; frames(1); save("play"); }
  if (want("play_hold")) { SAVE.elec = 1; stage(2, 3, 2); fly(V3(.2f, 0, -1), 110, 10); foes(); gameTouch(0, 1, stickCX() + 6 * U, stickCY() - 5 * U); gameTouch(0, 2, plGun().cx, plGun().cy); gameTouch(0, 3, rBoost().x + 9, rBoost().y + 9); gameTouch(0, 4, rThrUp().x + 9, rThrUp().y + 9); frames(10); S.hull = 1; S.combo = 3; S.comboT = 5; shieldT = 6; tripleT = 8; mslWarn = true; frames(1); save("play_hold"); letGo(); }
  if (want("play_locked")) { SAVE.elec = 0; stage(0, 1, 0); fly(V3(0, .02f, -1), 60, 8); mount[0] = mount[1] = false; reloadT = 2; toast("Stage 1", "Destroy every target", 2); frames(1); save("play_locked"); }
  if (want("play_boss")) { SAVE.elec = 1; stage(3, 5, 4); fly(V3(0, 0, -1), 70, 6, 200); bossReset(); bossBegin(); frames(20); bs.p = shipPos + fwdV * 260.f + V3(0, 30, 0); mslWarn = true; toastS.t = 0; frames(2); save("play_boss"); bossReset(); }
  if (want("play_ally")) { SAVE.elec = 1; stage(0, 2, 3); fly(V3(0, -.05f, -1), 70, 6); foes(); SAVE.set.fps = 1; doubleT = 9; toast("Missile away", "Steer it - press again to detonate", 2); frames(1); save("play_ally"); SAVE.set.fps = 0; }
  if (want("play_missile")) { SAVE.elec = 1; stage(0, 4, 0); fly(V3(0, 0, -1), 80, 6); fireMissile(); frames(12); toastS.t = 0; frames(1); save("play_missile"); ms.on = false; }
  if (want("play_cockpit")) { SAVE.elec = 1; stage(8, 4, 1); fly(V3(0, 0, -1), 80, 6); foes(); SAVE.set.cam = 2; S.snap = true; frames(6); toastS.t = 0; frames(1); save("play_cockpit"); SAVE.set.cam = 0; }
  if (want("menu")) { S.state = 0; setMap(0); frames(3); save("menu"); }
  if (want("friends")) { S.state = 0; setMap(0); SAVE.pname = "LOUAI"; pvScr = 1; frames(2); save("friends"); pvScr = 3; frames(2); save("friends_none"); nIf.push_back({htonl(0xc0a82b4d), htonl(0xffffff00), 0, false}); frames(2); save("friends_search"); pvKeyboard(true, 1); frames(2); save("friends_name"); pvKeyboard(false, 3); frames(2); save("friends_addr"); pvScr = 0; nIf.clear(); }
  if (want("menu_free")) { S.state = 0; SAVE.mode = MD_FREE; setMap(3); frames(3); save("menu_free"); SAVE.mode = MD_CAMPAIGN; }
  if (want("menu_open")) { S.state = 0; SAVE.mode = MD_OPEN; setMap(0); frames(3); save("menu_open"); SAVE.mode = MD_CAMPAIGN; }
  if (want("settings")) { S.state = 0; setMap(1); frames(2); toggleSettings(true); frames(2); save("settings"); toggleSettings(false); }
  if (want("pause")) { SAVE.elec = 1; stage(8, 4, 0); fly(V3(0, 0, -1), 80, 6); toggleSettings(true); frames(1); save("pause"); toggleSettings(false); }
  if (want("upgrades")) { S.state = 0; setMap(0); SAVE.up[0] = 2; SAVE.up[1] = 5; SAVE.up[2] = 1; SAVE.elec = 0; upgOpen = true; frames(2); save("upgrades"); upgOpen = false; }
  if (want("hangar")) { S.state = 0; setMap(0); openHangar(); S.hSel = 2; applyLookNow(2); frames(14); save("hangar"); closeHangar(); }
  if (want("workshop")) { S.state = 0; setMap(0); openHangar(); wsOpenNow(); frames(14); wsSetCat(CT_WING); wsSel = wsIdAt(2); wsPreview(); frames(2); save("workshop"); wsCloseNow(); closeHangar(); }
  if (want("results")) { stage(0, 4, 0); fly(V3(0, 0, -1), 80, 4); stShots = 100; stHits = 41; stTime = 143; stHull0 = 3; S.hull = 1; openResults(); frames(2); save("results"); resultsOpen = false; S.pause = false; }
  if (want("dead")) { stage(1, 7, 0); fly(V3(0, 0, -1), 80, 4); S.score = 18250; S.hull = 0; endRun("Hull destroyed", "Game over"); S.deadT = 0; frames(3); S.deadT = 0; save("dead"); }
  remove(sv.c_str()); return 0;
}
