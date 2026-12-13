// ---- HUD, menu, hangar, settings, touch input (chunky Breaker Run style)
static float U = 4;   // 1% of screen height in pixels
struct Rect { float x, y, w, h; };
static bool inRect(const Rect& r, float x, float y) { return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h; }
static const uint32_t C_INK = 0x0a0b0d, C_CONC = 0x2a2d31, C_SLAB = 0x4b5056, C_HAZE = 0x9aa0a6, C_ROCKET = 0xe23b2e, C_AMBER = 0xffb21e, C_HUD = 0xe9ecef;
static int boostId = -1, leverId = -1; static bool settingsFromPlay = false; static float touchFlash = 0;

static void chunkBox(Rect r, uint32_t fill, float fa, uint32_t border, float ba, bool shadow = true) {
  float b = std::max(2.f, U * .4f);
  if (shadow) fillRect(r.x + b, r.y + b, r.w, r.h, rgba(0, .8f));
  fillRect(r.x, r.y, r.w, r.h, rgba(border, ba)); fillRect(r.x + b, r.y + b, r.w - 2 * b, r.h - 2 * b, rgba(fill, fa));
}
static void drawBtn(Rect r, const char* label, uint32_t fill, bool dim = false, float px = 0) {
  if (px <= 0) px = U * 2.6f;
  chunkBox(r, fill, dim ? .4f : .95f, dim ? C_SLAB : C_HUD, dim ? .5f : .9f);
  drawText(label, r.x + r.w / 2, r.y + (r.h - px) / 2, px, rgba(dim ? C_HAZE : 0xffffff, 1), 1);
}
static std::vector<std::string> wrapText(const std::string& s, float maxW, float px) {
  std::vector<std::string> out; std::string line, word; size_t i = 0;
  auto push = [&]() { if (!word.empty()) { std::string t = line.empty() ? word : line + " " + word; if (textW(t.c_str(), px) > maxW && !line.empty()) { out.push_back(line); line = word; } else line = t; word.clear(); } };
  for (; i < s.size(); i++) { if (s[i] == ' ') push(); else word += s[i]; } push(); if (!line.empty()) out.push_back(line); return out;
}

// ---------- layout rects
static Rect rLaunch() { return {5 * U, 66 * U, 44 * U, 11 * U}; }
static Rect rHangar() { return {5 * U, 79 * U, 21 * U, 9 * U}; }
static Rect rSettingsB() { return {28 * U, 79 * U, 21 * U, 9 * U}; }
static Rect rMapPrev() { return {5 * U, 40 * U, 8 * U, 8 * U}; }
static Rect rMapNext() { return {41 * U, 40 * U, 8 * U, 8 * U}; }
static Rect rModePrev() { return {5 * U, 52 * U, 8 * U, 8 * U}; }
static Rect rModeNext() { return {41 * U, 52 * U, 8 * U, 8 * U}; }
static Rect rBoost() { return {SW - 25 * U, SH - 26 * U, 21 * U, 21 * U}; }
static Rect rDodge() { return {SW - 47 * U, SH - 17 * U, 17 * U, 17 * U - 4 * U + 4 * U}; }
static Rect rFire() { return {SW - 47 * U, SH - 38 * U, 17 * U, 17 * U}; }
static Rect rSpecial() { return {SW - 25 * U, SH - 50 * U, 17 * U, 17 * U}; }
static Rect rLever() { return {SW - 7.5f * U, 22 * U, 5 * U, 42 * U}; }
static Rect rLeverHit() { return {SW - 10 * U, 19 * U, 10 * U, 48 * U}; }
static Rect rGear() { return {SW - 11 * U, 10.5f * U, 8 * U, 6.5f * U}; }
static Rect rBack() { return {SW - 24 * U, 3 * U, 20 * U, 8 * U}; }
static Rect rSizeM() { return {4 * U, SH - 37 * U, 9 * U, 9 * U}; }
static Rect rSizeP() { return {26 * U, SH - 37 * U, 9 * U, 9 * U}; }
static Rect rBuy() { return {SW - 44 * U, SH - 38 * U, 40 * U, 10 * U}; }
static Rect rCard(int i) { float w = 14 * U, gap = 1.2f * U, tot = RK_N * w + (RK_N - 1) * gap, x0 = (SW - tot) / 2; return {x0 + i * (w + gap), SH - 24 * U, w, 21 * U}; }
static Rect rSetRow(int i) { int col = i / 6, row = i % 6; float w = (SW - 14 * U) / 2 - U; return {5 * U + col * (w + 2 * U), 17 * U + row * 11 * U, w, 9 * U}; }
static Rect rSetBack() { return {SW - 24 * U, SH - 13 * U, 20 * U, 9 * U}; }
static Rect rEnd() { return {5 * U, SH - 13 * U, 28 * U, 9 * U}; }
static Rect rRetry() { return {5 * U, 66 * U, 36 * U, 11 * U}; }
static Rect rToMenu() { return {5 * U, 79 * U, 36 * U, 9 * U}; }

