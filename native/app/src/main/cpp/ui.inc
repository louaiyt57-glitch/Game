// ---- HUD, menu, hangar, settings, touch input (chunky Breaker Run style)
static float U = 4;   // 1% of screen height in pixels
struct Rect { float x, y, w, h; };
static bool inRect(const Rect& r, float x, float y) { return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h; }
static const uint32_t C_INK = 0x0a0b0d, C_CONC = 0x22304e, C_SLAB = 0x4b5056, C_HAZE = 0x9aa0a6, C_ROCKET = 0xf06a3a, C_AMBER = 0xffb04a, C_HUD = 0xe9ecef;
static int boostId = -1, leverId = -1; static bool settingsFromPlay = false; static float touchFlash = 0;

static void inkText(const char* s, float x, float y, float px, uint32_t col);
static float stickCX() { return 17.f * U; } static float stickCY() { return SH - 16.f * U; }
static void rRect(float x, float y, float w, float h, float rad, uint32_t c) {   // rounded rectangle from quads and corner fans
  rad = std::max(0.f, std::min(rad, std::min(w, h) * .5f)); if (w <= 0 || h <= 0) return;
  fillRect(x + rad, y, w - 2 * rad, h, c); fillRect(x, y + rad, rad, h - 2 * rad, c); fillRect(x + w - rad, y + rad, rad, h - 2 * rad, c);
  const float cx[4] = {x + rad, x + w - rad, x + w - rad, x + rad}, cy[4] = {y + rad, y + rad, y + h - rad, y + h - rad};
  for (int k = 0; k < 4; k++) { float a0 = PI_ + k * PI_ * .5f; for (int i = 0; i < 5; i++) { float u0 = a0 + i * PI_ * .1f, u1 = a0 + (i + 1) * PI_ * .1f;
    V3 C(cx[k], cy[k], 0), P0(cx[k] + std::cos(u0) * rad, cy[k] + std::sin(u0) * rad, 0), P1(cx[k] + std::cos(u1) * rad, cy[k] + std::sin(u1) * rad, 0); fillQuad(C, P0, P1, P1, c); } }
}
static uint32_t mixC(uint32_t a, uint32_t b, float t) { auto ch = [&](int s) { return (uint32_t)((((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t)) << s; }; return ch(16) | ch(8) | ch(0); }
// HUD text that stays readable over bright snow, sky or sand: a soft dark halo, then the text drawn twice a hair apart (reads bolder)
static void hudText(const char* s, float x, float y, float px, uint32_t col, int align = 0, float a = 1.f) {
  float o = std::max(1.f, px * .055f); uint32_t h = rgba(0x050a16, .34f * a);
  for (int k = 0; k < 4; k++) drawText(s, x + ((k & 1) ? o : -o), y + ((k & 2) ? o : -o), px, h, align, false);
  drawText(s, x, y, px, rgba(col, a), align, false); drawText(s, x + std::max(.6f, px * .03f), y, px, rgba(col, a), align, false);
}
// soft dark glass card behind HUD groups: a faint shadow, the navy body, a hairline light rim on top
static void hudCard(float x, float y, float w, float h, float a = 1.f) {
  float rad = std::min(h * .5f, 2.4f * U);
  rRect(x, y + U * .35f, w, h, rad, rgba(0x000000, .14f * a));
  rRect(x, y, w, h, rad, rgba(0x0b1426, .46f * a));
  rRect(x + rad * .5f, y + std::max(1.f, U * .12f), w - rad, std::max(1.f, U * .14f), U * .07f, rgba(0xffffff, .10f * a));
}
static const uint32_t C_HUDDIM = 0xa9b6cc;   // labels inside HUD cards: cool light grey-blue
// cartoon panel: soft drop shadow, thick ink outline, rounded body with a glossy top and a darker belly
// calm glass panel: soft shadow, rounded body, a hairline rim and a faint sheen on top
static void chunkBox(Rect r, uint32_t fill, float fa, uint32_t border, float ba, bool shadow = true) {
  (void)border; (void)ba; float rad = std::min(r.h * .28f, 2.2f * U), o = std::max(1.f, U * .22f);
  if (shadow) rRect(r.x, r.y + U * .5f, r.w, r.h, rad, rgba(0x000000, .22f * fa));
  rRect(r.x - o, r.y - o, r.w + 2 * o, r.h + 2 * o, rad + o, rgba(0xffffff, .16f * fa));
  rRect(r.x, r.y, r.w, r.h, rad, rgba(fill, fa));
  rRect(r.x + o, r.y + o, r.w - 2 * o, r.h * .45f, rad, rgba(0xffffff, .06f * fa));
}
static void drawBtn(Rect r, const char* label, uint32_t fill, bool dim = false, float px = 0) {
  if (px <= 0) px = U * 2.6f;
  chunkBox(r, fill, dim ? .4f : .95f, dim ? C_SLAB : C_HUD, dim ? .5f : .9f);
  if (dim) drawText(label, r.x + r.w / 2, r.y + (r.h - px) / 2, px, rgba(C_HAZE, 1), 1); else inkText(label, r.x + r.w / 2, r.y + (r.h - px) / 2 - px * .05f, px, 0xffffff);
}
static std::vector<std::string> wrapText(const std::string& s, float maxW, float px) {
  std::vector<std::string> out; std::string line, word; size_t i = 0;
  auto push = [&]() { if (!word.empty()) { std::string t = line.empty() ? word : line + " " + word; if (textW(t.c_str(), px) > maxW && !line.empty()) { out.push_back(line); line = word; } else line = t; word.clear(); } };
  for (; i < s.size(); i++) { if (s[i] == ' ') push(); else word += s[i]; } push(); if (!line.empty()) out.push_back(line); return out;
}

// ---------- layout rects
static Rect rLaunch() { return {5 * U, 45 * U, 44 * U, 15 * U}; }
static Rect rChaptersB() { return {5 * U, 63 * U, 44 * U, 10.5f * U}; }
static Rect rSel(int i) { return {58 * U, 13.5f * U + i * 21.5f * U, std::min(80.f * U, SW - 63.f * U), 16.5f * U}; }   // the selectors on the right: MODE, then CHAPTER + STAGE (campaign) or MAP (free flight), then DIFFICULTY
static Rect rBoost() { return {SW - (22.f + 7.f) * U, (58.f - 7.f) * U, 2 * 7.f * U, 2 * 7.f * U}; }
static Rect rDodge() { return {SW - (35.f + 7.f) * U, (70.f - 7.f) * U, 2 * 7.f * U, 2 * 7.f * U}; }
static Rect rFire() { return {SW - (38.f + 7.5f) * U, (90.f - 7.5f) * U, 2 * 7.5f * U, 2 * 7.5f * U}; }
static Rect rSpecial() { return {SW - (50.f + 6.5f) * U, (64.f - 6.5f) * U, 2 * 6.5f * U, 2 * 6.5f * U}; }
static Rect rGun() { return {SW - (16.f + 11.f) * U, (84.f - 11.f) * U, 2 * 11.f * U, 2 * 11.f * U}; }   // hold: auto-aimed cannon
static Rect rZap() { return {SW - (52.f + 7.f) * U, (82.f - 7.f) * U, 2 * 7.f * U, 2 * 7.f * U}; }   // hold to charge the electric cannon, release to fire
static Rect rHangar2() { return {5 * U, 76 * U, 14 * U, 11 * U}; } static Rect rUpgB() { return {20.f * U, 76 * U, 14 * U, 11 * U}; } static Rect rSettingsB2() { return {35 * U, 76 * U, 14 * U, 11 * U}; }
static Rect rUpRow(int i) { return {6 * U, 15 * U + i * 13.f * U, SW - 12 * U, 11 * U}; }
static bool upgOpen = false;
static Rect rLever() { return {SW - 7.5f * U, 22 * U, 5 * U, 42 * U}; }
static Rect rLeverHit() { return {SW - 10 * U, 19 * U, 10 * U, 48 * U}; }
static Rect rGear() { return {SW - 11 * U, 10.5f * U, 8 * U, 6.5f * U}; }
static Rect rWsOpen() { return {SW - 44 * U, 14 * U, 40 * U, 10 * U}; }
static Rect rBack() { return {SW - 24 * U, 3 * U, 20 * U, 8 * U}; }
static Rect rSizeM() { return {4 * U, SH - 37 * U, 9 * U, 9 * U}; }
static Rect rSizeP() { return {26 * U, SH - 37 * U, 9 * U, 9 * U}; }
static Rect rBuy() { return {SW - 44 * U, SH - 38 * U, 40 * U, 10 * U}; }
static Rect rCard(int i) { float w = 14 * U, gap = 1.2f * U, tot = RK_N * w + (RK_N - 1) * gap, x0 = (SW - tot) / 2; return {x0 + i * (w + gap), SH - 24 * U, w, 21 * U}; }
static Rect rSetRow(int i) { int col = i / 7, row = i % 7; float w = (SW - 14 * U) / 2 - U; return {5 * U + col * (w + 2 * U), 17 * U + row * 11 * U, w, 9 * U}; }
static Rect rSetBack() { return {SW - 24 * U, SH - 13 * U, 20 * U, 9 * U}; }
static Rect rEnd() { return {5 * U, SH - 13 * U, 28 * U, 9 * U}; }
static Rect rRetry() { return {5 * U, 66 * U, 36 * U, 11 * U}; }
static Rect rToMenu() { return {5 * U, 79 * U, 36 * U, 9 * U}; }

// ---------- settings rows
struct Row { const char* name; int* val; int n; const char* const* labels; };
static const char* const L_PX[] = {"Auto", "1", "2", "3", "4", "5", "6", "7", "8"};
static const char* const L_FX[] = {"Off", "Low", "High"}; static const char* const L_ONOFF[] = {"Off", "On"};
static const char* const L_CTRL[] = {"Classic", "Sharp", "Drift", "Aim", "Free"}; static const char* const L_CAM[] = {"Chase", "Far", "Cockpit", "Top", "Orbit"};
static const char* const L_CULL[] = {"Off", "View", "Fine"}; static const char* const L_SHADOW[] = {"Off", "Normal", "Sharp"};
static int sensIdx = 0;
static Row rows[14];
static void initRows() {
  Settings& s = SAVE.set; sensIdx = (s.sens - 50) / 10;
  rows[0] = {"CONTROLS", &s.ctrl, 5, L_CTRL}; rows[1] = {"SENSITIVITY", &sensIdx, 16, nullptr}; rows[2] = {"CAMERA", &s.cam, 5, L_CAM}; rows[3] = {"SOUND", &s.sound, 2, L_ONOFF};
  rows[4] = {"MUSIC", &s.music, 2, L_ONOFF}; rows[5] = {"SHAKE", &s.shake, 2, L_ONOFF}; rows[6] = {"RADAR", &s.radar, 2, L_ONOFF};
  rows[7] = {"PIXEL SIZE", &s.px, 9, L_PX}; rows[8] = {"EFFECTS", &s.fx, 3, L_FX}; rows[9] = {"WEATHER", &s.weather, 2, L_ONOFF}; rows[10] = {"DRAW DIST", &s.cull, 3, L_CULL};
  rows[11] = {"SHADOWS", &s.shadow, 3, L_SHADOW}; rows[12] = {"FPS COUNTER", &s.fps, 2, L_ONOFF}; rows[13] = {nullptr, nullptr, 0, nullptr};
}
static const int NROWS = 13;

// ---------- menu actions
static void setMap(int i) {
  SAVE.map = (i + MAPS_N) % MAPS_N; saveGame(); if (S.state == 2) { S.state = 0; shipVisible = false; } previewLevel();
}
// campaign choice on the main menu: chapters.inc keeps the rules and the save, the menu only remembers which open stage LAUNCH starts
static int uiSel = 0;   // 0 = continue: the highest open stage
static int campTop() { int t = 1; for (int g = 1; g <= CAMP_STAGES; g++) if (campUnlocked(g)) t = g; return t; }
static int chTop(int c) { int t = c * STAGES_PER_CH + 1; for (int k = 1; k <= STAGES_PER_CH; k++) if (campUnlocked(c * STAGES_PER_CH + k)) t = c * STAGES_PER_CH + k; return t; }   // highest open stage of chapter c
static int uiSelG() { if (uiSel < 1 || uiSel > CAMP_STAGES || !campUnlocked(uiSel)) uiSel = 0; return uiSel ? uiSel : campTop(); }
static void uiPick(int g) { uiSel = g; campSetSelChapter(campCh(g)); }
static void setChapter(int d) { if (SAVE.mode != MD_CAMPAIGN) return; int n = campChapterOpen() + 1, c = (campCh(uiSelG()) + d + n * 4) % n; uiPick(chTop(c)); }
static void setStage(int d) {   // step through the open stages of the chosen chapter
  if (SAVE.mode != MD_CAMPAIGN) return; int g = uiSelG(), c = campCh(g), k = campStageInCh(g) - 1;
  for (int i = 0; i < STAGES_PER_CH; i++) { k = (k + d + STAGES_PER_CH) % STAGES_PER_CH; if (campUnlocked(c * STAGES_PER_CH + k + 1)) break; }
  uiPick(c * STAGES_PER_CH + k + 1); }
static void uiLaunchCamp(int g) {   // start campaign stage g; chapters.inc may show the chapter card first
  if (SAVE.mode != MD_CAMPAIGN) { SAVE.mode = MD_CAMPAIGN; saveGame(); }
  campStartStage(g); if (S.state == 0 && campScreen() == CS_NONE) startRun();
}
static void setMode(int) { SAVE.mode = SAVE.mode == MD_FREE ? MD_CAMPAIGN : MD_FREE; saveGame(); }   // only two modes: Campaign (varied missions) and Free flight
static void setDiff(int d) { SAVE.diff = (d + 3) % 3; saveGame(); }
static void openHangar() {
  ensurePreview(); S.state = 3; S.hSel = SAVE.rocket; applyLookNow(S.hSel); shipPos = V3(0, 2000, 0); shipScale = .85f; shipVisible = true; shipPitch = .12f; shipYaw = .75f; shipBodyRoll = 0;
}
static void closeHangar() { applyLookNow(SAVE.rocket); shipVisible = false; shipScale = SHIP_S; shipBodyRoll = 0; S.state = 0; ensurePreview(); }
static bool settingsOpen = false;
static void toggleSettings(bool on) {
  if (on) { settingsFromPlay = S.state == 1; if (settingsFromPlay) S.pause = true; stick = Stick(); btnBoost = false; btnGun = false; gunId = -1; leverId = -1; initRows(); settingsOpen = true; if (!settingsFromPlay) S.state = 4; }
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
  if (gMission != MS_STRIKE) { big = padN(S.score, 6); sl = "SCORE"; int left = (int)std::ceil(std::max(0.f, mTotal - mTime));
    if (gMission == MS_DEFEND) { tl = std::to_string(left) + " S"; lb = "DEFEND"; } else if (gMission == MS_ESCORT) { tl = std::to_string((int)(std::min(1.f, ally.t) * 100)) + "%"; lb = "ESCORT"; }
    else { tl = std::to_string(S.ringI) + "/" + std::to_string(raceRings.size()); lb = "RINGS " + std::to_string(left) + " S"; } return ""; }
  int alive = 0, tot = 0; for (Target* t : targets) { if (t->deco) continue; tot++; if (t->alive) alive++; }
  big = padN(S.score, 6); sl = "SCORE"; tl = std::to_string(tot - alive) + "/" + std::to_string(tot); lb = "TARGETS"; return "";
}
static void drawCombatHud();
static void drawMissionHud() {   // health of the thing you are protecting, top centre
  if (S.state != 1 || S.mode != MD_CAMPAIGN || !ally.on || ally.done) return;
  const char* nm = ally.kind == 0 ? "BASE" : "TRANSPORT"; float w = 34 * U, x = SW / 2.f - w / 2, y = 5.2f * U, f = clampf(ally.hp / ally.maxHp, 0.f, 1.f);
  drawText(nm, SW / 2.f, y - 3.2f * U, 1.9f * U, rgba(0x7ae0ff, 1), 1); chunkBox({x, y, w, 2.2f * U}, C_INK, .7f, C_HUD, .6f, false);
  fillRect(x + .5f * U, y + .5f * U, (w - U) * f, 1.2f * U, rgba(f > .5f ? 0x38e8a0 : f > .25f ? C_AMBER : C_ROCKET, ally.flash > 0 ? .6f : 1.f));
}
#include "radar.inc"
static void drawFunHud();
// ---------- round HUD buttons: dark glass disc, thin rim, a white icon, and a progress ring in the button's colour
static void arcRing(float cx, float cy, float r0, float r1, float a0, float a1, uint32_t col) {
  int n = std::max(2, (int)(std::fabs(a1 - a0) / .18f)); for (int i = 0; i < n; i++) { float u0 = a0 + (a1 - a0) * i / n, u1 = a0 + (a1 - a0) * (i + 1) / n;
    fillQuad(V3(cx + std::cos(u0) * r0, cy + std::sin(u0) * r0, 0), V3(cx + std::cos(u0) * r1, cy + std::sin(u0) * r1, 0), V3(cx + std::cos(u1) * r1, cy + std::sin(u1) * r1, 0), V3(cx + std::cos(u1) * r0, cy + std::sin(u1) * r0, 0), col); }
}
static void btnIcon(const char* lbl, float cx, float cy, float s, uint32_t c) {   // s: icon half-size
  auto Q = [&](float ax, float ay, float bx, float by, float qx, float qy, float dx, float dy) { fillQuad(V3(cx + ax * s, cy + ay * s, 0), V3(cx + bx * s, cy + by * s, 0), V3(cx + qx * s, cy + qy * s, 0), V3(cx + dx * s, cy + dy * s, 0), c); };
  std::string L = lbl;
  if (L == "GUN" || L == "HOT") { arcRing(cx, cy, s * .62f, s * .78f, 0, 6.2832f, c); Q(-.1f, -1, .1f, -1, .1f, -.42f, -.1f, -.42f); Q(-.1f, .42f, .1f, .42f, .1f, 1, -.1f, 1); Q(-1, -.1f, -.42f, -.1f, -.42f, .1f, -1, .1f); Q(.42f, -.1f, 1, -.1f, 1, .1f, .42f, .1f); rRect(cx - s * .12f, cy - s * .12f, s * .24f, s * .24f, s * .12f, c); }
  else if (L.rfind("FIRE", 0) == 0 || L == "RELOAD" || L == "BOOM") { Q(-.2f, -.35f, .2f, -.35f, .2f, .55f, -.2f, .55f); Q(-.2f, -.35f, 0, -1, 0, -1, .2f, -.35f); Q(-.2f, .25f, -.55f, .75f, -.2f, .55f, -.2f, .55f); Q(.2f, .25f, .55f, .75f, .2f, .55f, .2f, .55f); Q(-.12f, .6f, .12f, .6f, 0, 1, 0, 1); }
  else if (L == "ROLL") { arcRing(cx, cy, s * .55f, s * .78f, -2.4f, 2.0f, c); float a = 2.0f; float ex = std::cos(a) * .665f, ey = std::sin(a) * .665f; Q(ex - .38f, ey - .05f, ex + .3f, ey - .22f, ex + .02f, ey + .38f, ex + .02f, ey + .38f); }
  else if (L == "BOOST" || L == "SPEED") { for (int k = 0; k < 2; k++) { float y = -.15f + k * .55f; Q(-.8f, y + .25f, 0, y - .45f, 0, y - .1f, -.8f, y + .6f); Q(0, y - .45f, .8f, y + .25f, .8f, y + .6f, 0, y - .1f); } }
  else if (L == "ZAP") { Q(.15f, -1, -.55f, .12f, -.05f, .12f, .4f, -1); Q(.05f, -.12f, .55f, -.12f, -.15f, 1, -.15f, 1); }
  else { for (int i = 0; i < 5; i++) { float a0 = -1.5708f + i * 1.2566f, a1 = a0 + .6283f, a2 = a0 + 1.2566f; Q(0, 0, std::cos(a0), std::sin(a0), std::cos(a1) * .45f, std::sin(a1) * .45f, std::cos(a2), std::sin(a2)); } }
}
static void roundBtn(Rect r, const char* lbl, float fill, uint32_t col, bool down) {
  float cx = r.x + r.w * .5f, cy = r.y + r.h * .5f, R = r.w * .5f;
  rRect(cx - R, cy - R, 2 * R, 2 * R, R, rgba(0x0c1220, down ? .55f : .36f));
  arcRing(cx, cy, R - R * .1f, R, -1.5708f, 4.7124f, rgba(0xffffff, .14f));
  float f = clampf(fill, 0, 1); if (f > .002f) arcRing(cx, cy, R - R * .1f, R, -1.5708f, -1.5708f + f * 6.2832f, rgba(col, down ? 1.f : .85f));
  btnIcon(lbl, cx, cy - R * .1f, R * .42f, rgba(down ? col : 0xffffff, f >= .999f || down ? .95f : .6f));
  drawText(lbl, cx, cy + R * .48f, R * .2f, rgba(0xffffff, .75f), 1, false);
}
// ---------- campaign pieces shared by the menu, the campaign screens, the results and the HUD
static void bigStar(float cx, float cy, float R, uint32_t col) {
  for (int i = 0; i < 5; i++) { float a0 = -1.5708f + i * 1.2566f, a1 = a0 + .6283f, a2 = a0 + 1.2566f; V3 c(cx, cy, 0), p0(cx + std::cos(a0) * R, cy + std::sin(a0) * R, 0), p1(cx + std::cos(a1) * R * .45f, cy + std::sin(a1) * R * .45f, 0), p2(cx + std::cos(a2) * R, cy + std::sin(a2) * R, 0); fillQuad(c, p0, p1, p2, col); }
}
static const uint32_t C_STAR = 0xffd23a, C_STAROFF = 0x46506a;
static float starsRow(float x, float cy, float r, int n, int align = 0, float a = 1.f) {   // three small stars, n of them lit; returns the width
  float step = r * 2.35f, w = step * 2 + r * 2; if (align == 1) x -= w * .5f; else if (align == 2) x -= w;
  for (int k = 0; k < 3; k++) bigStar(x + r + k * step, cy, r, rgba(k < n ? C_STAR : C_STAROFF, a * (k < n ? 1.f : .8f)));
  return w;
}
static void lockIcon(float cx, float cy, float s, uint32_t c) {   // padlock, s = half width
  arcRing(cx, cy - s * .15f, s * .42f, s * .66f, PI_, 2 * PI_, c); fillRect(cx - s * .66f, cy - s * .16f, s * .24f, s * .2f, c); fillRect(cx + s * .42f, cy - s * .16f, s * .24f, s * .2f, c);
  rRect(cx - s, cy, 2 * s, s * 1.5f, s * .3f, c); rRect(cx - s * .13f, cy + s * .42f, s * .26f, s * .6f, s * .13f, rgba(0x0b1222, ((c >> 24) & 255) / 255.f * .8f));
}
static void playIcon(float cx, float cy, float s, uint32_t c) { fillQuad(V3(cx - s * .7f, cy - s, 0), V3(cx + s, cy, 0), V3(cx + s, cy, 0), V3(cx - s * .7f, cy + s, 0), c); }
#ifdef BR_DBG
static int (*gUiDbgStars)(int g) = nullptr; static float (*gUiDbgTime)(int g) = nullptr; static unsigned (*gUiDbgPortrait)(int id) = nullptr;   // shot_ui: fake progress and portraits
static int uiStars(int g) { return gUiDbgStars ? gUiDbgStars(g) : campStars(g); }
static float uiBest(int g) { return gUiDbgTime ? gUiDbgTime(g) : campBestTime(g); }
static unsigned uiPortrait(int id) { return gUiDbgPortrait ? gUiDbgPortrait(id) : bossPortrait(id); }
#else
static int uiStars(int g) { return campStars(g); }
static float uiBest(int g) { return campBestTime(g); }
static unsigned uiPortrait(int id) { return bossPortrait(id); }
#endif
static const bool UI_PORTRAITS_ALL = false;   // chapters screen: real portraits for all 20 bosses (true) or only the chosen chapter's five (chlook keeps few portraits alive)
static int chFirstStage(int c) { return c * STAGES_PER_CH + 1; }
static int bossStageOf(int id) { return (id / BOSSES_PER_CH) * STAGES_PER_CH + (id % BOSSES_PER_CH) * STAGES_PER_BOSS + STAGES_PER_BOSS; }
static bool bossBeaten(int id) { int g = bossStageOf(id); return uiStars(g) > 0 || uiBest(g) > 0; }
static int chStars(int c) { int n = 0; for (int k = 0; k < STAGES_PER_CH; k++) n += uiStars(chFirstStage(c) + k); return n; }
static int chCleared(int c) { int n = 0; for (int k = 0; k < STAGES_PER_CH; k++) { int g = chFirstStage(c) + k; if (uiStars(g) > 0 || uiBest(g) > 0) n++; } return n; }
static bool chOpen(int c) { return c <= campChapterOpen(); }
static std::string stageName(int g) { return "STAGE " + std::to_string(campStageInCh(g)); }
static std::string stageLong(int g) { return "CHAPTER " + std::to_string(campCh(g) + 1) + " - STAGE " + std::to_string(campStageInCh(g)); }
static const char* missionName(int g) {
  if (campIsBoss(g)) return "Boss"; switch (campMission(g)) { case MS_DEFEND: return "Defend the base"; case MS_ESCORT: return "Escort the transport"; case MS_RACE: return "Ring run"; default: return "Strike"; } }
static std::string mmss(float t) { int s = (int)std::lround(t); char b[16]; std::snprintf(b, 16, "%d:%02d", s / 60, s % 60); return b; }
static std::string bossFull(int id) { std::string t = bossTitleOf(id); std::string o = bossNameOf(id); if (!t.empty()) o += " - " + t; return o; }
// portrait textures from chlook.inc are drawn through a tiny shader of our own: colour * tint, optional grey, optional flat silhouette, clipped to a circle
static GLuint uiPortProg = 0;
static const char* UI_PFS = "precision mediump float;uniform sampler2D u_tex;uniform vec2 u_k;varying vec2 v_uv;varying vec4 v_col;\n"
  "void main(){vec4 t=texture2D(u_tex,v_uv);float g=dot(t.rgb,vec3(.3,.59,.11));vec3 c=mix(t.rgb,vec3(g),u_k.x);c=mix(c*v_col.rgb,v_col.rgb,u_k.y);gl_FragColor=vec4(c,t.a*v_col.a);}\n";
static void uiTexCircle(unsigned tex, float cx, float cy, float r, uint32_t tint, float grey, float sil) {
  if (!tex || !progU) return;
  if (!uiPortProg || glGetUniformLocation(uiPortProg, "u_k") < 0) {   // (re)build, also after a lost GL context
    uiPortProg = makeProg(UVS, UI_PFS); glBindAttribLocation(uiPortProg, 0, "a_pos"); glBindAttribLocation(uiPortProg, 1, "a_uv"); glBindAttribLocation(uiPortProg, 2, "a_col"); glLinkProgram(uiPortProg); }
  uiLayer();   // everything drawn so far goes first
  static std::vector<UVert> q; q.clear(); const int N = 28; uint8_t cr = (tint >> 16) & 255, cg = (tint >> 8) & 255, cb = tint & 255, ca = (tint >> 24) & 255;
  for (int i = 0; i < N; i++) { float a0 = i * 6.2832f / N, a1 = (i + 1) * 6.2832f / N, c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
    q.push_back({cx, cy, .5f, .5f, cr, cg, cb, ca}); q.push_back({cx + c0 * r, cy + s0 * r, .5f + .5f * c0, .5f + .5f * s0, cr, cg, cb, ca}); q.push_back({cx + c1 * r, cy + s1 * r, .5f + .5f * c1, .5f + .5f * s1, cr, cg, cb, ca}); }
  glUseProgram(uiPortProg); glUniform2f(glGetUniformLocation(uiPortProg, "u_scr"), (float)SW, (float)SH); glUniform1i(glGetUniformLocation(uiPortProg, "u_tex"), 0); glUniform2f(glGetUniformLocation(uiPortProg, "u_k"), grey, sil);
  glActiveTexture(GL_TEXTURE0); glDisable(GL_DEPTH_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3);
  flushBatch(q, tex);
}
// one boss in a round frame. st: 0 lit (beaten or shown in full), 1 not beaten yet (dim, grey), 2 silhouette (chapter card), 3 locked chapter
static void bossDisc(int id, float cx, float cy, float r, int st, float a = 1.f, bool portrait = true) {
  uint32_t col = bossColOf(id), rim = st == 0 ? col : st == 3 ? 0x3a4258 : mixC(col, 0x46506a, .6f);
  rRect(cx - r * 1.12f, cy - r * 1.12f, r * 2.24f, r * 2.24f, r * 1.12f, rgba(0x070b16, .55f * a));
  arcRing(cx, cy, r * 1.0f, r * 1.12f, 0, 6.2832f, rgba(rim, (st == 0 ? .95f : .6f) * a));
  if (st == 3) { rRect(cx - r, cy - r, 2 * r, 2 * r, r, rgba(0x1a2236, .9f * a)); lockIcon(cx, cy - r * .1f, r * .36f, rgba(0x8a94aa, .85f * a)); return; }
  unsigned tex = portrait ? uiPortrait(id) : 0;
  if (tex) {
    rRect(cx - r, cy - r, 2 * r, 2 * r, r, rgba(st == 2 ? mixC(col, 0x2a3450, .72f) : mixC(col, 0x0b1222, .78f), .95f * a));   // silhouettes need a lighter ground to read
    if (st == 2) uiTexCircle(tex, cx, cy, r, rgba(0x05070e, .92f * a), 0, 1); else uiTexCircle(tex, cx, cy, r, rgba(st == 0 ? 0xffffff : 0x9098aa, a), st == 0 ? 0.f : .85f, 0);
    return;
  }
  // no portrait yet: a disc in the boss colour with the cartoon eye every boss has
  uint32_t body = st == 0 ? col : st == 2 ? 0x10172a : mixC(col, 0x3a4258, .7f);
  rRect(cx - r, cy - r, 2 * r, 2 * r, r, rgba(body, (st == 2 ? .95f : .9f) * a));
  rRect(cx - r * .82f, cy - r * .82f, r * 1.64f, r * .8f, r * .4f, rgba(0xffffff, (st == 0 ? .14f : .05f) * a));
  if (st == 2) return;
  float ew = r * .62f, eh = r * .5f, ey = cy + r * .05f; rRect(cx - ew * .5f, ey - eh * .5f, ew, eh, eh * .5f, rgba(st == 0 ? 0xffffff : 0xb8bfcc, .95f * a));
  float pr = eh * .32f; rRect(cx - pr + ew * .06f, ey - pr, 2 * pr, 2 * pr, pr, rgba(0x0b1222, .95f * a));
}
static int uiBossId = -1, uiBossLv = 0; static float uiBossT = 0;   // last boss fight seen by the HUD: its time goes on the results panel
static void drawHud() {
  if (bs.on && S.mode == MD_CAMPAIGN) { uiBossId = bs.id; uiBossLv = S.level; if (!bs.dead) uiBossT = bs.t; }
  drawFunHud(); uiLayer();
  const Rocket& R = cur(); std::string big, sl, tl, lb; hudLabel(S.mode, big, sl, tl, lb);
  // top-left card: score (big), its label with the stage chip, then the flight data row
  { const float x0 = 2.6f * U, y0 = 1.8f * U, pad = 1.7f * U, xs = x0 + pad; char ro[96];
    std::string stg = S.mode == MD_CAMPAIGN ? stageLong(S.level) : std::string(); bool boss = S.mode == MD_CAMPAIGN && bossStage(S.level);
    int alt = (int)std::lround(focusPos().y), spd = (int)std::lround(ms.on ? ms.speed : vel.len()), vs = (int)std::lround(vel.y); bool showVs = SAVE.set.ctrl == 4;
    char va[16], vb[16], vc[16]; std::snprintf(va, 16, "%d", alt); std::snprintf(vb, 16, "%d", spd); std::snprintf(vc, 16, "%+d", vs);
    const float pB = 4.6f * U, pL = 1.75f * U, pV = 2.45f * U, gap = .7f * U, gap2 = 2.f * U;
    float wRow2 = textW(sl.c_str(), pL) + (stg.empty() ? 0 : gap2 + textW(stg.c_str(), 2.1f * U) + (boss ? gap + textW("BOSS", 2.1f * U) : 0));
    float wRow3 = textW("ALT", pL) + gap + std::max(textW("0000", pV), textW(va, pV)) + gap2 + textW("SPD", pL) + gap + std::max(textW("000", pV), textW(vb, pV)) + (showVs ? gap2 + textW("VS", pL) + gap + std::max(textW("+00", pV), textW(vc, pV)) : 0);
    float w = std::max(std::max(textW(big.c_str(), pB), wRow2), wRow3) + 2 * pad;
    hudCard(x0, y0, w, 15.6f * U);
    hudText(big.c_str(), xs, y0 + 1.5f * U, pB, 0xffffff);
    hudText(sl.c_str(), xs, y0 + 7.4f * U, pL, C_HUDDIM);
    if (!stg.empty()) { float sx = xs + textW(sl.c_str(), pL) + gap2; hudText(stg.c_str(), sx, y0 + 7.2f * U, 2.1f * U, 0xffb85c); if (boss) hudText("BOSS", sx + textW(stg.c_str(), 2.1f * U) + gap, y0 + 7.2f * U, 2.1f * U, 0xff6a50); }
    fillRect(xs, y0 + 10.5f * U, w - 2 * pad, std::max(1.f, .12f * U), rgba(0xffffff, .10f));   // hairline divider
    float x = xs, yr = y0 + 11.9f * U; auto item = [&](const char* l, const char* v, const char* wide, uint32_t c) {
      hudText(l, x, yr + .35f * U, pL, C_HUDDIM); x += textW(l, pL) + gap; hudText(v, x, yr, pV, c); x += std::max(textW(wide, pV), textW(v, pV)) + gap2; };
    item("ALT", va, "0000", 0xffffff); item("SPD", vb, "000", 0xffffff); if (showVs) item("VS", vc, "+00", vs < -18 ? 0xff7a5a : 0xffffff);
    if (SAVE.set.fps) { std::snprintf(ro, 96, "%d FPS  %d DC", (int)S.fps, drawCalls); hudText(ro, x0 + .4f * U, y0 + 16.6f * U, 1.6f * U, C_HUDDIM); } }
  // hull pips on a small glass pill
  float pw = 3.2f * U, px0 = SW / 2 - (R.hull * (pw + U)) / 2; hudCard(px0 - 1.2f * U, 1.9f * U, R.hull * (pw + U) - U + 2.4f * U, pw + 2.2f * U, .9f);
  for (int i = 0; i < R.hull; i++) { bool on = i < S.hull; rRect(px0 + i * (pw + U), 3 * U, pw, pw, pw * .3f, on ? rgba(0xff7a4a, 1) : rgba(0x55607a, .55f)); if (on) rRect(px0 + i * (pw + U) + pw * .18f, 3 * U + pw * .12f, pw * .64f, pw * .3f, pw * .15f, rgba(0xffffff, .22f)); }
  if (S.dmgAcc > .02f && S.hull > 0 && S.hull <= R.hull) { float b = std::max(2.f, U * .4f); Rect r{px0 + (S.hull - 1) * (pw + U), 3 * U, pw, pw}; fillRect(r.x + b, r.y + b, r.w - 2 * b, (r.h - 2 * b) * clampf(S.dmgAcc, 0, 1), rgba(0x2a3450, .9f)); }
  // top-right card: mission progress (left of the pause button row)
  { float pT = 4.2f * U, pL = 1.75f * U, w = std::max(textW(tl.c_str(), pT), textW(lb.c_str(), pL)) + 3.4f * U, xr = SW - 2.6f * U;
    hudCard(xr - w, 1.8f * U, w, 8.2f * U); hudText(tl.c_str(), xr - 1.7f * U, 2.9f * U, pT, 0xffffff, 2); hudText(lb.c_str(), xr - 1.7f * U, 7.4f * U, pL, C_HUDDIM, 2); }
  if (S.comboT > 0 && S.combo > 1) hudText(("COMBO x" + std::to_string(S.combo)).c_str(), SW / 2, 9.5f * U, 2.6f * U, 0xffb85c, 1);
  char ro[96];
  if (ms.on) {   // missile view: crosshair + fuel bar
    float cx = SW / 2.f, cy = SH / 2.f, a = 2 * U; fillRect(cx - a, cy - .15f * U, a * .8f, .3f * U, rgba(C_AMBER, 1)); fillRect(cx + a * .2f, cy - .15f * U, a * .8f, .3f * U, rgba(C_AMBER, 1)); fillRect(cx - .15f * U, cy - a, .3f * U, a * .8f, rgba(C_AMBER, 1)); fillRect(cx - .15f * U, cy + a * .2f, .3f * U, a * .8f, rgba(C_AMBER, 1));
    drawText("MISSILE", SW / 2.f, 15 * U, 2.4f * U, rgba(C_ROCKET, 1), 1); Rect fb{SW / 2.f - 12 * U, 19 * U, 24 * U, 1.6f * U}; chunkBox(fb, C_INK, .6f, C_HUD, .6f, false); fillRect(fb.x + .4f * U, fb.y + .4f * U, (fb.w - .8f * U) * clampf(ms.life / MSL_LIFE, 0, 1), fb.h - .8f * U, rgba(C_AMBER, 1)); }
  { Rect g = rGear(); chunkBox(g, C_INK, .5f, C_HAZE, .6f); drawText("II", g.x + g.w / 2, g.y + g.h / 2 - U * 1.2f, 2.4f * U, rgba(C_HUD, 1), 1); }
  if (S.warn) hudText("LEAVING AREA - TURN BACK", SW / 2, 22 * U, 3 * U, 0xff7a5a, 1);
  // toast
  if (toastS.t > 0) { float a = clampf(toastS.t / .25f, 0, 1); float w = std::max(textW(toastS.a.c_str(), 3.4f * U), textW(toastS.b.c_str(), 2.2f * U)) + 6 * U; Rect r{SW / 2 - w / 2, 15 * U + 6 * U, w, 10 * U};
    chunkBox(r, C_INK, .75f * a, C_AMBER, .9f * a); drawText(toastS.a.c_str(), SW / 2, r.y + 1.8f * U, 3.4f * U, rgba(C_HUD, a), 1); if (!toastS.b.empty()) drawText(toastS.b.c_str(), SW / 2, r.y + 6.2f * U, 2.2f * U, rgba(C_AMBER, a), 1); }
  // buttons
  auto fillBtn = [&](Rect r, const char* lbl, float fill, uint32_t col, bool down) { roundBtn(r, lbl, fill, col, down); };
  if (SAVE.elec) fillBtn(rZap(), "ZAP", zapCd > 0 ? 1 - zapCd / .9f : (btnZap ? zapCharge : 1.f), 0x4ab4ff, zapCd > 0 || btnZap);
  fillBtn(rBoost(), ms.on ? "SPEED" : "BOOST", ms.on ? 1.f : S.energy, C_ROCKET, btnBoost); fillBtn(rDodge(), "ROLL", R.dcd > 0 ? 1 - S.dodgeCd / R.dcd : 1, C_ROCKET, S.dodgeCd > 0);
  { static char fb[16]; int am = ammoLeft(); if (ms.on) std::snprintf(fb, 16, "BOOM"); else if (am > 0) std::snprintf(fb, 16, "FIRE %d", am); else std::snprintf(fb, 16, "RELOAD");
    fillBtn(rFire(), fb, ms.on ? 1.f : am > 0 ? 1 - fireCd / .9f : 1 - reloadT / (RELOAD_T * look().mRel), C_AMBER, ms.on || am == 0 || fireCd > 0); }
  if (R.special) fillBtn(rSpecial(), R.sname, R.cd > 0 ? 1 - S.spCd / R.cd : 1, C_AMBER, S.spCd > 0);
  fillBtn(rGun(), gunHot ? "HOT" : "GUN", 1.f - gunHeat, gunHot ? C_ROCKET : 0x3aa0ff, btnGun && !gunHot);
  if (SAVE.set.ctrl == 4) {   // throttle lever (free flight)
    Rect l = rLever(); chunkBox(l, C_INK, .6f, leverId >= 0 ? C_AMBER : C_HUD, .85f); float inner = l.h - 1.6f * U, hh = inner * S.throttle;
    fillRect(l.x + .8f * U, l.y + l.h - .8f * U - hh, l.w - 1.6f * U, hh, rgba(S.boostOn ? 0x2a7bff : C_ROCKET, .7f));
    float hy = l.y + l.h - .8f * U - inner * .5f; fillRect(l.x - U, hy - .15f * U, l.w + 2 * U, .3f * U, rgba(C_AMBER, .9f));   // hover mark
    float ky = l.y + l.h - .8f * U - hh; chunkBox({l.x - 1.2f * U, ky - 1.3f * U, l.w + 2.4f * U, 2.6f * U}, C_HUD, .95f, 0x000000, 1, false);
    hudText("THR", l.x + l.w / 2, l.y - 3.6f * U, 1.8f * U, C_HUD, 1); char tb[16]; std::snprintf(tb, 16, "%d%%", (int)std::lround(S.throttle * 100)); hudText(tb, l.x + l.w / 2, l.y + l.h + 1.2f * U, 1.8f * U, C_AMBER, 1);
  }
  // stick
  { float R2 = 9 * U, cx = stickCX(), cy = stickCY(), on = stick.id >= 0 ? 1.f : .55f;   // fixed stick: always in the same place
    rRect(cx - R2 - .5f * U, cy - R2 - .5f * U, 2 * R2 + U, 2 * R2 + U, R2 + .5f * U, rgba(0x1c1630, .45f * on)); rRect(cx - R2, cy - R2, 2 * R2, 2 * R2, R2, rgba(0x3f7fe0, .28f * on));
    float kx = cx + stick.x * R2, ky = cy + stick.y * R2, kr = 3.4f * U; rRect(kx - kr - .4f * U, ky - kr - .4f * U, 2 * kr + .8f * U, 2 * kr + .8f * U, kr + .4f * U, rgba(0x1c1630, .9f * on)); rRect(kx - kr, ky - kr, 2 * kr, 2 * kr, kr, rgba(0xf4f0ff, .92f * on)); }
  drawRadar(); drawMissionHud();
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
static void inkText(const char* s, float x, float y, float px, uint32_t col) { drawText(s, x, y, px, rgba(col, 1), 1, true); }
static void drawFunHud() {
  if (cloudIn > .02f) fillRect(0, 0, (float)SW, (float)SH, rgba(0xf4f6ff, .78f * cloudIn));   // inside a cloud
  if (hurtT > 0 || S.hull <= 1) {   // red edge: flashes on a hit, pulses while the hull is nearly gone
    float a = std::max(hurtT * .9f, S.hull <= 1 ? .22f + .14f * std::sin(S.t * 7.f) : 0.f), b = 5.f * U;
    for (int k = 0; k < 5; k++) { float t = k / 5.f, w = b * (1 - t), al = a * (1 - t) * .55f; uint32_t c = rgba(0xff2a3a, al);
      fillRect(0, 0, (float)SW, w * .6f, c); fillRect(0, SH - w * .6f, (float)SW, w * .6f, c); fillRect(0, 0, w, (float)SH, c); fillRect(SW - w, 0, w, (float)SH, c); }
  }
  if (hitMarkT > 0) { float x, y, an; if (hudPoint(hitMarkP, x, y, an)) { float d = 1.6f * U, g = .7f * U; uint32_t c = rgba(0xffffff, hitMarkT / .14f);
    for (int i = 0; i < 4; i++) { float sx = (i & 1) ? 1.f : -1.f, sy = (i & 2) ? 1.f : -1.f; fillQuad(V3(x + sx * g, y + sy * g - 2, 0), V3(x + sx * (g + d), y + sy * (g + d) - 2, 0), V3(x + sx * (g + d), y + sy * (g + d) + 2, 0), V3(x + sx * g, y + sy * g + 2, 0), c); } } }
  { float tm[3] = {shieldT, tripleT, doubleT}; const int ty[3] = {PU_SHIELD, PU_TRIPLE, PU_DOUBLE}; int n = 0; for (float t : tm) if (t > 0) n++;   // active power-ups under the hull pips
    float w = 11.f * U, h = 4.2f * U, x = SW * .5f - (n * (w + U) - U) * .5f, y = 8.2f * U;
    for (int i = 0; i < 3; i++) { if (tm[i] <= 0) continue; if (tm[i] < 2.f && std::fmod(tm[i], .3f) < .12f) { x += w + U; continue; }
      chunkBox({x, y, w, h}, PU_COL[ty[i]], .95f, C_HUD, .9f); char b[24]; std::snprintf(b, 24, "%s %d", PU_TAG[ty[i]], (int)std::ceil(tm[i])); inkText(b, x + w * .5f, y + h * .5f - 1.f * U, 2.f * U, 0xffffff); x += w + U; } }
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
    if (!e.alive) continue; float px, py, ang;
    if (hudPoint(e.p, px, py, ang)) hudBracket(px, py, clampf(hudRadius(e.p, e.R) * 1.35f, 1.6f * U, 7.f * U), t * .8f, rgba(RED, .85f)); else hudArrow(px, py, ang, rgba(RED, .85f));
  }
  for (const EMsl& m : emsls) {   // incoming missiles pulse amber
    if (m.life <= 0) continue; float px, py, ang, a = .5f + .5f * std::sin(S.t * 18.f);
    if (hudPoint(m.p, px, py, ang)) { float d = 1.5f * U; fillQuad(V3(px, py - d, 0), V3(px + d, py, 0), V3(px, py + d, 0), V3(px - d, py, 0), rgba(C_AMBER, .4f + .5f * a)); }
    else hudArrow(px, py, ang, rgba(C_AMBER, .5f + .5f * a));
  }
  if (!ms.on && (hostileMode() || btnGun || lockOn)) {   // cannon reticle where the nose points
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
    float a = (((int)std::floor(S.t * 5.f)) & 1) == 0 ? 1.f : .45f; hudText("! MISSILE INBOUND !", SW / 2.f, 33.f * U, 3.2f * U, 0xff5a48, 1, a);
    float e = 1.2f * U; fillRect(0, 0, e, (float)SH, rgba(RED, .35f * a)); fillRect(SW - e, 0, e, (float)SH, rgba(RED, .35f * a));
  }
  if (bs.on) {   // boss: name, health bar with phase notches, sub-part pips, bracket or edge arrow
    uint32_t bc = BOSSD[bs.id].col; float bw = 40.f * U, bx = SW / 2.f - bw / 2, by = 15.2f * U, bh = 1.8f * U, f = clampf(bs.hp / bs.maxHp, 0.f, 1.f);
    hudText(bossName().c_str(), SW / 2.f, 12.4f * U, 2.4f * U, bc, 1);
    fillRect(bx - t, by - t, bw + 2 * t, bh + 2 * t, rgba(0x000000, .7f)); fillRect(bx, by, bw * f, bh, rgba(f < .34f ? RED : bc, .95f));
    fillRect(bx + bw * .33f, by - t, t * .7f, bh + 2 * t, rgba(0xffffff, .7f)); fillRect(bx + bw * .66f, by - t, t * .7f, bh + 2 * t, rgba(0xffffff, .7f));
    for (int k = 0; k < bs.nsub; k++) { float sf = bs.subMax > 0 ? clampf(bs.sub[k] / bs.subMax, 0.f, 1.f) : 0.f; fillRect(SW / 2.f - bs.nsub * 1.3f * U + k * 2.6f * U, by + bh + 1.f * U, 2.f * U, .8f * U, rgba(sf > 0 ? 0xffffff : 0x555555, sf > 0 ? .9f : .6f)); }
    float px, py, ang; V3 bp = bs.p; if (hudPoint(bp, px, py, ang)) hudBracket(px, py, clampf(hudRadius(bp, BOSSD[bs.id].R) * 1.2f, 3.f * U, 12.f * U), t, rgba(bc, .9f)); else hudArrow(px, py, ang, rgba(bc, .95f));
    char b[24]; std::snprintf(b, 24, "%dm", (int)(bs.p - shipPos).len()); drawText(b, SW / 2.f, 18.6f * U, 1.6f * U, rgba(0xffffff, .8f), 1);
    if (!bs.dead) { char ab[40]; std::snprintf(ab, 40, "ABILITIES %d/6", std::min(6, bs.nAb + bs.phase)); drawText(ab, SW / 2.f, 21.f * U, 1.4f * U, rgba(0xffffff, .6f), 1); if (bs.act >= 0) drawText(bsAbName(bs.id, bs.act), SW / 2.f, 23.4f * U, 2.f * U, rgba(bc, 1), 1); }
  } else { int n = liveEnemies(); if (n > 0) { char b[24]; std::snprintf(b, 24, "HOSTILES %d", n); { float w = textW(b, 1.9f * U) + 2.6f * U; hudCard(SW / 2.f - w / 2, 12.7f * U, w, 3.6f * U, .85f); hudText(b, SW / 2.f, 13.6f * U, 1.9f * U, 0xff7a68, 1); } } }
}
static const char* const L_DIFF[3] = {"EASY", "NORMAL", "HARD"}; static const char* const L_DIFFSUB[3] = {"Fewer enemies, gentler fire", "Balanced", "More enemies, harder hits, more coins"};
static std::string noDot(const char* s) { std::string o; for (const char* p = s; *p; p++) { if ((unsigned char)p[0] == 0xC2 && (unsigned char)p[1] == 0xB7) { o += "-"; p++; } else o += *p; } return o; }   // the pixel font has no middle dot
static float menuCloudLift(V3 p, V3 dir) {   // clouds within ~300 m ahead of the menu camera: stay above their tops so none fills the view
  float h = -1e9f; for (const CloudBlob& b : cloudBlobs) { V3 d = b.c - p; d.y = 0; float t = clampf(d.dot(dir), 0.f, 320.f); V3 q = d - dir * t; if (q.x * q.x + q.z * q.z < (b.r + 60.f) * (b.r + 60.f)) h = std::max(h, b.c.y + b.r + 55.f); }
  return h;
}
static const char* const L_MODESUB[2] = {"4 chapters - 20 bosses", "No goal - no damage - just fly"};
static void menuSel(Rect r, const char* lab, const char* name, const char* sub, bool arrows, uint32_t nameCol = 0xffffff) {   // one selector box on the right
  drawText(lab, r.x + U, r.y - 3.8f * U, 1.9f * U, rgba(0xffa25a, 1), 0, true); chunkBox(r, 0x18223a, .82f, C_HUD, .5f);
  float a = arrows ? 1.f : .25f; drawText("<", r.x + 3.5f * U, r.y + 6.2f * U, 3.6f * U, rgba(0xffa25a, a), 1, true); drawText(">", r.x + r.w - 3.5f * U, r.y + 6.2f * U, 3.6f * U, rgba(0xffa25a, a), 1, true);
  float px = 3.2f * U, maxW = r.w - 15 * U; while (px > 2.f * U && textW(name, px) > maxW) px -= .2f * U;
  drawText(name, r.x + r.w / 2, r.y + 3.6f * U + (3.2f * U - px) * .5f, px, rgba(nameCol, 1), 1, true);
  std::string sb = noDot(sub); float ps = 1.7f * U; while (ps > 1.3f * U && textW(sb.c_str(), ps) > maxW + 4 * U) ps -= .1f * U;
  drawText(sb.c_str(), r.x + r.w / 2, r.y + 10.4f * U, ps, rgba(0xf4ecff, 1), 1);
}
static void drawMenu() {
  { const uint32_t N = 0x0b1222; float w = 64.f * U;   // the world shows through; a smooth shade behind the left column, a light wash over everything
    radarTriC(0, 0, rgba(N, .5f), w, 0, rgba(N, 0), w, (float)SH, rgba(N, 0)); radarTriC(0, 0, rgba(N, .5f), w, (float)SH, rgba(N, 0), 0, (float)SH, rgba(N, .5f));
    fillRect(0, 0, (float)SW, (float)SH, rgba(N, .08f)); }
  float bob = std::sin(S.t * 2.2f) * .6f * U;
  inkText("BREAKER", 27 * U, 11 * U + bob, 8.f * U, 0xffffff); inkText("RUN", 27 * U, 21.5f * U - bob, 8.f * U, 0xff8a4a);
  inkText("SKY ACES", 27 * U, 5.5f * U, 2.f * U, 0xb8c4dc);
  chunkBox({5 * U, 32 * U, 44 * U, 10 * U}, 0x18223a, .82f, C_AMBER, .9f);
  inkText((std::to_string(SAVE.coins) + " COINS").c_str(), 27 * U, 33.4f * U, 3.f * U, 0xffffff); drawText((std::string("PLANE  ") + cur().name).c_str(), 27 * U, 38.2f * U, 1.9f * U, rgba(0xb8c4dc, 1), 1, false);
  bool camp = SAVE.mode == MD_CAMPAIGN; int g = uiSelG(), c = campCh(g);
  { Rect r = rLaunch(); chunkBox(r, C_ROCKET, .95f, C_HUD, .9f); inkText("LAUNCH", r.x + r.w / 2, r.y + 2.6f * U, 4.6f * U, 0xffffff);
    std::string sub = camp ? stageLong(g) + (campIsBoss(g) ? "  BOSS" : "") : std::string("FREE FLIGHT - ") + MAPS[SAVE.map].name;
    drawText(sub.c_str(), r.x + r.w / 2, r.y + 9.9f * U, 1.9f * U, rgba(0xfff2e6, .95f), 1, false); }
  drawBtn(rChaptersB(), "CHAPTERS", 0x22304e, false, 2.6f * U);
  drawBtn(rHangar2(), "HANGAR", 0x22304e, false, 2.f * U); drawBtn(rUpgB(), "UPGRADE", 0x22304e, false, 2.f * U); drawBtn(rSettingsB2(), "SETTINGS", 0x22304e, false, 2.f * U);
  menuSel(rSel(0), "MODE", camp ? "Campaign" : "Free flight", L_MODESUB[camp ? 0 : 1], true);
  if (camp) {
    Rect r1 = rSel(1), r2 = rSel(2); int nOpen = campChapterOpen() + 1;
    std::string cn = "CHAPTER " + std::to_string(c + 1); menuSel(r1, cn.c_str(), chName(c), chSub(c), nOpen > 1, mixC(chAccent(c), 0xffffff, .45f));
    { char b[24]; std::snprintf(b, 24, "%d/45", chStars(c)); float x = r1.x + r1.w - U; drawText(b, x, r1.y - 3.8f * U, 1.9f * U, rgba(0xffffff, .9f), 2, true); bigStar(x - textW(b, 1.9f * U) - 1.6f * U, r1.y - 2.75f * U, 1.f * U, rgba(C_STAR, 1)); }
    int open = 0; for (int k = 1; k <= STAGES_PER_CH; k++) if (campUnlocked(chFirstStage(c) + k - 1)) open++;
    std::string sn = stageName(g) + (campIsBoss(g) ? "  BOSS" : ""), ss = campIsBoss(g) ? bossFull(campBoss(g)) : std::string(missionName(g)) + " - next boss " + bossNameOf(campBoss(g));
    menuSel(r2, "STAGE", sn.c_str(), ss.c_str(), open > 1, campIsBoss(g) ? mixC(bossColOf(campBoss(g)), 0xffffff, .35f) : 0xffffff);
    starsRow(r2.x + r2.w - U, r2.y - 2.75f * U, 1.f * U, uiStars(g), 2);
    if (campIsBoss(g)) bossDisc(campBoss(g), r2.x + 10.f * U, r2.y + r2.h * .5f, 2.6f * U, bossBeaten(campBoss(g)) ? 0 : 1);
    menuSel(rSel(3), "DIFFICULTY", L_DIFF[SAVE.diff], L_DIFFSUB[SAVE.diff], true);
  } else {
    const MapDef& M = MAPS[SAVE.map]; menuSel(rSel(1), "MAP", M.name, M.sub, true); menuSel(rSel(2), "DIFFICULTY", L_DIFF[SAVE.diff], L_DIFFSUB[SAVE.diff], true);
  }
}
static void drawDead() {
  fillRect(0, 0, (float)SW, (float)SH, rgba(0x0b1222, .76f));
  drawText(S.endKick.c_str(), 5 * U, 8 * U, 2.4f * U, rgba(0xffd23a, 1));
  std::string t = S.endTitle; size_t sp = t.find(' '); std::string a = sp == std::string::npos ? t : t.substr(0, sp), b = sp == std::string::npos ? "" : t.substr(sp + 1);
  inkText(a.c_str(), 5 * U + textW(a.c_str(), 6.5f * U) * .5f, 14 * U, 6.5f * U, 0xffffff); inkText(b.c_str(), 5 * U + textW(b.c_str(), 6.5f * U) * .5f, 23 * U, 6.5f * U, 0xff5a3c);
  char buf[64]; float y = 35 * U, st = 3.6f * U; auto line = [&](const char* s) { drawText(s, 5 * U, y, 2.4f * U, rgba(C_HUD, 1)); y += st; };
  if (S.mode == MD_FREE) { std::snprintf(buf, 64, "DISTANCE %.2f KM", S.dist / 1000); line(buf); }
  else if (S.mode == MD_RACE) { float best = SAVE.raceBest[SAVE.map]; if (S.raceDone) std::snprintf(buf, 64, "TIME %.1f S", S.raceT); else std::snprintf(buf, 64, "TIME DNF"); line(buf);
    if (best > 0) std::snprintf(buf, 64, "BEST %.1f S", best); else std::snprintf(buf, 64, "BEST --"); line(buf); line(("RINGS " + std::to_string(S.ringI) + "/" + std::to_string(RACE_N)).c_str()); line(("COINS +" + std::to_string(S.runCoins)).c_str()); }
  else { int k = S.mode == MD_CAMPAIGN ? 0 : S.mode == MD_ENDLESS ? 1 : 2; if (S.mode == MD_CAMPAIGN) line(stageLong(S.level).c_str()); line(("SCORE " + padN(S.score, 6)).c_str()); line(("BEST " + padN(SAVE.best[k], 6)).c_str());
    if (S.mode == MD_HOUSES) line(("HOUSES " + std::to_string(S.kills)).c_str()); else if (S.mode == MD_ENDLESS) line(("KILLS " + std::to_string(S.kills)).c_str()); line(("COINS +" + std::to_string(S.runCoins)).c_str()); }
  drawBtn(rRetry(), "RETRY", C_ROCKET, false, 4 * U); drawBtn(rToMenu(), "MENU", C_CONC);
}
static void drawPlaneIconAF(float cx, float cy, float px, int af) {   // top-view icon rasterised from the real model (see planes.inc)
  if (ICON_KEY[af] != lookKeyX(af, -1, -1)) rasterIcon(af);
  for (int r = 0; r < IC_H; r++) for (int c = 0; c < IC_W; c++) if (ICON[af][r][c]) fillRect(cx + (c - IC_W / 2.f) * px, cy + (r - IC_H / 2.f) * px, px + .6f, px + .6f, rgba(ICON[af][r][c] & 0xffffff, 1));
}
static void drawHangar() {   // dark panels on the sides, the real 3D plane turns in the middle
  { const uint32_t N = 0x0b1222; const float a = .84f, e = 3.f * U, xl = SW * .4f, xr = SW - 48 * U, yb = SH - 26 * U;   // calm navy side panels with soft inner edges (were hard black slabs)
    fillRect(0, 0, xl, (float)SH, rgba(N, a)); fillRect(xr, 0, 48 * U, (float)SH, rgba(N, a)); fillRect(xl, yb, xr - xl, 26 * U, rgba(N, a * .9f));
    radarTriC(xl, 0, rgba(N, a), xl + e, 0, rgba(N, 0), xl + e, yb, rgba(N, 0)); radarTriC(xl, 0, rgba(N, a), xl + e, yb, rgba(N, 0), xl, yb, rgba(N, a));
    radarTriC(xr - e, 0, rgba(N, 0), xr, 0, rgba(N, a), xr, yb, rgba(N, a)); radarTriC(xr - e, 0, rgba(N, 0), xr, yb, rgba(N, a), xr - e, yb, rgba(N, 0));
    radarTriC(xl, yb - e, rgba(N, 0), xr, yb - e, rgba(N, 0), xr, yb, rgba(N, a * .9f)); radarTriC(xl, yb - e, rgba(N, 0), xr, yb, rgba(N, a * .9f), xl, yb, rgba(N, a * .9f)); } const Rocket& R = RK[S.hSel]; bool owned = SAVE.owned & (1u << S.hSel);
  drawText("HANGAR", 4 * U, 4 * U, 4.2f * U, rgba(C_HUD, 1)); drawText((std::to_string(SAVE.coins) + " C").c_str(), 4 * U, 11 * U, 2.8f * U, rgba(C_AMBER, 1));
  drawText(R.name, 4 * U, 19 * U, 4 * U, rgba(C_AMBER, 1));
  float y = 25.5f * U; for (auto& l : wrapText(R.perk, SW * .38f - 4 * U, 1.9f * U)) { drawText(l.c_str(), 4 * U, y, 1.9f * U, rgba(0xd3d7db, 1)); y += 2.8f * U; }
  y += 2 * U; const char* bn[3] = {"SPEED", "HANDLING", "HULL"};
  for (int i = 0; i < 3; i++) { drawText(bn[i], 4 * U, y, 1.8f * U, rgba(C_HAZE, 1)); for (int k = 0; k < 5; k++) fillRect(18 * U + k * 3.2f * U, y + .2f * U, 2.6f * U, 1.6f * U, rgba(k < R.st[i] ? C_AMBER : C_HUD, k < R.st[i] ? 1.f : .18f)); y += 3.6f * U; }
  drawBtn(rBack(), "BACK", C_CONC); drawBtn(rWsOpen(), "WORKSHOP", C_ROCKET);
  { drawText("SIZE", 4 * U, SH - 41.5f * U, 1.8f * U, rgba(C_HAZE, 1)); drawBtn(rSizeM(), "-", C_CONC, SAVE.size <= 50); drawBtn(rSizeP(), "+", C_CONC, SAVE.size >= 200);
    drawText((std::to_string(SAVE.size) + "%").c_str(), 19.5f * U, SH - 34 * U, 2.6f * U, rgba(C_AMBER, 1), 1);
  }
  for (int i = 0; i < RK_N; i++) { Rect r = rCard(i); bool sel = i == S.hSel; chunkBox(r, sel ? 0x3c2800 : C_INK, sel ? .85f : .8f, sel ? C_AMBER : C_HUD, sel ? 1.f : .3f);
    // icon: little rocket from rects
    float cx = r.x + r.w / 2; drawPlaneIconAF(cx, r.y + 7.4f * U, .36f * U, i);
    drawText(RK[i].name, cx, r.y + 12.5f * U, 1.7f * U, rgba(C_HUD, 1), 1);
    std::string sub = SAVE.rocket == i ? "EQUIPPED" : (SAVE.owned & (1u << i)) ? "OWNED" : std::to_string(RK[i].cost) + " C"; drawText(sub.c_str(), cx, r.y + 16 * U, 1.5f * U, rgba(C_AMBER, 1), 1); }
  std::string lbl; bool dim = false; if (SAVE.rocket == S.hSel) { lbl = "EQUIPPED"; dim = true; } else if (owned) lbl = "EQUIP"; else { lbl = "BUY " + std::to_string(R.cost); dim = SAVE.coins < R.cost; }
  drawBtn(rBuy(), lbl.c_str(), C_ROCKET, dim);
}
static void drawSettings() {
  fillRect(0, 0, (float)SW, (float)SH, rgba(0x0b1222, settingsFromPlay ? .8f : .7f));
  inkText("SETTINGS", 5 * U + textW("SETTINGS", 5 * U) * .5f, 4 * U, 5 * U, 0xffffff); { Rect a = rSetRow(0), b = rSetRow(7); drawText("GAME", a.x, 12.2f * U, 2.2f * U, rgba(C_AMBER, 1)); drawText("GRAPHICS", b.x, 12.2f * U, 2.2f * U, rgba(C_AMBER, 1)); }
  for (int i = 0; i < NROWS; i++) { Rect r = rSetRow(i); chunkBox(r, 0x18223a, .85f, C_HUD, .4f); drawText(rows[i].name, r.x + 2.5f * U, r.y + 3 * U, 2.3f * U, rgba(0xffffff, 1));
    std::string v; if (rows[i].val == &sensIdx) v = std::to_string(50 + sensIdx * 10) + "%"; else if (rows[i].val == &SAVE.set.px && SAVE.set.px == 0) v = "AUTO (" + std::to_string(blockSize()) + ")"; else v = rows[i].labels[*rows[i].val];
    drawText(("< " + v + " >").c_str(), r.x + r.w - 2.5f * U, r.y + 3 * U, 2.3f * U, rgba(0xffd23a, 1), 2); }
  drawBtn(rSetBack(), "BACK", C_ROCKET); if (settingsFromPlay) drawBtn(rEnd(), "END RUN", 0x7a52d8);
}

// ---------- workshop: pick, buy and equip parts for the airframe (9 categories, ~290 parts)
static int wsCat = 0, wsPage[CT_N] = {0, 0, 0, 0, 0, 0, 0, 0, 0}, wsSel = -2;
static const int WS_ROWS = 6;
static Rect rTab(int i) { return {2 * U, 13 * U + i * 8 * U, 17 * U, 7 * U}; }
static Rect rRow(int i) { return {SW - 49 * U, 13 * U + i * 10.5f * U, 46 * U, 9.5f * U}; }
static Rect rPgPrev() { return {SW - 49 * U, 77 * U, 14 * U, 8 * U}; }
static Rect rPgNext() { return {SW - 17 * U, 77 * U, 14 * U, 8 * U}; }
static Rect rWsAct() { return {SW - 49 * U, SH - 13 * U, 30 * U, 10 * U}; }
static Rect rWsSell() { return {SW - 17 * U, SH - 13 * U, 14 * U, 10 * U}; }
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
static void drawWorkshop() {   // the 3D plane stays visible in the middle: only the side panels are dark
  fillRect(0, 0, 50 * U, (float)SH, rgba(0x000000, .86f)); fillRect(SW - 52 * U, 0, 52 * U, (float)SH, rgba(0x000000, .86f));
  drawText("WORKSHOP", 4 * U, 3 * U, 4.2f * U, rgba(C_HUD, 1)); drawText((std::to_string(SAVE.coins) + " C").c_str(), 4 * U, 9 * U, 2.6f * U, rgba(C_AMBER, 1));
  for (int i = 0; i < CT_N; i++) { Rect r = rTab(i); bool sel = i == wsCat; chunkBox(r, sel ? 0x3c2800 : C_INK, sel ? .9f : .8f, sel ? C_AMBER : C_HUD, sel ? 1.f : .3f);
    drawText(CT_NAME[i], r.x + r.w / 2, r.y + 2.2f * U, 2.1f * U, rgba(sel ? C_AMBER : C_HUD, 1), 1); }
  // stats of the ship as it will fly (preview vs what is equipped now)
  { Look A = composeLook(SAVE.rocket), B = composeLook(SAVE.rocket, pvCat, pvId); float y = 13 * U; const float px = 1.9f * U;
    struct L { const char* n; float a, b; int prec; bool lowGood; } ls[] = {{"SPEED", A.R.speed, B.R.speed, 1, false}, {"BOOST", A.R.boost, B.R.boost, 0, false}, {"HANDLING", A.R.turn * 10, B.R.turn * 10, 1, false}, {"HULL", (float)A.R.hull, (float)B.R.hull, 0, false},
      {"BOOST DRAIN", A.R.use * 100, B.R.use * 100, 0, true}, {"REGEN", A.R.regen * 100, B.R.regen * 100, 0, false}, {"HITBOX", A.R.hit * 100, B.R.hit * 100, 0, true}, {"BLAST", A.blast * 100, B.blast * 100, 0, false},
      {"MISSILE SPD", A.mSpd * 100, B.mSpd * 100, 0, false}, {"RELOAD TIME", A.mRel * 100, B.mRel * 100, 0, true}};
    drawText(std::string(RK[SAVE.rocket].name).c_str(), 22 * U, y - 4.6f * U, 2.6f * U, rgba(C_AMBER, 1));
    for (auto& l : ls) { char b[40]; std::snprintf(b, sizeof b, l.prec ? "%.1f" : "%.0f", l.b); drawText(l.n, 22 * U, y, px, rgba(C_HAZE, 1)); drawText(b, 44 * U, y, px, rgba(C_HUD, 1), 2);
      float d = l.b - l.a; if (std::fabs(d) > (l.prec ? .04f : .4f)) { std::snprintf(b, sizeof b, l.prec ? "%+.1f" : "%+.0f", d); bool good = l.lowGood ? d < 0 : d > 0; drawText(b, 46 * U, y, px, rgba(good ? 0x58e07a : 0xff5a4a, 1)); } y += 3.2f * U; } }
  // item list
  int n = wsCount(), pages = (n + WS_ROWS - 1) / WS_ROWS; wsPage[wsCat] = std::max(0, std::min(pages - 1, wsPage[wsCat]));
  for (int i = 0; i < WS_ROWS; i++) {
    int idx = wsPage[wsCat] * WS_ROWS + i; if (idx >= n) break; int id = wsIdAt(idx); Rect r = rRow(i); bool sel = wsSel == id, eq = SAVE.equip[wsCat] == id, own = id < 0 || partOwned(id);
    chunkBox(r, sel ? 0x3c2800 : C_INK, sel ? .9f : .8f, sel ? C_AMBER : C_HUD, sel ? 1.f : .3f);
    float tx = r.x + 2 * U; bool sw = wsCat == CT_PAINT || wsCat == CT_ACCENT || wsCat == CT_FLAME || wsCat == CT_GLASS;
    if (sw) { fillRect(r.x + 2 * U, r.y + 2 * U, 5.5f * U, 5.5f * U, rgba(0xffffff, .9f)); fillRect(r.x + 2.3f * U, r.y + 2.3f * U, 4.9f * U, 4.9f * U, rgba(wsSwatch(wsCat, id), 1)); tx += 7.5f * U; }
    drawText(id < 0 ? "Stock" : PARTS[id].name.c_str(), tx, r.y + 1.3f * U, 1.8f * U, rgba(C_HUD, 1));
    drawText(id < 0 ? "Airframe default" : PARTS[id].note.c_str(), tx, r.y + 5 * U, 1.4f * U, rgba(C_HAZE, 1));
    std::string st = eq ? "EQUIPPED" : own ? "OWNED" : std::to_string(PARTS[id].cost) + " C"; drawText(st.c_str(), r.x + r.w - 2 * U, r.y + 1.5f * U, 1.5f * U, rgba(eq ? 0x58e07a : own ? C_HUD : (SAVE.coins >= PARTS[id].cost ? C_AMBER : 0xff5a4a), 1), 2);
  }
  drawBtn(rPgPrev(), "PREV", C_CONC, wsPage[wsCat] == 0, 2.2f * U); drawBtn(rPgNext(), "NEXT", C_CONC, wsPage[wsCat] >= pages - 1, 2.2f * U);
  drawText((std::to_string(wsPage[wsCat] + 1) + "/" + std::to_string(pages)).c_str(), SW - 26 * U, 79.5f * U, 2.2f * U, rgba(C_HAZE, 1), 1);
  if (wsSel != -2) {
    bool own = wsSel < 0 || partOwned(wsSel), eq = SAVE.equip[wsCat] == wsSel; std::string lb = eq ? (wsSel < 0 ? "STOCK" : "UNEQUIP") : own ? "EQUIP" : "BUY " + std::to_string(PARTS[wsSel].cost);
    drawBtn(rWsAct(), lb.c_str(), C_ROCKET, eq && wsSel < 0 ? true : (!own && SAVE.coins < PARTS[wsSel].cost));
    if (wsSel >= 0 && own) drawBtn(rWsSell(), "SELL", C_CONC, false, 2.2f * U);
  } else drawText("Tap a part to preview it", SW - 49 * U, SH - 9 * U, 1.9f * U, rgba(C_HAZE, 1));
  drawBtn(rBack(), "BACK", C_CONC);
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
static const uint32_t UP_COL[5] = {0x18223a, 0x18223a, 0x18223a, 0x18223a, 0x1a2c48};
static void drawUpgrades() {
  fillRect(0, 0, (float)SW, (float)SH, rgba(0x0b1222, .8f));
  inkText("UPGRADES", 6 * U + textW("UPGRADES", 5 * U) * .5f, 4 * U, 5 * U, 0xffffff);
  { std::string c = std::to_string(SAVE.coins) + " COINS"; inkText(c.c_str(), SW * .5f + 8 * U, 5 * U, 3 * U, 0xffd23a); }
  for (int i = 0; i < 5; i++) {
    Rect r = rUpRow(i); chunkBox(r, UP_COL[i], .95f, C_HUD, .5f);
    const char* nm = i < 4 ? UP_NAME[i] : "ELECTRIC CANNON"; const char* ds = i < 4 ? UP_DESC[i] : "hold ZAP to charge, release: a bolt that arcs to nearby enemies";
    drawText(nm, r.x + 2.5f * U, r.y + 2 * U, 2.6f * U, rgba(0xffffff, 1)); drawText(ds, r.x + 2.5f * U, r.y + 6.4f * U, 1.6f * U, rgba(0xf4ecff, 1));
    float bx = r.x + r.w - 20 * U; Rect b = {bx, r.y + 1.5f * U, 18 * U, r.h - 3 * U};
    if (i < 4) { for (int k = 0; k < UP_MAX; k++) { float px = r.x + r.w * .55f + k * 3.6f * U; rRect(px, r.y + 3.5f * U, 2.8f * U, 4 * U, .8f * U, rgba(0x1c1630, .9f)); if (k < SAVE.up[i]) rRect(px + .4f * U, r.y + 3.9f * U, 2.f * U, 3.2f * U, .6f * U, rgba(0xffd23a, 1)); }
      if (SAVE.up[i] >= UP_MAX) drawBtn(b, "MAX", 0x2a6a52, true, 2.2f * U); else { std::string c = std::to_string(upCost(i)); drawBtn(b, c.c_str(), SAVE.coins >= upCost(i) ? C_ROCKET : 0x3a4258, SAVE.coins < upCost(i), 2.2f * U); } }
    else { if (SAVE.elec) drawBtn(b, "OWNED", 0x2a6a52, true, 2.2f * U); else { std::string c = std::to_string(ELEC_COST); drawBtn(b, c.c_str(), SAVE.coins >= ELEC_COST ? C_ROCKET : 0x3a4258, SAVE.coins < ELEC_COST, 2.2f * U); } }
  }
  drawBtn(rSetBack(), "BACK", C_ROCKET);
}
static void upgTap(float x, float y) {
  if (inRect(rSetBack(), x, y)) { upgOpen = false; return; }
  for (int i = 0; i < 5; i++) { Rect r = rUpRow(i); Rect b = {r.x + r.w - 20 * U, r.y + 1.5f * U, 18 * U, r.h - 3 * U}; if (!inRect(b, x, y)) continue;
    if (i < 4) { if (SAVE.up[i] < UP_MAX && SAVE.coins >= upCost(i)) { SAVE.coins -= upCost(i); SAVE.up[i]++; sPing(); saveGame(); } }
    else if (!SAVE.elec && SAVE.coins >= ELEC_COST) { SAVE.coins -= ELEC_COST; SAVE.elec = 1; sWin(); saveGame(); }
    return; }
}
// ---------- stage results panel
static Rect rResPanel() { return {SW * .5f - 40 * U, 10 * U, 80 * U, 80 * U}; }
static Rect rResNext() { Rect p = rResPanel(); return {p.x + p.w - 38 * U, p.y + p.h - 15 * U, 34 * U, 11 * U}; }
static Rect rResMenu() { Rect p = rResPanel(); return {p.x + 4 * U, p.y + p.h - 15 * U, 24 * U, 11 * U}; }
static void drawResults() {
  fillRect(0, 0, (float)SW, (float)SH, rgba(0x060a14, .5f)); Rect p = rResPanel(); chunkBox(p, 0x141d33, .94f, C_HUD, .9f);
  bool boss = campIsBoss(S.level); int bid = campBoss(S.level); uint32_t acc0 = chAccent(campCh(S.level));
  drawText(stageLong(S.level).c_str(), p.x + p.w * .5f, p.y + 3.f * U, 2.f * U, rgba(mixC(acc0, 0xffffff, .3f), 1), 1, true);
  inkText(boss ? "BOSS DOWN" : "STAGE CLEAR", p.x + p.w * .5f, p.y + 6.4f * U, 4.f * U, boss ? mixC(bossColOf(bid), 0xffffff, .4f) : 0xffffff);
  for (int k = 0; k < 3; k++) { float cx = p.x + p.w * .5f + (k - 1) * 14 * U, cy = p.y + 19.5f * U - (k == 1 ? 1.5f * U : 0), R = (k == 1 ? 6.f : 5.f) * U;
    bigStar(cx, cy, R * 1.18f, rgba(0x1c1630, 1)); bigStar(cx, cy, R, rgba(k < stStars ? C_STAR : 0x5a5478, 1)); }
  int acc = stAccuracy(), lost = std::max(0, stHull0 - S.hull); char b[64];
  float y = p.y + 29.5f * U, st = boss ? 4.6f * U : 5.f * U; auto line = [&](const char* k, const char* v, uint32_t vc) { drawText(k, p.x + 6 * U, y, 2.3f * U, rgba(0xd8d0ff, 1)); drawText(v, p.x + p.w - 6 * U, y, 2.3f * U, rgba(vc, 1), 2); y += st; };
  if (boss && uiBossId == bid && uiBossLv == S.level && uiBossT > 0) { std::string k = std::string("FIGHT TIME - ") + bossNameOf(bid); line(k.c_str(), mmss(uiBossT).c_str(), mixC(bossColOf(bid), 0xffffff, .3f)); }
  line("TIME", mmss(stTime).c_str(), 0x9aff6a);
  std::snprintf(b, 64, "%d%%", acc); line("ACCURACY  (30% FOR A STAR)", b, acc >= 30 ? 0x9aff6a : 0xffffff);
  std::snprintf(b, 64, "%d", lost); line("HULL LOST  (1 OR LESS FOR A STAR)", b, lost <= 1 ? 0x9aff6a : 0xffffff);
  std::snprintf(b, 64, "+%d", S.runCoins - stCoins0); line("COINS THIS STAGE", b, 0x9aff6a);
  std::snprintf(b, 64, "+%d", stBonus); line("STAR BONUS", b, 0x9aff6a);
  bool last = campStageInCh(S.level) == STAGES_PER_CH;   // after a chapter's last boss the next screen is the chapter clear
  drawBtn(rResMenu(), "MENU", 0x22304e, false, 2.4f * U); drawBtn(rResNext(), last ? "CONTINUE" : "NEXT STAGE", C_ROCKET, false, 2.6f * U);
}
// ---------- campaign screens (chapters.inc keeps the state and decides which screen shows; this file draws them and handles their taps)
static int uiCsLast = CS_NONE, uiPrevState = 0, uiHoldId = -1, uiShakeCh = -1; static float uiCsT0 = 0, uiLastT = 0, uiCredY = 0, uiCredHold = -1e9f, uiShakeT0 = -10;
static const char* const ENDING_LINES[4] = {"The storm is gone.", "OMEGA has fallen, and the four lands are quiet again.", "Over the hills, the dunes, the ash and the night ridges, the sky is open.", "Thank you, pilot. Fly wherever you like."};
static void uiNext() { uiCsLast = -1; campNextFromCard(); }   // go on from a card; the next screen starts its own timers even if it is the same kind
static void uiToMenu() { campOpen(CS_NONE); upgOpen = false; resultsOpen = false; S.pause = false; if (S.state != 0) { S.state = 0; shipVisible = false; previewLevel(); } }
static void uiCreditsDone() { uiNext(); if (campScreen() == CS_NONE) uiToMenu(); }
static void uiBack() {   // the on-screen BACK buttons do what Android back does
  sUi(UI_BACK); if (campBack()) return; int cs = campScreen();
  if (cs == CS_STAGES) campOpen(CS_CHAPTERS); else if (cs == CS_CREDITS) uiCreditsDone(); else campOpen(CS_NONE);
}
static void screenHead(const char* title, const char* kicker, uint32_t kc) {   // big title top-left, a small line above it
  if (kicker) drawText(kicker, 5 * U, 3.f * U, 2.f * U, rgba(kc, 1), 0, true);
  drawText(title, 5 * U, kicker ? 6.f * U : 4.f * U, 5.f * U, rgba(0xffffff, 1), 0, true);
}
static void backBtn(const char* l = "BACK") { Rect r = rBack(); chunkBox(r, 0x22304e, .92f, C_HUD, .9f); float s = 1.3f * U, x = r.x + 4.f * U, y = r.y + r.h * .5f;
  fillQuad(V3(x - s, y, 0), V3(x + s * .6f, y - s * 1.1f, 0), V3(x + s * .6f, y + s * 1.1f, 0), V3(x - s, y, 0), rgba(0xffffff, .9f)); drawText(l, r.x + r.w * .5f + 2.f * U, r.y + (r.h - 2.4f * U) * .5f, 2.4f * U, rgba(0xffffff, 1), 1, true); }
static void calmWash(float a = .78f) { fillRect(0, 0, (float)SW, (float)SH, rgba(0x0b1222, a)); }
static float fitPx(const char* s, float px, float maxW, float minPx) { while (px > minPx && textW(s, px) > maxW) px -= .1f * U; return px; }
static float shakeX(int c) { float t = S.t - uiShakeT0; return uiShakeCh == c && t < .35f ? std::sin(t * 45.f) * 1.2f * U * (1 - t / .35f) : 0.f; }
// --- Chapters: four cards side by side (2 x 2 on narrow screens)
static Rect rChCard(int c) { int n = SW >= 150.f * U ? 4 : 2, rows = (CH_N + n - 1) / n, col = c % n, row = c / n; float top = 15.5f * U, bot = SH - 5 * U, gap = 2.4f * U, w = (SW - 10 * U - (n - 1) * gap) / n, h = (bot - top - (rows - 1) * gap) / rows;
  return {5 * U + col * (w + gap), top + row * (h + gap), w, h}; }
static void drawChapterTile(int c) {
  Rect r = rChCard(c); r.x += shakeX(c); bool open = chOpen(c), sel = c == campSelChapter(), tall = r.h > 55 * U; uint32_t ac = chAccent(c), acL = mixC(ac, 0xffffff, .35f);
  if (sel && open) rRect(r.x - .6f * U, r.y - .6f * U, r.w + 1.2f * U, r.h + 1.2f * U, 2.6f * U, rgba(ac, .75f));
  chunkBox(r, open ? 0x18223a : 0x121828, open ? .9f : .72f, C_HUD, .5f);
  rRect(r.x + 2.4f * U, r.y + 1.3f * U, r.w - 4.8f * U, .55f * U, .27f * U, rgba(ac, open ? .9f : .3f));
  float x = r.x + 2.6f * U, w = r.w - 5.2f * U, y = r.y + 3.4f * U, al = open ? 1.f : .5f;
  drawText(("CHAPTER " + std::to_string(c + 1)).c_str(), x, y, 2.f * U, rgba(acL, al), 0, true); y += 3.6f * U;
  float pn = fitPx(chName(c), 3.4f * U, w, 2.2f * U); drawText(chName(c), x, y, pn, rgba(0xffffff, al), 0, true); y += 5.2f * U;
  int nl = 0; for (auto& l : wrapText(chSub(c), w, 1.75f * U)) { if (++nl > (tall ? 3 : 2)) break; drawText(l.c_str(), x, y, 1.75f * U, rgba(0xe4e8f2, al * .95f), 0, false); y += 2.6f * U; }
  float py = tall ? r.y + 37.f * U : y + 4.5f * U, step = w / 5.f, pr = std::min(step * .41f, 4.6f * U);
  if (!tall) { float by0 = r.y + r.h - 12.4f * U; pr = std::min(pr, (by0 - y) * .5f - 1.f * U); py = (y + by0) * .5f - .6f * U; }
  bool real = UI_PORTRAITS_ALL || c == campSelChapter();
  for (int k = 0; k < BOSSES_PER_CH; k++) { int id = c * BOSSES_PER_CH + k; bossDisc(id, x + step * (k + .5f), py, pr, !open ? 3 : bossBeaten(id) ? 0 : 1, 1.f, real); }
  if (tall) { std::string maps; int last = -1; for (int k = 0; k < BOSSES_PER_CH; k++) { int m = campMap(chFirstStage(c) + k * STAGES_PER_BOSS); if (m == last || maps.find(MAPS[m].name) != std::string::npos) continue; if (!maps.empty()) maps += ", "; maps += MAPS[m].name; last = m; }
    float my = r.y + r.h - 22.f * U; drawText("MAPS", x, my, 1.5f * U, rgba(0xffa25a, al), 0, false); my += 2.5f * U;
    int k2 = 0; for (auto& l : wrapText(maps, w, 1.6f * U)) { if (++k2 > 2) break; drawText(l.c_str(), x, my, 1.6f * U, rgba(C_HUDDIM, al), 0, false); my += 2.4f * U; } }
  // bottom: progress bar, stars, state pill
  int done = chCleared(c), stars = chStars(c); float by = r.y + r.h - 12.4f * U;
  rRect(x, by, w, .9f * U, .45f * U, rgba(0x000000, .35f)); if (done > 0) rRect(x, by, w * done / (float)STAGES_PER_CH, .9f * U, .45f * U, rgba(ac, open ? .95f : .4f));
  char b[24]; std::snprintf(b, 24, "%d/%d", done, STAGES_PER_CH); drawText(b, x, by + 2.f * U, 1.7f * U, rgba(C_HUDDIM, al), 0, false); drawText("STAGES", x + textW(b, 1.7f * U) + .8f * U, by + 2.2f * U, 1.4f * U, rgba(C_HUDDIM, al * .8f), 0, false);
  std::snprintf(b, 24, "%d/45", stars); drawText(b, x + w, by + 2.f * U, 1.7f * U, rgba(0xffffff, al), 2, false); bigStar(x + w - textW(b, 1.7f * U) - 1.5f * U, by + 3.f * U, .95f * U, rgba(C_STAR, al));
  Rect pill{x, r.y + r.h - 6.6f * U, w, 4.6f * U};
  if (open) { bool full = done >= STAGES_PER_CH; rRect(pill.x, pill.y, pill.w, pill.h, pill.h * .5f, rgba(full ? 0x2a6a52 : mixC(ac, 0x18223a, .25f), .92f));
    drawText(full ? "COMPLETE" : done > 0 ? "CONTINUE" : "START", pill.x + pill.w * .5f, pill.y + 1.2f * U, 2.1f * U, rgba(0xffffff, 1), 1, true); }
  else { rRect(pill.x, pill.y, pill.w, pill.h, pill.h * .5f, rgba(0x2a3248, .8f)); std::string t = "FINISH CHAPTER " + std::to_string(c); float pt = fitPx(t.c_str(), 1.7f * U, pill.w - 8 * U, 1.2f * U);
    lockIcon(pill.x + 3.f * U, pill.y + pill.h * .42f, .9f * U, rgba(0x8a94aa, .9f)); drawText(t.c_str(), pill.x + pill.w * .5f + 1.5f * U, pill.y + (pill.h - pt) * .5f, pt, rgba(0xaab2c4, 1), 1, false); }
}
static void drawChapters() {
  calmWash(.74f); screenHead("CHAPTERS", "CAMPAIGN", 0xffa25a); backBtn();
  int tot = 0; for (int c = 0; c < CH_N; c++) tot += chStars(c); char b[24]; std::snprintf(b, 24, "%d/180", tot);
  float x = rBack().x - 3 * U; drawText(b, x, 5.6f * U, 2.6f * U, rgba(0xffffff, 1), 2, true); bigStar(x - textW(b, 2.6f * U) - 2.f * U, 7.f * U, 1.4f * U, rgba(C_STAR, 1));
  for (int c = 0; c < CH_N; c++) drawChapterTile(c);
}
// --- Stages of one chapter: five boss blocks side by side, each two stages and the boss
static Rect rStChip(int k) { int blk = k / STAGES_PER_BOSS, i = k % STAGES_PER_BOSS; float top = 17.f * U, bot = 75.5f * U, gap = 2.2f * U, w = (SW - 10 * U - 4 * gap) / 5, hN = 12.5f * U, gv = 1.8f * U, hB = bot - top - 2 * hN - 2 * gv;
  return {5 * U + blk * (w + gap), top + i * (hN + gv), w, i == 2 ? hB : hN}; }
static Rect rStLaunch() { return {SW - 47 * U, 79.5f * U, 42 * U, 14.5f * U}; }
static Rect rChPrev() { return {5 * U, 3.f * U, 9.f * U, 9.f * U}; }
static Rect rChNext() { int c = campSelChapter(); float w = std::max(textW(chName(c), 4.2f * U), textW("CHAPTER 4", 2.f * U)); return {17 * U + w + 2.5f * U, 3.f * U, 9.f * U, 9.f * U}; }
static int stepOpenCh(int c, int d) { int n = campChapterOpen() + 1; return (c + d + n * 4) % n; }
static void arrowBtn(Rect r, int dir, bool on) { chunkBox(r, 0x22304e, on ? .9f : .4f, C_HUD, .8f); float cx = r.x + r.w * .5f, cy = r.y + r.h * .5f, s = 1.5f * U * dir;
  fillQuad(V3(cx - s * .6f, cy - std::fabs(s), 0), V3(cx + s * .7f, cy, 0), V3(cx + s * .7f, cy, 0), V3(cx - s * .6f, cy + std::fabs(s), 0), rgba(0xffffff, on ? .95f : .35f)); }
static void drawStages() {
  calmWash(.76f); int c = campSelChapter(), g0 = chFirstStage(c), sel = uiSelG(); uint32_t ac = chAccent(c), acL = mixC(ac, 0xffffff, .35f); bool many = campChapterOpen() > 0;
  arrowBtn(rChPrev(), -1, many); arrowBtn(rChNext(), 1, many);
  drawText(("CHAPTER " + std::to_string(c + 1)).c_str(), 17 * U, 3.2f * U, 2.f * U, rgba(acL, 1), 0, true); drawText(chName(c), 17 * U, 6.4f * U, 4.2f * U, rgba(0xffffff, 1), 0, true);
  backBtn(); { char b[24]; std::snprintf(b, 24, "%d/45", chStars(c)); float x = rBack().x - 3 * U; drawText(b, x, 5.6f * U, 2.6f * U, rgba(0xffffff, 1), 2, true); bigStar(x - textW(b, 2.6f * U) - 2.f * U, 7.f * U, 1.4f * U, rgba(C_STAR, 1)); }
  for (int k = 0; k < STAGES_PER_CH; k++) {
    int g = g0 + k; Rect r = rStChip(k); bool open = campUnlocked(g), on = g == sel && open, boss = campIsBoss(g); int st = uiStars(g), id = campBoss(g); uint32_t bc = bossColOf(id);
    if (on) rRect(r.x - .55f * U, r.y - .55f * U, r.w + 1.1f * U, r.h + 1.1f * U, 2.4f * U, rgba(boss ? bc : ac, .85f));
    chunkBox(r, on ? 0x26324e : open ? 0x18223a : 0x111726, open ? .92f : .7f, C_HUD, .5f, !on);
    float al = open ? 1.f : .45f;
    if (!boss) {
      std::string nm = stageName(g); bool narrow = textW(nm.c_str(), 2.3f * U) + 12.5f * U > r.w;   // narrow chips: stars go to the lower right
      drawText(nm.c_str(), r.x + 2.f * U, r.y + 2.3f * U, 2.3f * U, rgba(0xffffff, al), 0, true);
      const char* mn = missionName(g); drawText(mn, r.x + 2.f * U, r.y + 7.f * U, fitPx(mn, 1.6f * U, r.w - (narrow ? 11.f : 4.f) * U, 1.1f * U), rgba(C_HUDDIM, al), 0, false);
      float sy = narrow ? r.y + r.h - 2.6f * U : r.y + 3.6f * U;
      if (open) starsRow(r.x + r.w - 1.8f * U, sy, .95f * U, st, 2); else lockIcon(r.x + r.w - 3.6f * U, sy - .4f * U, 1.f * U, rgba(0x8a94aa, .8f));
    } else {
      float pr = std::min(r.w * .24f, 6.2f * U), cy = r.y + 2.2f * U + pr; bossDisc(id, r.x + r.w * .5f, cy, pr, open ? (bossBeaten(id) ? 0 : 1) : 2, 1.f);
      float ty = cy + pr + 2.f * U; const char* nm = bossNameOf(id); drawText(nm, r.x + r.w * .5f, ty, fitPx(nm, 2.5f * U, r.w - 3 * U, 1.6f * U), rgba(open ? mixC(bc, 0xffffff, .3f) : 0x8a94aa, 1), 1, true);
      const char* tt = bossTitleOf(id); drawText(tt, r.x + r.w * .5f, ty + 3.6f * U, fitPx(tt, 1.45f * U, r.w - 3 * U, 1.1f * U), rgba(C_HUDDIM, al), 1, false);
      std::string sl = stageName(g) + " - BOSS"; drawText(sl.c_str(), r.x + r.w * .5f, ty + 6.2f * U, 1.4f * U, rgba(0xffffff, al * .7f), 1, false);
      if (open) starsRow(r.x + r.w * .5f, r.y + r.h - 3.f * U, 1.05f * U, st, 1); else lockIcon(r.x + r.w * .5f, r.y + r.h - 4.f * U, 1.1f * U, rgba(0x8a94aa, .8f));
    }
  }
  // bottom: what LAUNCH will start, and LAUNCH
  { Rect p{5 * U, 79.5f * U, SW - 57 * U, 14.5f * U}; chunkBox(p, 0x18223a, .9f, C_HUD, .5f); bool boss = campIsBoss(sel);
    std::string a = stageLong(sel) + "  -  " + (boss ? bossFull(campBoss(sel)) : std::string(missionName(sel)));
    drawText(a.c_str(), p.x + 2.6f * U, p.y + 2.6f * U, fitPx(a.c_str(), 2.4f * U, p.w - 5 * U, 1.6f * U), rgba(boss ? mixC(bossColOf(campBoss(sel)), 0xffffff, .35f) : 0xffffff, 1), 0, true);
    float bt = uiBest(sel); std::string b = bt > 0 ? "BEST TIME " + mmss(bt) : std::string("NOT CLEARED YET"); drawText(b.c_str(), p.x + 2.6f * U, p.y + 8.4f * U, 1.8f * U, rgba(C_HUDDIM, 1), 0, false);
    if (bt > 0 || uiStars(sel) > 0) starsRow(p.x + 2.6f * U + textW(b.c_str(), 1.8f * U) + 2.f * U, p.y + 9.4f * U, 1.f * U, uiStars(sel), 0); }
  { Rect r = rStLaunch(); chunkBox(r, C_ROCKET, .95f, C_HUD, .9f); inkText("LAUNCH", r.x + r.w * .5f + 2.f * U, r.y + (r.h - 4.4f * U) * .5f, 4.4f * U, 0xffffff); playIcon(r.x + 6.f * U, r.y + r.h * .5f, 1.6f * U, rgba(0xffffff, .95f)); }
}
// --- chapter card, chapter clear, ending, credits: full-screen, over the painted backdrop from chlook.inc
static void drawCard() {
  float t = S.t - uiCsT0, a = clampf(t / .6f, 0, 1); int ch = curChapter(); uint32_t acL = mixC(chAccent(ch), 0xffffff, .3f);
  drawChapterCard(ch, t, a);
  drawText(("CHAPTER " + std::to_string(ch + 1)).c_str(), SW * .5f, 20.f * U, 3.f * U, rgba(acL, a), 1, true);
  inkText(chName(ch), SW * .5f, 26.f * U, fitPx(chName(ch), 9.f * U, SW - 20 * U, 5 * U), 0xffffff);
  drawText(chSub(ch), SW * .5f, 40.f * U, 2.6f * U, rgba(0xf0f2f8, a), 1, true);
  float step = 15.f * U, x0 = SW * .5f - step * 2;
  for (int k = 0; k < BOSSES_PER_CH; k++) { int id = ch * BOSSES_PER_CH + k; float ak = clampf((t - .5f - k * .12f) / .4f, 0, 1); bossDisc(id, x0 + k * step, 58.f * U, 5.4f * U, bossBeaten(id) ? 0 : 2, ak); }
  float p = .55f + .35f * std::sin(t * 3.f); drawText("TAP TO FLY", SW * .5f, 79.f * U, 2.6f * U, rgba(0xffffff, a * p), 1, true);
  float bw = 24 * U; rRect(SW * .5f - bw * .5f, 84.f * U, bw, .6f * U, .3f * U, rgba(0xffffff, .18f * a)); rRect(SW * .5f - bw * .5f, 84.f * U, bw * clampf(t / 4.f, 0, 1), .6f * U, .3f * U, rgba(acL, .8f * a));
  if (t > 4.f && campScreen() == CS_CARD) uiNext();   // goes on by itself after 4 s
}
static Rect rClrMenu() { return {SW * .5f - 37 * U, 81 * U, 24 * U, 11 * U}; }
static Rect rClrNext() { return {SW * .5f - 10 * U, 81 * U, 47 * U, 11 * U}; }
static void drawClear() {
  float t = S.t - uiCsT0, a = clampf(t / .5f, 0, 1); int ch = curChapter(); uint32_t acL = mixC(chAccent(ch), 0xffffff, .3f);
  drawChapterCard(ch, t, a);
  drawText(("CHAPTER " + std::to_string(ch + 1) + " COMPLETE").c_str(), SW * .5f, 7.f * U, 2.8f * U, rgba(acL, a), 1, true);
  inkText(chName(ch), SW * .5f, 11.5f * U, fitPx(chName(ch), 6.5f * U, SW - 20 * U, 4 * U), 0xffffff);
  float step = 19.f * U, x0 = SW * .5f - step * 2; float tot = 0; for (int k = 0; k < STAGES_PER_CH; k++) tot += uiBest(chFirstStage(ch) + k);
  for (int k = 0; k < BOSSES_PER_CH; k++) { int id = ch * BOSSES_PER_CH + k; float ak = clampf((t - .3f - k * .15f) / .4f, 0, 1), x = x0 + k * step;
    bossDisc(id, x, 32.f * U, 5.f * U, 0, ak); drawText(bossNameOf(id), x, 39.4f * U, 2.f * U, rgba(mixC(bossColOf(id), 0xffffff, .35f), ak), 1, true);
    float bt = uiBest(bossStageOf(id)); if (bt > 0) drawText(mmss(bt).c_str(), x, 42.6f * U, 1.6f * U, rgba(C_HUDDIM, ak), 1, false); }
  Rect p{SW * .5f - 32 * U, 50 * U, 64 * U, 24 * U}; chunkBox(p, 0x141d33, .9f * a, C_HUD, .9f);
  float y = p.y + 3.f * U; char b[32]; auto row = [&](const char* k, const char* v, uint32_t vc) { drawText(k, p.x + 4 * U, y, 2.3f * U, rgba(0xd8d0ff, a)); drawText(v, p.x + p.w - 4 * U, y, 2.3f * U, rgba(vc, a), 2); y += 6.6f * U; };
  std::snprintf(b, 32, "%d/45", chStars(ch)); row("STARS", b, C_STAR);
  row("TOTAL TIME", tot > 0 ? mmss(tot).c_str() : "-", 0xffffff);
  std::snprintf(b, 32, "+%d", 1000 * (ch + 1)); row("CHAPTER BONUS", b, 0x9aff6a);
  drawBtn(rClrMenu(), "MENU", 0x22304e, false, 2.4f * U); drawBtn(rClrNext(), ch + 1 < CH_N ? "NEXT CHAPTER" : "FINISH", C_ROCKET, false, 2.6f * U);
}
static void drawEnding() {
  float t = S.t - uiCsT0, a = clampf(t / 1.2f, 0, 1); drawChapterCard(CH_N, t, a);
  for (int i = 0; i < 4; i++) { float ai = clampf((t - 1.f - i * 1.6f) / 1.f, 0, 1); bool first = i == 0;
    drawText(ENDING_LINES[i], SW * .5f, (first ? 26.f : 36.f + (i - 1) * 7.5f) * U, first ? 5.f * U : 2.8f * U, rgba(0xffffff, ai), 1, true); }
  if (t > 8.f) { float p = .5f + .3f * std::sin(t * 2.5f); drawText("TAP TO CONTINUE", SW * .5f, 82.f * U, 2.2f * U, rgba(0xffffff, p * clampf(t - 8.f, 0, 1)), 1, true); }
}
static float creditLineH(const char* l) { return !*l ? 2.6f * U : l[0] == '#' ? 6.2f * U : 3.9f * U; }
static void drawCredits() {
  float now = S.t, dt = clampf(now - uiLastT, 0, .1f); uiLastT = now; float t = now - uiCsT0;
  drawChapterCard(CH_N, t, 1.f); fillRect(0, 0, (float)SW, (float)SH, rgba(0x0b1222, .25f));
  bool thanks = false; float H = 0; int n = 0; for (; CREDITS_LINES[n]; n++) { H += creditLineH(CREDITS_LINES[n]); if (std::strstr(CREDITS_LINES[n], "THANK YOU")) thanks = true; }
  float lastH = thanks ? 0 : 6.2f * U; H += lastH;
  float stopY = SH * .44f, maxY = SH + 2 * U + H - (thanks ? creditLineH(CREDITS_LINES[n - 1]) : lastH) - stopY;   // the last line stops in the middle of the screen
  bool rolling = uiCredY < maxY;
  if (rolling) uiCredY = std::min(maxY, uiCredY + dt * (uiHoldId >= 0 ? 24.f : 5.f) * U);
  else { uiCredY = maxY; if (uiCredHold < -1e8f) uiCredHold = now; if (now - uiCredHold > 3.5f && campScreen() == CS_CREDITS) { uiCreditsDone(); return; } }
  float y0 = SH + 2 * U - uiCredY;
  float y = y0;
  for (int i = 0; i <= n; i++) { const char* l = i < n ? CREDITS_LINES[i] : (thanks ? nullptr : "#THANK YOU FOR PLAYING"); if (!l) break; float h = creditLineH(l);
    if (y > -6 * U && y < SH + 2 * U) { float e = clampf(std::min(y / (12 * U), (SH - y) / (12 * U)), 0, 1);   // fade near the edges
      if (l[0] == '#') drawText(l + 1, SW * .5f, y + 1.6f * U, 3.f * U, rgba(0xffc070, e), 1, true); else if (*l) drawText(l, SW * .5f, y, 2.2f * U, rgba(0xffffff, e * .95f), 1, true); }
    y += h; }
  backBtn("SKIP"); if (rolling) drawText("HOLD TO SPEED UP", 5.f * U, 5.4f * U, 1.7f * U, rgba(0xffffff, .5f), 0, false);
}
static void drawCampScreen(int cs) {
  switch (cs) { case CS_CHAPTERS: drawChapters(); break; case CS_STAGES: drawStages(); break; case CS_CARD: drawCard(); break; case CS_CLEAR: drawClear(); break; case CS_ENDING: drawEnding(); break; case CS_CREDITS: drawCredits(); break; default: break; }
}
static void uiTrack() {   // screen changes: start timers, sounds once
  int cs = campScreen();
  if (cs != uiCsLast) { uiCsT0 = uiLastT = S.t;
    if (cs == CS_CARD) sChapterCard(curChapter()); else if (cs == CS_CLEAR) sChapterClear();
    else if (cs == CS_CREDITS) { uiCredY = 0; uiCredHold = -1e9f; uiHoldId = -1; }
    else if (cs == CS_STAGES) { int c = campSelChapter(); if (campCh(uiSelG()) != c) uiPick(chTop(c)); }
    uiCsLast = cs; }
  if (S.state != uiPrevState) { if (S.state == 0 && (uiPrevState == 1 || uiPrevState == 2)) uiSel = 0; uiPrevState = S.state; }   // back from a run: LAUNCH continues
}
static void campTouch(int action, int id, float x, float y) {
  int cs = campScreen();
  if (cs == CS_CREDITS) { if (action == 0) { if (inRect(rBack(), x, y)) { sUi(UI_BACK); uiCreditsDone(); return; } if (uiHoldId < 0) uiHoldId = id; } else if (action != 1 && id == uiHoldId) uiHoldId = -1; return; }
  if (action != 0) return;
  float t = S.t - uiCsT0;
  if (cs == CS_CHAPTERS) {
    if (inRect(rBack(), x, y)) { uiBack(); return; }
    for (int c = 0; c < CH_N; c++) if (inRect(rChCard(c), x, y)) { if (!chOpen(c)) { sUi(UI_LOCKED); uiShakeCh = c; uiShakeT0 = S.t; return; } sUi(UI_TAP); campSetSelChapter(c); if (campCh(uiSelG()) != c) uiPick(chTop(c)); campOpen(CS_STAGES); return; }
  } else if (cs == CS_STAGES) {
    if (inRect(rBack(), x, y)) { uiBack(); return; }
    int c = campSelChapter(); bool many = campChapterOpen() > 0;
    if (many && (inRect(rChPrev(), x, y) || inRect(rChNext(), x, y))) { sUi(UI_PAGE); int nc = stepOpenCh(c, inRect(rChPrev(), x, y) ? -1 : 1); campSetSelChapter(nc); uiPick(chTop(nc)); return; }
    if (inRect(rStLaunch(), x, y)) { sUi(UI_TAP); uiLaunchCamp(uiSelG()); return; }
    for (int k = 0; k < STAGES_PER_CH; k++) if (inRect(rStChip(k), x, y)) { int g = chFirstStage(c) + k; if (campUnlocked(g)) { sUi(UI_TAP); uiPick(g); } else sUi(UI_LOCKED); return; }
  } else if (cs == CS_CARD) { if (t > .35f) { sUi(UI_TAP); uiNext(); } }
  else if (cs == CS_CLEAR) { if (inRect(rClrMenu(), x, y)) { sUi(UI_TAP); uiToMenu(); } else if (inRect(rClrNext(), x, y)) { sUi(UI_TAP); uiNext(); } }
  else if (cs == CS_ENDING) { if (t < 8.f) uiCsT0 = S.t - 8.f; else { sUi(UI_TAP); uiNext(); } }   // first tap shows every line, the next goes on
}
static void drawUI() {
  uiTrack(); int cs = campScreen();
  if (cs != CS_NONE && !settingsOpen) drawCampScreen(cs);
  else if (S.state == 1 && !settingsOpen) { drawHud(); if (resultsOpen) { uiLayer(); drawResults(); } }
  else if (S.state == 0 && !settingsOpen) { if (upgOpen) drawUpgrades(); else drawMenu(); }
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
  if (settingsFromPlay && inRect(rEnd(), x, y)) { toggleSettings(false); endRun("Run ended", "Run Over"); return; }
  for (int i = 0; i < NROWS; i++) { Rect r = rSetRow(i); if (!inRect(r, x, y)) continue; int d = x < r.x + r.w * .55f ? -1 : 1; int& v = *rows[i].val; v = (v + d + rows[i].n) % rows[i].n;
    if (rows[i].val == &sensIdx) SAVE.set.sens = 50 + sensIdx * 10; if (rows[i].val == &SAVE.set.sound) aMuted = !SAVE.set.sound; if (rows[i].val == &SAVE.set.px) resizeFbo(); lastCull = -1; distCull(); saveGame(); return; }
}
static void handleTouch(int action, int id, float x, float y) {
  if (campScreen() != CS_NONE && !settingsOpen) { campTouch(action, id, x, y); return; }
  if (resultsOpen && S.state == 1 && !settingsOpen) { if (action == 0) { if (inRect(rResNext(), x, y)) resultsNext(); else if (inRect(rResMenu(), x, y)) { resultsOpen = false; S.pause = false; S.state = 0; shipVisible = false; previewLevel(); } } return; }
  if (settingsOpen) { if (action == 0) settingsTap(x, y); return; }
  if (S.state == 0) {
    if (action != 0) return;
    if (upgOpen) { upgTap(x, y); return; }
    bool camp = SAVE.mode == MD_CAMPAIGN;
    if (inRect(rLaunch(), x, y)) { sUi(UI_TAP); if (camp) uiLaunchCamp(uiSelG()); else startRun(); }
    else if (inRect(rChaptersB(), x, y)) { sUi(UI_TAP); campSetSelChapter(campCh(uiSelG())); campOpen(CS_CHAPTERS); }
    else if (inRect(rHangar2(), x, y)) { sUi(UI_TAP); openHangar(); } else if (inRect(rUpgB(), x, y)) { sUi(UI_TAP); upgOpen = true; } else if (inRect(rSettingsB2(), x, y)) { sUi(UI_TAP); toggleSettings(true); }
    else for (int i = 0; i < (camp ? 4 : 3); i++) { Rect r = rSel(i); if (!inRect(r, x, y)) continue; int d = x < r.x + r.w * .5f ? -1 : 1; sUi(UI_PAGE);
      if (i == 0) setMode(d); else if (i == (camp ? 3 : 2)) setDiff(SAVE.diff + d); else if (!camp) setMap(SAVE.map + d); else if (i == 1) setChapter(d); else setStage(d); break; }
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
  if (action == 0) {
    if (inRect(rGear(), x, y)) { toggleSettings(true); return; }
    if (radarTap(x, y)) return;
    if (SAVE.set.ctrl == 4 && inRect(rLeverHit(), x, y) && leverId < 0) { leverId = id; Rect l = rLever(); S.throttle = clampf(1 - (y - l.y) / l.h, 0, 1); return; }
    if (inRect(rBoost(), x, y)) { btnBoost = true; boostId = id; return; }
    if (inRect(rGun(), x, y)) { btnGun = true; gunId = id; return; }
    if (SAVE.elec && inRect(rZap(), x, y)) { btnZap = true; zapId = id; return; }
    if (inRect(rFire(), x, y)) { fireMissile(); return; }
    if (inRect(rDodge(), x, y)) { dodge(); return; }
    if (cur().special && inRect(rSpecial(), x, y)) { special(); return; }
    if (SAVE.set.cam == 4 && x > SW * .5f && y < SH * .6f && orbId < 0) { orbId = id; orbX = x; orbY = y; return; }
    if (stick.id < 0 && x < SW * .55f) { stick.id = id; stick.ox = stickCX(); stick.oy = stickCY(); float dx = x - stick.ox, dy = y - stick.oy, R2 = 9 * U, len = std::max(1e-4f, std::hypot(dx, dy)), k = std::min(1.f, len / R2); stick.x = dx / len * k; stick.y = dy / len * k; }
  } else if (action == 1) {
    if (id == stick.id) { float dx = x - stick.ox, dy = y - stick.oy, R2 = 9 * U, len = std::max(1e-4f, std::hypot(dx, dy)), k = std::min(1.f, len / R2); stick.x = dx / len * k; stick.y = dy / len * k; }
    else if (id == leverId) { Rect l = rLever(); S.throttle = clampf(1 - (y - l.y) / l.h, 0, 1); }
    else if (id == orbId) { S.orbYaw -= (x - orbX) * .009f; S.orbPit = clampf(S.orbPit + (y - orbY) * .006f, -.25f, 1.3f); orbX = x; orbY = y; }
  } else {
    if (id == stick.id) stick = Stick(); if (id == boostId) { btnBoost = false; boostId = -1; } if (id == gunId) { btnGun = false; gunId = -1; } if (id == zapId) { btnZap = false; zapId = -1; } if (id == orbId) orbId = -1; if (id == leverId) leverId = -1;
  }
}
