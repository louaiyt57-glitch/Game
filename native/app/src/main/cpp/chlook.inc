// ---- chlook.inc (owner: graphics): chapter visual identity on top of the maps, chapter card backgrounds, boss portraits. Contract version: stand-ins.
static void chapterLook(int ch) { (void)ch; }
static void drawChapterCard(int ch, float t, float a) { (void)t; fillRect(0, 0, (float)SW, (float)SH, rgba(mixC(0x0b1222, chAccent(ch), .18f), .92f * a)); }
static unsigned bossPortrait(int id) { (void)id; return 0; }
static void chlookForgetGl() {}
