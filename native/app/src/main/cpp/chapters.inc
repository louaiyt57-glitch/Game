// ---- chapters.inc (owner: campaign): the campaign layout, its rules and the campaign screen state. 4 chapters x 5 bosses; every boss block is
// 2 normal stages + 1 boss stage (MS_BOSS, "Intercept") = 60 stages. g = global stage 1..60 (S.level in a campaign run).
// ui.inc (menus) draws every screen and handles taps; this file decides what opens when (chapter card, chapter clear, ending, credits).
struct ChapterDef { const char* name; const char* sub; uint32_t accent; int map[BOSSES_PER_CH]; uint8_t ms[STAGES_PER_CH]; float eff0, eff1; int song, bossSong;
                    float gunship, phantom, lead, missK, jetSpd; int tanks; };   // wave mix: gunship / phantom share of the jets, tank shot lead (0..1), jet missile rate, jet speed, extra tanks
static const ChapterDef CH[CH_N] = {
  {"GOLDEN FRONTIER", "Green hills, open sea and a golden sunset", 0xffb04a, {0, 8, 0, 5, 5},
   {MS_STRIKE, MS_DEFEND, MS_BOSS, MS_STRIKE, MS_RACE, MS_BOSS, MS_ESCORT, MS_STRIKE, MS_BOSS, MS_DEFEND, MS_STRIKE, MS_BOSS, MS_ESCORT, MS_RACE, MS_BOSS}, 1, 12, MU_CH1, MU_BOSS1,
   0.f, .35f, .5f, .8f, 1.f, 0},
  {"STORM WASTES", "Sand storms and frozen peaks", 0x7ad0ff, {1, 1, 2, 2, 2},
   {MS_STRIKE, MS_ESCORT, MS_BOSS, MS_DEFEND, MS_STRIKE, MS_BOSS, MS_RACE, MS_ESCORT, MS_BOSS, MS_STRIKE, MS_DEFEND, MS_BOSS, MS_ESCORT, MS_STRIKE, MS_BOSS}, 9, 20, MU_CH2, MU_BOSS2,
   .2f, .4f, 1.f, 1.f, 1.f, 0},
  {"FIRE RING", "Black ash, lava lakes and crimson cliffs", 0xff6a3a, {4, 7, 7, 4, 4},
   {MS_DEFEND, MS_STRIKE, MS_BOSS, MS_ESCORT, MS_RACE, MS_BOSS, MS_STRIKE, MS_DEFEND, MS_BOSS, MS_ESCORT, MS_STRIKE, MS_BOSS, MS_DEFEND, MS_ESCORT, MS_BOSS}, 16, 27, MU_CH3, MU_BOSS3,
   .25f, .45f, 1.f, 1.3f, 1.f, 1},
  {"NIGHT CITADEL", "Night ridges and the last canyon", 0xb070ff, {3, 3, 6, 6, 3},
   {MS_STRIKE, MS_ESCORT, MS_BOSS, MS_RACE, MS_DEFEND, MS_BOSS, MS_ESCORT, MS_STRIKE, MS_BOSS, MS_DEFEND, MS_RACE, MS_BOSS, MS_STRIKE, MS_ESCORT, MS_BOSS}, 22, 34, MU_CH4, MU_BOSS4,
   .25f, .45f, 1.f, 1.3f, 1.08f, 1}};
static const int CH_BONUS = 1000, ENDING_BONUS = 5000;   // coins: the first clear of chapter c pays CH_BONUS * (c + 1); the ending pays ENDING_BONUS once
static int gCampScreen = CS_NONE, gCampSelCh = 0, gCampBonus = 0; static float gCampScreenT = 0;   // gCampBonus: coins the chapter clear / ending just paid (0 on a replay)
static int campIdx(int g) { return (std::max(1, g) - 1) % CAMP_STAGES; }
static int campCh(int g) { return campIdx(g) / STAGES_PER_CH; }
static int campStageInCh(int g) { return campIdx(g) % STAGES_PER_CH + 1; }
static int campSlot(int g) { return (campStageInCh(g) - 1) / STAGES_PER_BOSS; }
static bool campIsBoss(int g) { return g > 0 && campStageInCh(g) % STAGES_PER_BOSS == 0; }
static int campBoss(int g) { return campCh(g) * BOSSES_PER_CH + campSlot(g); }
static int campMap(int g) { return CH[campCh(g)].map[campSlot(g)]; }
static int campTanks(int g) { return CH[campCh(g)].tanks; }
static int campMission(int g) { return CH[campCh(g)].ms[campStageInCh(g) - 1]; }
static float campEff(int g) { const ChapterDef& c = CH[campCh(g)]; return c.eff0 + (c.eff1 - c.eff0) * (campStageInCh(g) - 1) / (STAGES_PER_CH - 1.f) + 12.f * ((std::max(1, g) - 1) / CAMP_STAGES); }
static std::string campLabel(int g) { return std::to_string(campCh(g) + 1) + "-" + std::to_string(campStageInCh(g)); }   // "2-5": chapter - stage
static bool inCampRun() { return S.mode == MD_CAMPAIGN && (S.state == 1 || S.state == 2); }
static int curChapter() {
  if (inCampRun()) return campCh(S.level);
  if (gCampScreen == CS_CHAPTERS || gCampScreen == CS_STAGES) return gCampSelCh;
  return campCh(SAVE.sel);
}
static const ChapterDef& runCh() { return CH[S.mode == MD_CAMPAIGN ? campCh(S.level) : 0]; }   // wave mix of the stage in play
static const char* chName(int c) { return CH[std::max(0, std::min(CH_N - 1, c))].name; }
static const char* chSub(int c) { return CH[std::max(0, std::min(CH_N - 1, c))].sub; }
static uint32_t chAccent(int c) { return CH[std::max(0, std::min(CH_N - 1, c))].accent; }
static int campScreen() { return gCampScreen; }

