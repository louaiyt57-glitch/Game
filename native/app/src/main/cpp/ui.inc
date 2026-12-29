// ---- HUD, menu, hangar, settings, touch input. The look (dark metal, cyan lines, angled plates) lives in skin.inc
static float U = 4;   // 1% of screen height in pixels
struct Rect { float x, y, w, h; };
static bool inRect(const Rect& r, float x, float y) { return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h; }
static Rect grow(Rect r, float m) { return {r.x - m, r.y - m, r.w + 2 * m, r.h + 2 * m}; }
#include "skin.inc"
static const uint32_t C_INK = 0x0a0b0d, C_HAZE = C_LABEL, C_AMBER = 0xffbe4a, C_HUD = 0xeef4f6, C_RED = 0xff5a44;
static int boostId = -1, thrUpId = -1, thrDnId = -1; static bool settingsFromPlay = false; static float touchFlash = 0;

static void inkText(const char* s, float x, float y, float px, uint32_t col);
static float stickCX() { return 20.f * U; } static float stickCY() { return SH - 19.5f * U; }
static void rRect(float x, float y, float w, float h, float rad, uint32_t c) {   // rounded rectangle from quads and corner fans
  rad = std::max(0.f, std::min(rad, std::min(w, h) * .5f)); if (w <= 0 || h <= 0) return;
  fillRect(x + rad, y, w - 2 * rad, h, c); fillRect(x, y + rad, rad, h - 2 * rad, c); fillRect(x + w - rad, y + rad, rad, h - 2 * rad, c);
  const float cx[4] = {x + rad, x + w - rad, x + w - rad, x + rad}, cy[4] = {y + rad, y + rad, y + h - rad, y + h - rad};
  for (int k = 0; k < 4; k++) { float a0 = PI_ + k * PI_ * .5f; for (int i = 0; i < 5; i++) { float u0 = a0 + i * PI_ * .1f, u1 = a0 + (i + 1) * PI_ * .1f;
    V3 C(cx[k], cy[k], 0), P0(cx[k] + std::cos(u0) * rad, cy[k] + std::sin(u0) * rad, 0), P1(cx[k] + std::cos(u1) * rad, cy[k] + std::sin(u1) * rad, 0); fillQuad(C, P0, P1, P1, c); } }
}
static uint32_t mixC(uint32_t a, uint32_t b, float t) { auto ch = [&](int s) { return (uint32_t)((((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t)) << s; }; return ch(16) | ch(8) | ch(0); }
// HUD text that stays readable over bright snow, sky or sand: a soft dark halo under heavy letters
static float heavyW(const char* s, float px) { return textW(s, px, F_HEAVY); }
static void hudText(const char* s, float x, float y, float px, uint32_t col, int align = 0, float a = 1.f) {
  float o = std::max(1.f, px * .06f); uint32_t h = rgba(0x03070a, .36f * a); for (int k = 0; k < 4; k++) drawText(s, x + ((k & 1) ? o : -o), y + ((k & 2) ? o : -o), px, h, align, false, F_HEAVY);
  drawText(s, x, y, px, rgba(col, a), align, false, F_HEAVY);
}
static float fitPx(const char* s, float px, float maxW, int face = F_TEXT) { float w = textW(s, px, face); return w > maxW ? px * maxW / w : px; }   // shrink a line that would leave its panel
static void btnLabel(const char* s, float cx, float cy, float px, uint32_t col) { drawText(s, cx, cy - px * .53f, px, rgba(col, 1), 1, true, F_HEAVY); }   // centred both ways
static void drawBtn(Rect r, const char* label, int kind, bool dim = false, float px = 0, int ic = -1) {
  if (px <= 0) px = U * 2.8f; metal(r.x, r.y, r.w, r.h, dim ? PN_OFF : kind); uint32_t c = dim ? 0x8b9aa3 : 0xffffff; float cy = r.y + r.h * .5f;
  if (ic < 0) { btnLabel(label, r.x + r.w * .5f, cy, px, c); return; }
  float is = px * 1.75f, w = is + px * .45f + heavyW(label, px), x = r.x + (r.w - w) * .5f; icon(ic, x + is * .5f, cy, is, rgba(c, 1)); drawText(label, x + is + px * .45f, cy - px * .53f, px, rgba(c, 1), 0, true, F_HEAVY);
}
static void coinsTag(float x, float y, float px, int align) {   // coin and amount on a black plate; align 0: x is the left end, 2: the right end
  std::string c = std::to_string(SAVE.coins); float w = heavyW(c.c_str(), px) + px * 3.6f, h = px * 1.9f; if (align == 2) x -= w; smokedBar(x, y, w, h, .82f); icon(IC_COIN, x + px * 1.45f, y + h * .5f, px * 1.6f, rgba(C_AMBER, 1)); drawText(c.c_str(), x + px * 2.5f, y + h * .5f - px * .53f, px, rgba(0xffffff, 1), 0, false, F_HEAVY);
}
static void screenTitle(const char* t) { smokedBar(-3 * U, 3.2f * U, heavyW(t, 4.4f * U) + 12.5f * U, 8.4f * U, .8f); drawText(t, 5 * U, 5.1f * U, 4.4f * U, rgba(0xffffff, 1), 0, true, F_HEAVY); fillRect(5 * U, 10.2f * U, heavyW(t, 4.4f * U), std::max(1.5f, .3f * U), rgba(C_CYAN, 1)); }
static void dimWorld(float a) { fillRect(0, 0, (float)SW, (float)SH, rgba(0x070d11, a)); }
static std::vector<std::string> wrapText(const std::string& s, float maxW, float px) {
  std::vector<std::string> out; std::string line, word; size_t i = 0;
  auto push = [&]() { if (!word.empty()) { std::string t = line.empty() ? word : line + " " + word; if (textW(t.c_str(), px) > maxW && !line.empty()) { out.push_back(line); line = word; } else line = t; word.clear(); } };
  for (; i < s.size(); i++) { if (s[i] == ' ') push(); else word += s[i]; } push(); if (!line.empty()) out.push_back(line); return out;
}

// ---------- layout rects
static Rect rLaunch() { return {5 * U, 56 * U, 46 * U, 12.6f * U}; } static Rect rFriends() { return {5 * U, 69.8f * U, 46 * U, 9.4f * U}; }
static Rect rHangar2() { return {5 * U, 81 * U, 14.4f * U, 14 * U}; } static Rect rUpgB() { return {20.8f * U, 81 * U, 14.4f * U, 14 * U}; } static Rect rSettingsB2() { return {36.6f * U, 81 * U, 14.4f * U, 14 * U}; }
static Rect rSel(int i) { return {60 * U, 11.f * U + i * 21.f * U, std::min(84.f * U, SW - 65.f * U), 14.f * U}; }   // the four selectors on the right: MAP, MODE, DIFFICULTY, STAGE
static Rect rUpRow(int i) { return {5 * U, 15 * U + i * 13.f * U, SW - 10 * U, 11.6f * U}; }
static bool upgOpen = false;
// ---- play screen: weapons are tilted plates stacked down the right edge, square keys to the left of the cannon
struct Plate { float cx, cy, w, h, ang; };   // centre, size, tilt
static bool inPlate(const Plate& p, float x, float y, float m) {   // the touch is turned back into the plate's own frame; the count above the plate belongs to it
  float c = std::cos(-p.ang), s = std::sin(-p.ang), dx = x - p.cx, dy = y - p.cy, u = dx * c - dy * s, v = dx * s + dy * c; return std::fabs(u) <= p.w * .5f + m && v >= -p.h * .5f - 5.f * U && v <= p.h * .5f + m; }
static Plate plMsl() { return {SW - 18.f * U, 31.8f * U, 25 * U, 13.5f * U, -.15f}; }
static Plate plZap() { return {SW - 17.f * U, 54.f * U, 25 * U, 13.f * U, -.03f}; }     // hold to charge the electric cannon, release to fire
static Plate plGun() { return {SW - 19.5f * U, 82.5f * U, 30 * U, 21.f * U, .12f}; }    // hold: auto-aimed cannon
static bool hasThrottle() { return SAVE.set.ctrl == 4; }   // the other control styles have no throttle: their keys move into its place
static Rect rKey(int col, int row) { return {SW - (51.5f + col * 14.4f) * U, (68.5f + row * 16.f) * U, 13.f * U, 12.f * U}; }   // col 0 next to the cannon
static Rect rThrUp() { return rKey(0, 0); } static Rect rThrDn() { return rKey(0, 1); }
static Rect rBoost() { return rKey(hasThrottle() ? 1 : 0, 0); }
static Rect rDodge() { return rKey(hasThrottle() ? 1 : 0, 1); }
static bool narrow() { return SW < 205.f * U; }   // 16:9 and squarer screens
static Rect rSpecial() { return narrow() ? rKey(hasThrottle() ? 2 : 1, 1) : rKey(0, -1); }
// ---- on wheels: gas where the cannon was, the gun above it, brake to the left; one key changes the plane into its vehicle and back
static Plate plGas() { return plGun(); }
static Plate plVGun() { return {SW - 17.5f * U, 54.f * U, 27 * U, 15.f * U, -.03f}; }
static Plate plBrk() { return {SW - 45.f * U, 83.5f * U, 14.5f * U, 19.f * U, .04f}; }
static Rect rForm() { return SW >= 221.f * U ? Rect{SW - 45.5f * U, 37.5f * U, 13.f * U, 12.f * U} : rKey(hasThrottle() ? 2 : 1, 0); }
static int gasId = -1, brkId = -1;
static Rect rGear() { return {SW - 12.5f * U, 3.f * U, 8.5f * U, 7.5f * U}; }
static Rect rCam() { return {SW - 12.5f * U, 12.f * U, 8.5f * U, 7.5f * U}; }
static Rect rWsOpen() { return {SW - 47 * U, 14 * U, 42 * U, 11 * U}; }
static Rect rBack() { return {SW - 25 * U, 3 * U, 20 * U, 9 * U}; }
static Rect rSizeM() { return {5 * U, 55.5f * U, 10 * U, 10 * U}; }
static Rect rSizeP() { return {28 * U, 55.5f * U, 10 * U, 10 * U}; }
static Rect rBuy() { return {SW - 47 * U, SH - 39 * U, 42 * U, 11 * U}; }
static Rect rCard(int i) { float w = 17.5f * U, gap = 1.4f * U, tot = RK_N * w + (RK_N - 1) * gap, x0 = (SW - tot) / 2; return {x0 + i * (w + gap), SH - 24 * U, w, 21 * U}; }
static Rect rSetRow(int i) { int col = i < 7 || i == 13 ? 0 : 1, row = i < 7 ? i : i == 13 ? 7 : i >= 14 ? i - 14 : i - 5; /* PERFORMANCE and FRAME RATE head the graphics column, FPS COUNTER ends the other */ float w = (SW - 14 * U) / 2 - U; return {5 * U + col * (w + 4 * U), 19 * U + row * 8.5f * U, w, 7.6f * U}; }
static Rect rSetBack() { return {SW - 33 * U, SH - 12.5f * U, 28 * U, 9.5f * U}; }
static Rect rEnd() { return {5 * U, SH - 12.5f * U, 28 * U, 9.5f * U}; }
static Rect rEndPanel() { return {SW * .5f - 40 * U, 13 * U, 80 * U, 74 * U}; }
static Rect rRetry() { Rect p = rEndPanel(); return {p.x + p.w - 39 * U, p.y + p.h - 16 * U, 35 * U, 12 * U}; }
static Rect rToMenu() { Rect p = rEndPanel(); return {p.x + 4 * U, p.y + p.h - 16 * U, 27 * U, 12 * U}; }

// ---------- settings rows
struct Row { const char* name; int* val; int n; const char* const* labels; };
static const char* const L_PX[] = {"Auto", "1", "2", "3", "4", "5", "6", "7", "8"};
static const char* const L_FX[] = {"Off", "Low", "High"}; static const char* const L_ONOFF[] = {"Off", "On"};
static const char* const L_CTRL[] = {"Classic", "Sharp", "Drift", "Aim", "Free"}; static const char* const L_CAM[] = {"Chase", "Far", "Cockpit", "Top", "Orbit"};
static const char* const L_CULL[] = {"Off", "View", "Fine"}; static const char* const L_SHADOW[] = {"Off", "Normal", "Sharp"}; static const char* const L_FOG[] = {"Off", "Light", "Thick"};
static const char* const L_RATE[] = {"60", "Max"};
static int sensIdx = 0;
static Row rows[16];
static void initRows() {
  Settings& s = SAVE.set; sensIdx = (s.sens - 50) / 10;
  rows[0] = {"CONTROLS", &s.ctrl, 5, L_CTRL}; rows[1] = {"SENSITIVITY", &sensIdx, 16, nullptr}; rows[2] = {"CAMERA", &s.cam, 5, L_CAM}; rows[3] = {"SOUND", &s.sound, 2, L_ONOFF};
  rows[4] = {"MUSIC", &s.music, 2, L_ONOFF}; rows[5] = {"SHAKE", &s.shake, 2, L_ONOFF}; rows[6] = {"RADAR", &s.radar, 2, L_ONOFF};
  rows[14] = {"PERFORMANCE", &s.lite, 2, L_ONOFF}; rows[15] = {"FRAME RATE", &s.rate, 2, L_RATE}; rows[7] = {"PIXEL SIZE", &s.px, 9, L_PX}; rows[8] = {"EFFECTS", &s.fx, 3, L_FX}; rows[9] = {"WEATHER", &s.weather, 2, L_ONOFF}; rows[10] = {"DRAW DIST", &s.cull, 3, L_CULL};
  rows[11] = {"SHADOWS", &s.shadow, 3, L_SHADOW}; rows[12] = {"FAR FOG", &s.fog, 3, L_FOG}; rows[13] = {"FPS COUNTER", &s.fps, 2, L_ONOFF};
}
static const int NROWS = 16;

// ---------- menu actions
static void setMap(int i) {
  SAVE.map = mapStep(i, 0); saveGame(); if (S.state == 2) { S.state = 0; shipVisible = false; } previewLevel();
}
static void setStage(int d) {   // pick any stage that starts right after a boss you have already beaten
  if (SAVE.mode != MD_CAMPAIGN) return; int n = (SAVE.cp - 1) / 5 + 1, i = ((SAVE.stage - 1) / 5 + d + n * 4) % n; SAVE.stage = i * 5 + 1; saveGame(); }
static void setMode(int d) { static const int M[3] = {MD_CAMPAIGN, MD_FREE, MD_OPEN}; int i = SAVE.mode == MD_OPEN ? 2 : SAVE.mode == MD_FREE ? 1 : 0; SAVE.mode = M[(i + (d < 0 ? 2 : 1)) % 3]; saveGame(); }   // three modes: Campaign (varied missions), Free flight over one map, Open world
static void setDiff(int d) { SAVE.diff = (d + 3) % 3; saveGame(); }
static void openHangar() {
  ensurePreview(); S.state = 3; S.hSel = SAVE.rocket; applyLookNow(S.hSel); shipPos = V3(0, 2000, 0); shipScale = .85f; shipVisible = true; shipPitch = .12f; shipYaw = .75f; shipBodyRoll = 0;
}
static void closeHangar() { applyLookNow(SAVE.rocket); shipVisible = false; shipScale = SHIP_S; shipBodyRoll = 0; S.state = 0; ensurePreview(); }
static const float STICK_R = 9.f;   // stick travel in U
static void letGo() { stick = Stick(); btnBoost = false; btnGun = false; btnZap = btnGas = btnBrk = false; gunId = boostId = thrUpId = thrDnId = zapId = gasId = brkId = -1; }   // forget every finger that was on the play screen
// throttle keys: hold to move it (full range in about a second); the setting stays where you let go
static void throttleTick(float dt) { if (S.state != 1 || S.pause || !hasThrottle()) return; if (thrUpId >= 0) S.throttle = std::min(1.f, S.throttle + dt * .9f); if (thrDnId >= 0) S.throttle = std::max(0.f, S.throttle - dt * .9f); }
static bool settingsOpen = false;
static void toggleSettings(bool on) {
  if (on) { settingsFromPlay = S.state == 1; if (settingsFromPlay) S.pause = !pvOn; letGo(); initRows(); settingsOpen = true; if (!settingsFromPlay) S.state = 4; }
  else { settingsOpen = false; S.pause = false; saveGame(); if (S.state == 4) S.state = 0; }
}

// ---------- drawing
static void owHud(std::string& tl, std::string& lb);   // openenv.inc
static const char* hudLabel0(int mode, std::string& big, std::string& sl, std::string& tl, std::string& lb) {
  char b[48];
  switch (mode) {
    case MD_PVP: { const int s = std::max(0, (int)std::ceil(pvTime)); big = std::to_string(pvMe >= 0 ? ST[pvMe].kills : 0) + "/" + std::to_string(pvLimit); sl = "KILLS"; std::snprintf(b, 48, "%d:%02d", s / 60, s % 60); tl = b; lb = "TIME"; return ""; }
    case MD_ENDLESS: big = padN(S.score, 6); sl = "SCORE"; tl = std::to_string(S.kills); lb = "KILLS"; return "";
    case MD_FREE: std::snprintf(b, 48, "%.2f KM", S.dist / 1000); big = b; sl = "DISTANCE"; if (owOn) { owHud(tl, lb); return ""; } tl = "FREE"; lb = "NO GOAL"; return "";
    case MD_HOUSES: big = padN(S.score, 6); sl = "SCORE"; tl = std::to_string((int)std::ceil(S.timeLeft)) + " S"; lb = std::to_string(S.kills) + " HOUSES"; return "";
    case MD_RACE: std::snprintf(b, 48, "%.1f S", S.raceT); big = b; sl = "TIME"; tl = std::to_string(S.ringI) + "/" + std::to_string(RACE_N); lb = "RINGS"; return "";
  }
  if (gMission != MS_STRIKE) { big = padN(S.score, 6); sl = "SCORE"; int left = (int)std::ceil(std::max(0.f, mTotal - mTime));
    if (gMission == MS_DEFEND) { tl = std::to_string(left) + " S"; lb = "DEFEND"; } else if (gMission == MS_ESCORT) { tl = std::to_string((int)(std::min(1.f, ally.t) * 100)) + "%"; lb = "ESCORT"; }
    else { tl = std::to_string(S.ringI) + "/" + std::to_string(raceRings.size()); lb = "RINGS " + std::to_string(left) + " S"; } return ""; }
  int alive = 0, tot = 0; for (Target* t : targets) { if (t->deco) continue; tot++; if (t->alive) alive++; }
  big = padN(S.score, 6); sl = "SCORE"; tl = std::to_string(tot - alive) + "/" + std::to_string(tot); lb = "TARGETS"; return "";
}
static const char* hudLabel(int mode, std::string& big, std::string& sl, std::string& tl, std::string& lb) {
  const char* r = hudLabel0(mode, big, sl, tl, lb);
  if (mode == MD_CAMPAIGN) sl = "SCORE   STAGE " + std::to_string(S.level) + (bossStage(S.level) ? " BOSS" : "");   // the stage number sits next to the score
  return r;
}
static void drawCombatHud(); static void drawRivalTag(const Enemy& e, float px, float py, float s); static void drawPvHud();
static float hudY = 12;   // running line of the blocks under the top bar, in U: ally, boss, hostiles, power-ups never cover each other
static void drawMissionHud() {   // health of the thing you are protecting
  if (S.state != 1 || S.mode != MD_CAMPAIGN || !ally.on || ally.done) return;
  const char* nm = ally.kind == 0 ? "BASE" : "TRANSPORT"; float w = 34 * U, x = SW / 2.f - w / 2 + 6 * U, y = hudY * U, f = clampf(ally.hp / ally.maxHp, 0.f, 1.f);
  hudText(nm, x - 1.5f * U, y + .1f * U, 2.3f * U, 0x8ff0c0, 2); smokedBar(x, y, w, 2.8f * U); Pt p[4] = {{x + 1.4f * U, y + .7f * U}, {x + 1.4f * U + (w - 2.8f * U) * f, y + .7f * U}, {x + .9f * U + (w - 2.8f * U) * f, y + 2.1f * U}, {x + .9f * U, y + 2.1f * U}};
  uint32_t c = rgba(f > .5f ? 0x3fe0a0 : f > .25f ? C_AMBER : C_RED, ally.flash > 0 ? .6f : 1.f); if (f > .01f) polyFill(p, 4, c, c, false); hudY += 4.4f;
}
#include "radar.inc"
static void drawFunHud();
// ---------- play-screen controls
static void key(Rect r, bool down, uint32_t edge = C_CYAN) {   // square smoked key, a touch narrower at the bottom
  const float s = .7f * U; Pt p[4] = {{r.x, r.y}, {r.x + r.w, r.y}, {r.x + r.w - s, r.y + r.h}, {r.x + s, r.y + r.h}}; smoked(p, 4, down ? .82f : .60f, edge, down ? 1.f : .5f); if (down) polyFill(p, 4, rgba(edge, .06f), rgba(edge, .30f));
}
static void keyBar(Rect r, float f, uint32_t c) { float x = r.x + 1.5f * U, w = r.w - 3 * U, y = r.y + r.h - 1.75f * U, h = .75f * U; fillRect(x, y, w, h, rgba(0x000000, .55f)); fillRect(x, y, w * clampf(f, 0, 1), h, rgba(c, 1)); }
static void keyBtn(Rect r, int ic, const char* lbl, float fill, uint32_t col, bool down, bool ready) {   // icon, name and how far it is charged
  key(r, down, col); icon(ic, r.x + r.w * .5f, r.y + 4.2f * U, 6.8f * U, rgba(ready ? 0xffffff : 0x9fb0b8, ready ? 1.f : .7f)); drawText(lbl, r.x + r.w * .5f, r.y + 7.5f * U, 2.1f * U, rgba(0xffffff, ready ? .95f : .7f), 1, false, F_HEAVY); keyBar(r, fill, col);
}
static void weaponPlate(const Plate& p, const SkR& pic, float pw, const std::string& count, bool down, bool ready, float level, uint32_t lc) {   // tilted plate, the weapon drawn on it, its count above the left corner
  UiTilt T(p.cx, p.cy, p.ang); const float x = p.cx - p.w * .5f, y = p.cy - p.h * .5f, k = 1.1f * U; Pt q[4] = {{x, y}, {x + p.w, y}, {x + p.w - k, y + p.h}, {x + k, y + p.h}};
  smoked(q, 4, down ? .80f : .58f, down ? 0xffffff : C_CYAN, down ? .95f : .55f); if (down) polyFill(q, 4, rgba(C_CYAN, .05f), rgba(C_CYAN, .28f));
  const float ph = pw * pic.h / pic.w, by = level >= 0 ? .6f * U : 0; skImg(pic, p.cx - pw * .5f, p.cy - ph * .5f - by, pw, ph, rgba(ready ? 0xffffff : 0x8a98a0, ready ? 1.f : .62f));
  if (level >= 0) { float bx = x + 2.2f * U, bw = p.w - 4.4f * U, yb = y + p.h - 1.55f * U; fillRect(bx, yb, bw, .8f * U, rgba(0x000000, .55f)); fillRect(bx, yb, bw * clampf(level, 0, 1), .8f * U, rgba(lc, 1)); }
  hudText(count.c_str(), x + .2f * U, y - 4.7f * U, 4.4f * U, ready ? 0xffffff : 0xffb0a0);
}
static void drawForm() {
  if (pvOn) return;   // DRIVE near the ground, then RAMP on the ground and FLY in a high jump
  const Rect r = rForm(); const float beat = .5f + .5f * std::sin(S.t * 9.f); const bool bike = !VSP[SAVE.rocket % RK_N].awd;
  if (dr.st == DV_PLANE || dr.st == DV_OUT) { const char* w; const bool ok = canDrive(&w); const float h = driveClear(); keyBtn(r, bike ? IC_BIKE : IC_CAR, "DRIVE", clampf(1 - (h - DV_MAXH) / 220.f, 0, 1), ok ? 0x5fe08a : C_CYAN, ok && beat > .75f, ok); return; }
  if (dr.st == DV_IN) { keyBtn(r, bike ? IC_BIKE : IC_CAR, "DRIVE", dr.t, 0x5fe08a, true, true); return; }
  if (dr.air) { const bool ok = canFly(); keyBtn(r, IC_JET, "FLY", clampf((dr.p.y - gH(dr.p.x, dr.p.z)) / DV_FLYH, 0, 1), ok ? 0x5fe08a : C_AMBER, ok && beat > .5f, ok); if (ok) hudText("FLY", r.x + r.w * .5f, r.y - 4.6f * U, 3.6f * U, 0x5fe08a, 1, .55f + .45f * beat); }
  else keyBtn(r, IC_RAMP, "RAMP", 1 - dr.rampCd / 4.f, 0xffc838, ramp.on && !ramp.used, dr.rampCd <= 0 && dr.sinkT <= 0);
}
static void drawPauseCamStick();
static void pedal(const Plate& p, const SkR& pic, float ph, const char* name, bool down, uint32_t col) {
  UiTilt T(p.cx, p.cy, p.ang); const float x = p.cx - p.w * .5f, y = p.cy - p.h * .5f, k = 1.1f * U; Pt q[4] = {{x, y}, {x + p.w, y}, {x + p.w - k, y + p.h}, {x + k, y + p.h}}; smoked(q, 4, down ? .80f : .58f, down ? 0xffffff : col, down ? .95f : .55f); if (down) polyFill(q, 4, rgba(col, .08f), rgba(col, .42f));
  const float s = down ? .93f : 1.f, h = ph * s, w = h * pic.w / pic.h; skImg(pic, p.cx - w * .5f, p.cy - h * .5f + (down ? .5f * U : 0), w, h, rgba(down ? 0xffffff : 0xe8eef0, 1)); hudText(name, x + .4f * U, y - 4.2f * U, 3.4f * U, 0xffffff);
}
static void drawDriveControls() {
  char b[24]; std::snprintf(b, 24, "%d%%", (int)std::lround((1 - gunHeat) * 100)); weaponPlate(plVGun(), SK_SHELL, 19.f * U, gunHot ? "OVERHEAT" : b, btnGun && !gunHot, !gunHot && dr.st == DV_ON, 1 - gunHeat, gunHot ? C_RED : gunHeat > .7f ? C_AMBER : C_CYAN);
  pedal(plGas(), SK_GAS, 18.6f * U, "GAS", btnGas, 0x5fe08a); pedal(plBrk(), SK_BRK, 11.8f * U, "BRAKE", btnBrk, 0xff7a5a); drawForm(); drawPauseCamStick();
}
static void drawDriveTags() {   // hidden or spotted, and the slide that is being counted
  if (!driving()) return; if (hostileMode() && dr.st == DV_ON) { const bool sp = dr.seenT > 0; const uint32_t c = sp ? 0xff6a50 : 0x5fe0a8; const float w = 24.f * U, h = 5.2f * U, x = SW * .5f - w * .5f, y = hudY * U; smokedBar(x, y, w, h, .8f); icon(sp ? IC_CAM : IC_HIDE, x + 4.4f * U, y + h * .5f, 4.6f * U, rgba(c, 1)); drawText(sp ? "SPOTTED" : "HIDDEN", x + 14.2f * U, y + h * .5f - 1.38f * U, 2.6f * U, rgba(c, 1), 1, false, F_HEAVY); hudY += 6.2f; }
  if (dr.driftT > .7f) { hudText(("DRIFT +" + std::to_string((int)(dr.driftP / 10) * 10)).c_str(), SW * .5f, hudY * U, 3.f * U, C_AMBER, 1); hudY += 4.2f; } else if (dr.air && dr.airT > .7f) { char b[24]; std::snprintf(b, 24, "AIR %.1f S", dr.airT); hudText(b, SW * .5f, hudY * U, 3.f * U, C_CYAN, 1); hudY += 4.2f; }
}
static void drawControls() {
  if (driving()) { drawDriveControls(); return; }
  const Rocket& R = cur(); char b[24]; const int am = ammoLeft();
  // missiles under the wings
  { float f = ms.on ? clampf(ms.life / MSL_LIFE, 0, 1) : am > 0 ? 1 - fireCd / .9f : 1 - reloadT / (RELOAD_T * look().mRel); std::snprintf(b, 24, "%02d", am); weaponPlate(plMsl(), SK_MSL, 21.f * U, ms.on ? "DETONATE" : am ? b : "RELOAD", ms.on, ms.on || am > 0, f, ms.on || am > 0 ? C_CYAN : C_AMBER); }
  // electric cannon: a locked plate until it is bought
  if (hasElec()) { float f = zapCd > 0 ? 1 - zapCd / .9f : btnZap ? zapCharge : 1.f; std::snprintf(b, 24, "%d%%", (int)std::lround(f * 100)); weaponPlate(plZap(), SK_ZAP, 21.f * U, btnZap || zapCd > 0 ? b : "ZAP", btnZap, zapCd <= 0, f, 0x6ac8ff); }
  else { Plate p = plZap(); weaponPlate(p, SK_ZAP, 21.f * U, "LOCKED", false, false, -1, 0); icon(IC_LOCK, p.cx, p.cy, 9.f * U, rgba(0xffffff, .92f)); }
  // cannon: the number is how much firing is left before it overheats
  std::snprintf(b, 24, "%d%%", (int)std::lround((1 - gunHeat) * 100)); weaponPlate(plGun(), SK_SHELL, 26.f * U, gunHot ? "OVERHEAT" : b, btnGun && !gunHot, !gunHot, 1 - gunHeat, gunHot ? C_RED : gunHeat > .7f ? C_AMBER : C_CYAN);
  // throttle keys with the setting between them (the notch is hover power)
  if (hasThrottle()) { Rect u = rThrUp(), d = rThrDn(); key(u, thrUpId >= 0); key(d, thrDnId >= 0); chevrons(u.x + u.w * .5f, u.y + u.h * .5f, 3.1f * U, 0, rgba(S.throttle >= .995f ? 0xffffff : 0x3fb8f0, 1)); chevrons(d.x + d.w * .5f, d.y + d.h * .5f, 3.1f * U, 1, rgba(S.throttle <= .005f ? 0xffffff : 0x3fb8f0, 1));
    float gy = u.y + u.h + 1.f * U; std::snprintf(b, 24, "%d%%", (int)std::lround(S.throttle * 100)); hudText(b, u.x + 5.4f * U, gy + .05f * U, 2.1f * U, 0xffffff, 2); float x = u.x + 6.1f * U, w = u.w - 6.6f * U; fillRect(x, gy + .5f * U, w, 1.1f * U, rgba(0x05090b, .75f)); fillRect(x, gy + .5f * U, w * S.throttle, 1.1f * U, rgba(C_CYAN, 1)); fillRect(x + w * .5f - .12f * U, gy + .1f * U, .24f * U, 1.9f * U, rgba(0xffffff, .85f)); }
  keyBtn(rBoost(), IC_BOOST, ms.on ? "SPEED" : "BOOST", ms.on ? 1.f : S.energy, 0xff9a3c, btnBoost, ms.on || S.energy > .05f);
  keyBtn(rDodge(), IC_ROLL, "ROLL", R.dcd > 0 ? 1 - S.dodgeCd / R.dcd : 1, C_CYAN, S.dodgeT > 0, S.dodgeCd <= 0);
  if (R.special) keyBtn(rSpecial(), R.special == SP_CLONE ? IC_CLONE : R.special == SP_WARP ? IC_WARP : IC_NOVA, R.sname, R.cd > 0 ? 1 - S.spCd / R.cd : 1, C_AMBER, false, S.spCd <= 0);
  drawForm(); drawPauseCamStick();
}
static void drawPauseCamStick() {
  // pause and camera
  { Rect g = rGear(), c = rCam(); for (Rect r : {g, c}) { Pt p[8]; float k = 1.3f * U; p[0] = {r.x + k, r.y}; p[1] = {r.x + r.w - k, r.y}; p[2] = {r.x + r.w, r.y + k}; p[3] = {r.x + r.w, r.y + r.h - k}; p[4] = {r.x + r.w - k, r.y + r.h}; p[5] = {r.x + k, r.y + r.h}; p[6] = {r.x, r.y + r.h - k}; p[7] = {r.x, r.y + k}; polyFill(p, 8, rgba(0x2a3338, .74f), rgba(0x12181c, .74f)); polyLine(p, 8, std::max(1.f, .16f * U), rgba(0xc6d6dc, .30f)); }
    float cx = g.x + g.w * .5f, cy = g.y + g.h * .5f; for (int s = -1; s <= 1; s += 2) rRect(cx + s * 1.25f * U - .75f * U, cy - 2.1f * U, 1.5f * U, 4.2f * U, .2f * U, rgba(0xffffff, 1)); icon(IC_CAM, c.x + c.w * .5f, c.y + c.h * .5f, 6.4f * U, rgba(0xffffff, 1)); }
  // stick: always in the same place, the four arrows show which way it goes
  { const float cx = stickCX(), cy = stickCY(), on = stick.id >= 0 ? 1.f : .86f, D = 30.f * U * (160.f / 156.f), K = 13.2f * U * (72.f / 68.f); skImg(SK_STICK, cx - D * .5f, cy - D * .5f, D, D, rgba(0xffffff, on)); float kx = cx + stick.x * STICK_R * U * .94f, ky = cy + stick.y * STICK_R * U * .94f; skImg(SK_KNOB, kx - K * .5f, ky - K * .5f, K, K, rgba(0xffffff, on)); }
}
// ---------- flight data: two thin arcs round the plane, a black tag rides each one
static void arcTag(bool left, float f, const std::string& num, const char* unit) {   // f 0..1 from the foot of the arc to its top
  const float R = 50.f * U, H = narrow() ? .35f : .44f, cx = SW * .5f, cy = SH * .5f, dir = left ? -1.f : 1.f; 
  const float a0 = left ? PI_ - H : -H, a1 = left ? PI_ + H : H; softArc(cx, cy, R, .95f * U, a0, a1, rgba(0x031016, .30f), .08f, 1.5f); softArc(cx, cy, R, .42f * U, a0, a1, rgba(C_CYAN, .95f), .08f);
  for (int i = 0; i <= 6; i++) { float a = (H * .86f) * (1 - i / 3.f), ca = std::cos(a), sa = std::sin(a), r0 = R - 1.7f * U, r1 = R - (i % 3 ? 3.4f : 4.4f) * U, w = .20f * U; Pt p[4] = {{cx + dir * ca * r1, cy + sa * r1 - w}, {cx + dir * ca * r0, cy + sa * r0 - w}, {cx + dir * ca * r0, cy + sa * r0 + w}, {cx + dir * ca * r1, cy + sa * r1 + w}}; if (left) { std::swap(p[0], p[1]); std::swap(p[2], p[3]); } polyFill(p, 4, rgba(0xffffff, .9f), rgba(0xffffff, .9f)); }
  const float a = (H * .86f) * (1 - 2 * clampf(f, 0, 1)), y = cy + std::sin(a) * R, tip = cx + dir * (std::cos(a) * R - .9f * U), h = 5.4f * U, px = 3.1f * U, tw = 3.6f * U; const std::string s = num + " " + unit; const float w = std::max(heavyW(s.c_str(), px), heavyW(left ? "0000 KPH" : "0000 M", px)) + 2.4f * U;
  auto X = [&](float d) { return tip - dir * d; }; Pt t[3] = {{X(0), y}, {X(tw), y - h * .5f}, {X(tw), y + h * .5f}}; if (left) std::swap(t[1], t[2]); if (left) { Pt q[3] = {{X(0), y}, {X(tw), y - h * .5f}, {X(tw), y + h * .5f}}; polyFill(q, 3, rgba(0x05090b, .85f), rgba(0x05090b, .85f)); polyLine(q, 3, .34f * U, rgba(C_CYAN, 1)); } else { Pt q[3] = {{X(tw), y - h * .5f}, {X(0), y}, {X(tw), y + h * .5f}}; polyFill(q, 3, rgba(0x05090b, .85f), rgba(0x05090b, .85f)); polyLine(q, 3, .34f * U, rgba(C_CYAN, 1)); }
  float bx = left ? X(tw) : X(tw + w); Pt b[4] = {{bx, y - h * .5f}, {bx + w, y - h * .5f}, {bx + w, y + h * .5f}, {bx, y + h * .5f}}; polyFill(b, 4, rgba(0x05090b, .82f), rgba(0x05090b, .82f)); polyLine(b, 4, .34f * U, rgba(C_CYAN, 1)); drawText(s.c_str(), bx + w * .5f, y - px * .53f, px, rgba(0xffffff, 1), 1, false, F_HEAVY);
}
static void drawFlightData() {
  if (driving()) { char b[24]; std::snprintf(b, 24, "%d", (int)std::lround(vel.len() * 3.6f)); arcTag(true, dr.hv.len() / (VSP[dr.kind].vmax * 1.15f), b, "KPH"); const bool rev = dr.hv.dot(hdF(dr.hd)) < -1.f; std::snprintf(b, 24, "%d", dr.gear); arcTag(false, dr.rpm, "GEAR", rev ? "R" : dr.kind == VK_FUTURE ? "E" : b); return; }
  const Rocket& R = cur(); const float sp = ms.on ? ms.speed : vel.len(), top = ms.on ? 180.f : R.boost * PL_SPD * upBoostK() * upSpeedK() * 1.5f; char b[24]; std::snprintf(b, 24, "%d", (int)std::lround(sp * 3.6f));   // the world is in metres: metres per second -> KPH
  arcTag(true, sp / std::max(1.f, top), b, "KPH"); float alt = std::max(0.f, focusPos().y); std::snprintf(b, 24, "%d", (int)std::lround(alt)); arcTag(false, alt / 620.f, b, "M");
  if (hasThrottle() && !ms.on && std::fabs(vel.y) > 6.f) { float x = SW * .5f + 53.f * U, y = SH * .5f + (vel.y > 0 ? -2.f : 2.f) * U; chevrons(x, y, 1.5f * U, vel.y > 0 ? 0 : 1, rgba(vel.y < -18 ? 0xff7a5a : C_CYAN, 1), std::fabs(vel.y) > 25.f ? 2 : 1); }   // climbing or sinking
}
static void drawTopBar() {   // one black strip, top centre: score and stage | hull | mission progress
  const Rocket& R = cur(); std::string big, sl, tl, lb; hudLabel0(S.mode, big, sl, tl, lb); const bool camp = S.mode == MD_CAMPAIGN, boss = camp && bossStage(S.level); const float y = 2.6f * U, h = 7.4f * U, pL = 2.f * U, pV = 3.5f * U, g = 1.f * U;
  std::string st = camp ? (boss ? "BOSS STAGE " : "STAGE ") + std::to_string(S.level) : sl; const float pip = 3.1f * U, wm = R.hull * (pip + .7f * U) - .7f * U + 5.f * U;
  const float wl = std::max(heavyW(big.c_str(), pV), textW(st.c_str(), pL)) + 5.4f * U, wr = std::max(heavyW(tl.c_str(), pV), textW(lb.c_str(), pL)) + 5.4f * U, cx = SW * .5f, xm = cx - wm * .5f;
  smokedBar(xm - g - wl + 2.f * U, y, wl, h); smokedBar(xm, y, wm, h); smokedBar(xm + wm + g - 2.f * U, y, wr, h);
  float lx = xm - g + 2.f * U - 2.9f * U, rx = xm + wm + g - 2.f * U + 3.1f * U; drawText(big.c_str(), lx, y + .7f * U, pV, rgba(0xffffff, 1), 2, false, F_HEAVY); drawText(st.c_str(), lx - .6f * U, y + 4.7f * U, pL, rgba(boss ? 0xff8a70 : camp ? C_AMBER : C_LABEL, 1), 2, false);
  drawText(tl.c_str(), rx, y + .7f * U, pV, rgba(0xffffff, 1), 0, false, F_HEAVY); drawText(lb.c_str(), rx - .6f * U, y + 4.7f * U, pL, rgba(C_LABEL, 1), 0, false);
  for (int i = 0; i < R.hull; i++) { float x = xm + 2.5f * U + i * (pip + .7f * U), k = .55f * U, yp = y + 1.f * U, hp = 3.2f * U; Pt p[4] = {{x + k, yp}, {x + pip, yp}, {x + pip - k, yp + hp}, {x, yp + hp}}; bool on = i < S.hull; uint32_t c = S.hull <= 1 ? C_RED : 0x5fe08a; polyFill(p, 4, on ? rgba(mixC(c, 0xffffff, .3f), 1) : rgba(0x3a464d, .8f), on ? rgba(c, 1) : rgba(0x2a343a, .8f)); if (i == S.hull - 1 && S.dmgAcc > .02f) fillRect(x + k, yp, pip - 2 * k, hp * clampf(S.dmgAcc, 0, 1), rgba(0x20292e, .85f)); }   // the last plate wears away with partial damage
  drawText("HULL", cx, y + 4.7f * U, pL, rgba(C_LABEL, 1), 1, false);
}
static void drawPowerTags() {   // running power-ups
  float tm[3] = {shieldT, tripleT, doubleT}; const int ty[3] = {PU_SHIELD, PU_TRIPLE, PU_DOUBLE}; const char* const nm[3] = {"SHIELD", "TRIPLE", "SCORE x2"}; int n = 0; for (float t : tm) if (t > 0) n++; if (!n) return; float w = 17.f * U, h = 4.2f * U, x = SW * .5f - (n * (w + U) - U) * .5f, y = hudY * U;
  for (int i = 0; i < 3; i++) { if (tm[i] <= 0) continue; if (!(tm[i] < 2.f && std::fmod(tm[i], .3f) < .12f)) { smokedBar(x, y, w, h, .8f); char b[24]; std::snprintf(b, 24, "%s  %d", nm[i], (int)std::ceil(tm[i])); drawText(b, x + w * .5f, y + h * .5f - 1.27f * U, 2.4f * U, rgba(mixC(PU_COL[ty[i]], 0xffffff, .25f), 1), 1, false, F_HEAVY); } x += w + U; } hudY += 5.4f;
}
static void drawWorldMarks() {   // brackets, arrows and distances that sit on things in the world
  // target marker
  Target* best = nullptr; float bd = 1e9f; V3 bpos;
  if (S.state == 1) {
    if (racing()) { if (S.ringI < (int)raceRings.size()) { bpos = raceRings[S.ringI].pos; bd = bpos.dist(focusPos()); best = (Target*)1; } }
    else if (S.mode == MD_CAMPAIGN && ally.on && ally.alive && !ally.done) { bpos = ally.p; bd = bpos.dist(focusPos()); best = (Target*)1; }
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
    char d[24]; std::snprintf(d, 24, "%d M", (int)std::lround(bd)); hudText(d, px, py + (off ? 3 * U : 3.4f * U), 2 * U, C_AMBER, 1);
  }
  drawCombatHud();
}
static void drawBossHud();
static void drawHud() {
  drawFunHud(); drawWorldMarks(); uiLayer(); hudY = 11.8f; char ro[96];
  drawFlightData(); drawTopBar(); drawRadar(); drawMissionHud(); drawBossHud(); drawPowerTags(); drawDriveTags(); drawPvHud();
  if (S.comboT > 0 && S.combo > 1) { hudText(("COMBO x" + std::to_string(S.combo)).c_str(), SW / 2, hudY * U, 3.f * U, C_AMBER, 1); hudY += 4.2f; }
  if (ms.on) {   // missile view: crosshair and what is left of its fuel
    float cx = SW / 2.f, cy = SH / 2.f, a = 2 * U; fillRect(cx - a, cy - .15f * U, a * .8f, .3f * U, rgba(C_CYAN, 1)); fillRect(cx + a * .2f, cy - .15f * U, a * .8f, .3f * U, rgba(C_CYAN, 1)); fillRect(cx - .15f * U, cy - a, .3f * U, a * .8f, rgba(C_CYAN, 1)); fillRect(cx - .15f * U, cy + a * .2f, .3f * U, a * .8f, rgba(C_CYAN, 1)); softArc(cx, cy, 5.5f * U, .3f * U, 0, 6.2832f, rgba(C_CYAN, .6f));
    float x = SW / 2.f - 10 * U, y = hudY * U; hudText("MISSILE", x - 1.2f * U, y, 2.4f * U, 0xffffff, 2); smokedBar(x, y, 26 * U, 2.8f * U); fillRect(x + 1.3f * U, y + .8f * U, 23.4f * U * clampf(ms.life / MSL_LIFE, 0, 1), 1.2f * U, rgba(C_AMBER, 1)); hudY += 4.4f; }
  if (S.warn) { hudText("LEAVING AREA - TURN BACK", SW / 2, hudY * U, 3.2f * U, 0xff7a5a, 1); hudY += 4.6f; }
  if (toastS.t > 0) { float a = clampf(toastS.t / .25f, 0, 1), w = std::max(heavyW(toastS.a.c_str(), 3.4f * U), textW(toastS.b.c_str(), 2.4f * U)) + 9 * U, h = toastS.b.empty() ? 6.2f * U : 9.6f * U, y = std::max(hudY, 17.f) * U;   // message
    smokedBar(SW / 2 - w / 2, y, w, h, .78f * a); drawText(toastS.a.c_str(), SW / 2, y + 1.2f * U, 3.4f * U, rgba(0xffffff, a), 1, false, F_HEAVY); if (!toastS.b.empty()) drawText(toastS.b.c_str(), SW / 2, y + 5.7f * U, 2.4f * U, rgba(C_AMBER, a), 1, false); }
  if (SAVE.set.fps) { static std::string gpu; static int ep = -1; if (ep != glEpoch) { ep = glEpoch; const char* g = (const char*)glGetString(0x1F01 /* GL_RENDERER */); gpu = g ? std::string(g).substr(0, 24) : ""; }   // one line that says it all in a screenshot: speed, slowest frame of the last second, quality step, picture size, screen, GPU
    std::snprintf(ro, 96, "%d FPS  %s  MAX %d MS  Q%d  %dx%d / %dx%d  %s", (int)std::lround(S.fps), scrNow > 1 ? (std::to_string((int)std::lround(scrNow)) + " HZ").c_str() : "", (int)fpsWorst, perf.lvl, fbW, fbH, SW, SH, gpu.c_str()); hudText(ro, SW * .5f, SH - 3.6f * U, 1.9f * U, C_LABEL, 1); }
  drawControls();
}

// ---------- combat HUD: cannon reticle, lock-on bracket with lead marker, enemy markers (edge arrows when off screen), incoming-missile warning
static void hudBracket(float px, float py, float s, float t, uint32_t col) {   // four corner brackets around (px,py), half-size s
  const float l = s * .6f;
  for (int k = 0; k < 4; k++) {
    float sx = (k & 1) ? 1.f : -1.f, sy = (k & 2) ? 1.f : -1.f, cx = px + sx * s, cy = py + sy * s;
    fillRect(sx > 0 ? cx - l : cx, sy > 0 ? cy - t : cy, l, t, col); fillRect(sx > 0 ? cx - t : cx, sy > 0 ? cy - l : cy, t, l, col);
  }
}
// screen position of a world point; false when it is outside the safe area, then px,py sit on the screen edge and ang points toward it
static bool hudPoint(V3 w, float& px, float& py, float& ang) {
  bool behind; V3 n = projectPt(w, behind); float x = n.x, y = n.y; bool off = behind || std::fabs(x) > .93f || std::fabs(y) > .84f;
  if (off) { if (behind && std::fabs(x) < .05f && std::fabs(y) < .05f) x = .9f; float m = std::max(std::max(std::fabs(x) / .9f, std::fabs(y) / .78f), 1e-4f); x /= m; y /= m; }
  px = (x * .5f + .5f) * SW; py = (-y * .5f + .5f) * SH; ang = std::atan2(-y, x); return !off;
}
static float hudRadius(V3 p, float r) {   // on-screen radius in pixels of a sphere around p
  bool b1, b2; V3 a = projectPt(p, b1), c = projectPt(p + camUp * r, b2); return std::fabs((c.y - a.y) * .5f * SH);
}
// hit marker and the red "hurt" edge (state lives in fun.inc)
static void inkText(const char* s, float x, float y, float px, uint32_t col) { drawText(s, x, y, px, rgba(col, 1), 1, true, F_HEAVY); }
static void drawFunHud() {
  if (cloudIn > .02f) fillRect(0, 0, (float)SW, (float)SH, rgba(0xf4f6ff, .78f * cloudIn));   // inside a cloud
  if (hurtT > 0 || S.hull <= 1) {   // red edge: flashes on a hit, pulses while the hull is nearly gone
    float a = std::max(hurtT * .9f, S.hull <= 1 ? .22f + .14f * std::sin(S.t * 7.f) : 0.f), b = 5.f * U;
    for (int k = 0; k < 5; k++) { float t = k / 5.f, w = b * (1 - t), al = a * (1 - t) * .55f; uint32_t c = rgba(0xff2a3a, al);
      fillRect(0, 0, (float)SW, w * .6f, c); fillRect(0, SH - w * .6f, (float)SW, w * .6f, c); fillRect(0, 0, w, (float)SH, c); fillRect(SW - w, 0, w, (float)SH, c); }
  }
  if (hitMarkT > 0) { float x, y, an; if (hudPoint(hitMarkP, x, y, an)) { float d = 1.6f * U, g = .7f * U; uint32_t c = rgba(0xffffff, hitMarkT / .14f);
    for (int i = 0; i < 4; i++) { float sx = (i & 1) ? 1.f : -1.f, sy = (i & 2) ? 1.f : -1.f; fillQuad(V3(x + sx * g, y + sy * g - 2, 0), V3(x + sx * (g + d), y + sy * (g + d) - 2, 0), V3(x + sx * (g + d), y + sy * (g + d) + 2, 0), V3(x + sx * g, y + sy * g + 2, 0), c); } } }
  for (const PowerUp& u : powerUps) { float x, y, an; if (!hudPoint(u.p, x, y, an)) continue; float d = u.p.dist(shipPos); if (d > 600.f) continue;   // tag over each capsule
    inkText(PU_TAG[u.type], x, y - clampf(hudRadius(u.p, 3.f), 1.f * U, 6.f * U) - 3.f * U, 2.4f * U, PU_COL[u.type]); }
}
static void hudArrow(float px, float py, float ang, uint32_t col) {
  float c = std::cos(ang), sn = std::sin(ang); auto P = [&](float a, float b) { return V3(px + a * c - b * sn, py + a * sn + b * c, 0); };
  fillQuad(P(1.9f * U, 0), P(-1.1f * U, -1.5f * U), P(-.3f * U, 0), P(-1.1f * U, 1.5f * U), col);
}
static void drawCombatHud() {
  if (S.state != 1) return;
  const uint32_t RED = 0xff3a2a; const float t = std::max(2.f, U * .32f);
  for (const Enemy& e : enemies) {   // hostile aircraft: red brackets, or an edge arrow when they are off screen
    if (!e.alive) continue; float px, py, ang; const bool rv = e.type == EN_PLAYER; const uint32_t ec = rv ? SEAT_COL[e.var] : RED;
    if (rv && hudPoint(e.p, px, py, ang)) drawRivalTag(e, px, py, clampf(hudRadius(e.p, e.R) * 1.35f, 1.6f * U, 7.f * U));
    if (hudPoint(e.p, px, py, ang)) hudBracket(px, py, clampf(hudRadius(e.p, e.R) * 1.35f, 1.6f * U, 7.f * U), t * .8f, rgba(ec, .85f)); else hudArrow(px, py, ang, rgba(ec, .85f));
  }
  for (const EMsl& m : emsls) {   // incoming missiles pulse amber
    if (m.life <= 0) continue; float px, py, ang, a = .5f + .5f * std::sin(S.t * 18.f);
    if (hudPoint(m.p, px, py, ang)) { float d = 1.5f * U; fillQuad(V3(px, py - d, 0), V3(px + d, py, 0), V3(px, py + d, 0), V3(px - d, py, 0), rgba(C_AMBER, .4f + .5f * a)); }
    else hudArrow(px, py, ang, rgba(C_AMBER, .5f + .5f * a));
  }
  if (!ms.on && !pvDead && (hostileMode() || pvOn || btnGun || lockOn)) {   // cannon reticle where the nose points
    float px, py, ang; if (hudPoint(shipPos + fwdV * 420.f, px, py, ang)) {
      uint32_t c = gunHot ? rgba(RED, .95f) : rgba(0xd8ffff, btnGun ? .95f : .6f); float g = 1.6f * U, l2 = 1.3f * U, w = std::max(1.5f, U * .22f);
      fillRect(px - g - l2, py - w * .5f, l2, w, c); fillRect(px + g, py - w * .5f, l2, w, c); fillRect(px - w * .5f, py - g - l2, w, l2, c); fillRect(px - w * .5f, py + g, w, l2, c); fillRect(px - w, py - w, w * 2, w * 2, c);
    }
  }
  if (lockOn && !ms.on) {   // locked target: bracket, lead marker, range
    float px, py, ang; if (hudPoint(lockPos, px, py, ang)) {
      float s = clampf(hudRadius(lockPos, 6.f) * 1.5f, 2.6f * U, 8.f * U); uint32_t c = rgba(RED, 1); hudBracket(px, py, s, t, c);
      float lx, ly, la; if (hudPoint(lockPos + lockVel * (lockDist / PB_SPD), lx, ly, la)) { float d = .8f * U; fillQuad(V3(lx, ly - d, 0), V3(lx + d, ly, 0), V3(lx, ly + d, 0), V3(lx - d, ly, 0), rgba(0xffe08a, 1)); }
      char d[24]; std::snprintf(d, 24, "%d M", (int)std::lround(lockDist)); hudText(d, px, py + s + .8f * U, 1.9f * U, RED, 1);
    }
  }
  if (mslWarn) {
    float a = (((int)std::floor(S.t * 5.f)) & 1) == 0 ? 1.f : .45f; hudText("MISSILE INBOUND", SW / 2.f, 34.f * U, 3.8f * U, 0xff5a48, 1, a);
    float e = 1.2f * U; fillRect(0, 0, e, (float)SH, rgba(RED, .35f * a)); fillRect(SW - e, 0, e, (float)SH, rgba(RED, .35f * a));
  }
}
static void drawBossHud() {   // boss: name, health bar with phase notches, armour pods, current ability; otherwise how many hostiles are left
  if (S.state != 1) return; const uint32_t RED = 0xff3a2a; const float t = std::max(2.f, U * .32f);
  if (bs.on) {
    const uint32_t bc = mixC(BOSSD[bs.id].col, 0xffffff, .2f); const float bw = 46.f * U, bx = SW / 2.f - bw / 2, y = hudY * U, by = y + 3.9f * U, bh = 2.8f * U, f = clampf(bs.hp / bs.maxHp, 0.f, 1.f); char b[48];
    drawText(bossName().c_str(), bx + .8f * U, y + .4f * U, 2.9f * U, rgba(bc, 1), 0, true, F_HEAVY); std::snprintf(b, 48, "%d M", (int)(bs.p - shipPos).len()); drawText(b, bx + bw - .4f * U, y + .8f * U, 2.3f * U, rgba(0xffffff, .95f), 2, true, F_HEAVY);
    smokedBar(bx, by, bw, bh, .85f); const float in = 1.4f * U, iw = bw - 2 * in; Pt p[4] = {{bx + in, by + .7f * U}, {bx + in + iw * f, by + .7f * U}, {bx + in + iw * f - .4f * U, by + bh - .7f * U}, {bx + in - .4f * U, by + bh - .7f * U}}; if (f > .01f) polyFill(p, 4, rgba(mixC(f < .34f ? RED : bc, 0xffffff, .25f), 1), rgba(f < .34f ? RED : bc, 1), false);
    for (float q : {.33f, .66f}) fillRect(bx + in + iw * q, by + .4f * U, t * .7f, bh - .8f * U, rgba(0xffffff, .85f));
    for (int k = 0; k < bs.nsub; k++) { float sf = bs.subMax > 0 ? clampf(bs.sub[k] / bs.subMax, 0.f, 1.f) : 0.f; fillRect(bx + 1.f * U + k * 2.7f * U, by + bh + .9f * U, 2.1f * U, 1.f * U, rgba(sf > 0 ? 0xffffff : 0x4a565d, sf > 0 ? .95f : .7f)); }
    if (!bs.dead) { std::snprintf(b, 48, "ABILITIES %d/6", std::min(6, bs.nAb + bs.phase)); drawText(b, bx + bw - .6f * U, by + bh + .5f * U, 1.9f * U, rgba(C_LABEL, 1), 2, true); if (bs.act >= 0) hudText(bsAbName(bs.id, bs.act), SW / 2.f, by + bh + .6f * U, 2.4f * U, bc, 1); }
    float px, py, ang; if (hudPoint(bs.p, px, py, ang)) hudBracket(px, py, clampf(hudRadius(bs.p, BOSSD[bs.id].R) * 1.2f, 3.f * U, 12.f * U), t, rgba(bc, .9f)); else hudArrow(px, py, ang, rgba(bc, .95f));
    hudY += 11.f;
  } else if (!pvOn) { int n = liveEnemies(); if (n > 0) { char b[24]; std::snprintf(b, 24, "HOSTILES  %d", n); float w = heavyW(b, 2.4f * U) + 5.f * U; smokedBar(SW / 2.f - w / 2, hudY * U, w, 4.1f * U, .72f); drawText(b, SW / 2.f, (hudY + .8f) * U, 2.4f * U, rgba(0xff8a78, 1), 1, false, F_HEAVY); hudY += 5.3f; } }
}
static const char* const L_DIFF[3] = {"EASY", "NORMAL", "HARD"}; static const char* const L_DIFFSUB[3] = {"Fewer enemies, gentler fire", "Balanced", "More enemies, harder hits, more coins"};
static std::string noDot(const char* s) { std::string o; for (const char* p = s; *p; p++) { if ((unsigned char)p[0] == 0xC2 && (unsigned char)p[1] == 0xB7) { o += "-"; p++; } else o += *p; } return o; }   // the pixel font has no middle dot
static float menuCloudLift(V3 p, V3 dir) {   // the cloud layer is always higher than the menu camera (see updateCamera)
  (void)p; (void)dir; return -1e9f;
}
static void drawPlaneIconAF(float cx, float cy, float w, int af) {   // top view rasterised from the real model (see planes.inc), kept in the atlas
  static int epoch = -1; static bool up[5]; if (epoch != glEpoch) { epoch = glEpoch; for (bool& b : up) b = false; }
  if (ICON_KEY[af] != lookKeyX(af, -1, -1)) { rasterIcon(af); up[af] = false; } const SkR R = {8 + af * (IC_W + 8), 820, IC_W, IC_H};
  if (!up[af]) { up[af] = true; std::vector<uint8_t> p(IC_W * IC_H * 4); for (int i = 0; i < IC_W * IC_H; i++) { uint32_t c = ICON[af][i / IC_W][i % IC_W]; uint32_t q = c; if (!(c >> 24)) { int n = 0, sr = 0, sg = 0, sb = 0; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int X = i % IC_W + dx, Y = i / IC_W + dy; if (X < 0 || Y < 0 || X >= IC_W || Y >= IC_H) continue; uint32_t v = ICON[af][Y][X]; if (v >> 24) { n++; sr += (v >> 16) & 255; sg += (v >> 8) & 255; sb += v & 255; } } if (n) q = (uint32_t)(sr / n) << 16 | (uint32_t)(sg / n) << 8 | (uint32_t)(sb / n) | (uint32_t)(n * 255 / 10) << 24; } p[i * 4] = (q >> 16) & 255; p[i * 4 + 1] = (q >> 8) & 255; p[i * 4 + 2] = q & 255; p[i * 4 + 3] = q >> 24; }
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tSkin); glTexSubImage2D(GL_TEXTURE_2D, 0, R.x, R.y, IC_W, IC_H, GL_RGBA, GL_UNSIGNED_BYTE, p.data()); glGenerateMipmap(GL_TEXTURE_2D); }
  const float h = w * IC_H / IC_W; skImg(R, cx - w * .5f, cy - h * .5f, w, h);
}
static void drawMenu() {
  { const uint32_t N = 0x070d11; float w = 74.f * U;   // the world shows through; a smooth shade behind the left column, a light wash over everything
    radarTriC(0, 0, rgba(N, .78f), w, 0, rgba(N, 0), w, (float)SH, rgba(N, 0)); radarTriC(0, 0, rgba(N, .78f), w, (float)SH, rgba(N, 0), 0, (float)SH, rgba(N, .78f)); fillRect(0, 0, (float)SW, (float)SH, rgba(N, .16f)); }
  drawText("BREAKER", 5 * U, 7 * U, 11.f * U, rgba(0xffffff, 1), 0, true, F_HEAVY); { float w = heavyW("BREAKER", 11.f * U), y = 20.4f * U; fillRect(5.4f * U, y, w - 1.4f * U, .45f * U, rgba(C_CYAN, 1)); drawText("RUN", 5 * U, 22.4f * U, 8.f * U, rgba(C_CYAN, 1), 0, true, F_HEAVY); chevrons(5 * U + heavyW("RUN", 8.f * U) + 6.f * U, 27.f * U, 3.2f * U, 3, rgba(C_CYAN, .85f), 3); drawText("SKY ACES", 5 * U + w - .8f * U, 24.4f * U, 2.4f * U, rgba(C_LABEL, 1), 2, true); }
  coinsTag(4.5f * U, 36.5f * U, 3.f * U, 0); metal(5 * U, 44.8f * U, 46 * U, 10.f * U, PN_SLAB, .9f); drawPlaneIconAF(11.6f * U, 49.8f * U, 9.f * U, SAVE.rocket); drawText("PLANE", 18.5f * U, 46.4f * U, 2.f * U, rgba(C_LABEL, 1)); drawText(cur().name, 18.5f * U, 49.3f * U, 3.4f * U, rgba(0xffffff, 1), 0, true, F_HEAVY);
  drawBtn(rLaunch(), "LAUNCH", PN_MAIN, false, 5.4f * U, IC_JET); drawBtn(rFriends(), "PLAY WITH FRIENDS", PN_DARK, false, 3.2f * U, IC_CLONE);
  { const Rect r[3] = {rHangar2(), rUpgB(), rSettingsB2()}; const char* n[3] = {"HANGAR", "UPGRADE", "SETTINGS"}; const int ic[3] = {IC_JET, IC_UP, IC_GEAR}; for (int i = 0; i < 3; i++) { metal(r[i].x, r[i].y, r[i].w, r[i].h); icon(ic[i], r[i].x + r[i].w * .5f, r[i].y + 5.2f * U, 7.f * U, rgba(C_CYAN, 1)); btnLabel(n[i], r[i].x + r[i].w * .5f, r[i].y + 11.2f * U, 2.5f * U, 0xffffff); } }
  const MapDef& M = MAPS[SAVE.map]; const ModeDef& D = MODES[SAVE.mode];
  bool camp = SAVE.mode == MD_CAMPAIGN; std::string stN = camp ? "Stage " + std::to_string(SAVE.stage) : std::string("-"), stS = !camp ? "Campaign only" : SAVE.cp == 1 ? "Beat the stage 5 boss to unlock more" : "Boss at stage " + std::to_string(SAVE.stage + 4) + " - tap arrows to change";
  const char* lab[4] = {"MAP", "MODE", "DIFFICULTY", "START"}; const bool open = SAVE.mode == MD_OPEN; const char* nm[4] = {open ? "All eight lands" : M.name, D.name, L_DIFF[SAVE.diff], stN.c_str()}; const char* sb[4] = {open ? "Mixed anew every time you enter" : M.sub, D.sub, L_DIFFSUB[SAVE.diff], stS.c_str()}; const bool live[4] = {!open, true, !open, camp && SAVE.cp > 5};
  for (int i = 0; i < 4; i++) { Rect r = rSel(i); const float k = r.h; drawText(lab[i], r.x + U, r.y - 3.6f * U, 2.5f * U, rgba(C_CYAN, 1), 0, true, F_HEAVY);
    metal(r.x + k + U, r.y, r.w - 2 * k - 2 * U, r.h, PN_SLAB); for (int s = 0; s < 2; s++) { Rect b = {s ? r.x + r.w - k : r.x, r.y, k, k}; metal(b.x, b.y, b.w, b.h, live[i] ? PN_DARK : PN_OFF); chevrons(b.x + b.w * .5f, b.y + b.h * .5f, 3.4f * U, 2 + s, rgba(live[i] ? C_CYAN : 0x66747c, 1)); }
    const std::string sub = noDot(sb[i]); inkText(nm[i], r.x + r.w / 2, r.y + 2.3f * U, 4.f * U, 0xffffff); drawText(sub.c_str(), r.x + r.w / 2, r.y + 8.6f * U, fitPx(sub.c_str(), 2.4f * U, r.w - 2 * k - 6 * U), rgba(0xc4d2d8, 1), 1); }
}
static void drawDead() {   // end of a run: what you got, and the two ways on
  dimWorld(.55f); Rect p = rEndPanel(); metal(p.x, p.y, p.w, p.h, PN_SLAB); const bool bad = S.hull <= 0; drawText(S.endKick.c_str(), p.x + p.w * .5f, p.y + 5 * U, 2.8f * U, rgba(C_AMBER, 1), 1, true); inkText(S.endTitle.c_str(), p.x + p.w * .5f, p.y + 10 * U, 7.f * U, bad ? 0xff7a60 : 0xffffff); fillRect(p.x + 6 * U, p.y + 21.5f * U, p.w - 12 * U, std::max(1.f, .16f * U), rgba(C_CYAN, .6f));
  float y = p.y + 25 * U; char b[64]; auto line = [&](const char* k, const std::string& v, uint32_t c = 0xffffff) { drawText(k, p.x + 7 * U, y, 3.f * U, rgba(C_LABEL, 1)); drawText(v.c_str(), p.x + p.w - 7 * U, y, 3.2f * U, rgba(c, 1), 2, false, F_HEAVY); y += 6.4f * U; };
  if (S.mode == MD_FREE) { std::snprintf(b, 64, "%.2f KM", S.dist / 1000); line("DISTANCE", b); }
  else if (S.mode == MD_RACE) { float best = SAVE.raceBest[SAVE.map]; if (S.raceDone) std::snprintf(b, 64, "%.1f S", S.raceT); else std::snprintf(b, 64, "DID NOT FINISH"); line("TIME", b); if (best > 0) std::snprintf(b, 64, "%.1f S", best); else std::snprintf(b, 64, "-"); line("BEST", b); line("RINGS", std::to_string(S.ringI) + "/" + std::to_string(RACE_N)); line("COINS", "+" + std::to_string(S.runCoins), C_AMBER); }
  else { int k = S.mode == MD_CAMPAIGN ? 0 : S.mode == MD_ENDLESS ? 1 : 2; if (S.mode == MD_CAMPAIGN) line("STAGE", std::to_string(S.level)); line("SCORE", padN(S.score, 6)); line("BEST", padN(SAVE.best[k], 6)); if (S.mode == MD_HOUSES) line("HOUSES", std::to_string(S.kills)); else if (S.mode == MD_ENDLESS) line("KILLS", std::to_string(S.kills)); line("COINS", "+" + std::to_string(S.runCoins), C_AMBER); }
  drawBtn(rRetry(), "RETRY", PN_MAIN, false, 4 * U, IC_RETRY); drawBtn(rToMenu(), "MENU", PN_DARK, false, 3.2f * U, IC_HOME);
}
static void drawHangar() {   // metal side panels, the real 3D plane turns in the middle
  const Rocket& R = RK[S.hSel]; bool owned = SAVE.owned & (1u << S.hSel); const float pw = 50 * U;
  screenTitle("HANGAR"); coinsTag(SW - 29 * U, 4.2f * U, 3.f * U, 2);
  metal(5 * U, 14 * U, pw, 38.f * U, PN_SLAB); drawText(R.name, 8 * U, 16.2f * U, 4.6f * U, rgba(0xffffff, 1), 0, true, F_HEAVY);
  float y = 23.f * U; for (auto& l : wrapText(R.perk, pw - 6 * U, 2.2f * U)) { drawText(l.c_str(), 8 * U, y, 2.2f * U, rgba(0xc4d2d8, 1)); y += 3.2f * U; }
  y = std::max(y + .8f * U, 33.5f * U); const char* bn[3] = {"SPEED", "HANDLING", "HULL"};
  for (int i = 0; i < 3; i++) { drawText(bn[i], 8 * U, y, 2.2f * U, rgba(C_LABEL, 1)); for (int k = 0; k < 5; k++) { float x = 24 * U + k * 5.4f * U; Pt p[4] = {{x + .5f * U, y + .1f * U}, {x + 4.8f * U, y + .1f * U}, {x + 4.3f * U, y + 2.3f * U}, {x, y + 2.3f * U}}; uint32_t c = k < R.st[i] ? rgba(C_CYAN, 1) : rgba(0xffffff, .13f); polyFill(p, 4, c, c); } y += 3.7f * U; }
  { const VSpec& q = VSP[S.hSel % RK_N]; icon(q.awd ? IC_CAR : IC_BIKE, 10.6f * U, 48.f * U, 5.6f * U, rgba(C_AMBER, 1)); drawText("TURNS INTO", 14.8f * U, 45.5f * U, 1.9f * U, rgba(C_LABEL, 1)); drawText(q.name, 14.8f * U, 47.7f * U, 2.7f * U, rgba(0xffffff, 1), 0, true, F_HEAVY); }
  drawBtn(rBack(), "BACK", PN_DARK); drawBtn(rWsOpen(), "WORKSHOP", PN_DARK, false, 3.2f * U, IC_GEAR);
  { drawBtn(rSizeM(), "-", PN_DARK, SAVE.size <= 50, 4 * U); drawBtn(rSizeP(), "+", PN_DARK, SAVE.size >= 200, 4 * U); drawText("SIZE", 21.5f * U, 56.4f * U, 2.1f * U, rgba(C_LABEL, 1), 1); drawText((std::to_string(SAVE.size) + "%").c_str(), 21.5f * U, 60.f * U, 3.2f * U, rgba(0xffffff, 1), 1, true, F_HEAVY); }
  for (int i = 0; i < RK_N; i++) { Rect r = rCard(i); bool sel = i == S.hSel, eq = SAVE.rocket == i, own = SAVE.owned & (1u << i); metal(r.x, r.y, r.w, r.h, sel ? PN_SEL : PN_DARK); float cx = r.x + r.w / 2; drawPlaneIconAF(cx, r.y + 7.2f * U, 12.f * U, i);
    inkText(RK[i].name, cx, r.y + 13.4f * U, 2.6f * U, 0xffffff); std::string sub = eq ? "EQUIPPED" : own ? "OWNED" : std::to_string(RK[i].cost); float px = 2.2f * U; if (eq || own) drawText(sub.c_str(), cx, r.y + 17.1f * U, px, rgba(eq ? 0x7af0a4 : C_LABEL, 1), 1); else { float w = heavyW(sub.c_str(), px) + 3.f * U; icon(IC_COIN, cx - w * .5f + 1.1f * U, r.y + 18.2f * U, 2.7f * U, rgba(C_AMBER, 1)); drawText(sub.c_str(), cx + w * .5f, r.y + 17.1f * U, px, rgba(C_AMBER, 1), 2, false, F_HEAVY); } }
  std::string lbl; bool dim = false; int ic = IC_CHECK; if (SAVE.rocket == S.hSel) { lbl = "EQUIPPED"; dim = true; } else if (owned) lbl = "EQUIP"; else { lbl = "BUY " + std::to_string(R.cost); dim = SAVE.coins < R.cost; ic = IC_CART; }
  drawBtn(rBuy(), lbl.c_str(), PN_MAIN, dim, 3.4f * U, ic);
}
static void drawSettings() {   // also the pause screen
  dimWorld(settingsFromPlay ? .66f : .60f); screenTitle(pvOn ? "SETTINGS - THE FIGHT GOES ON" : settingsFromPlay ? "PAUSED" : "SETTINGS");
  { Rect a = rSetRow(0), b = rSetRow(14); drawText("GAME", a.x + U, 14.6f * U, 2.6f * U, rgba(C_CYAN, 1), 0, true, F_HEAVY); drawText("GRAPHICS", b.x + U, 14.6f * U, 2.6f * U, rgba(C_CYAN, 1), 0, true, F_HEAVY); }
  for (int i = 0; i < NROWS; i++) { Rect r = rSetRow(i); metal(r.x, r.y, r.w, r.h, PN_SLAB); const float cy = r.y + r.h * .5f; drawText(rows[i].name, r.x + 3 * U, cy - 1.4f * U, 2.6f * U, rgba(0xffffff, 1));
    std::string v; if (rows[i].val == &sensIdx) v = std::to_string(50 + sensIdx * 10) + "%"; else if (rows[i].val == &SAVE.set.px && SAVE.set.px == 0) v = "AUTO (" + std::to_string(blockSize()) + ")"; else if (rows[i].val == &SAVE.set.rate && SAVE.set.rate && scrMax > 1) v = "MAX (" + std::to_string((int)std::lround(scrMax)) + ")"; else v = rows[i].labels[*rows[i].val];
    const bool sw = rows[i].labels == L_ONOFF; const float vx = r.x + r.w * .74f;
    if (sw) { bool on = *rows[i].val; float w = 13 * U, h = 5.2f * U, x = vx - w * .5f, y = cy - h * .5f; smokedBar(x, y, w, h, .9f); float kx = on ? x + w * .5f : x; Pt p[4] = {{kx + 1.9f * U, y + .7f * U}, {kx + w * .5f - .4f * U, y + .7f * U}, {kx + w * .5f - 1.6f * U, y + h - .7f * U}, {kx + .7f * U, y + h - .7f * U}}; uint32_t c = on ? rgba(C_CYAN, 1) : rgba(0x55646c, 1); polyFill(p, 4, c, c); drawText(on ? "ON" : "OFF", on ? x + w * .27f : x + w * .73f, cy - 1.15f * U, 2.2f * U, rgba(on ? 0xffffff : C_LABEL, 1), 1, false, F_HEAVY); }
    else { chevrons(vx - r.w * .20f, cy, 2.f * U, 2, rgba(C_CYAN, 1), 1); chevrons(vx + r.w * .20f, cy, 2.f * U, 3, rgba(C_CYAN, 1), 1); drawText(v.c_str(), vx, cy - 1.4f * U, 2.6f * U, rgba(0xffffff, 1), 1, false, F_HEAVY); } }
  if (settingsFromPlay) { drawBtn(rSetBack(), "RESUME", PN_MAIN, false, 3.2f * U, IC_PLAY); drawBtn(rEnd(), pvOn ? "LEAVE" : "END RUN", PN_WARN, false, 3.2f * U, IC_HOME); } else drawBtn(rSetBack(), "BACK", PN_MAIN, false, 3.2f * U);
}