// ---------- settings rows
struct Row { const char* name; int* val; int n; const char* const* labels; };
static const char* const L_PX[] = {"Auto", "1", "2", "3", "4", "5", "6", "7", "8"};
static const char* const L_FX[] = {"Off", "Low", "High"}; static const char* const L_ONOFF[] = {"Off", "On"};
static const char* const L_CTRL[] = {"Classic", "Sharp", "Drift", "Aim", "Free"}; static const char* const L_CAM[] = {"Chase", "Far", "Cockpit", "Top", "Orbit"};
static const char* const L_CULL[] = {"Off", "View", "Fine"};
static int sensIdx = 0;
static Row rows[11];
static void initRows() {
  Settings& s = SAVE.set; sensIdx = (s.sens - 50) / 10;
  rows[0] = {"PIXEL SIZE", &s.px, 9, L_PX}; rows[1] = {"EFFECTS", &s.fx, 3, L_FX}; rows[2] = {"WEATHER", &s.weather, 2, L_ONOFF}; rows[3] = {"SHAKE", &s.shake, 2, L_ONOFF};
  rows[4] = {"SOUND", &s.sound, 2, L_ONOFF}; rows[5] = {"SENSITIVITY", &sensIdx, 16, nullptr}; rows[6] = {"CONTROLS", &s.ctrl, 5, L_CTRL}; rows[7] = {"CAMERA", &s.cam, 5, L_CAM};
  rows[8] = {"DRAW DIST", &s.cull, 3, L_CULL}; rows[9] = {"FPS", &s.fps, 2, L_ONOFF}; rows[10] = {nullptr, nullptr, 0, nullptr};
}
static const int NROWS = 10;

// ---------- menu actions
static void setMap(int i) {
  SAVE.map = (i + MAPS_N) % MAPS_N; saveGame(); if (S.state == 2) { S.state = 0; shipVisible = false; } previewLevel();
}
static void setMode(int i) {   // the Endless (infinite map) mode is removed from the menu: skip it in either direction
  int d = i >= SAVE.mode ? 1 : -1; i = (i + MODES_N) % MODES_N; if (i == MD_ENDLESS) i = (i + d + MODES_N) % MODES_N; SAVE.mode = i; saveGame();
}
static void openHangar() {
  ensurePreview(); S.state = 3; S.hSel = SAVE.rocket; applyLookNow(S.hSel); shipPos = V3(0, 60, 0); shipScale = .95f; shipVisible = true; shipPitch = .12f; shipYaw = .75f; shipBodyRoll = 0;
}
static void closeHangar() { applyLookNow(SAVE.rocket); shipVisible = false; shipScale = SHIP_S; shipBodyRoll = 0; S.state = 0; ensurePreview(); }
static void openSettings() { settingsFromPlay = S.state == 1; if (settingsFromPlay) S.pause = true; stick = Stick(); btnBoost = false; initRows(); S.state = settingsFromPlay ? 1 : 4; if (!settingsFromPlay) S.pause = false; }
static bool settingsOpen = false;
static void toggleSettings(bool on) {
  if (on) { settingsFromPlay = S.state == 1; if (settingsFromPlay) S.pause = true; stick = Stick(); btnBoost = false; leverId = -1; initRows(); settingsOpen = true; if (!settingsFromPlay) S.state = 4; }
  else { settingsOpen = false; S.pause = false; saveGame(); if (S.state == 4) S.state = 0; }
}

