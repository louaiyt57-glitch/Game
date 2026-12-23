// ---- bosstab.inc (owner: bosses): the 20 bosses. Contract version: names, titles, colours and models are final;
// hp / points are first guesses and the chapter 2-4 bosses still borrow the chapter-1 behaviour (bossai.inc uses id % ORB_N) until the bosses worker lands.
enum { ORB_N = 5 };   // the five orb models of chapter 1
struct BossDef { const char* name; const char* title; float hp, R; int pts; uint32_t col; int model; };
static const BossDef BOSSD[BOSS_N] = {
  {"AEGIS", "THE GUARDIAN", 320, 30, 4000, 0x4aa8ff, 0},     {"THORN", "THE TRICKSTER", 360, 31, 5000, 0x8aff40, 1},  {"FORGE", "THE BRUTE", 400, 31, 6000, 0xffa02a, 2},
  {"TYRANT", "THE SNIPER", 440, 34, 7500, 0xff3050, 3},      {"ORACLE", "THE MYSTIC", 500, 33, 9000, 0xc060ff, 4},
  {"SIROCCO", "THE WHIRLWIND", 560, 32, 10000, 0xffd27a, 5}, {"MIRAGE", "THE ILLUSIONIST", 580, 31, 10500, 0x40f0e0, 6}, {"GLACIER", "THE ICE FORTRESS", 680, 36, 11000, 0xb8f0ff, 7},
  {"TEMPEST", "THE STORM", 620, 33, 11500, 0xfff23a, 8},      {"BOREAS", "THE NORTH WIND", 760, 38, 13000, 0xd8e0ff, 9},
  {"MAGMAW", "THE DRILL", 780, 35, 14000, 0xff5a14, 10},     {"HYDRA", "THE MANY-HEADED", 820, 38, 14500, 0x3dffb0, 11}, {"SCORPIO", "THE STINGER", 800, 35, 15000, 0xffb81c, 12},
  {"WARDEN", "THE FORTRESS", 900, 40, 15500, 0xff6a8a, 13},  {"COLOSSUS", "THE IRON TITAN", 1000, 42, 17000, 0xffe8a0, 14},
  {"SPECTRE", "THE PHANTOM", 960, 34, 18000, 0xb0ffd8, 15},  {"ECLIPSE", "THE DARK SUN", 1040, 40, 19000, 0xff3cd0, 16}, {"NEXUS", "THE LATTICE", 1080, 38, 20000, 0x7a6aff, 17},
  {"LEVIATHAN", "THE SKY SERPENT", 1150, 44, 21000, 0x28d8ff, 18}, {"OMEGA", "THE HEART OF THE STORM", 1400, 46, 30000, 0xffffff, 19}};
static int bossClampId(int id) { return std::max(0, std::min(BOSS_N - 1, id)); }
static const char* bossNameOf(int id) { return BOSSD[bossClampId(id)].name; }
static const char* bossTitleOf(int id) { return BOSSD[bossClampId(id)].title; }
static uint32_t bossColOf(int id) { return BOSSD[bossClampId(id)].col; }
static float bossROf(int id) { return BOSSD[bossClampId(id)].R; }