// ---------- campaign <-> menus
static void startRun(); static void nextLevel(); static void leaveToMenu();   // play.inc (campaign flow)
static int campChapterOpen() { return campCh(std::max(1, std::min<int>(CAMP_STAGES, SAVE.top))); }   // chapter c opens once top >= 15c + 1
static bool campUnlocked(int g) { return g >= 1 && g <= std::min<int>(CAMP_STAGES, SAVE.top); }
static int campStars(int g) { return g >= 1 && g <= CAMP_STAGES ? SAVE.cstars[g - 1] : 0; }
static float campBestTime(int g) { return g >= 1 && g <= CAMP_STAGES ? SAVE.ctime[g - 1] : 0.f; }
static int campSelChapter() { return gCampSelCh; }
static void campSetSelChapter(int c) { gCampSelCh = std::max(0, std::min(campChapterOpen(), c)); }
static void campOpen(int cs) {
  if (cs == CS_CHAPTERS && gCampScreen != CS_STAGES) gCampSelCh = std::min(campChapterOpen(), campCh(SAVE.sel));
  gCampScreen = cs; gCampScreenT = S.t;
  if (cs == CS_CARD) { int c = curChapter(); SAVE.cardsSeen |= 1 << c; sChapterCard(c); }
  else if (cs == CS_CLEAR) sChapterClear();
}
static void campStartStage(int g) {   // the Stages screen: start a campaign run at stage g
  if (!campUnlocked(g)) { sUi(UI_LOCKED); return; }
  SAVE.mode = MD_CAMPAIGN; SAVE.sel = g; gCampScreen = CS_NONE; saveGame(); startRun();
}
static void campNextFromCard() {   // tap through a chapter card / chapter clear / ending / credits
  switch (gCampScreen) {
    case CS_CARD: gCampScreen = CS_NONE; S.pause = false; break;                 // the stage is already built behind the card: fly
    case CS_CLEAR: gCampScreen = CS_NONE; S.pause = false; nextLevel(); break;   // the next chapter's first stage (nextLevel opens its card)
    case CS_ENDING: campOpen(CS_CREDITS); break;
    case CS_CREDITS: leaveToMenu(); break;
    default: gCampScreen = CS_NONE; break;
  }
}
static bool campBack() {   // Android back: one campaign screen back
  switch (gCampScreen) {
    case CS_STAGES: gCampScreen = CS_CHAPTERS; return true;
    case CS_CHAPTERS: gCampScreen = CS_NONE; return true;
    case CS_ENDING: campOpen(CS_CREDITS); return true;
    case CS_CARD: case CS_CLEAR: case CS_CREDITS: leaveToMenu(); return true;
    default: return false;
  }
}
// a stage was cleared (results panel): checkpoint, stars and best time. True when this was the first clear of the stage.
static bool campRecordClear(int g, int stars, float secs) {
  if (g < 1 || g > CAMP_STAGES) return false;
  bool first = SAVE.cstars[g - 1] == 0;   // never cleared before (a cleared stage always holds at least one star)
  SAVE.top = std::max(SAVE.top, std::min<int>(CAMP_STAGES, g + 1)); SAVE.sel = std::min<int>(CAMP_STAGES, g + 1);
  uint8_t& st = SAVE.cstars[g - 1]; st = (uint8_t)std::max<int>(st, std::max(0, std::min(3, stars)));
  float& bt = SAVE.ctime[g - 1]; float t = std::max(1.f, std::round(secs)); if (bt <= 0 || t < bt) bt = t;
  return first;
}
// after the results of stage g: true when a campaign screen takes over (chapter clear after a fifth boss, the ending after OMEGA)
static bool campAfterResults(int g, bool firstClear) {
  gCampBonus = 0;
  if (g == CAMP_STAGES) {   // OMEGA fell: the ending, then the credits; every chapter stays open
    if (!SAVE.ending) { SAVE.ending = 1; gCampBonus = ENDING_BONUS + CH_BONUS * CH_N; SAVE.coins += gCampBonus; S.runCoins += gCampBonus; }
    SAVE.sel = CAMP_STAGES; saveGame(); S.pause = true; campOpen(CS_ENDING); return true;
  }
  if (campStageInCh(g) == STAGES_PER_CH) {   // the chapter's fifth boss: chapter clear
    if (firstClear) { gCampBonus = CH_BONUS * (campCh(g) + 1); SAVE.coins += gCampBonus; S.runCoins += gCampBonus; }
    saveGame(); S.pause = true; campOpen(CS_CLEAR); return true;
  }
  return false;
}
