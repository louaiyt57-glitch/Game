// ---- sfx.inc (owner: sound): sound hooks the other workers call (see iface.inc). Contract version: mapped onto today's one-shots.
static int gSong = MU_MENU;
static void sSetSong(int song) { gSong = song; }
static void sAbility(int kind, int stage) { (void)kind; if (stage == 0) sAlarm(); else sShell(); }
static void sBossIntro(int id) { (void)id; sBossWarn(); }
static void sBossPhase(int phase) { (void)phase; sAlarm(); }
static void sBossDown(int id) { (void)id; sBoom(3.f); sWin(); }
static void sChapterCard(int ch) { (void)ch; sPing(); }
static void sChapterClear() { sWin(); }
static void sUi(int k) { if (k == UI_LOCKED) sFail(); else if (k == UI_STAR) sPing(); }
static void sLoop(int id, float gain) { (void)id; (void)gain; }
