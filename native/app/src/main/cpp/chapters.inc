// ---- chapters.inc (owner: campaign): the campaign layout. 4 chapters x 5 bosses; every boss block is 2 normal stages + 1 boss stage = 60 stages.
// g = global stage 1..60 (S.level in a campaign run). Contract version: the layout is final, the menus / saves / MS_BOSS mission come with the campaign worker.
struct ChapterDef { const char* name; const char* sub; uint32_t accent; int map[BOSSES_PER_CH]; uint8_t ms[STAGES_PER_CH]; float eff0, eff1; int song, bossSong; };
static const ChapterDef CH[CH_N] = {
  {"GOLDEN FRONTIER", "Green hills, open sea and a golden sunset", 0xffb04a, {0, 8, 0, 5, 5},
   {MS_STRIKE, MS_DEFEND, MS_BOSS, MS_STRIKE, MS_RACE, MS_BOSS, MS_ESCORT, MS_STRIKE, MS_BOSS, MS_DEFEND, MS_STRIKE, MS_BOSS, MS_ESCORT, MS_RACE, MS_BOSS}, 1, 12, MU_CH1, MU_BOSS1},
  {"STORM WASTES", "Sand storms and frozen peaks", 0x7ad0ff, {1, 1, 2, 2, 2},
   {MS_STRIKE, MS_ESCORT, MS_BOSS, MS_DEFEND, MS_STRIKE, MS_BOSS, MS_RACE, MS_ESCORT, MS_BOSS, MS_STRIKE, MS_DEFEND, MS_BOSS, MS_ESCORT, MS_STRIKE, MS_BOSS}, 9, 20, MU_CH2, MU_BOSS2},
  {"FIRE RING", "Black ash, lava lakes and crimson cliffs", 0xff6a3a, {4, 7, 7, 4, 4},
   {MS_DEFEND, MS_STRIKE, MS_BOSS, MS_ESCORT, MS_RACE, MS_BOSS, MS_STRIKE, MS_DEFEND, MS_BOSS, MS_ESCORT, MS_STRIKE, MS_BOSS, MS_DEFEND, MS_ESCORT, MS_BOSS}, 16, 27, MU_CH3, MU_BOSS3},
  {"NIGHT CITADEL", "Night ridges and the last canyon", 0xb070ff, {3, 3, 6, 6, 3},
   {MS_STRIKE, MS_ESCORT, MS_BOSS, MS_RACE, MS_DEFEND, MS_BOSS, MS_ESCORT, MS_STRIKE, MS_BOSS, MS_DEFEND, MS_RACE, MS_BOSS, MS_STRIKE, MS_ESCORT, MS_BOSS}, 22, 34, MU_CH4, MU_BOSS4}};
static int gCampScreen = CS_NONE;
static int campIdx(int g) { int i = (std::max(1, g) - 1) % CAMP_STAGES; return i; }
static int campCh(int g) { return campIdx(g) / STAGES_PER_CH; }
static int campStageInCh(int g) { return campIdx(g) % STAGES_PER_CH + 1; }
static int campSlot(int g) { return (campStageInCh(g) - 1) / STAGES_PER_BOSS; }
static bool campIsBoss(int g) { return g > 0 && campStageInCh(g) % STAGES_PER_BOSS == 0; }
static int campBoss(int g) { return campCh(g) * BOSSES_PER_CH + campSlot(g); }
static int campMap(int g) { return CH[campCh(g)].map[campSlot(g)]; }
static int campMission(int g) { int m = CH[campCh(g)].ms[campStageInCh(g) - 1]; return m == MS_BOSS ? MS_STRIKE : m; }   // contract: boss stages are strikes until the campaign worker adds MS_BOSS
static float campEff(int g) { const ChapterDef& c = CH[campCh(g)]; return c.eff0 + (c.eff1 - c.eff0) * (campStageInCh(g) - 1) / (STAGES_PER_CH - 1.f) + 12.f * ((std::max(1, g) - 1) / CAMP_STAGES); }
static int curChapter() { return campCh(S.mode == MD_CAMPAIGN && S.state != 0 ? S.level : SAVE.stage); }
static const char* chName(int c) { return CH[std::max(0, std::min(CH_N - 1, c))].name; }
static const char* chSub(int c) { return CH[std::max(0, std::min(CH_N - 1, c))].sub; }
static uint32_t chAccent(int c) { return CH[std::max(0, std::min(CH_N - 1, c))].accent; }
static int campScreen() { return gCampScreen; }
static bool campBack() { return false; }
// contract stand-ins for the menus <-> campaign functions (campaign replaces them)
static void campOpen(int cs) { gCampScreen = cs; }
static int campChapterOpen() { return campCh(std::max(1, SAVE.stage)); }
static bool campUnlocked(int g) { return g >= 1 && g <= std::max(1, SAVE.stage); }
static int campStars(int g) { (void)g; return 0; }
static float campBestTime(int g) { (void)g; return 0.f; }
static int gCampSelCh = 0;
static int campSelChapter() { return gCampSelCh; }
static void campSetSelChapter(int c) { gCampSelCh = std::max(0, std::min(CH_N - 1, c)); }
static void campStartStage(int g) { SAVE.stage = std::max(1, g); gCampScreen = CS_NONE; }
static void campNextFromCard() { gCampScreen = CS_NONE; }