// ---------- workshop: pick, buy and equip parts for the airframe (9 categories, ~290 parts)
static int wsCat = 0, wsPage[CT_N] = {0, 0, 0, 0, 0, 0, 0, 0, 0}, wsSel = -2;
static const int WS_ROWS = 6;
static Rect rTab(int i) { return {5 * U, 14 * U + i * 9.2f * U, 19 * U, 8.4f * U}; }
static Rect rRow(int i) { return {SW - 55 * U, 14 * U + i * 10.4f * U, 50 * U, 9.6f * U}; }
static Rect rPgPrev() { return {SW - 55 * U, 77 * U, 15 * U, 8 * U}; }
static Rect rPgNext() { return {SW - 20 * U, 77 * U, 15 * U, 8 * U}; }
static Rect rWsAct() { return {SW - 55 * U, SH - 13 * U, 33 * U, 10 * U}; }
static Rect rWsSell() { return {SW - 20 * U, SH - 13 * U, 15 * U, 10 * U}; }
static int wsCount() { return CAT_COUNT[wsCat] + 1; }                       // + the stock item
static int wsIdAt(int idx) { return idx == 0 ? -1 : CAT_FIRST[wsCat] + idx - 1; }
static void wsPreview() { pvCat = wsSel == -2 ? -1 : wsCat; pvId = wsSel == -2 ? -1 : wsSel; applyLookNow(SAVE.rocket); }
static void wsSetCat(int c) { wsCat = c; wsSel = -2; wsPreview(); }
static void wsOpenNow() { wsOpen = true; ensureOwn(); S.hSel = SAVE.rocket; wsSel = -2; wsPreview(); }
static void wsCloseNow() { wsOpen = false; wsSel = -2; pvCat = pvId = -1; applyLookNow(SAVE.rocket); }
static uint32_t wsSwatch(int cat, int id) {
  if (id >= 0) return PARTS[id].col;
  switch (cat) { case CT_PAINT: return RK[SAVE.rocket].body; case CT_ACCENT: return RK[SAVE.rocket].acc; case CT_FLAME: return 0xffa030; default: return 0x5cc0ff; }
}
static void drawWorkshop() {   // the 3D plane stays visible in the middle, panels on both sides
  screenTitle("WORKSHOP"); coinsTag(SW - 29 * U, 4.2f * U, 3.f * U, 2);
  for (int i = 0; i < CT_N; i++) { Rect r = rTab(i); bool sel = i == wsCat; metal(r.x, r.y, r.w, r.h, sel ? PN_SEL : PN_DARK); btnLabel(CT_NAME[i], r.x + r.w / 2, r.y + r.h * .5f, 2.7f * U, sel ? 0xffffff : 0xc4d2d8); }
  // stats of the ship as it will fly (preview vs what is equipped now)
  { Look A = composeLook(SAVE.rocket), B = composeLook(SAVE.rocket, pvCat, pvId); const float px = 2.1f * U, X = 26 * U, w = 37 * U; float y = 21.5f * U; metal(X, 14 * U, w, 44.f * U, PN_SLAB, .88f);
    struct L { const char* n; float a, b; int prec; bool lowGood; } ls[] = {{"SPEED", A.R.speed, B.R.speed, 1, false}, {"BOOST", A.R.boost, B.R.boost, 0, false}, {"HANDLING", A.R.turn * 10, B.R.turn * 10, 1, false}, {"HULL", (float)A.R.hull, (float)B.R.hull, 0, false},
      {"BOOST DRAIN", A.R.use * 100, B.R.use * 100, 0, true}, {"REGEN", A.R.regen * 100, B.R.regen * 100, 0, false}, {"HITBOX", A.R.hit * 100, B.R.hit * 100, 0, true}, {"BLAST", A.blast * 100, B.blast * 100, 0, false},
      {"MISSILE SPEED", A.mSpd * 100, B.mSpd * 100, 0, false}, {"RELOAD TIME", A.mRel * 100, B.mRel * 100, 0, true}};
    drawText(RK[SAVE.rocket].name, X + 2.6f * U, 16 * U, 3.2f * U, rgba(C_CYAN, 1), 0, true, F_HEAVY);
    for (auto& l : ls) { char b[40]; std::snprintf(b, sizeof b, l.prec ? "%.1f" : "%.0f", l.b); drawText(l.n, X + 2.6f * U, y, px, rgba(C_LABEL, 1)); drawText(b, X + w - 10.5f * U, y, px, rgba(C_HUD, 1), 2, false, F_HEAVY);
      float d = l.b - l.a; if (std::fabs(d) > (l.prec ? .04f : .4f)) { std::snprintf(b, sizeof b, l.prec ? "%+.1f" : "%+.0f", d); bool good = l.lowGood ? d < 0 : d > 0; drawText(b, X + w - 2.4f * U, y, px, rgba(good ? 0x7af0a4 : 0xff7a68, 1), 2, false, F_HEAVY); } y += 3.55f * U; } }
  // item list
  int n = wsCount(), pages = (n + WS_ROWS - 1) / WS_ROWS; wsPage[wsCat] = std::max(0, std::min(pages - 1, wsPage[wsCat]));
  for (int i = 0; i < WS_ROWS; i++) {
    int idx = wsPage[wsCat] * WS_ROWS + i; if (idx >= n) break; int id = wsIdAt(idx); Rect r = rRow(i); bool sel = wsSel == id, eq = SAVE.equip[wsCat] == id, own = id < 0 || partOwned(id);
    metal(r.x, r.y, r.w, r.h, sel ? PN_SEL : PN_SLAB);
    float tx = r.x + 3 * U; bool sw = wsCat == CT_PAINT || wsCat == CT_ACCENT || wsCat == CT_FLAME || wsCat == CT_GLASS;
    if (sw) { fillRect(r.x + 3 * U, r.y + 2.f * U, 5.6f * U, 5.6f * U, rgba(0xffffff, .9f)); fillRect(r.x + 3.3f * U, r.y + 2.3f * U, 5.f * U, 5.f * U, rgba(wsSwatch(wsCat, id), 1)); tx += 7.4f * U; }
    drawText(id < 0 ? "Stock" : PARTS[id].name.c_str(), tx, r.y + 1.5f * U, 2.4f * U, rgba(0xffffff, 1), 0, false, F_HEAVY);
    drawText(id < 0 ? "Airframe default" : PARTS[id].note.c_str(), tx, r.y + 5.6f * U, 1.9f * U, rgba(C_LABEL, 1), 0, false);
    std::string st = eq ? "EQUIPPED" : own ? "OWNED" : std::to_string(PARTS[id].cost); if (!eq && !own) icon(IC_COIN, r.x + r.w - 4.f * U - heavyW(st.c_str(), 2.f * U), r.y + 2.6f * U, 2.5f * U, rgba(SAVE.coins >= PARTS[id].cost ? C_AMBER : 0xff7a68, 1)); drawText(st.c_str(), r.x + r.w - 2.6f * U, r.y + 1.6f * U, 2.f * U, rgba(eq ? 0x7af0a4 : own ? C_HUD : (SAVE.coins >= PARTS[id].cost ? C_AMBER : 0xff7a68), 1), 2, false, F_HEAVY);
  }
  drawBtn(rPgPrev(), "PREV", PN_DARK, wsPage[wsCat] == 0, 2.6f * U); drawBtn(rPgNext(), "NEXT", PN_DARK, wsPage[wsCat] >= pages - 1, 2.6f * U);
  drawText((std::to_string(wsPage[wsCat] + 1) + "/" + std::to_string(pages)).c_str(), SW - 30 * U, 79.6f * U, 2.8f * U, rgba(0xffffff, 1), 1, true, F_HEAVY);
  if (wsSel != -2) {
    bool own = wsSel < 0 || partOwned(wsSel), eq = SAVE.equip[wsCat] == wsSel; std::string lb = eq ? (wsSel < 0 ? "STOCK" : "UNEQUIP") : own ? "EQUIP" : "BUY " + std::to_string(PARTS[wsSel].cost);
    drawBtn(rWsAct(), lb.c_str(), PN_MAIN, eq && wsSel < 0 ? true : (!own && SAVE.coins < PARTS[wsSel].cost));
    if (wsSel >= 0 && own) drawBtn(rWsSell(), "SELL", PN_WARN, false, 2.6f * U);
  } else drawText("Tap a part to preview it", SW - 30 * U, SH - 9.5f * U, 2.4f * U, rgba(C_HUD, 1), 1);
  drawBtn(rBack(), "BACK", PN_DARK);
}
static void wsTouch(float x, float y) {
  if (inRect(rBack(), x, y)) { wsCloseNow(); return; }
  for (int i = 0; i < CT_N; i++) if (inRect(rTab(i), x, y)) { wsSetCat(i); return; }
  int n = wsCount(), pages = (n + WS_ROWS - 1) / WS_ROWS;
  if (inRect(rPgPrev(), x, y)) { wsPage[wsCat] = std::max(0, wsPage[wsCat] - 1); return; } if (inRect(rPgNext(), x, y)) { wsPage[wsCat] = std::min(pages - 1, wsPage[wsCat] + 1); return; }
  for (int i = 0; i < WS_ROWS; i++) { int idx = wsPage[wsCat] * WS_ROWS + i; if (idx < n && inRect(rRow(i), x, y)) { wsSel = wsIdAt(idx); wsPreview(); return; } }
  if (wsSel == -2) return;
  if (inRect(rWsAct(), x, y)) {
    bool own = wsSel < 0 || partOwned(wsSel);
    if (!own) { if (SAVE.coins < PARTS[wsSel].cost) return; SAVE.coins -= PARTS[wsSel].cost; SAVE.own[wsSel] = 1; SAVE.equip[wsCat] = wsSel; }
    else if (SAVE.equip[wsCat] == wsSel && wsSel >= 0) SAVE.equip[wsCat] = -1; else SAVE.equip[wsCat] = wsSel;
    saveGame(); wsSel = -2; wsPreview(); return;
  }
  if (wsSel >= 0 && partOwned(wsSel) && inRect(rWsSell(), x, y)) { SAVE.coins += PARTS[wsSel].cost / 2; SAVE.own[wsSel] = 0; if (SAVE.equip[wsCat] == wsSel) SAVE.equip[wsCat] = -1; saveGame(); wsSel = -2; wsPreview(); }
}
// ---------- upgrades (shared by every plane): engine speed, afterburner, cannon damage, fire rate, and the electric cannon
static const char* const UP_NAME[4] = {"ENGINE SPEED", "AFTERBURNER", "CANNON DAMAGE", "FIRE RATE"};
static const char* const UP_DESC[4] = {"+5% cruise speed per level", "+6% boost speed, burns less fuel", "+15% damage per level (cannon and zap)", "+12% rounds per second per level"};
static Rect rUpBuy(int i) { Rect r = rUpRow(i); return {r.x + r.w - 25 * U, r.y + 1.4f * U, 23 * U, r.h - 2.8f * U}; }
static void drawUpgrades() {
  dimWorld(.60f); screenTitle("UPGRADES"); coinsTag(SW - 5 * U, 4.2f * U, 3.2f * U, 2); static const int ic[5] = {IC_JET, IC_BOOST, IC_NOVA, IC_WARP, -1};
  for (int i = 0; i < 5; i++) {
    Rect r = rUpRow(i); metal(r.x, r.y, r.w, r.h, PN_SLAB); const float cy = r.y + r.h * .5f; if (ic[i] >= 0) icon(ic[i], r.x + 7 * U, cy, 7.6f * U, rgba(C_CYAN, 1)); else skImg(SK_ZAP, r.x + .8f * U, cy - 3.5f * U, 12.4f * U, 7.f * U);
    const char* nm = i < 4 ? UP_NAME[i] : "ELECTRIC CANNON"; const char* ds = i < 4 ? UP_DESC[i] : "Hold to charge, let go to fire a bolt that jumps between enemies";
    drawText(nm, r.x + 14 * U, r.y + 2.f * U, 3.2f * U, rgba(0xffffff, 1), 0, true, F_HEAVY); drawText(ds, r.x + 14 * U, r.y + 7.f * U, 2.2f * U, rgba(C_LABEL, 1), 0, false); Rect b = rUpBuy(i); const bool full = i < 4 ? SAVE.up[i] >= UP_MAX : SAVE.elec != 0; const int cost = i < 4 ? upCost(i) : ELEC_COST;
    if (i < 4) for (int k = 0; k < UP_MAX; k++) { float x = b.x - 3 * U - (UP_MAX - k) * 5.2f * U; Pt p[4] = {{x + 1.f * U, cy - 2.3f * U}, {x + 4.6f * U, cy - 2.3f * U}, {x + 3.6f * U, cy + 2.3f * U}, {x, cy + 2.3f * U}}; uint32_t c = k < SAVE.up[i] ? rgba(C_CYAN, 1) : rgba(0xffffff, .13f); polyFill(p, 4, c, c); }
    if (full) drawBtn(b, i < 4 ? "MAX" : "OWNED", PN_DARK, true, 2.8f * U, IC_CHECK); else drawBtn(b, std::to_string(cost).c_str(), PN_MAIN, SAVE.coins < cost, 3.2f * U, IC_COIN);
  }
  drawBtn(rSetBack(), "BACK", PN_MAIN, false, 3.2f * U);
}
static void upgTap(float x, float y) {
  if (inRect(rSetBack(), x, y)) { upgOpen = false; return; }
  for (int i = 0; i < 5; i++) { if (!inRect(grow(rUpBuy(i), 1.4f * U), x, y)) continue;
    if (i < 4) { if (SAVE.up[i] < UP_MAX && SAVE.coins >= upCost(i)) { SAVE.coins -= upCost(i); SAVE.up[i]++; sPing(); saveGame(); } }
    else if (!SAVE.elec && SAVE.coins >= ELEC_COST) { SAVE.coins -= ELEC_COST; SAVE.elec = 1; sWin(); saveGame(); }
    return; }
}
// ---------- stage results panel
static Rect rResPanel() { return {SW * .5f - 44 * U, 6 * U, 88 * U, 88 * U}; }
static Rect rResNext() { Rect p = rResPanel(); return {p.x + p.w - 45 * U, p.y + p.h - 16 * U, 41 * U, 12 * U}; }
static Rect rResMenu() { Rect p = rResPanel(); return {p.x + 4 * U, p.y + p.h - 16 * U, 27 * U, 12 * U}; }
static void bigStar(float cx, float cy, float R, uint32_t col) {
  for (int i = 0; i < 5; i++) { float a0 = -1.5708f + i * 1.2566f, a1 = a0 + .6283f, a2 = a0 + 1.2566f; V3 c(cx, cy, 0), p0(cx + std::cos(a0) * R, cy + std::sin(a0) * R, 0), p1(cx + std::cos(a1) * R * .45f, cy + std::sin(a1) * R * .45f, 0), p2(cx + std::cos(a2) * R, cy + std::sin(a2) * R, 0); fillQuad(c, p0, p1, p2, col); }
}
static void drawResults() {
  dimWorld(.5f); Rect p = rResPanel(); metal(p.x, p.y, p.w, p.h, PN_SLAB);
  bool fin = S.level == 25; std::string t = fin ? "CAMPAIGN COMPLETE" : "STAGE " + std::to_string(S.level) + " CLEAR";
  inkText(t.c_str(), p.x + p.w * .5f, p.y + 4.5f * U, 5.6f * U, fin ? C_AMBER : 0xffffff);
  for (int k = 0; k < 3; k++) { float cx = p.x + p.w * .5f + (k - 1) * 16 * U, cy = p.y + 22.5f * U - (k == 1 ? 1.5f * U : 0), R = (k == 1 ? 7.5f : 6.2f) * U; bigStar(cx, cy, R * 1.2f, rgba(0x05090b, 1)); bigStar(cx, cy, R, rgba(k < stStars ? 0xffc84a : 0x46535b, 1)); }
  int acc = stAccuracy(), lost = std::max(0, stHull0 - S.hull), tm = (int)stTime; char b[64];
  float y = p.y + 34.5f * U; auto line = [&](const char* k, const char* note, const char* v, int ok) { drawText(k, p.x + 7 * U, y, 2.9f * U, rgba(0xffffff, 1)); if (note[0]) drawText(note, p.x + 7 * U + textW(k, 2.9f * U) + 2 * U, y + .35f * U, 2.2f * U, rgba(C_LABEL, 1)); float x = p.x + p.w - 7 * U; if (ok >= 0) { icon(IC_CHECK, x - 1.6f * U, y + 1.5f * U, 3.4f * U, rgba(ok ? 0x7af0a4 : 0x46535b, 1)); } drawText(v, x - 5 * U, y, 3.f * U, rgba(0xffffff, 1), 2, false, F_HEAVY); fillRect(p.x + 7 * U, y + 4.6f * U, p.w - 14 * U, std::max(1.f, .1f * U), rgba(0xffffff, .10f)); y += 6.8f * U; };
  std::snprintf(b, 64, "%d:%02d", tm / 60, tm % 60); line("TIME", "", b, -1);
  std::snprintf(b, 64, "%d%%", acc); line("ACCURACY", "30% earns a star", b, acc >= 30);
  std::snprintf(b, 64, "%d", lost); line("HULL LOST", "1 or less earns a star", b, lost <= 1);
  std::snprintf(b, 64, "+%d", S.runCoins - stCoins0); line("COINS THIS STAGE", "", b, -1);
  std::snprintf(b, 64, "+%d", stBonus); line("STAR BONUS", "", b, -1);
  drawBtn(rResMenu(), "MENU", PN_DARK, false, 3.2f * U, IC_HOME); drawBtn(rResNext(), fin ? "KEEP GOING" : "NEXT STAGE", PN_MAIN, false, 3.8f * U, IC_PLAY);
}
#include "pvpui.inc"
static void drawUI() {
  if (S.state == 1 && !settingsOpen) { if (resultsOpen) drawResults(); else if (pvOver && pvOverT > 1.2f) drawPvEnd(); else drawHud(); }
  else if (S.state == 0 && !settingsOpen) { if (pvScr) drawFriends(); else if (upgOpen) drawUpgrades(); else { drawMenu(); pvNoteBar(2 * U); } }
  else if (S.state == 2 && !settingsOpen && S.deadT <= 0) drawDead();
  else if (S.state == 3) { if (wsOpen) drawWorkshop(); else drawHangar(); }
  if (settingsOpen) drawSettings();
  if (flashA > .01f) fillRect(0, 0, (float)SW, (float)SH, rgba(flashCol, flashA));
  uiLayer();
}