// ---------- drawing
static const char* hudLabel(int mode, std::string& big, std::string& sl, std::string& tl, std::string& lb) {
  char b[48];
  switch (mode) {
    case MD_ENDLESS: big = padN(S.score, 6); sl = "SCORE"; tl = std::to_string(S.kills); lb = "KILLS"; return "";
    case MD_FREE: std::snprintf(b, 48, "%.2f KM", S.dist / 1000); big = b; sl = "DISTANCE"; tl = "FREE"; lb = "NO GOAL"; return "";
    case MD_HOUSES: big = padN(S.score, 6); sl = "SCORE"; tl = std::to_string((int)std::ceil(S.timeLeft)) + " S"; lb = std::to_string(S.kills) + " HOUSES"; return "";
    case MD_RACE: std::snprintf(b, 48, "%.1f S", S.raceT); big = b; sl = "TIME"; tl = std::to_string(S.ringI) + "/" + std::to_string(RACE_N); lb = "RINGS"; return "";
  }
  int alive = 0, tot = 0; for (Target* t : targets) { if (t->deco) continue; tot++; if (t->alive) alive++; }
  big = padN(S.score, 6); sl = "SCORE"; tl = std::to_string(tot - alive) + "/" + std::to_string(tot); lb = "SECTOR " + std::to_string(S.level); return "";
}
static void drawHud() {
  const Rocket& R = cur(); std::string big, sl, tl, lb; hudLabel(S.mode, big, sl, tl, lb);
  drawText(big.c_str(), 4 * U, 3 * U, 5 * U, rgba(C_HUD, 1)); drawText(sl.c_str(), 4 * U, 9 * U, 2.2f * U, rgba(C_AMBER, 1));
  // hull pips
  float pw = 3.2f * U, px0 = SW / 2 - (R.hull * (pw + U)) / 2; for (int i = 0; i < R.hull; i++) { Rect r{px0 + i * (pw + U), 3 * U, pw, pw}; chunkBox(r, i < S.hull ? C_ROCKET : C_CONC, i < S.hull ? 1.f : .5f, 0x000000, 1, false); }
  drawText(tl.c_str(), SW - 4 * U, 3 * U, 4.5f * U, rgba(C_HUD, 1), 2); drawText(lb.c_str(), SW - 4 * U, 8.5f * U, 2.2f * U, rgba(C_AMBER, 1), 2);
  if (S.comboT > 0 && S.combo > 1) drawText(("COMBO x" + std::to_string(S.combo)).c_str(), SW / 2, 9.5f * U, 3 * U, rgba(C_AMBER, 1), 1);
  char ro[96]; std::snprintf(ro, 96, "ALT %03d  SPD %03d", (int)std::lround(focusPos().y), (int)std::lround(ms.on ? ms.speed : vel.len())); drawText(ro, 4 * U, 13 * U, 2 * U, rgba(C_HAZE, 1));
  if (ms.on) {   // missile view: crosshair + fuel bar
    float cx = SW / 2.f, cy = SH / 2.f, a = 2 * U; fillRect(cx - a, cy - .15f * U, a * .8f, .3f * U, rgba(C_AMBER, 1)); fillRect(cx + a * .2f, cy - .15f * U, a * .8f, .3f * U, rgba(C_AMBER, 1)); fillRect(cx - .15f * U, cy - a, .3f * U, a * .8f, rgba(C_AMBER, 1)); fillRect(cx - .15f * U, cy + a * .2f, .3f * U, a * .8f, rgba(C_AMBER, 1));
    drawText("MISSILE", SW / 2.f, 15 * U, 2.4f * U, rgba(C_ROCKET, 1), 1); Rect fb{SW / 2.f - 12 * U, 19 * U, 24 * U, 1.6f * U}; chunkBox(fb, C_INK, .6f, C_HUD, .6f, false); fillRect(fb.x + .4f * U, fb.y + .4f * U, (fb.w - .8f * U) * clampf(ms.life / MSL_LIFE, 0, 1), fb.h - .8f * U, rgba(C_AMBER, 1)); }
  if (SAVE.set.fps) { std::snprintf(ro, 96, "%d FPS  %d DC", (int)S.fps, drawCalls); drawText(ro, 4 * U, 16.5f * U, 2 * U, rgba(C_HAZE, 1)); }
  { Rect g = rGear(); chunkBox(g, C_INK, .5f, C_HAZE, .6f); drawText("II", g.x + g.w / 2, g.y + g.h / 2 - U * 1.2f, 2.4f * U, rgba(C_HUD, 1), 1); }
  if (S.warn) drawText("LEAVING AREA - TURN BACK", SW / 2, 22 * U, 3 * U, rgba(C_ROCKET, 1), 1);
  // toast
  if (toastS.t > 0) { float a = clampf(toastS.t / .25f, 0, 1); float w = std::max(textW(toastS.a.c_str(), 3.4f * U), textW(toastS.b.c_str(), 2.2f * U)) + 6 * U; Rect r{SW / 2 - w / 2, 15 * U + 6 * U, w, 10 * U};
    chunkBox(r, C_INK, .75f * a, C_AMBER, .9f * a); drawText(toastS.a.c_str(), SW / 2, r.y + 1.8f * U, 3.4f * U, rgba(C_HUD, a), 1); if (!toastS.b.empty()) drawText(toastS.b.c_str(), SW / 2, r.y + 6.2f * U, 2.2f * U, rgba(C_AMBER, a), 1); }
  // buttons
  auto fillBtn = [&](Rect r, const char* lbl, float fill, uint32_t col, bool down) {
    chunkBox(r, C_INK, .6f, down ? C_AMBER : C_HUD, .85f); float hh = (r.h - 1.6f * U) * clampf(fill, 0, 1); fillRect(r.x + .8f * U, r.y + r.h - .8f * U - hh, r.w - 1.6f * U, hh, rgba(col, .6f));
    drawText(lbl, r.x + r.w / 2, r.y + (r.h - 2.8f * U) / 2, 2.8f * U, rgba(down ? C_AMBER : C_HUD, 1), 1); };
  fillBtn(rBoost(), ms.on ? "SPEED" : "BOOST", ms.on ? 1.f : S.energy, C_ROCKET, btnBoost); fillBtn(rDodge(), "ROLL", R.dcd > 0 ? 1 - S.dodgeCd / R.dcd : 1, C_ROCKET, S.dodgeCd > 0);
  { static char fb[16]; int am = ammoLeft(); if (ms.on) std::snprintf(fb, 16, "BOOM"); else if (am > 0) std::snprintf(fb, 16, "FIRE %d", am); else std::snprintf(fb, 16, "RELOAD");
    fillBtn(rFire(), fb, ms.on ? 1.f : am > 0 ? 1 - fireCd / .9f : 1 - reloadT / RELOAD_T, C_AMBER, ms.on || am == 0 || fireCd > 0); }
  if (R.special) fillBtn(rSpecial(), R.sname, R.cd > 0 ? 1 - S.spCd / R.cd : 1, C_AMBER, S.spCd > 0);
  if (SAVE.set.ctrl == 4) {   // throttle lever (free flight)
    Rect l = rLever(); chunkBox(l, C_INK, .6f, leverId >= 0 ? C_AMBER : C_HUD, .85f); float inner = l.h - 1.6f * U, hh = inner * S.throttle;
    fillRect(l.x + .8f * U, l.y + l.h - .8f * U - hh, l.w - 1.6f * U, hh, rgba(S.boostOn ? 0x2a7bff : C_ROCKET, .7f));
    float hy = l.y + l.h - .8f * U - inner * .5f; fillRect(l.x - U, hy - .15f * U, l.w + 2 * U, .3f * U, rgba(C_AMBER, .9f));   // hover mark
    float ky = l.y + l.h - .8f * U - hh; chunkBox({l.x - 1.2f * U, ky - 1.3f * U, l.w + 2.4f * U, 2.6f * U}, C_HUD, .95f, 0x000000, 1, false);
    drawText("THR", l.x + l.w / 2, l.y - 3.6f * U, 1.8f * U, rgba(C_HUD, 1), 1); char tb[16]; std::snprintf(tb, 16, "%d%%", (int)std::lround(S.throttle * 100)); drawText(tb, l.x + l.w / 2, l.y + l.h + 1.2f * U, 1.8f * U, rgba(C_AMBER, 1), 1);
    char vs[32]; std::snprintf(vs, 32, "VS %+d", (int)std::lround(vel.y)); drawText(vs, 4 * U, 19.5f * U, 2 * U, rgba(vel.y < -18 ? C_ROCKET : C_HAZE, 1));
  }
  // stick
  if (stick.id >= 0) { float R2 = 9 * U; chunkBox({stick.ox - R2, stick.oy - R2, 2 * R2, 2 * R2}, C_INK, .25f, C_HUD, .35f, false); float kx = stick.ox + stick.x * R2, ky = stick.oy + stick.y * R2; chunkBox({kx - 3 * U, ky - 3 * U, 6 * U, 6 * U}, C_HUD, .8f, 0x000000, 1, false); }
  // target marker
  Target* best = nullptr; float bd = 1e9f; V3 bpos;
  if (S.state == 1) {
    if (S.mode == MD_RACE) { if (S.ringI < (int)raceRings.size()) { bpos = raceRings[S.ringI].pos; bd = bpos.dist(focusPos()); best = (Target*)1; } }
    else if (S.mode != MD_FREE) for (Target* t : targets) { if (!t->alive || t->deco) continue; float d = t->center.dist(focusPos()); if (d < bd) { bd = d; best = t; bpos = t->center; } }
  }
  if (best) {
    bool behind; V3 n = projectPt(bpos, behind); float x = n.x, y = n.y;
    bool off = behind || std::fabs(x) > .9f || std::fabs(y) > .78f;
    if (off) { float m = std::max(std::max(std::fabs(x) / .9f, std::fabs(y) / .78f), 1e-4f); x /= m; y /= m; if (behind && std::fabs(x) < .05f && std::fabs(y) < .05f) x = .9f; }
    float px = (x * .5f + .5f) * SW, py = (-y * .5f + .5f) * SH, ang = off ? std::atan2(-y, x) : 0, s = 2.6f * U;
    if (!off) { for (int k = 0; k < 4; k++) { float dx = (k % 2 ? 1 : -1), dy = (k / 2 ? 1 : -1); fillRect(px + dx * s - (dx > 0 ? .5f * U : 0) - (dx < 0 ? 0 : 0), py + dy * s - .25f * U, .5f * U + 1, .5f * U, rgba(C_AMBER, 1)); } 
      fillRect(px - s, py - s, 1.6f * U, .4f * U, rgba(C_AMBER, 1)); fillRect(px + s - 1.6f * U, py - s, 1.6f * U, .4f * U, rgba(C_AMBER, 1)); fillRect(px - s, py + s - .4f * U, 1.6f * U, .4f * U, rgba(C_AMBER, 1)); fillRect(px + s - 1.6f * U, py + s - .4f * U, 1.6f * U, .4f * U, rgba(C_AMBER, 1)); }
    else { float c = std::cos(ang), sn = std::sin(ang); auto P = [&](float a, float b) { return V3(px + a * c - b * sn, py + a * sn + b * c, 0); }; fillQuad(P(2 * U, 0), P(-1.2f * U, -1.8f * U), P(-.2f * U, 0), P(-1.2f * U, 1.8f * U), rgba(C_AMBER, 1)); }
    char d[24]; std::snprintf(d, 24, "%d M", (int)std::lround(bd)); drawText(d, px, py + (off ? 3 * U : 3.4f * U), 2 * U, rgba(C_AMBER, 1), 1);
  }
}
static void drawMenu() {
  fillRect(0, 0, (float)SW, (float)SH, rgba(0x000000, 1));
  drawText("PIXEL ARCADE FLIGHT", 5 * U, 7 * U, 2.4f * U, rgba(C_AMBER, 1)); drawText("BREAKER", 5 * U, 13 * U, 8.5f * U, rgba(C_HUD, 1)); drawText("RUN", 5 * U, 23.5f * U, 8.5f * U, rgba(C_ROCKET, 1));
  const MapDef& M = MAPS[SAVE.map]; const ModeDef& D = MODES[SAVE.mode];
  drawBtn(rMapPrev(), "<", C_CONC); drawBtn(rMapNext(), ">", C_CONC); drawBtn(rModePrev(), "<", C_CONC); drawBtn(rModeNext(), ">", C_CONC);
  float cx = 27 * U; drawText(M.name, cx, 40.5f * U, 2.4f * U, rgba(C_HUD, 1), 1); drawText(M.sub, cx, 45.5f * U, 1.6f * U, rgba(C_AMBER, 1), 1);
  drawText(D.name, cx, 52.5f * U, 2.4f * U, rgba(C_HUD, 1), 1); drawText(D.sub, cx, 57.5f * U, 1.6f * U, rgba(C_AMBER, 1), 1);
  drawBtn(rLaunch(), "LAUNCH", C_ROCKET, false, 4 * U); drawBtn(rHangar(), "HANGAR", C_CONC); drawBtn(rSettingsB(), "SETTINGS", C_CONC);
  chunkBox({5 * U, 30 * U, 14 * U, 6 * U}, C_INK, .6f, C_AMBER, .9f, false); drawText((std::to_string(SAVE.coins) + " C").c_str(), 12 * U, 31.6f * U, 2.8f * U, rgba(C_AMBER, 1), 1);
  drawText((std::string("PLANE ") + cur().name).c_str(), 22 * U, 32 * U, 2 * U, rgba(C_HAZE, 1));
}
static void drawDead() {
  fillRect(0, 0, (float)SW, (float)SH, rgba(0x000000, 1));
  drawText(S.endKick.c_str(), 5 * U, 8 * U, 2.4f * U, rgba(C_AMBER, 1));
  std::string t = S.endTitle; size_t sp = t.find(' '); std::string a = sp == std::string::npos ? t : t.substr(0, sp), b = sp == std::string::npos ? "" : t.substr(sp + 1);
  drawText(a.c_str(), 5 * U, 14 * U, 6.5f * U, rgba(C_HUD, 1)); drawText(b.c_str(), 5 * U, 23 * U, 6.5f * U, rgba(C_ROCKET, 1));
  char buf[64]; float y = 35 * U, st = 3.6f * U; auto line = [&](const char* s) { drawText(s, 5 * U, y, 2.4f * U, rgba(C_HUD, 1)); y += st; };
  if (S.mode == MD_FREE) { std::snprintf(buf, 64, "DISTANCE %.2f KM", S.dist / 1000); line(buf); }
  else if (S.mode == MD_RACE) { float best = SAVE.raceBest[SAVE.map]; if (S.raceDone) std::snprintf(buf, 64, "TIME %.1f S", S.raceT); else std::snprintf(buf, 64, "TIME DNF"); line(buf);
    if (best > 0) std::snprintf(buf, 64, "BEST %.1f S", best); else std::snprintf(buf, 64, "BEST --"); line(buf); line(("RINGS " + std::to_string(S.ringI) + "/" + std::to_string(RACE_N)).c_str()); line(("COINS +" + std::to_string(S.runCoins)).c_str()); }
  else { int k = S.mode == MD_CAMPAIGN ? 0 : S.mode == MD_ENDLESS ? 1 : 2; line(("SCORE " + padN(S.score, 6)).c_str()); line(("BEST " + padN(SAVE.best[k], 6)).c_str());
    if (S.mode == MD_HOUSES) line(("HOUSES " + std::to_string(S.kills)).c_str()); else if (S.mode == MD_ENDLESS) line(("KILLS " + std::to_string(S.kills)).c_str()); line(("COINS +" + std::to_string(S.runCoins)).c_str()); }
  drawBtn(rRetry(), "RETRY", C_ROCKET, false, 4 * U); drawBtn(rToMenu(), "MENU", C_CONC);
}
static void drawPlaneIcon(float cx, float ty, float px, uint32_t body, uint32_t acc) {   // top view of the plane from rects, nose up
  fillRect(cx - .4f * px, ty, .8f * px, 1.5f * px, rgba(acc, 1)); fillRect(cx - .7f * px, ty + 1.5f * px, 1.4f * px, 6.5f * px, rgba(body, 1));
  fillRect(cx - .35f * px, ty + 2.4f * px, .7f * px, 1.6f * px, rgba(0x58b8ff, 1)); fillRect(cx - 4 * px, ty + 4 * px, 8 * px, 1.3f * px, rgba(body, 1));
  fillRect(cx - 4 * px, ty + 4 * px, px, 1.3f * px, rgba(acc, 1)); fillRect(cx + 3 * px, ty + 4 * px, px, 1.3f * px, rgba(acc, 1));
  fillRect(cx - 2 * px, ty + 7.2f * px, 4 * px, .9f * px, rgba(body, 1)); fillRect(cx - .25f * px, ty + 6.4f * px, .5f * px, 1.6f * px, rgba(acc, 1));
  fillRect(cx - .4f * px, ty + 8.2f * px, .8f * px, 1.4f * px, rgba(0xff9620, 1));
}
static void drawHangar() {
  fillRect(0, 0, (float)SW, (float)SH, rgba(0x000000, 1)); const Rocket& R = RK[S.hSel]; bool owned = SAVE.owned & (1u << S.hSel);
  drawText("HANGAR", 4 * U, 4 * U, 4.2f * U, rgba(C_HUD, 1)); drawText((std::to_string(SAVE.coins) + " C").c_str(), 4 * U, 11 * U, 2.8f * U, rgba(C_AMBER, 1));
  drawText(R.name, 4 * U, 19 * U, 4 * U, rgba(C_AMBER, 1));
  float y = 25.5f * U; for (auto& l : wrapText(R.perk, SW * .38f - 4 * U, 1.9f * U)) { drawText(l.c_str(), 4 * U, y, 1.9f * U, rgba(0xd3d7db, 1)); y += 2.8f * U; }
  y += 2 * U; const char* bn[3] = {"SPEED", "HANDLING", "HULL"};
  for (int i = 0; i < 3; i++) { drawText(bn[i], 4 * U, y, 1.8f * U, rgba(C_HAZE, 1)); for (int k = 0; k < 5; k++) fillRect(18 * U + k * 3.2f * U, y + .2f * U, 2.6f * U, 1.6f * U, rgba(k < R.st[i] ? C_AMBER : C_HUD, k < R.st[i] ? 1.f : .18f)); y += 3.6f * U; }
  drawBtn(rBack(), "BACK", C_CONC);
  { drawText("SIZE", 4 * U, SH - 41.5f * U, 1.8f * U, rgba(C_HAZE, 1)); drawBtn(rSizeM(), "-", C_CONC, SAVE.size <= 50); drawBtn(rSizeP(), "+", C_CONC, SAVE.size >= 200);
    drawText((std::to_string(SAVE.size) + "%").c_str(), 19.5f * U, SH - 34 * U, 2.6f * U, rgba(C_AMBER, 1), 1);
    float px = U * 1.5f * SAVE.size / 100.f, cx = SW * .64f, ty = SH * .46f - 5 * px; uint32_t body = RK[S.hSel].body, acc = RK[S.hSel].acc;   // size preview (same rocket icon, scaled)
    drawPlaneIcon(cx, ty, px, body, acc); }
  for (int i = 0; i < RK_N; i++) { Rect r = rCard(i); bool sel = i == S.hSel; chunkBox(r, sel ? 0x3c2800 : C_INK, sel ? .85f : .8f, sel ? C_AMBER : C_HUD, sel ? 1.f : .3f);
    // icon: little rocket from rects
    float cx = r.x + r.w / 2, ty = r.y + 2 * U, px = U * .55f; uint32_t body = RK[i].body, acc = RK[i].acc;
    drawPlaneIcon(cx, ty, px, body, acc);
    drawText(RK[i].name, cx, r.y + 12.5f * U, 1.7f * U, rgba(C_HUD, 1), 1);
    std::string sub = SAVE.rocket == i ? "EQUIPPED" : (SAVE.owned & (1u << i)) ? "OWNED" : std::to_string(RK[i].cost) + " C"; drawText(sub.c_str(), cx, r.y + 16 * U, 1.5f * U, rgba(C_AMBER, 1), 1); }
  std::string lbl; bool dim = false; if (SAVE.rocket == S.hSel) { lbl = "EQUIPPED"; dim = true; } else if (owned) lbl = "EQUIP"; else { lbl = "BUY " + std::to_string(R.cost); dim = SAVE.coins < R.cost; }
  drawBtn(rBuy(), lbl.c_str(), C_ROCKET, dim);
}
static void drawSettings() {
  fillRect(0, 0, (float)SW, (float)SH, rgba(0x000000, settingsFromPlay ? .92f : 1.f));
  drawText("SETTINGS", 5 * U, 5 * U, 5 * U, rgba(C_HUD, 1));
  for (int i = 0; i < NROWS; i++) { Rect r = rSetRow(i); chunkBox(r, C_INK, .8f, C_HUD, .4f); drawText(rows[i].name, r.x + 2.5f * U, r.y + 3 * U, 2.3f * U, rgba(C_HAZE, 1));
    std::string v; if (i == 5) v = std::to_string(50 + sensIdx * 10) + "%"; else if (i == 0 && SAVE.set.px == 0) v = "AUTO (" + std::to_string(blockSize()) + ")"; else v = rows[i].labels[*rows[i].val];
    drawText(("< " + v + " >").c_str(), r.x + r.w - 2.5f * U, r.y + 3 * U, 2.3f * U, rgba(C_AMBER, 1), 2); }
  drawBtn(rSetBack(), "BACK", C_ROCKET); if (settingsFromPlay) drawBtn(rEnd(), "END RUN", C_CONC);
}
static void drawUI() {
  if (S.state == 1 && !settingsOpen) drawHud();
  else if (S.state == 0 && !settingsOpen) drawMenu();
  else if (S.state == 2 && !settingsOpen && S.deadT <= 0) drawDead();
  else if (S.state == 3) drawHangar();
  if (settingsOpen) drawSettings();
  if (flashA > .01f) fillRect(0, 0, (float)SW, (float)SH, rgba(flashCol, flashA));
  uiLayer();
}