// ---------- touch input
static int uiDownId = -1;
static void settingsTap(float x, float y) {
  if (inRect(rSetBack(), x, y)) { toggleSettings(false); return; }
  if (settingsFromPlay && inRect(rEnd(), x, y)) { toggleSettings(false); if (pvOn) pvLeave(nullptr); else endRun("Run ended", "Run Over"); return; }
  for (int i = 0; i < NROWS; i++) { Rect r = rSetRow(i); if (!inRect(r, x, y)) continue; int d = x < r.x + r.w * .55f ? -1 : 1; int& v = *rows[i].val; v = (v + d + rows[i].n) % rows[i].n;
    if (rows[i].val == &sensIdx) SAVE.set.sens = 50 + sensIdx * 10; if (rows[i].val == &SAVE.set.sound) aMuted = !SAVE.set.sound; if (rows[i].val == &SAVE.set.rate) { perf.best = 1e9f; perf.warm = 1.f; } if (rows[i].val == &SAVE.set.px || rows[i].val == &SAVE.set.lite) resizeFbo(); lastCull = -1; distCull(); saveGame(); return; }
}
static void nextView() {   // camera button: behind, far behind, cockpit (Settings also has the top and orbit views)
  int& c = SAVE.set.cam; c = c == 0 ? 1 : c == 1 ? 2 : 0; saveGame(); S.snap = true; toast(c == 0 ? "Chase view" : c == 1 ? "Far view" : "Cockpit view", "", .9f);
}
static void handleTouch(int action, int id, float x, float y) {
  if (resultsOpen && S.state == 1 && !settingsOpen) { if (action == 0) { if (inRect(rResNext(), x, y)) resultsNext(); else if (inRect(rResMenu(), x, y)) { resultsOpen = false; S.pause = false; S.state = 0; shipVisible = false; previewLevel(); } } return; }
  if (settingsOpen) { if (action == 0) settingsTap(x, y); return; }
  if (S.state == 0) {
    if (action != 0) return;
    if (pvScr) { friendsTap(x, y); return; }
    if (upgOpen) { upgTap(x, y); return; }
    if (inRect(rLaunch(), x, y)) startRun(); else if (inRect(rFriends(), x, y)) pvScr = 1; else if (inRect(rHangar2(), x, y)) openHangar(); else if (inRect(rUpgB(), x, y)) upgOpen = true; else if (inRect(rSettingsB2(), x, y)) toggleSettings(true);
    else for (int i = 0; i < 4; i++) { Rect r = rSel(i); if (!inRect(r, x, y)) continue; int d = x < r.x + r.w * .5f ? -1 : 1; if (SAVE.mode == MD_OPEN && (i == 0 || i == 2)) break; if (i == 0) setMap(mapStep(SAVE.map, d)); else if (i == 1) setMode(d); else if (i == 2) setDiff(SAVE.diff + d); else setStage(d); break; }
    return;
  }
  if (S.state == 2) { if (action != 0 || S.deadT > 0) return; if (inRect(rRetry(), x, y)) startRun(); else if (inRect(rToMenu(), x, y)) { S.state = 0; shipVisible = false; previewLevel(); } return; }
  if (S.state == 3) {
    if (action != 0) return;
    if (wsOpen) { wsTouch(x, y); return; }
    if (inRect(rWsOpen(), x, y)) { wsOpenNow(); return; }
    if (inRect(rBack(), x, y)) { closeHangar(); return; }
    for (int i = 0; i < RK_N; i++) if (inRect(rCard(i), x, y)) { S.hSel = i; applyLookNow(i); }
    if (inRect(rSizeM(), x, y)) { SAVE.size = std::max(50, SAVE.size - 10); saveGame(); return; }
    if (inRect(rSizeP(), x, y)) { SAVE.size = std::min(200, SAVE.size + 10); saveGame(); return; }
    if (inRect(rBuy(), x, y)) { const Rocket& R = RK[S.hSel]; if (!(SAVE.owned & (1u << S.hSel))) { if (SAVE.coins < R.cost) return; SAVE.coins -= R.cost; SAVE.owned |= 1u << S.hSel; } SAVE.rocket = S.hSel; saveGame(); }
    return;
  }
  if (S.state != 1 || S.pause) return;
  if (pvOver) { if (action == 0) pvEndTap(x, y); return; }
  if (action == 0) {
    if (inRect({rGear().x - 1.5f * U, 0, SW - rGear().x + 1.5f * U, rCam().y - .75f * U}, x, y)) { toggleSettings(true); return; }   // the corner of the screen counts too
    if (inRect({rCam().x - 1.5f * U, rCam().y - .75f * U, SW - rCam().x + 1.5f * U, rCam().h + 1.5f * U}, x, y)) { nextView(); return; }
    if (radarTap(x, y)) return;
    const float m = .9f * U;   // a little slack round every key, less than half the gap to its neighbour
    if (!pvOn && inRect(grow(rForm(), m), x, y)) { const int st = dr.st; driveButton(); if (dr.st != st) { const Stick keep = stick; letGo(); stick = keep; } return; }
    if (driving()) { if (inPlate(plGas(), x, y, 1.5f * U)) { btnGas = true; gasId = id; return; } if (inPlate(plBrk(), x, y, 1.f * U)) { btnBrk = true; brkId = id; return; } if (inPlate(plVGun(), x, y, 1.f * U)) { btnGun = true; gunId = id; return; } }
    else {
    if (hasThrottle() && inRect(grow(rThrUp(), m), x, y)) { thrUpId = id; S.throttle = std::min(1.f, S.throttle + .04f); return; } if (hasThrottle() && inRect(grow(rThrDn(), m), x, y)) { thrDnId = id; S.throttle = std::max(0.f, S.throttle - .04f); return; }
    if (inRect(grow(rBoost(), m), x, y)) { btnBoost = true; boostId = id; return; }
    if (inRect(grow(rDodge(), m), x, y)) { dodge(); return; }
    if (cur().special && inRect(grow(rSpecial(), m), x, y)) { special(); return; }
    if (inPlate(plGun(), x, y, 1.5f * U)) { btnGun = true; gunId = id; return; }
    if (inPlate(plMsl(), x, y, 1.f * U)) { fireMissile(); return; }
    if (inPlate(plZap(), x, y, 1.f * U)) { if (hasElec()) { btnZap = true; zapId = id; } else toast("Electric cannon locked", "Buy it in UPGRADES", 1.4f); return; }
    }
    if (SAVE.set.cam == 4 && x > SW * .5f && y < SH * .6f && orbId < 0) { orbId = id; orbX = x; orbY = y; return; }
    if (stick.id < 0 && x < SW * .55f) { stick.id = id; stick.ox = stickCX(); stick.oy = stickCY(); float dx = x - stick.ox, dy = y - stick.oy, R2 = STICK_R * U, len = std::max(1e-4f, std::hypot(dx, dy)), k = std::min(1.f, len / R2); stick.x = dx / len * k; stick.y = dy / len * k; }
  } else if (action == 1) {
    if (id == stick.id) { float dx = x - stick.ox, dy = y - stick.oy, R2 = STICK_R * U, len = std::max(1e-4f, std::hypot(dx, dy)), k = std::min(1.f, len / R2); stick.x = dx / len * k; stick.y = dy / len * k; }
    else if (driving() && (id == gasId || id == brkId || id == gunId)) {   // one thumb drives: slide from gas up to the gun to fire with the pedal still down, or across to the brake
      if (id == gasId) { if (inPlate(plVGun(), x, y, 0)) { btnGun = true; gunId = id; } else if (gunId == id) { btnGun = false; gunId = -1; } if (inPlate(plBrk(), x, y, 0)) { btnGas = false; gasId = -1; btnBrk = true; brkId = id; } }
      else if (id == brkId) { if (inPlate(plGas(), x, y, 0)) { btnBrk = false; brkId = -1; btnGas = true; gasId = id; } }
      else if (inPlate(plGas(), x, y, 0)) { btnGun = false; gunId = -1; btnGas = true; gasId = id; } }
    else if (id == orbId) { S.orbYaw -= (x - orbX) * .009f; S.orbPit = clampf(S.orbPit + (y - orbY) * .006f, -.25f, 1.3f); orbX = x; orbY = y; }
  } else {
    if (id == stick.id) stick = Stick(); if (id == boostId) { btnBoost = false; boostId = -1; } if (id == gunId) { btnGun = false; gunId = -1; } if (id == zapId) { btnZap = false; zapId = -1; } if (id == gasId) { btnGas = false; gasId = -1; } if (id == brkId) { btnBrk = false; brkId = -1; } if (id == orbId) orbId = -1; if (id == thrUpId) thrUpId = -1; if (id == thrDnId) thrDnId = -1;
  }
}