// ---------- touch input
static int uiDownId = -1;
static void settingsTap(float x, float y) {
  if (inRect(rSetBack(), x, y)) { toggleSettings(false); return; }
  if (settingsFromPlay && inRect(rEnd(), x, y)) { toggleSettings(false); endRun("Run ended", "Run Over"); return; }
  for (int i = 0; i < NROWS; i++) { Rect r = rSetRow(i); if (!inRect(r, x, y)) continue; int d = x < r.x + r.w * .55f ? -1 : 1; int& v = *rows[i].val; v = (v + d + rows[i].n) % rows[i].n;
    if (i == 5) SAVE.set.sens = 50 + sensIdx * 10; if (i == 4) aMuted = !SAVE.set.sound; if (i == 0) resizeFbo(); lastCull = -1; distCull(); saveGame(); return; }
}
static void handleTouch(int action, int id, float x, float y) {
  if (settingsOpen) { if (action == 0) settingsTap(x, y); return; }
  if (S.state == 0) {
    if (action != 0) return;
    if (inRect(rLaunch(), x, y)) startRun(); else if (inRect(rHangar(), x, y)) openHangar(); else if (inRect(rSettingsB(), x, y)) toggleSettings(true);
    else if (inRect(rMapPrev(), x, y)) setMap(SAVE.map - 1); else if (inRect(rMapNext(), x, y)) setMap(SAVE.map + 1);
    else if (inRect(rModePrev(), x, y)) setMode(SAVE.mode - 1); else if (inRect(rModeNext(), x, y)) setMode(SAVE.mode + 1);
    return;
  }
  if (S.state == 2) { if (action != 0 || S.deadT > 0) return; if (inRect(rRetry(), x, y)) startRun(); else if (inRect(rToMenu(), x, y)) { S.state = 0; shipVisible = false; previewLevel(); } return; }
  if (S.state == 3) {
    if (action != 0) return;
    if (inRect(rBack(), x, y)) { closeHangar(); return; }
    for (int i = 0; i < RK_N; i++) if (inRect(rCard(i), x, y)) { S.hSel = i; applyLookNow(i); }
    if (inRect(rSizeM(), x, y)) { SAVE.size = std::max(50, SAVE.size - 10); saveGame(); return; }
    if (inRect(rSizeP(), x, y)) { SAVE.size = std::min(200, SAVE.size + 10); saveGame(); return; }
    if (inRect(rBuy(), x, y)) { const Rocket& R = RK[S.hSel]; if (!(SAVE.owned & (1u << S.hSel))) { if (SAVE.coins < R.cost) return; SAVE.coins -= R.cost; SAVE.owned |= 1u << S.hSel; } SAVE.rocket = S.hSel; saveGame(); }
    return;
  }
  if (S.state != 1 || S.pause) return;
  if (action == 0) {
    if (inRect(rGear(), x, y)) { toggleSettings(true); return; }
    if (SAVE.set.ctrl == 4 && inRect(rLeverHit(), x, y) && leverId < 0) { leverId = id; Rect l = rLever(); S.throttle = clampf(1 - (y - l.y) / l.h, 0, 1); return; }
    if (inRect(rBoost(), x, y)) { btnBoost = true; boostId = id; return; }
    if (inRect(rFire(), x, y)) { fireMissile(); return; }
    if (inRect(rDodge(), x, y)) { dodge(); return; }
    if (cur().special && inRect(rSpecial(), x, y)) { special(); return; }
    if (SAVE.set.cam == 4 && x > SW * .5f && y < SH * .6f && orbId < 0) { orbId = id; orbX = x; orbY = y; return; }
    if (stick.id < 0 && x < SW * .55f) { stick.id = id; stick.ox = x; stick.oy = y; stick.x = stick.y = 0; }
  } else if (action == 1) {
    if (id == stick.id) { float dx = x - stick.ox, dy = y - stick.oy, R2 = 9 * U, len = std::max(1e-4f, std::hypot(dx, dy)), k = std::min(1.f, len / R2); stick.x = dx / len * k; stick.y = dy / len * k; }
    else if (id == leverId) { Rect l = rLever(); S.throttle = clampf(1 - (y - l.y) / l.h, 0, 1); }
    else if (id == orbId) { S.orbYaw -= (x - orbX) * .009f; S.orbPit = clampf(S.orbPit + (y - orbY) * .006f, -.25f, 1.3f); orbX = x; orbY = y; }
  } else {
    if (id == stick.id) stick = Stick(); if (id == boostId) { btnBoost = false; boostId = -1; } if (id == orbId) orbId = -1; if (id == leverId) leverId = -1;
  }
}
