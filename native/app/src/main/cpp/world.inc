// ---- game data tables, save data, procedural world generation (port of makeGen/genCell), targets, chunks
enum { SP_NONE, SP_CLONE, SP_NOVA, SP_WARP };
struct Rocket { const char* id; const char* name; const char* perk; int cost; uint32_t body, acc; float speed, boost, turn; int hull; float use, regen, dcd, hit, girth, flame, nose; int special; const char* sname; float cd; bool aoe; int st[3]; };
static const Rocket RK[] = {
  {"falcon", "Falcon", "Balanced fast fighter. Blue delta wings, easy to fly.", 0, 0xc4cbd4, 0x56677c, 38, 70, 1.05f, 3, .4f, .18f, 1.3f, 1.15f, 1, 1, 1, SP_NONE, "", 0, false, {4, 4, 3}},
  {"crimson", "Crimson", "Heavy gunship: hull 6, every kill also blasts nearby targets. Slow to turn.", 500, 0x6c747e, 0x9a4a3c, 33, 60, .8f, 6, .4f, .18f, 1.3f, 1.2f, 1, 1, 1, SP_NONE, "", 0, true, {2, 2, 5}},
  {"viper", "Viper", "Strike fighter: boost burns 40% less and refills fast. SPECIAL: 3 homing clones.", 900, 0x8c978b, 0x4a6650, 37, 92, 1.1f, 3, .24f, .32f, 1.3f, 1.15f, 1, 1.4f, 1, SP_CLONE, "CLONE", 12, false, {4, 5, 2}},
  {"wraith", "Wraith", "Stealth crescent: tiny hitbox, dodge ready in 0.6 s. SPECIAL: 2.5 s phase warp.", 1400, 0x2e323c, 0x6f6a8c, 38, 66, 1.15f, 3, .4f, .18f, .6f, .7f, .9f, 1, 1.3f, SP_WARP, "WARP", 15, false, {4, 5, 2}},
  {"titan", "Titan", "Twin-boom bomber: hull 5, huge engines. SPECIAL: nova shockwave wipes out all close targets.", 1900, 0xa89c84, 0x5c503c, 34, 62, .85f, 5, .4f, .18f, 1.3f, 1.15f, 1, 1.2f, 1, SP_NOVA, "NOVA", 18, false, {2, 2, 5}}};
static const int RK_N = 5;
static const uint32_t AF_FLAME[RK_N] = {0x8cc8ff, 0xff7a24, 0xffa340, 0xb890ff, 0xffa81c};   // every airframe burns in its own colour at the nozzle; the tip cools to orange
#include "parts.inc"

enum { MK_STD, MK_BLOCKY, MK_METRO, MK_CITY, MK_GAUNT, MK_MAZE, MK_ISLAND, MK_LAND };   // MK_LAND: the procedural terrain worlds (every map now)
enum { GK_NONE, GK_GRASS, GK_SAND, GK_SNOW, GK_UNUSED, GK_ROAD, GK_SEA };
enum { WX_DUST, WX_SAND, WX_SNOW, WX_SPARK, WX_LEAF, WX_UNUSED, WX_SPRAY };
struct MapDef { const char* name; const char* sub; int kind; uint32_t sky[5]; uint32_t fog; float fd; uint32_t hemiS, hemiG; float hemiI; uint32_t sunC; float sunI;
  uint32_t ground; int gk; uint32_t walls[4]; uint32_t conc, dark, rust, lit, wdark, tank; float mix[5]; int wx; float wr; };
static const MapDef MAPS[] = {
  {"Golden Highlands", "Green hills · blue lakes · golden haze", MK_LAND, {0x1f5cb0, 0x74acE2, 0xe6e2d6, 0xc9bda8, 0x7a6858}, 0xccccc8, .0033f, 0x9ab4d0, 0x5a4034, .95f, 0xffca92, 1.25f, 0x34363a, GK_NONE, {0x8a8f94, 0x5a6168, 0x8f7a68, 0x65707c}, 0x7c8085, 0x1c2024, 0x9a4a28, 0xffc060, 0x1b2430, 0x58623f, {.26f, .62f, .76f, .86f, .91f}, WX_DUST, 14},
  {"Dune Sea", "Dunes · mesas · oasis lakes", MK_LAND, {0x2467b8, 0x8cbce4, 0xf4e2bc, 0xd8b078, 0xa07a48}, 0xe2bf8c, .0034f, 0xb4d2f0, 0x8a5c3c, .62f, 0xfff0d0, .95f, 0xd2a867, GK_SAND, {0xc9a06a, 0xb48a58, 0xd8b484, 0x9c7a50}, 0xb09270, 0x3a2e24, 0x9a4a22, 0xffe0a0, 0x2c2016, 0x6f6a45, {.14f, .58f, .76f, .88f, .93f}, WX_SAND, 40},
  {"Frostbite", "Snow peaks · frozen lakes", MK_LAND, {0x174a86, 0x5b95cf, 0xcfe2f6, 0xa8c4e0, 0x6f93b0}, 0xa9c4e0, .0040f, 0xb0cef0, 0x7a8a9c, .62f, 0xfff0d8, 1.05f, 0xc9d9ea, GK_SNOW, {0x7d8c9c, 0x4e6074, 0x93a5b6, 0xb0bcc7}, 0x8c99a6, 0x28323e, 0xb04a30, 0xffd890, 0x1b2a3a, 0x3f5f7a, {.2f, .5f, .66f, .82f, .94f}, WX_SNOW, 55},
  {"Midnight Peaks", "Moonlit ridges · dark lakes", MK_LAND, {0x060a12, 0x0e1a28, 0x3c5262, 0x1a2831, 0x070a0e}, 0x25343f, .0030f, 0x5f7188, 0x2a3136, 1.f, 0xc6d6ee, 1.10f, 0x15101f, GK_NONE, {0x2c2c60, 0x1c3a6c, 0x4a2870, 0x204c78}, 0x383566, 0x0b0918, 0xff2f8a, 0x28f0ff, 0x0a0a22, 0x6a2a9a, {.34f, .5f, .62f, .76f, .88f}, WX_DUST, 10},
  {"Golden Highlands", "Green hills · blue lakes · golden haze", MK_LAND, {0x1f5cb0, 0x74acE2, 0xe6e2d6, 0xc9bda8, 0x7a6858}, 0xccccc8, .0033f, 0x9ab4d0, 0x5a4034, .95f, 0xffca92, 1.25f, 0x34363a, GK_NONE, {0x8a8f94, 0x5a6168, 0x8f7a68, 0x65707c}, 0x7c8085, 0x1c2024, 0x9a4a28, 0xffc060, 0x1b2430, 0x58623f, {.26f, .62f, .76f, .86f, .91f}, WX_DUST, 14},   // 4: retired (MAP_GONE), a stand-in so that the numbers of the others stay
  {"Sunset Valley", "Autumn woods · wide lakes · sunset", MK_LAND, {0x2e4a72, 0x8296ae, 0xf2bc8a, 0xb48c78, 0x3c3636}, 0xb69a8c, .0032f, 0xa6b0cc, 0x4c4038, .95f, 0xffb87c, 1.32f, 0x1e2026, GK_ROAD, {0x3c4a64, 0x2c3a54, 0x5a5a78, 0x3e5068}, 0x59607a, 0x14161e, 0xb04a6a, 0xffd890, 0x10182a, 0x4a5a6a, {.6f, .76f, .88f, .95f, 1}, WX_LEAF, 12},
  {"The Gauntlet", "Winding canyon · hardest", MK_LAND, {0x34495a, 0x6a7f8e, 0xbcc8ca, 0x7e8a8e, 0x2c3436}, 0x98a4a8, .0036f, 0xaabac6, 0x3e4440, .95f, 0xffeedc, 1.02f, 0x16242a, GK_NONE, {0x424e56, 0x343e46, 0x56626a, 0x3a464e}, 0x4c585e, 0x10181c, 0xff6a1a, 0x40ffe0, 0x0a1416, 0x2a4a3a, {.5f, .6f, .7f, .8f, .9f}, WX_DUST, 16},
  {"Razor Badlands", "Red buttes · cliffs", MK_LAND, {0x2c5e9c, 0x84acd0, 0xeacfb0, 0xc29c7c, 0x704c3a}, 0xd2b496, .0032f, 0xaac0e0, 0x7e543e, .75f, 0xffe0b6, 1.15f, 0x1a0a10, GK_NONE, {0x4c3c46, 0x3a2c36, 0x5a4a54, 0x403440}, 0x5a4a52, 0x14080c, 0xffb020, 0xff4060, 0x10060a, 0x6a2a3a, {.5f, .6f, .7f, .8f, .9f}, WX_SAND, 20},
  {"Archipelago", "Open sea · islands · coral", MK_LAND, {0x0f4aa0, 0x4a92e0, 0xd8eefa, 0x9ccaee, 0x2a6db8}, 0xb4d4ec, .0021f, 0xc4dcff, 0x4a5a3c, .78f, 0xffe6bc, 1.25f, 0x1a62ab, GK_SEA, {0xcfd6dc, 0xaab4bd, 0xe1d6c4, 0x8fa0b0}, 0x9aa0a6, 0x2a2d33, 0x7a4a30, 0xffd890, 0x1b2128, 0x4a5240, {.6f, .76f, .88f, .95f, 1}, WX_SPRAY, 14}};
static const int MAPS_N = 9, MAP_GONE = 4;   // the volcanic map was taken out at the user's wish. The numbers of the other maps stay: saves, best times and the layout of every map hang on them
static int mapStep(int i, int d) { i = ((i + d) % MAPS_N + MAPS_N) % MAPS_N; return i == MAP_GONE ? (i + (d < 0 ? MAPS_N - 1 : 1)) % MAPS_N : i; }   // the next map in the list, over the gap
#include "terrain.inc"
struct ModeDef { const char* id; const char* name; const char* sub; bool inf; };
static const ModeDef MODES[] = {{"campaign", "Campaign", "Strike, defend, escort, race · boss every 5 stages", false}, {"endless", "Endless", "Infinite map · dogfight", true}, {"free", "Free flight", "No goal · no damage", true},
  {"houses", "Camp strike", "90 s · hit the camps", true}, {"race", "Race", "10 rings · beat the clock", true}, {"open", "Open world", "Every land in one · never ends · no enemies", true}};
static const int MODES_N = 6;
enum { MD_CAMPAIGN, MD_ENDLESS, MD_FREE, MD_HOUSES, MD_RACE, MD_OPEN, MD_PVP };   // MD_OPEN is only chosen in the menu: while it runs S.mode is MD_FREE (no damage, no goal) and owOn is set
enum { MS_STRIKE, MS_DEFEND, MS_ESCORT, MS_RACE };   // campaign mission kinds (mission.inc)

struct Settings { int px = 0, fx = 2, weather = 1, shake = 1, sound = 1, sens = 100, ctrl = 4, cam = 0, cull = 1, fps = 0, shadow = 1, radar = 1, music = 1, fog = 0, lite = 0, rate = 1; };   // lite: the PERFORMANCE choice; rate: 0 = 60 frames per second, 1 = as many as the screen can show
#define BR_FOG 1
struct Save { int coins = 0; uint32_t owned = 1; int rocket = 0, map = 0, mode = 0, diff = 1; int cp = 1, stage = 1; int size = 100; int best[3] = {0, 0, 0}; float raceBest[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}; Settings set;
  std::string pname; int up[4] = {0, 0, 0, 0}; int elec = 0;   // shared upgrades: engine speed, boost, cannon damage, fire rate (0..5); electric cannon owned
  int equip[CT_N]; std::vector<uint8_t> own; Save() { for (int i = 0; i < CT_N; i++) equip[i] = -1; } };
static bool lkDirty = true;
static const int UP_MAX = 5, ELEC_COST = 3000;
static int upCost(int i);
static float upSpeedK(); static float upBoostK(); static float upDmgK(); static float upRateK();
static Save SAVE; static std::string savePath; static uint32_t owCount = 0;   // open worlds entered so far
static int landId() { return owOn ? owHere : SAVE.map; }
static void ensureOwn() { partsInit(); if (SAVE.own.size() != PARTS.size()) SAVE.own.resize(PARTS.size(), 0); }
static bool partOwned(int id) { ensureOwn(); return id >= 0 && id < (int)PARTS.size() && SAVE.own[id]; }
static int upCost(int i) { int L = SAVE.up[i]; return 250 * (L + 1) * (L + 2) / 2; }   // 250, 750, 1500, 2500, 3750
static float upSpeedK() { return pvOn ? 1.f : 1.f + .05f * SAVE.up[0]; }   // cruise speed
static float upBoostK() { return pvOn ? 1.f : 1.f + .06f * SAVE.up[1]; }   // afterburner speed (and it burns less fuel)
static float upDmgK() { return pvOn ? 1.f : 1.f + .15f * SAVE.up[2]; }     // cannon and electric damage
static float upRateK() { return pvOn ? 1.f : 1.f + .12f * SAVE.up[3]; }    // cannon rate of fire
// adaptive quality: lvl = step on the resolution ladder (play.inc). Kept in the save file, so a phone starts every run where it settled last time.
struct Perf { int lvl = 0; float sum = 0, top = 0, warm = 0, good = 0, upWait = 25, sinceUp = 1e9f, best = 1e9f; int n = 0; };   // best: the fastest window seen, tells whether the screen really runs above 60
static Perf perf; static float scrMax = 0, scrNow = 0;   // refresh rate of the screen: the highest it offers and the one it runs at (0: not known)
static void saveGame() {
  lkDirty = true;
  if (savePath.empty()) return;
  FILE* f = std::fopen(savePath.c_str(), "w"); if (!f) return;
  std::fprintf(f, "coins %d\nowned %u\nrocket %d\nmap %d\nmode %d\ndiff %d\nbest %d %d %d\n", SAVE.coins, SAVE.owned, SAVE.rocket, pvMapKeep >= 0 ? pvMapKeep : SAVE.map, SAVE.mode, SAVE.diff, SAVE.best[0], SAVE.best[1], SAVE.best[2]);
  std::fprintf(f, "stage %d %d\n", SAVE.cp, SAVE.stage); std::fprintf(f, "size %d\n", SAVE.size); std::fprintf(f, "race"); for (int i = 0; i < 12; i++) std::fprintf(f, " %.1f", SAVE.raceBest[i]);
  const Settings& s = SAVE.set; std::fprintf(f, "\nset %d %d %d %d %d %d %d %d %d %d\n", s.px, s.fx, s.weather, s.shake, s.sound, s.sens, s.ctrl, s.cam, s.cull, s.fps); std::fprintf(f, "gfx %d %d %d\nfog %d\nlite %d\nrate %d\n", s.shadow, s.radar, s.music, s.fog, s.lite, s.rate);
  std::fprintf(f, "perf %d\nworlds %u\n", perf.lvl, owCount);
  std::fprintf(f, "upg %d %d %d %d %d\n", SAVE.up[0], SAVE.up[1], SAVE.up[2], SAVE.up[3], SAVE.elec);
  if (!SAVE.pname.empty()) std::fprintf(f, "pname %s\n", [] { std::string s = SAVE.pname; for (char& c : s) if (c == ' ') c = '_'; return s; }().c_str());
  std::fprintf(f, "equip"); for (int i = 0; i < CT_N; i++) std::fprintf(f, " %d", SAVE.equip[i]);
  ensureOwn(); { int n = 0; for (uint8_t b : SAVE.own) n += b; std::fprintf(f, "\nparts %d", n); for (int i = 0; i < (int)SAVE.own.size(); i++) if (SAVE.own[i]) std::fprintf(f, " %d", i); std::fprintf(f, "\n"); }
  std::fclose(f);
}
static void loadGame() {
  FILE* f = std::fopen(savePath.c_str(), "r"); if (!f) return;
  char k[16];
  while (std::fscanf(f, "%15s", k) == 1) {
    if (!std::strcmp(k, "coins")) std::fscanf(f, "%d", &SAVE.coins);
    else if (!std::strcmp(k, "owned")) std::fscanf(f, "%u", &SAVE.owned);
    else if (!std::strcmp(k, "rocket")) std::fscanf(f, "%d", &SAVE.rocket);
    else if (!std::strcmp(k, "map")) std::fscanf(f, "%d", &SAVE.map);
    else if (!std::strcmp(k, "mode")) std::fscanf(f, "%d", &SAVE.mode);
    else if (!std::strcmp(k, "diff")) std::fscanf(f, "%d", &SAVE.diff);
    else if (!std::strcmp(k, "best")) std::fscanf(f, "%d %d %d", &SAVE.best[0], &SAVE.best[1], &SAVE.best[2]);
    else if (!std::strcmp(k, "stage")) std::fscanf(f, "%d %d", &SAVE.cp, &SAVE.stage);
    else if (!std::strcmp(k, "upg")) { std::fscanf(f, "%d %d %d %d %d", &SAVE.up[0], &SAVE.up[1], &SAVE.up[2], &SAVE.up[3], &SAVE.elec); for (int& u : SAVE.up) u = std::max(0, std::min(5, u)); }
    else if (!std::strcmp(k, "perf")) { int v = 0; if (std::fscanf(f, "%d", &v) == 1) perf.lvl = std::max(0, std::min(5, v)); }
    else if (!std::strcmp(k, "worlds")) std::fscanf(f, "%u", &owCount);
    else if (!std::strcmp(k, "pname")) { char b[16]; if (std::fscanf(f, "%15s", b) == 1) { SAVE.pname = b; for (char& c : SAVE.pname) if (c == '_') c = ' '; } }
    else if (!std::strcmp(k, "size")) std::fscanf(f, "%d", &SAVE.size);
    else if (!std::strcmp(k, "race")) { for (int i = 0; i < 12; i++) if (std::fscanf(f, "%f", &SAVE.raceBest[i]) != 1) break; }
    else if (!std::strcmp(k, "equip")) { for (int i = 0; i < CT_N; i++) if (std::fscanf(f, "%d", &SAVE.equip[i]) != 1) break; }
    else if (!std::strcmp(k, "parts")) { ensureOwn(); int n = 0; if (std::fscanf(f, "%d", &n) == 1) for (int i = 0; i < n && i < 4096; i++) { int id; if (std::fscanf(f, "%d", &id) != 1) break; if (id >= 0 && id < (int)SAVE.own.size()) SAVE.own[id] = 1; } }
    else if (!std::strcmp(k, "rate")) { int v = 1; if (std::fscanf(f, "%d", &v) == 1) SAVE.set.rate = v != 0; }
    else if (!std::strcmp(k, "lite")) { int v = 0; if (std::fscanf(f, "%d", &v) == 1) SAVE.set.lite = v != 0; }
    else if (!std::strcmp(k, "fog")) { int v = 0; if (std::fscanf(f, "%d", &v) == 1) SAVE.set.fog = std::max(0, std::min(2, v)); }
    else if (!std::strcmp(k, "gfx")) { Settings& s = SAVE.set; { int mu = 1; if (std::fscanf(f, "%d %d %d", &s.shadow, &s.radar, &mu) == 3) s.music = mu ? 1 : 0; } s.shadow = std::max(0, std::min(2, s.shadow)); s.radar = std::max(0, std::min(1, s.radar)); }
    else if (!std::strcmp(k, "set")) { Settings& s = SAVE.set; std::fscanf(f, "%d %d %d %d %d %d %d %d %d %d", &s.px, &s.fx, &s.weather, &s.shake, &s.sound, &s.sens, &s.ctrl, &s.cam, &s.cull, &s.fps); }
  }
  std::fclose(f);
  SAVE.rocket = std::max(0, std::min(RK_N - 1, SAVE.rocket)); SAVE.map = std::max(0, std::min(MAPS_N - 1, SAVE.map)); if (SAVE.map == MAP_GONE) SAVE.map = 0; SAVE.mode = std::max(0, std::min(MODES_N - 1, SAVE.mode)); if (SAVE.mode != MD_FREE && SAVE.mode != MD_OPEN) SAVE.mode = MD_CAMPAIGN; SAVE.diff = std::max(0, std::min(2, SAVE.diff)); SAVE.owned |= 1;
  SAVE.cp = std::max(1, std::min(496, SAVE.cp - (SAVE.cp - 1) % 5)); SAVE.stage = std::max(1, std::min(SAVE.cp, SAVE.stage - (SAVE.stage - 1) % 5));   // start stages are 1, 6, 11 ... up to the last boss beaten
  ensureOwn(); for (int c = 0; c < CT_N; c++) { int e = SAVE.equip[c]; if (e < -1 || e >= (int)PARTS.size() || (e >= 0 && (PARTS[e].cat != c || !SAVE.own[e]))) SAVE.equip[c] = -1; }
  lkDirty = true; SAVE.size = std::max(50, std::min(200, SAVE.size)); SAVE.set.sens = std::max(50, std::min(200, SAVE.set.sens)); aMuted = !SAVE.set.sound;
}
// ---- the airframe plus every equipped part = what the player actually flies
struct Look { Rocket R; float blast = 1, mSpd = 1, mRel = 1; uint32_t flame = 0xffa030, glass = 0x214a9c; int wing = 0, decal = 0; };
static Look composeLook(int af, int ovCat = -1, int ovId = -1) {
  ensureOwn(); Look L; L.R = RK[af]; L.flame = AF_FLAME[af % RK_N]; Rocket& R = L.R; float hit = 1;
  for (int c = 0; c < CT_N; c++) {
    int id = c == ovCat ? ovId : SAVE.equip[c]; if (id < 0 || id >= (int)PARTS.size() || (c != ovCat && !SAVE.own[id])) continue; const GearPart& p = PARTS[id];
    R.speed += p.dSpeed; R.boost += p.dBoost; R.turn += p.dTurn; R.use += p.dUse; R.regen += p.dRegen; R.hull += p.hull; hit += p.dHit;
    switch (c) { case CT_MISSILE: L.blast = p.blast; L.mSpd = p.mSpd; L.mRel = p.mRel; break; case CT_PAINT: R.body = p.col; break; case CT_ACCENT: R.acc = p.col; break;
      case CT_FLAME: L.flame = p.col; break; case CT_GLASS: L.glass = p.col; break; case CT_WING: L.wing = p.shape; break; case CT_DECAL: L.decal = p.shape; break; }
  }
  R.hit *= std::max(.55f, std::min(1.2f, hit)); R.turn = std::max(.6f, std::min(1.9f, R.turn)); R.use = std::max(.1f, R.use); R.regen = std::min(.9f, R.regen); R.hull = std::max(1, std::min(14, R.hull));
  return L;
}
static Look LK;
static bool hasElec() { return SAVE.elec || pvOn; }   // between players everybody has the same weapons
static const Look& look() { if (pvOn) { static Look P; P.R = RK[SAVE.rocket]; return P; } if (lkDirty) { LK = composeLook(SAVE.rocket); lkDirty = false; } return LK; }
static const Rocket& cur() { return look().R; }
static float Q() { static const float b[3] = {0, .5f, 1}; return b[std::max(0, std::min(2, SAVE.set.fx))]; }   // effects follow the setting only: the adaptive quality never thins them out

// ---- constants
static const int GRID = 7, OFFC = 3, CHK = 3, RACE_N = 10; static const float CELL = 84, WK = 1.7f, RING_R = 26, LODD = 260;
static const float CSIZE = CELL * WK * CHK;

// ---- materials per generation key
enum { K_W0, K_W1, K_W2, K_W3, K_CONC, K_DARK, K_RUST, K_TLEAF, K_TTRUNK, K_RMARK, K_ROOFC, K_VC, K_N };
static Mat matK[K_N], matHaz, matTower, matHouseT, matRoofT, matGround, matCityTint[5];
static GLuint texWallT[4] = {0, 0, 0, 0}, texConcT = 0, texHazT = 0, texGroundT = 0, texDarkT = 0, texRustT = 0; static int curMapIdx = -1;
static Mesh tankBody, tankTurret, beaconTall, beaconSmall; static bool tankBuilt = false;

struct AABB { float x0, x1, y0, y1, z0, z1; };
enum { PT_NORMAL, PT_BEACON, PT_RING };
struct Part { Mesh* mesh = nullptr; Mesh own; bool owns = false; Mat mat; M4 local; int type = PT_NORMAL; bool visible = true; float spin = 0, ringY = 0; const Mesh* lo = nullptr; };
struct Target {
  float px = 0, pz = 0, sc = 1, ysc = 1, rotY = 0, rotZ = 0, gy = 0, pitch = 0;   // gy: ground height under the target (final units)
  std::vector<Part> parts; int roofPart = -1;
  bool alive = true, tank = false, house = false, deco = false, visible = true, hasB0 = false, isCity = false, lo = false;
  float cT = -1, dust = 0, tilt = 0, h = 0, w = 0, d = 0, hf = 1, tiltNow = 0, smolder = 0, sm = 0, hitCd = 0, cy0 = 0;
  int hp = 0, maxHp = 0, ty = 0;
  AABB b{}, b0{}; V3 center; std::string nm;   // nm: 'Ship' / 'Plane' / 'Car' for toasts
  // tank
  bool axisX = false; float lane = 0, a = 0, b2 = 0, u = 0, sp = 10, ph = 0, puff = 0; int dir = 1; float turAng = 0;
  float gunCd = 2.5f, armor = 1.f, aimA = 0; bool aimInit = false; float chg = 0; V3 chgP;   // tank gun (enemy.inc); chg: wind-up before a shot, chgP: the point it fires at
  void release() { for (auto& p : parts) if (p.owns) p.own.release(); parts.clear(); }
};
struct StaticMesh { Mesh m; int key; bool vis = true; };
#include "flora.inc"
struct Chunk { int ci = 0, cj = 0; std::string id; std::vector<StaticMesh> meshes; std::vector<TreeCell> trees; std::vector<AABB> ob; std::vector<Target*> tg; float ox = 0, oz = 0; };   // ox, oz: how far the origin has moved since its meshes were made (open world)
static std::vector<Chunk*> chunks; static std::vector<Target*> targets;
static bool infActive = false; struct RaceRing { V3 pos, dir; float scl = 1; Mesh m; bool vis = false; float alpha = .5f; uint32_t col = 0x2ad0ff; };
static std::vector<RaceRing> raceRings; static std::vector<V3> course; static Mesh ringMesh;

// ---- city meshes (shared)
static Mesh cityMesh[3][2]; static bool cityBuilt = false;
static void buildCity() {
  if (cityBuilt) return; cityBuilt = true;
  for (int t = 0; t < 3; t++) for (int lod = 0; lod < 2; lod++) {
    const CityMesh& cm = lod ? CITY_B[t].lo : CITY_B[t].hi; std::vector<Vert> v; v.reserve(cm.ni);
    for (int i = 0; i + 2 < cm.ni; i += 3) {
      V3 p[3]; uint32_t c[3];
      for (int k = 0; k < 3; k++) { int ix = cm.i[i + k]; p[k] = V3(cm.p[ix * 3] / 1000.f, cm.p[ix * 3 + 1] / 1000.f, cm.p[ix * 3 + 2] / 1000.f); c[k] = (cm.k[ix * 3] << 16) | (cm.k[ix * 3 + 1] << 8) | cm.k[ix * 3 + 2]; }
      V3 n = (p[1] - p[0]).cross(p[2] - p[0]).norm();
      for (int k = 0; k < 3; k++) v.push_back({p[k].x, p[k].y, p[k].z, n.x, n.y, n.z, 0, 0, (uint8_t)(c[k] >> 16), (uint8_t)(c[k] >> 8), (uint8_t)c[k], 255});
    }
    cityMesh[t][lod] = makeMesh(v);
  }
}
// ---- procedural houses (5 types x 3 variants), flat-shaded vertex colours
struct HouseGeo { Mesh m; float w = 0, d = 0, h = 0; int hp = 0; bool built = false; };
static HouseGeo houseGeos[5][3];
typedef int C3[3];
static void hBox(std::vector<Vert>& o, float x, float y, float z, float w, float h, float d, const int* col) {
  uint32_t c = (col[0] << 16) | (col[1] << 8) | col[2];
  emitCol(o, V3(x - w / 2, y, z - d / 2), V3(x + w / 2, y + h, z + d / 2), c);
}
static void hGable(std::vector<Vert>& o, float x, float y, float z, float w, float h, float d, const int* col) {
  uint32_t c = (col[0] << 16) | (col[1] << 8) | col[2];
  float x0 = x - w / 2, x1 = x + w / 2, z0 = z - d / 2, z1 = z + d / 2, ym = y + h;
  pushTri(o, V3(x0, y, z1), V3(x1, y, z1), V3(x1, ym, z), c); pushTri(o, V3(x0, y, z1), V3(x1, ym, z), V3(x0, ym, z), c);
  pushTri(o, V3(x1, y, z0), V3(x0, y, z0), V3(x0, ym, z), c); pushTri(o, V3(x1, y, z0), V3(x0, ym, z), V3(x1, ym, z), c);
  pushTri(o, V3(x0, y, z0), V3(x0, y, z1), V3(x0, ym, z), c); pushTri(o, V3(x1, y, z1), V3(x1, y, z0), V3(x1, ym, z), c);
}
static HouseGeo& houseGeo(int type, int v) {
  HouseGeo& H = houseGeos[type][v]; if (H.built) return H; H.built = true;
  static const int WALL[6][3] = {{232, 224, 205}, {214, 178, 120}, {170, 186, 200}, {196, 120, 96}, {222, 206, 150}, {150, 170, 140}};
  static const int ROOF[5][3] = {{150, 70, 50}, {96, 98, 108}, {70, 92, 74}, {120, 84, 60}, {60, 70, 96}};
  static const int DK[3] = {38, 46, 60}, LT[3] = {255, 214, 120}, TR[3] = {244, 240, 230}, DOOR[3] = {96, 66, 44}, GRY[3] = {120, 122, 126};
  Rng r(900 + type * 31 + v * 7); std::vector<Vert> o;
  const int* wc = WALL[(int)(r() * 6)]; const int* rc = ROOF[(int)(r() * 5)];
  auto win = [&](float x, float y, float z, float w, float h, bool lit) { hBox(o, x, y, z, w, h, .35f, lit ? LT : DK); };
  float w, d, h; int hp;
  if (type == 0) {
    w = 15 + r() * 4; d = 11 + r() * 3; h = 6.5f + r() * 1.5f; hp = 2;
    hBox(o, 0, 0, 0, w, h, d, wc); hGable(o, 0, h, 0, w + 1.8f, 4.2f, d + 1.8f, rc);
    static const int CH[3] = {120, 100, 90}; hBox(o, w * .28f, h + 1, -d * .15f, 1.6f, 4, 1.6f, CH);
    hBox(o, -w * .2f, 0, d / 2 + .05f, 2.2f, 3.6f, .35f, DOOR);
    for (float sx : {.1f, .32f}) win(w * sx, 2.4f, d / 2 + .05f, 2.4f, 2.2f, r() < .3f);
    win(-w * .42f, 2.4f, d / 2 + .05f, 2.2f, 2.2f, r() < .3f);
    for (float sx : {-.3f, .1f, .3f}) win(w * sx, 2.4f, -d / 2 - .05f, 2.4f, 2.2f, r() < .3f);
  } else if (type == 1) {
    w = 10 + r() * 2; d = 10 + r() * 2; h = 14 + r() * 3; hp = 3;
    hBox(o, 0, 0, 0, w, h, d, wc); hBox(o, 0, h, 0, w + 1, .9f, d + 1, TR); hBox(o, -w * .2f, h + .9f, 0, 2.4f, 1.4f, 2.4f, GRY);
    hBox(o, 0, 0, d / 2 + .05f, 2, 3.4f, .35f, DOOR); hBox(o, 0, 0, d / 2 + .9f, 3.4f, .6f, 1.8f, TR);
    for (int row = 0; row < 3; row++) for (float sx : {-.26f, .26f}) win(w * sx, 4.2f + row * 3.4f, d / 2 + .05f, 2, 2.2f, r() < .25f);
    for (int row = 0; row < 3; row++) for (float sx : {-.26f, .26f}) win(w * sx, 4.2f + row * 3.4f, -d / 2 - .05f, 2, 2.2f, r() < .25f);
  } else if (type == 2) {
    w = 17 + r() * 3; d = 11 + r() * 2; h = 8; hp = 2;
    static const int GR[3] = {90, 93, 98}; hBox(o, 0, 0, 0, w, h, d, wc); hBox(o, 0, h, 0, w + .4f, .5f, d + .4f, GR);
    hBox(o, -w * .12f, 1, d / 2 + .05f, w * .55f, 3.2f, .35f, LT); hBox(o, w * .3f, 0, d / 2 + .05f, 2.2f, 3.4f, .35f, DOOR);
    static const int AW[3][3] = {{196, 50, 40}, {40, 110, 170}, {60, 140, 80}}; hBox(o, -w * .12f, 4.4f, d / 2 + 1.1f, w * .62f, .4f, 2.4f, AW[(int)(r() * 3)]);
    for (float sx : {-.3f, 0.f, .3f}) win(w * sx, 5.4f, d / 2 + .05f, 2.2f, 1.8f, r() < .3f);
    static const int SG[2][3] = {{240, 200, 60}, {230, 230, 230}}; hBox(o, 0, h + .5f, d / 2 - .4f, w * .5f, 1.6f, .5f, SG[(int)(r() * 2)]);
  } else if (type == 3) {
    w = 24 + r() * 4; d = 16 + r() * 3; h = 8 + r() * 1.5f; hp = 3;
    static const int WH[3][3] = {{150, 160, 170}, {170, 150, 130}, {140, 150, 140}}, GB[3] = {96, 98, 108}, DR[3] = {88, 96, 110};
    hBox(o, 0, 0, 0, w, h, d, WH[(int)(r() * 3)]); hGable(o, 0, h, 0, w + 1, 2.6f, d + 1, GB);
    hBox(o, -w * .2f, 0, d / 2 + .05f, 6, 5.2f, .35f, DR);
    for (int i = 0; i < 5; i++) win(-w * .4f + i * w * .2f, 6.4f, d / 2 + .05f, 2.2f, 1.2f, false);
  } else {
    w = 19 + r() * 3; d = 13 + r() * 2; h = 20 + r() * 5; hp = 4;
    static const int GR[3] = {90, 93, 98}, B1[3] = {150, 100, 70}, B2[3] = {160, 162, 166};
    hBox(o, 0, 0, 0, w, h, d, wc); hBox(o, 0, h, 0, w + .6f, .8f, d + .6f, GR);
    hBox(o, w * .25f, h + .8f, -d * .2f, 3, 2.6f, 3, B1); hBox(o, -w * .25f, h + .8f, d * .1f, 2.4f, 1.2f, 2.4f, B2);
    hBox(o, 0, 0, d / 2 + .05f, 3, 3.2f, .35f, DOOR);
    int rows = (int)std::floor((h - 4) / 3.2f);
    for (int row = 0; row < rows; row++) for (int i = 0; i < 4; i++) { float x = (i - 1.5f) * (w / 4.4f); win(x, 4 + row * 3.2f, d / 2 + .05f, 2.2f, 1.8f, r() < .28f); win(x, 4 + row * 3.2f, -d / 2 - .05f, 2.2f, 1.8f, r() < .28f); }
  }
  H.m = makeMesh(o); H.w = w; H.d = d; H.h = h; H.hp = hp; return H;
}

// ---- trees
static std::vector<float> treeNrm[24]; static bool treeNrmBuilt = false;
static int treePartStart[9];
static void buildTreeNormals() {
  if (treeNrmBuilt) return; treeNrmBuilt = true; int cnt[8] = {0};
  for (int p = 0; p < TREE_NPARTS; p++) cnt[TREE_PARTS[p].tree]++;
  int s = 0; for (int t = 0; t < 8; t++) { treePartStart[t] = s; s += cnt[t]; } treePartStart[8] = s;
  for (int p = 0; p < TREE_NPARTS; p++) {
    const TreePart& tp = TREE_PARTS[p]; treeNrm[p].assign(tp.nv * 3, 0);
    for (int i = 0; i + 2 < tp.ni; i += 3) {
      int a = tp.i[i], b = tp.i[i + 1], c = tp.i[i + 2];
      V3 A(tp.p[a * 3], tp.p[a * 3 + 1], tp.p[a * 3 + 2]), B(tp.p[b * 3], tp.p[b * 3 + 1], tp.p[b * 3 + 2]), C(tp.p[c * 3], tp.p[c * 3 + 1], tp.p[c * 3 + 2]);
      V3 n = (B - A).cross(C - A);
      for (int ix : {a, b, c}) { treeNrm[p][ix * 3] += n.x; treeNrm[p][ix * 3 + 1] += n.y; treeNrm[p][ix * 3 + 2] += n.z; }
    }
    for (int v = 0; v < tp.nv; v++) { V3 n(treeNrm[p][v * 3], treeNrm[p][v * 3 + 1], treeNrm[p][v * 3 + 2]); n = n.norm(); treeNrm[p][v * 3] = n.x; treeNrm[p][v * 3 + 1] = n.y; treeNrm[p][v * 3 + 2] = n.z; }
  }
}

// ---- tank / beacon meshes (built once per map)
static void emitBoxXf(std::vector<Vert>& o, float w, float h, float d, const M4& xf, uint32_t col) {
  std::vector<Vert> t; emitCol(t, V3(-w / 2, -h / 2, -d / 2), V3(w / 2, h / 2, d / 2), col);
  for (size_t i = 0; i + 2 < t.size(); i += 3) {
    V3 p[3]; for (int k = 0; k < 3; k++) { const Vert& q = t[i + k]; p[k] = V3(xf.m[0] * q.x + xf.m[4] * q.y + xf.m[8] * q.z + xf.m[12], xf.m[1] * q.x + xf.m[5] * q.y + xf.m[9] * q.z + xf.m[13], xf.m[2] * q.x + xf.m[6] * q.y + xf.m[10] * q.z + xf.m[14]); }
    pushTri(o, p[0], p[1], p[2], col);
  }
}
static uint32_t hslShift(uint32_t c, float dh, float dl) {
  float r = ((c >> 16) & 255) / 255.f, g = ((c >> 8) & 255) / 255.f, b = (c & 255) / 255.f, mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b)), l = (mx + mn) / 2, h = 0, s = 0;
  if (mx != mn) { float d = mx - mn; s = l > .5f ? d / (2 - mx - mn) : d / (mx + mn); if (mx == r) h = (g - b) / d + (g < b ? 6 : 0); else if (mx == g) h = (b - r) / d + 2; else h = (r - g) / d + 4; h /= 6; }
  h += dh; l = clampf(l + dl, 0, 1); h -= std::floor(h);
  auto f = [&](float p, float q, float t) { t -= std::floor(t); if (t < 1.f / 6) return p + (q - p) * 6 * t; if (t < .5f) return q; if (t < 2.f / 3) return p + (q - p) * (2.f / 3 - t) * 6; return p; };
  float q = l < .5f ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
  float R = s == 0 ? l : f(p, q, h + 1.f / 3), G = s == 0 ? l : f(p, q, h), B = s == 0 ? l : f(p, q, h - 1.f / 3);
  return ((int)(R * 255 + .5f) << 16) | ((int)(G * 255 + .5f) << 8) | (int)(B * 255 + .5f);
}
static uint32_t scaleCol(uint32_t c, float k) { return ((int)(((c >> 16) & 255) * k) << 16) | ((int)(((c >> 8) & 255) * k) << 8) | (int)((c & 255) * k); }
static void buildTank(uint32_t tankC) {
  tankBody.release(); tankTurret.release();
  uint32_t TK = tankC, TR = 0x15171a, DK = scaleCol(tankC, .55f), CM = hslShift(tankC, .04f, -.05f), ST = 0x34383c;
  std::vector<Vert> vb, vt;
  auto Bx = [&](int par, float w, float h, float d, float x, float y, float z, uint32_t c, float rx = 0) {
    float oy = par == 2 ? .55f : 0, oz = par == 2 ? 2.2f : 0;
    emitBoxXf(par == 0 ? vb : vt, w, h, d, mul(mTrans(x, y + oy, z + oz), mRotX(rx)), c);
  };
  auto Cy = [&](int par, float r, float h, float x, float y, float z, uint32_t c, float rx, float rz, int seg) {
    float oy = par == 2 ? .55f : 0, oz = par == 2 ? 2.2f : 0;
    emitCyl(par == 0 ? vb : vt, r, r, h, seg, c, true, mul(mTrans(x, y + oy, z + oz), mul(mRotX(rx), mRotZ(rz))));
  };
  const float HP2 = PI_ / 2;
  for (int sg = -1; sg <= 1; sg += 2) {
    float sx = (float)sg;
    Bx(0, .8f, .95f, 7, sx * 1.7f, .55f, 0, TR); Bx(0, .14f, .5f, 6.6f, sx * 2.15f, 1.2f, 0, TK);
    for (int k = 0; k < 6; k++) Cy(0, .42f, .22f, sx * 2.05f, .5f, -2.5f + k, ST, 0, HP2, 12);
    Cy(0, .52f, .22f, sx * 2.05f, .6f, 3.2f, ST, 0, HP2, 12); Cy(0, .45f, .22f, sx * 2.05f, .7f, -3.3f, ST, 0, HP2, 12);
    Bx(0, .4f, .4f, .9f, sx * 1.6f, 1.7f, -1.2f, DK);
  }
  Bx(0, 3.2f, .85f, 6.4f, 0, 1.2f, 0, TK); Bx(0, 3.1f, .14f, 1.5f, 0, 1.55f, 3.45f, TK, .55f); Bx(0, 3.0f, .3f, 1.8f, 0, 1.78f, -2.4f, DK);
  for (int k = 0; k < 5; k++) Bx(0, 2.4f, .06f, .12f, 0, 1.95f, -2.9f + k * .35f, ST);
  Bx(0, .18f, .18f, .7f, -1.1f, 1.85f, 3.0f, DK);
  Bx(1, 2.5f, .85f, 3, 0, .45f, -.2f, TK); Bx(1, 2.5f, .7f, 1.1f, 0, .4f, 1.55f, CM, -.25f); Bx(1, 2.7f, .45f, .9f, 0, .55f, -1.5f, CM); Bx(1, 1.1f, .7f, .9f, 0, .5f, 1.95f, ST);
  Cy(1, .36f, .3f, .65f, 1.0f, -.5f, TK, 0, 0, 10); Cy(1, .28f, .12f, .65f, 1.2f, -.5f, ST, 0, 0, 10);
  Cy(1, .2f, .14f, -.7f, .95f, .2f, ST, 0, 0, 8); Bx(1, .07f, .07f, .55f, -.7f, 1.1f, .45f, ST);
  Bx(1, .9f, .4f, .6f, -1.5f, .5f, -.8f, DK); Bx(1, .9f, .4f, .6f, 1.5f, .5f, -.8f, DK);
  Cy(1, .06f, 2.8f, -1.1f, 2.2f, -1.3f, ST, 0, 0, 6);
  Cy(2, .15f, 3.6f, 0, 0, 1.8f, ST, HP2, 0, 10); Cy(2, .21f, 1.4f, 0, 0, 1.2f, DK, HP2, 0, 10); Cy(2, .24f, .5f, 0, 0, 3.7f, ST, HP2, 0, 10);
  tankBody = makeMesh(vb); tankTurret = makeMesh(vt);
}
static void buildShared() {
  if (beaconTall.vbo) return;
  auto cyl = [](float r, float h) { std::vector<Vert> v; emitCyl(v, r, r, h, 10, 0xffffff, false, M4(), true); return makeMesh(v); };
  beaconTall = cyl(.9f, 110); beaconSmall = cyl(.5f, 70);
  std::vector<Vert> rv; emitTorus(rv, RING_R, 1.3f, 8, 36); ringMesh = makeMesh(rv);
}

// ---- apply a map: environment + textures
static uint32_t satColor(uint32_t c, float k) {
  float r = ((c >> 16) & 255) / 255.f, g = ((c >> 8) & 255) / 255.f, b = (c & 255) / 255.f, y = .299f * r + .587f * g + .114f * b;
  auto f = [&](float v) { return (uint32_t)(clampf(y + (v - y) * k, 0, 1) * 255.f + .5f); }; return (f(r) << 16) | (f(g) << 8) | f(b);
}
#include "fx.inc"
static void applyMap(int mi) {
  const MapDef& M = MAPS[mi]; const MapFx& FX = MAPFX[mi]; buildShared(); terrainSetMap(mi);
  static const float MSAT[MAPS_N] = {1.f, 1.f, 1.02f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f};   // close to the palettes: real light adds the contrast
  const float SATK = MSAT[mi];
  env.sat = SATK;
  freeTex(tSky); tSky = texSkyDome(M, FX, SATK);
  env.fogC = rgbV(satColor(M.fog, SATK)); env.fogD = M.fd * .7f; env.hemiS = rgbV(M.hemiS) * M.hemiI; env.hemiG = rgbV(M.hemiG) * M.hemiI;
  env.sunC = rgbV(M.sunC) * M.sunI; env.sunD = FX.sun.norm();
  post.shT = rgbV(FX.shT); post.hiT = rgbV(FX.hiT); post.con = FX.con * .7f; post.vib = 1.f + (FX.vib - 1.f) * .7f; post.bloom = FX.bloom; post.expo = FX.expo; post.vig = FX.vig * .62f; post.thr = .55f + FX.thr * .55f; post.sunCol = rgbV(FX.disc) * .95f; post.sunI = 0;
  for (int i = 0; i < 4; i++) freeTex(texWallT[i]); freeTex(texConcT); freeTex(texDarkT); freeTex(texRustT); freeTex(texGroundT); freeTex(texHazT);
  texHazT = texHazard();
  for (int i = 0; i < K_N; i++) matK[i] = Mat();
  if (M.kind == MK_BLOCKY) {
    for (int i = 0; i < 4; i++) { static const int bk[4] = {0, 1, 2, 3}; texWallT[i] = texBlock(bk[i]); matK[K_W0 + i].tex = texWallT[i]; }
    texConcT = texBlock(6); matK[K_CONC].tex = texConcT; texDarkT = texBlock(4); matK[K_DARK].tex = texDarkT; texRustT = texBlock(5); matK[K_RUST].tex = texRustT;
  } else {
    for (int i = 0; i < 4; i++) { texWallT[i] = texWall(M.walls[i], 11 + i * 13, M.lit, M.wdark); matK[K_W0 + i].tex = texWallT[i]; }
    texConcT = texConc(M.conc); matK[K_CONC].tex = texConcT; matK[K_DARK].tint = rgbV(M.dark); matK[K_RUST].tint = rgbV(M.rust);
  }
  matK[K_VC].vc = true;
  matK[K_TLEAF].tint = rgbV(0x4f9a3c); matK[K_TTRUNK].tint = rgbV(0x7a5230);
  matK[K_RMARK].tint = rgbV(0xece2b0); matK[K_RMARK].emis = rgbV(0x22200e); matK[K_ROOFC].tint = rgbV(0x5a5d62);
  matHaz = Mat(); matHaz.tex = texHazT; matHaz.emis = rgbV(0x3a2200);
  matTower = matK[K_W1]; matTower.emis = rgbV(0x2a1400);
  matHouseT = matK[K_W3]; matHouseT.emis = rgbV(0x2a1200);
  matRoofT = Mat(); matRoofT.tint = rgbV(0xd0561e); matRoofT.emis = rgbV(0x401800);
  static const uint32_t CT[5] = {0xffffff, 0xe6ecff, 0xffe6c4, 0xd2dccb, 0xe0c8c0};
  for (int i = 0; i < 5; i++) { matCityTint[i] = Mat(); matCityTint[i].vc = true; matCityTint[i].tint = rgbV(CT[i]); }
  texGroundT = texGround(M.ground, M.gk); matGround = Mat(); matGround.tex = texGroundT;
  buildTank(M.tank); curMapIdx = mi;
}

// ---- generator
struct Gen {
  Rng& rnd; const MapDef& M; int lv; bool blocky; int cellId = 0;
  std::vector<std::pair<int, std::vector<Vert>>> acc;   // (cell*16+key)
  std::vector<AABB> ob; std::vector<Target*> tg; std::vector<TInst> trees;
  Gen(Rng& r, const MapDef& m, int level) : rnd(r), M(m), lv(level), blocky(m.kind == MK_BLOCKY) { buildTreeNormals(); buildCity(); }
  std::vector<Vert>& batch(int key) {
    int k = cellId * 16 + key;
    for (auto& e : acc) if (e.first == k) return e.second;
    acc.emplace_back(k, std::vector<Vert>()); return acc.back().second;
  }
  void setCell(int c) { cellId = c; }
  void addOb(float w, float h, float d, float x, float y, float z) { ob.push_back({x - w / 2, x + w / 2, y - h / 2, y + h / 2, z - d / 2, z + d / 2}); }
  void add(int key, float w, float h, float d, float x, float y, float z, bool col = true) {
    emitBox(batch(key), w, h, d, x, y, z); if (col) addOb(w, h, d, x, y, z);
  }
  void rebar(float x, float y0, float z, int n) {
    if (blocky) return;
    for (int i = 0; i < n; i++) { float hh = 3 + rnd() * 6; float ax = rnd(), az = rnd(); add(K_RUST, .4f, hh, .4f, x + (ax - .5f) * 3, y0 + hh / 2, z + (az - .5f) * 3, false); }
  }
  int variant() { return K_W0 + (int)(rnd() * 4); }
  void solid(float cx, float cz, float w, float d, float h, int key = -1) {
    int k = key >= 0 ? key : variant(); float h0 = h * (.6f + rnd() * .2f);
    add(k, w, h0, d, cx, h0 / 2, cz);
    int n = 2 + (int)(rnd() * 3);
    for (int i = 0; i < n; i++) {
      float pw = w * (.25f + rnd() * .35f), pd = d * (.25f + rnd() * .35f), ph = (h - h0) * (.3f + rnd() * .7f) + 2, ox = rnd(), oz = rnd();
      add(k, pw, ph, pd, cx + (ox - .5f) * (w - pw), h0 + ph / 2, cz + (oz - .5f) * (d - pd));
    }
    rebar(cx, h0, cz, 4);
    add(K_DARK, w + .8f, 3.4f, d + .8f, cx, 1.7f, cz, false);
    add(K_CONC, w + .5f, .9f, .7f, cx, h0 + .45f, cz - d / 2 + .35f, false); add(K_CONC, w + .5f, .9f, .7f, cx, h0 + .45f, cz + d / 2 - .35f, false);
    add(K_CONC, .7f, .9f, d, cx - w / 2 + .35f, h0 + .45f, cz, false); add(K_CONC, .7f, .9f, d, cx + w / 2 - .35f, h0 + .45f, cz, false);
    if (!blocky) {
      add(K_RUST, 3, 3.2f, 3, cx + w * .28f, h0 + 1.6f, cz + d * .25f, false);
      for (int i = 0; i < 3; i++) add(K_DARK, 2.4f, 1.2f, 1.6f, cx - w * .3f + i * 3, h0 + .6f, cz - d * .2f, false);
      add(K_DARK, .3f, 9, .3f, cx - w * .38f, h0 + 4.5f, cz + d * .3f, false);
    }
  }
  void town(float cx, float cz) {
    int roofKey = blocky ? K_CONC : K_RUST; int n = 3 + (int)(rnd() * 2);
    for (int i = 0; i < n; i++) {
      float a = rnd(), b = rnd(); float hx = cx + ((i % 2) - .5f) * 30 + (a - .5f) * 6, hz = cz + ((i >> 1) - .5f) * 30 + (b - .5f) * 6;
      float w = 13 + rnd() * 6, d = 10 + rnd() * 5, hh = 6 + rnd() * 3; int k = blocky ? K_W3 : variant();
      add(k, w, hh, d, hx, hh / 2, hz);
      emitRoof(batch(roofKey), w + 1.6f, 3.6f, d + 1.6f, hx, hh, hz);
      ob.push_back({hx - w / 2, hx + w / 2, hh, hh + 1.6f, hz - d / 2, hz + d / 2});
      add(K_DARK, 1.1f, 3.6f, 1.1f, hx + w * .25f, hh + 2.6f, hz, false); add(K_DARK, 2.2f, 3.6f, .3f, hx - w * .2f, 1.8f, hz + d / 2 + .1f, false);
      if (!blocky) { add(K_CONC, w + 3, .3f, d + 3, hx, .15f, hz, false); if (rnd() < .6f) add(K_DARK, .2f, 6, .2f, hx + w * .1f, hh + 5.5f, hz - d * .2f, false); }
    }
  }
  void hill(float cx, float cz, float w, float d) {
    int n = 3 + (int)(rnd() * 3); float lh = 9;
    for (int i = 0; i < n; i++) { float f = 1 - i * .7f / n, a = rnd(), b = rnd(); add(i < n - 1 ? K_W1 : K_W0, w * f, lh, d * f, cx + (a - .5f) * 4, lh * i + lh / 2, cz + (b - .5f) * 4); }
  }
  void placeTree(float tx, float tz, float sc, float rot, int tree, float yo = 0) {
    float c = std::cos(rot), s = std::sin(rot), x0 = 1e9f, x1 = -1e9f, y1 = 0, z0 = 1e9f, z1 = -1e9f;
    for (int pi = treePartStart[tree]; pi < treePartStart[tree + 1]; pi++) {
      const TreePart& tp = TREE_PARTS[pi]; std::vector<Vert>& o = batch(tp.cls == 0 ? K_TLEAF : K_TTRUNK);
      std::vector<V3> pos(tp.nv), nr(tp.nv);
      for (int v = 0; v < tp.nv; v++) {
        float x = tp.p[v * 3] * sc, y = tp.p[v * 3 + 1] * sc + yo, z = tp.p[v * 3 + 2] * sc; float X = tx + x * c - z * s, Z = tz + x * s + z * c;
        pos[v] = V3(X, y, Z); float nx = treeNrm[pi][v * 3], nz = treeNrm[pi][v * 3 + 2]; nr[v] = V3(nx * c - nz * s, treeNrm[pi][v * 3 + 1], nx * s + nz * c);
        x0 = std::min(x0, X); x1 = std::max(x1, X); z0 = std::min(z0, Z); z1 = std::max(z1, Z); y1 = std::max(y1, y);
      }
      for (int i = 0; i < tp.ni; i++) { int ix = tp.i[i]; o.push_back({pos[ix].x, pos[ix].y, pos[ix].z, nr[ix].x, nr[ix].y, nr[ix].z, 0, 0, 255, 255, 255, 255}); }
    }
    if (x1 > x0) { float mx = (x0 + x1) / 2, mz = (z0 + z1) / 2, hw = (x1 - x0) * .3f, hd = (z1 - z0) * .3f; ob.push_back({mx - hw, mx + hw, yo, y1, mz - hd, mz + hd}); }
  }
  void treeCluster(float cx, float cz, int n) {
    for (int i = 0; i < n; i++) { int key = (int)(rnd() * 8); float a = rnd(), b = rnd(), sc = 16 * (.8f + rnd() * .6f), rot = rnd() * PI_ * 2; placeTree(cx + (a - .5f) * 64, cz + (b - .5f) * 64, sc, rot, key); }
  }
  void scatter(float cx, float cz) { treeCluster(cx, cz, 1 + (int)(rnd() * 2)); }
  void oldTrees(float cx, float cz, int n, float sp, float sm, float yo) { for (int i = 0; i < n; i++) { int key = (int)(rnd() * 8); float a = rnd(), b = rnd(), s = 16 * (.8f + rnd() * .6f) * sm, rot = rnd() * PI_ * 2; placeTree(cx + (a - .5f) * sp, cz + (b - .5f) * sp, s, rot, key, yo); } }
  void forest(float cx, float cz) {
    if (blocky) { treeCluster(cx, cz, 3 + (int)(rnd() * 4)); return; }
    int n = 3 + (int)(rnd() * 3);
    for (int i = 0; i < n; i++) { float a = rnd(), b = rnd(), th = 14 + rnd() * 8, tx = cx + (a - .5f) * 60, tz = cz + (b - .5f) * 60; add(K_DARK, 4, th, 4, tx, th / 2, tz); add(K_RUST, 16, 7, 16, tx, th + 3, tz); add(K_RUST, 10, 6, 10, tx, th + 9, tz); }
  }
  void frame(float cx, float cz, float w, float d) {
    int floors = 3 + (int)(rnd() * 3); float gap = 14 + rnd() * 3, Hc = floors * gap + gap * .7f, cw = 3, ix = w / 2 - cw / 2 - .2f, iz = d / 2 - cw / 2 - .2f;
    int broken = (int)(rnd() * 4), ci = 0;
    for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) { float hc = ci == broken ? Hc * .45f : Hc; add(K_CONC, cw, hc, cw, cx + sx * ix, hc / 2, cz + sz * iz); rebar(cx + sx * ix, hc, cz + sz * iz, 2); ci++; }
    if (w > 52 && rnd() < .6f) { float hc = Hc * (.6f + rnd() * .4f), a = rnd(), b = rnd(); add(K_CONC, cw, hc, cw, cx + (a - .5f) * w * .3f, hc / 2, cz + (b - .5f) * d * .3f); }
    for (int f = 1; f <= floors; f++) {
      bool part = f == floors && rnd() < .6f; float sw = part ? w * .55f : w, sd = part ? d * .7f : d, sgn = (part && rnd() < .5f) ? -1.f : 1.f;
      add(K_CONC, sw, 1.2f, sd, cx + (part ? (w - sw) / 2 * sgn : 0), f * gap, cz + (part ? (d - sd) / 2 : 0));
    }
  }
  void foundation(float cx, float cz, float w, float d) {
    add(K_CONC, w, 1, d, cx, .5f, cz);
    for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) { if (rnd() < .35f) continue; float hh = 3 + rnd() * 8, x = cx + a * (w / 2 - 3), z = cz + b * (d / 2 - 3); add(K_CONC, 2.2f, hh, 2.2f, x, 1 + hh / 2, z); rebar(x, 1 + hh, z, 2); }
  }
  void gate(float cx, float cz) {
    float gw = 15 + rnd() * 4; bool alongX = rnd() < .5f; float p = gw / 2 + 2;
    auto P = [&](float a, float y, float h) { if (alongX) add(K_CONC, 4, h, 4, cx + a, y, cz); else add(K_CONC, 4, h, 4, cx, y, cz + a); };
    P(-p, 22, 44); P(p, 22, 44);
    if (alongX) { add(K_CONC, gw + 8, 4, 4, cx, 42, cz); add(K_DARK, gw + 4, 1.4f, 2.4f, cx, 12.5f, cz); }
    else { add(K_CONC, 4, 4, gw + 8, cx, 42, cz); add(K_DARK, 2.4f, 1.4f, gw + 4, cx, 12.5f, cz); }
  }
  void stack(float cx, float cz) { add(K_DARK, 14, 10, 14, cx, 5, cz); add(K_CONC, 7, 34, 7, cx, 27, cz); add(K_RUST, 9, 2, 9, cx, 45.5f, cz); }
  // ---- targets
  Target* newTarget(float cx, float cz) { Target* t = new Target(); t->px = cx; t->pz = cz; tg.push_back(t); return t; }
  void addBeaconRing(Target* t, float w, float d, float h, bool ring) {
    // (no sky pillar: the HUD marker and the radar mark targets)
    if (ring) {
      Part r; std::vector<Vert> v; emitTorus(v, std::max(w, d) * .62f, .45f, 6, 32); r.own = makeMesh(v); r.owns = true; r.mesh = &r.own; r.type = PT_RING; r.ringY = h + 8; r.mat.unlit = true; r.mat.tint = rgbV(0xffb21e); t->parts.push_back(r);
      t->parts.back().mesh = nullptr;   // fixed up after move (see fixParts)
    }
  }
  void tower(float cx, float cz, float w, float d, float h) {
    Target* t = newTarget(cx, cz); t->tilt = (rnd() - .5f) * 2;
    Part a; std::vector<Vert> v; emitBox(v, w, h, d, 0, h / 2, 0); a.own = makeMesh(v); a.owns = true; a.mat = matTower; t->parts.push_back(a);
    Part z; std::vector<Vert> v2; emitBox(v2, w + .8f, 7, d + .8f, 0, h - 3.5f, 0); z.own = makeMesh(v2); z.owns = true; z.mat = matHaz; t->parts.push_back(z);
    addBeaconRing(t, w, d, h, true);
    t->h = h; t->w = w; t->d = d; t->b = {cx - w / 2 - .3f, cx + w / 2 + .3f, 0, h + 1, cz - d / 2 - .3f, cz + d / 2 + .3f}; t->center = V3(cx, h * .6f, cz);
  }
  void houseT(float cx, float cz) {
    float w = 13 + rnd() * 6, d = 10 + rnd() * 5, hh = 6 + rnd() * 3; Target* t = newTarget(cx, cz); t->tilt = (rnd() - .5f) * 2; t->house = true;
    Part a; std::vector<Vert> v; emitBox(v, w, hh, d, 0, hh / 2, 0); a.own = makeMesh(v); a.owns = true; a.mat = matHouseT; t->parts.push_back(a);
    Part r; std::vector<Vert> v2; emitRoof(v2, w + 1.6f, 3.6f, d + 1.6f, 0, hh, 0); r.own = makeMesh(v2); r.owns = true; r.mat = matRoofT; t->parts.push_back(r); t->roofPart = 1;
    t->h = hh + 3.6f; t->w = w; t->d = d; t->b = {cx - w / 2 - .3f, cx + w / 2 + .3f, 0, hh + 4, cz - d / 2 - .3f, cz + d / 2 + .3f}; t->center = V3(cx, hh * .7f, cz);
  }
  void townT(float cx, float cz) { int n = 3 + (int)(rnd() * 2); for (int i = 0; i < n; i++) { float a = rnd(), b = rnd(); houseT(cx + ((i % 2) - .5f) * 34 + (a - .5f) * 6, cz + ((i >> 1) - .5f) * 34 + (b - .5f) * 6); } }
  void tank(float lane, float a, float b2, bool axisX) {
    Target* t = new Target(); tg.push_back(t); t->tank = true; t->axisX = axisX; t->lane = lane * WK; t->a = a * WK; t->b2 = b2 * WK; t->dir = rnd() < .5f ? 1 : -1; t->sp = 10 + rnd() * 6 + lv * .8f; t->ph = rnd() * 6;
    t->w = 9; t->d = 9; t->h = 5;
    // (no sky pillar on tanks either)
    t->u = t->a + rnd() * (t->b2 - t->a); placeTank(*t);
  }
  static void placeTank(Target& t) {
    if (t.axisX) { t.center = V3(t.u, 2.4f, t.lane); t.rotY = t.dir > 0 ? PI_ / 2 : -PI_ / 2; }
    else { t.center = V3(t.lane, 2.4f, t.u); t.rotY = t.dir > 0 ? 0 : PI_; }
    t.px = t.center.x; t.pz = t.center.z;
    t.gy = gH(t.px, t.pz); t.center.y = t.gy + 2.4f;   // sit on the terrain and tilt with the slope along the heading
    { float fx = t.axisX ? (t.dir > 0 ? 1.f : -1.f) : 0.f, fz = t.axisX ? 0.f : (t.dir > 0 ? 1.f : -1.f); t.pitch = std::atan2(gH(t.px + fx * 5, t.pz + fz * 5) - gH(t.px - fx * 5, t.pz - fz * 5), 10.f); }
  }
  void roads(float cx, float cz) {
    float sx = std::round(cx / CELL) * CELL, sz = std::round(cz / CELL) * CELL, hx = sx + CELL / 2, hz = sz + CELL / 2, W = 20, Y = .185f;
    add(K_DARK, CELL, .16f, W, sx, .08f, hz, false); add(K_DARK, W, .16f, CELL, hx, .08f, sz, false); add(K_DARK, W, .16f, W, hx, .08f, hz, false);
    for (float o = 17; o < CELL - 16; o += 8) { add(K_RMARK, 4, .05f, .5f, sx - CELL / 2 + o, Y, hz, false); add(K_RMARK, .5f, .05f, 4, hx, Y, sz - CELL / 2 + o, false); }
    for (float q = -7; q <= 7; q += 2.4f) {
      add(K_RMARK, 3, .05f, 1.1f, hx + W / 2 + 2.5f, Y, hz + q, false); add(K_RMARK, 3, .05f, 1.1f, hx - W / 2 - 2.5f, Y, hz + q, false);
      add(K_RMARK, 1.1f, .05f, 3, hx + q, Y, hz + W / 2 + 2.5f, false); add(K_RMARK, 1.1f, .05f, 3, hx + q, Y, hz - W / 2 - 2.5f, false);
    }
  }
  void city(float cx, float cz, bool mission, bool beacon) {
    int ty = (int)(rnd() * 3); const CityB& B = CITY_B[ty]; float s = 1.9f + rnd() * .5f, ys = .85f + rnd() * .6f; int k = (int)(rnd() * 4); float rot = k * PI_ / 2; bool sw = k % 2 == 1;
    float w = (sw ? B.d : B.w) * s, d = (sw ? B.w : B.d) * s, h = B.h * s * ys;
    Target* t = newTarget(cx, cz); t->isCity = true; t->ty = ty;
    Part m; m.mesh = &cityMesh[ty][0]; m.mat = matCityTint[(int)(rnd() * 5)]; m.local = mul(mRotY(rot), mScale(s, s * ys, s)); t->parts.push_back(m);
    add(K_CONC, w + 7, .5f, d + 7, cx, .25f, cz, false);
    if (beacon) addBeaconRing(t, w, d, h, true);
    t->house = mission && !beacon; t->deco = !mission; t->tilt = (rnd() - .5f) * 2; t->h = h; t->w = w; t->d = d; t->hp = t->maxHp = B.hp;
    t->b = {cx - w / 2 - .3f, cx + w / 2 + .3f, 0, h + 1, cz - d / 2 - .3f, cz + d / 2 + .3f}; t->center = V3(cx, h * .6f, cz);
  }
  void house(float cx, float cz, int ty, bool mission) {
    HouseGeo& Hg = houseGeo(ty, (int)(rnd() * 3)); Target* t = newTarget(cx, cz);
    Part m; m.mesh = &Hg.m; m.mat = matCityTint[0]; m.local = mRotY((float)((int)(rnd() * 2)) * PI_); t->parts.push_back(m);
    t->house = true; t->deco = !mission; t->tilt = (rnd() - .5f) * 2; t->h = Hg.h + 4; t->w = Hg.w; t->d = Hg.d; t->hp = t->maxHp = Hg.hp;
    t->b = {cx - Hg.w / 2 - .3f, cx + Hg.w / 2 + .3f, 0, Hg.h + 4, cz - Hg.d / 2 - .3f, cz + Hg.d / 2 + .3f}; t->center = V3(cx, Hg.h * .6f, cz);
  }
  void houseBlock(float cx, float cz, bool mission) {
    add(K_CONC, 60, .5f, 60, cx, .25f, cz, false);
    float sl[4][2] = {{-17, -16}, {17, -16}, {-17, 16}, {17, 16}};
    for (int i = 3; i > 0; i--) { int j = (int)(rnd() * (i + 1)); std::swap(sl[i][0], sl[j][0]); std::swap(sl[i][1], sl[j][1]); }
    int n = mission ? 4 : 2 + (int)(rnd() * 3);
    for (int i = 0; i < n; i++) house(cx + sl[i][0], cz + sl[i][1], (int)(rnd() * 3), mission);
  }
  void bigHouse(float cx, float cz, bool mission) { add(K_CONC, 34, .5f, 26, cx, .25f, cz, false); house(cx, cz, 3 + (int)(rnd() * 2), mission); }
  // upload everything into a chunk (scales static data by WK like the web flush())
  void flush(Chunk& ch) {
    for (auto& e : acc) { StaticMesh sm; sm.key = e.first % 16; sm.m = makeMesh(e.second); sm.m.c = sm.m.c * WK; sm.m.r *= WK; ch.meshes.push_back(sm); }
    for (auto& o : ob) { o.x0 *= WK; o.x1 *= WK; o.y0 *= WK; o.y1 *= WK; o.z0 *= WK; o.z1 *= WK; }
    if (!trees.empty()) treesToCells(trees, ch.trees); trees.clear(); ch.ob = ob;
    for (Target* t : tg) {
      if (!t->tank) { t->px *= WK; t->pz *= WK; t->sc = WK; t->center = t->center * WK; t->b.x0 *= WK; t->b.x1 *= WK; t->b.y0 *= WK; t->b.y1 *= WK; t->b.z0 *= WK; t->b.z1 *= WK; t->h *= WK; t->w *= WK; t->d *= WK; }
      for (auto& p : t->parts) if (p.owns) p.mesh = &p.own;
      ch.tg.push_back(t);
    }
    acc.clear(); ob.clear(); tg.clear();
  }
};

static void genCell(Gen& G, const MapDef& M, float cx, float cz, Rng& rnd, int special /*0 none,1 tower,2 houses*/) {
  float w = 26 + rnd() * 20, d = 26 + rnd() * 20;
  if (M.kind == MK_CITY) G.roads(cx, cz);
  if (M.kind == MK_CITY && special == 1) { G.city(cx, cz, true, true); return; }
  if (M.kind == MK_CITY && special == 2) { if (rnd() < .7f) G.houseBlock(cx, cz, true); else G.bigHouse(cx, cz, true); return; }
  if (special == 1) { float a = rnd(), b = rnd(), c = rnd(); G.tower(cx, cz, 26 + a * 8, 26 + b * 8, M.kind == MK_METRO ? 60 + c * 30 : 34 + c * 14); return; }
  if (special == 2) { G.townT(cx, cz); return; }
  float r = rnd();
  if (M.kind == MK_BLOCKY) {
    if (r < .26f) G.hill(cx, cz, w + 10, d + 10); else if (r < .52f) G.forest(cx, cz);
    else if (r < .66f) G.solid(cx, cz, w * .6f, d * .6f, 30 + rnd() * 40, K_W2);
    else if (r < .82f) G.town(cx, cz); else if (r < .9f) G.foundation(cx, cz, w + 8, d + 8); else if (r < .97f) G.scatter(cx, cz);
  } else if (M.kind == MK_CITY) {
    if (r < .42f) G.city(cx, cz, false, false); else if (r < .76f) G.houseBlock(cx, cz, false); else if (r < .88f) G.bigHouse(cx, cz, false);
    else if (r < .94f) G.scatter(cx, cz); else G.city(cx, cz, false, false);
  } else if (M.kind == MK_GAUNT) {   // hardest map: dense pillars, floating beams, gates and frames in every cell
    if (std::fabs(cx) < 70 && std::fabs(cz) < 70) return;   // clear start area (endless / free / race)
    int n = 5 + (int)(rnd() * 3);
    for (int i = 0; i < n; i++) {
      float t = rnd(), px = cx + (rnd() - .5f) * 74, pz = cz + (rnd() - .5f) * 74;
      if (t < .42f) { float s = 4 + rnd() * 5, h = 50 + rnd() * 100, s2 = s * (.8f + rnd() * .6f); G.add(G.variant(), s, h, s2, px, h / 2, pz); }
      else if (t < .64f) { float L = 30 + rnd() * 44, y = 16 + rnd() * 54; bool ax = rnd() < .5f; G.add(K_RUST, ax ? L : 5, 4, ax ? 5 : L, px, y, pz); }
      else if (t < .78f) G.gate(px, pz); else if (t < .9f) { float a = rnd(), b = rnd(); G.frame(px, pz, 40 + a * 16, 40 + b * 16); } else G.stack(px, pz);
    }
  } else if (M.kind == MK_MAZE) {   // extreme: long walls with narrow slits, slalom pillars and low beams in every cell
    if (std::fabs(cx) < 70 && std::fabs(cz) < 70) return;
    for (int wI = 0; wI < 2; wI++) {
      bool ax = wI == 0; float h = 60 + rnd() * 70, L = 76, off = (rnd() - .5f) * 50, gap = 15 + rnd() * 6, gp = (rnd() - .5f) * 40;
      float a0 = -L / 2, a1 = gp - gap / 2, b0 = gp + gap / 2, b1 = L / 2;   // wall with a slit at gp
      for (int seg = 0; seg < 2; seg++) {
        float s0 = seg ? b0 : a0, s1 = seg ? b1 : a1, len = s1 - s0; if (len < 3) continue; float mid = (s0 + s1) / 2;
        if (ax) G.add(G.variant(), len, h, 4, cx + mid, h / 2, cz + off); else G.add(G.variant(), 4, h, len, cx + off, h / 2, cz + mid);
      }
      float by = 12 + rnd() * 20; if (ax) G.add(K_RUST, gap + 6, 3, 4.5f, cx + gp, by + 22, cz + off); else G.add(K_RUST, 4.5f, 3, gap + 6, cx + off, by + 22, cz + gp);   // lintel over the slit
    }
    for (int i = 0; i < 3; i++) { float s = 3.5f + rnd() * 3, h = 40 + rnd() * 90; G.add(G.variant(), s, h, s, cx + (rnd() - .5f) * 74, h / 2, cz + (rnd() - .5f) * 74); }
  } else if (M.kind == MK_METRO) {
    if (r < .6f) G.solid(cx, cz, w * .8f, d * .8f, 80 + rnd() * 90); else if (r < .76f) { float a = rnd(), b = rnd(); G.frame(cx, cz, 46 + a * 20, 46 + b * 20); }
    else if (r < .88f) G.gate(cx, cz); else if (r < .95f) G.town(cx, cz);
  } else {
    const float* mix = M.mix;
    if (r < mix[0]) G.solid(cx, cz, w, d, 30 + rnd() * 44); else if (r < mix[1]) { float a = rnd(), b = rnd(); G.frame(cx, cz, 46 + a * 20, 46 + b * 20); }
    else if (r < mix[2]) G.foundation(cx, cz, w + 8, d + 8); else if (r < mix[3]) G.gate(cx, cz); else if (r < mix[4]) G.stack(cx, cz); else G.town(cx, cz);
  }
}

// ---- Sea Island map: terraced island in open water with a city, forest, hills, airfield, harbour, cars, planes and ships.
// Everything below is authored in final world units; the builders divide by WK because meshes are drawn with a WK scale.
struct VC {   // vertex-coloured box / cylinder builder
  Gen* G; Rng& rnd; std::vector<Vert> local; bool own;
  VC(Gen* g, Rng& r, bool o) : G(g), rnd(r), own(o) {}
  std::vector<Vert>& dst() { return own ? local : G->batch(K_VC); }
  uint32_t jit(uint32_t c, float j) {
    if (j <= 0) return c; float k = 1 + (rnd() - .5f) * j; auto ch = [&](int s) { return (uint32_t)clampf(((c >> s) & 255) * k, 0, 255); };
    return (ch(16) << 16) | (ch(8) << 8) | ch(0);
  }
  VC& box(float w, float h, float d, float x, float y, float z, uint32_t col, float j = 0, float ry = 0) {
    col = jit(col, j); float cs = std::cos(ry), sn = std::sin(ry), k = 1 / WK;
    auto P = [&](float sx, float sy, float sz) { float lx = sx * w / 2, lz = sz * d / 2; return V3((x + lx * cs + lz * sn) * k, (y + sy * h / 2) * k, (z - lx * sn + lz * cs) * k); };
    V3 a = P(-1, -1, -1), b = P(1, -1, -1), c = P(1, 1, -1), dd = P(-1, 1, -1), e = P(-1, -1, 1), f = P(1, -1, 1), g = P(1, 1, 1), hh = P(-1, 1, 1);
    std::vector<Vert>& o = dst(); auto q = [&](V3 p0, V3 p1, V3 p2, V3 p3) { pushTri(o, p0, p1, p2, col); pushTri(o, p0, p2, p3, col); };
    q(e, f, g, hh); q(b, a, dd, c); q(f, b, c, g); q(a, e, hh, dd); q(hh, g, c, dd); q(a, b, f, e); return *this;
  }
  VC& cyl(float rt, float rb, float h, int seg, float x, float y, float z, uint32_t col, float rx = 0, float rz = 0, float sx = 1, float sz = 1) {
    M4 xf = mul(mScale(1 / WK, 1 / WK, 1 / WK), mul(mTrans(x, y, z), mul(mRotZ(rz), mul(mRotX(rx), mScale(sx, 1, sz)))));
    emitCyl(dst(), rb, rt, h, seg, col, true, xf); return *this;
  }
};
struct Hill { float x, z, r, h; };
struct Isl { float cx, cz, R, p[3]; std::vector<Hill> hills; };
static const float ISL_CELL = 24, ISL_GRASS = 1.2f, ISL_BEACH = .8f;
static const Hill ISL_HILLS[3] = {{-170, -110, 150, 60}, {-60, -240, 105, 46}, {-260, 30, 95, 32}};
static float coastR(const Isl& s, float ang) { return s.R * (1 + .09f * std::sin(3 * ang + s.p[0]) + .06f * std::sin(5 * ang + s.p[1]) + .03f * std::sin(9 * ang + s.p[2])); }
static bool onLand(const Isl& s, float x, float z, float margin) { float dx = x - s.cx, dz = z - s.cz; return std::hypot(dx, dz) < coastR(s, std::atan2(dz, dx)) - margin; }
static int hillLevel(const Isl& s, float x, float z) {
  int best = 0; for (const Hill& h : s.hills) { float t = 1 - std::hypot(x - h.x, z - h.z) / h.r; if (t > 0) { int v = (int)std::floor(h.h * t / 14); if (v > best) best = v; } } return best;
}
static void obFinal(Gen& G, float x0, float x1, float y0, float y1, float z0, float z1) { G.ob.push_back({x0 / WK, x1 / WK, y0 / WK, y1 / WK, z0 / WK, z1 / WK}); }
static void islandTerrain(Gen& G, Rng& rnd, const Isl& isl) {
  VC b(&G, rnd, false); int n = (int)std::ceil(isl.R * 1.25f / ISL_CELL); float cs = ISL_CELL;
  for (int j = -n; j <= n; j++) {
    int runStart = -99999, runLvl = 0;
    auto flushRun = [&](int i1) { if (runStart != -99999) { obFinal(G, runStart * cs - cs / 2 + isl.cx, i1 * cs - cs / 2 + isl.cx, 0, runLvl * 14.f, j * cs - cs / 2 + isl.cz, j * cs + cs / 2 + isl.cz); runStart = -99999; } };
    for (int i = -n; i <= n; i++) {
      float x = i * cs + isl.cx, z = j * cs + isl.cz, dx = x - isl.cx, dz = z - isl.cz, d = std::hypot(dx, dz), rc = coastR(isl, std::atan2(dz, dx)); int lvl = 0;
      if (d < rc - cs * .5f) {
        lvl = hillLevel(isl, x, z); bool beach = d > rc - cs * 1.6f && lvl == 0;
        if (lvl > 0) { float top = lvl * 14.f;
          b.box(cs, top + 3, cs, x, (top - 3) / 2, z, lvl >= 2 ? 0x6b655c : 0x5e5850, .14f);
          b.box(cs + .2f, 1.2f, cs + .2f, x, top - .6f, z, lvl >= 4 ? 0xeef2f5 : lvl >= 3 ? 0x8a847a : lvl == 2 ? 0x4a8a30 : 0x3f8a32, .22f);
        } else b.box(cs, (beach ? ISL_BEACH : ISL_GRASS) + 3, cs, x, ((beach ? ISL_BEACH : ISL_GRASS) - 3) / 2, z, beach ? 0xdcc384 : (((i + j) & 1) ? 0x3d8a30 : 0x468f35), .2f);
      } else if (d < rc + cs * 1.3f) b.box(cs, 3.1f, cs, x, -1.4f, z, 0x3fb5c8, .1f);
      if (lvl > 0) { if (runStart == -99999 || runLvl != lvl) { flushRun(i); runStart = i; runLvl = lvl; } } else flushRun(i);
    }
    flushRun(n + 1);
  }
}
static const uint32_t CAR_COLS[7] = {0xd9402e, 0x2f6fd0, 0xe8e8e8, 0x2a2a2e, 0xf0c030, 0x3aa05a, 0x8a8f96};
static std::vector<Vert> carMesh(Rng& rnd) {
  VC b(nullptr, rnd, true); uint32_t c = CAR_COLS[(int)(rnd() * 7)];
  b.box(2.6f, 1.1f, 5.6f, 0, 1.1f, 0, c).box(2.3f, 1, 3, 0, 2.1f, -.3f, c).box(2.1f, .7f, 2.6f, 0, 2.15f, -.3f, 0x9fd0ee);
  for (float sx : {-1.3f, 1.3f}) for (float sz : {-1.8f, 1.8f}) b.box(.5f, 1, 1, sx, .5f, sz, 0x16171a);
  return b.local;
}
static std::vector<Vert> planeMeshV(Rng& rnd, int kind) {
  VC b(nullptr, rnd, true); static const uint32_t BD[4] = {0xf2f4f6, 0xd9402e, 0x2f6fd0, 0xf0c030}, AC[4] = {0xd9402e, 0xf2f4f6, 0xf2f4f6, 0x2a2a2e}; uint32_t body = BD[kind % 4], acc = AC[kind % 4];
  b.box(3.4f, 3.4f, 20, 0, 3.3f, 0, body).cyl(0, 1.7f, 4, 6, 0, 3.3f, 12, body, PI_ / 2).box(30, .6f, 5.6f, 0, 3, 1.5f, acc).box(11, .5f, 3, 0, 3.6f, -8.6f, acc)
   .box(.6f, 4.6f, 3.6f, 0, 5.7f, -8.4f, acc).box(3.4f, .4f, 3, 0, 4.9f, 2, 0x9fd0ee).box(.5f, 5, .5f, 0, 3.3f, 14.3f, 0x2a2a2e).box(.5f, .5f, 5, 0, 3.3f, 14.3f, 0x2a2a2e);
  for (float sx : {-3.f, 3.f}) b.box(.7f, 2, .7f, sx, 1, 1, 0x16171a);
  return b.local;
}
static std::vector<Vert> shipMeshV(Rng& rnd, int kind) {
  VC b(nullptr, rnd, true);
  if (kind == 0) {   // cargo ship with containers
    b.box(18, 7, 64, 0, .5f, 0, 0x33383f).box(18.4f, 2, 64.4f, 0, 3.6f, 0, 0xb0302a).cyl(10.4f, 10.4f, 7, 3, 0, .5f, 34, 0x33383f, 0, 0, 1, 1.2f).box(18, .5f, 64, 0, 4.8f, 0, 0x8a8f96);
    b.box(16, 13, 8, 0, 11, -24, 0xeef0f2).box(14, 2, 8.2f, 0, 13, -24, 0x2a3a4a).box(4, 5, 4, 0, 19, -24, 0xd9402e);
    static const uint32_t CC[6] = {0xd9402e, 0x2f6fd0, 0xf0c030, 0x3aa05a, 0xe8e8e8, 0xd9782e};
    for (int r = 0; r < 4; r++) for (int c = 0; c < 2; c++) for (int l = 0; l < (r < 2 ? 2 : 1); l++) b.box(7, 4, 12, (c - .5f) * 8, 8 + l * 4.1f, -8 + r * 13.f, CC[(int)(rnd() * 6)], .08f);
  } else if (kind == 1) {   // tanker
    b.box(16, 6, 78, 0, .2f, 0, 0x2a2f36).box(16.4f, 2, 78.4f, 0, 3.1f, 0, 0x3a5a8a).cyl(9.2f, 9.2f, 6, 3, 0, .2f, 38, 0x2a2f36, 0, 0, 1, 1.2f).box(15, .8f, 76, 0, 4.1f, 0, 0x6a6f76);
    b.box(14, 12, 9, 0, 10, -32, 0xeef0f2).box(12, 2, 9.2f, 0, 12, -32, 0x2a3a4a).cyl(1.4f, 1.4f, 6, 6, 0, 18, -34, 0x2a2f36);
    for (int k = 0; k < 6; k++) b.cyl(3.2f, 3.2f, 3, 10, 0, 6.3f, -20.f + k * 10, 0xc9ced4);
    b.box(1, 1, 60, 0, 6, 2, 0xd9402e);
  } else {   // warship
    b.box(14, 6.5f, 70, 0, .6f, 0, 0x6b747d).cyl(8.1f, 8.1f, 6.5f, 3, 0, .6f, 36, 0x6b747d, 0, 0, 1, 1.3f).box(14.4f, 1.4f, 70.4f, 0, 3.9f, 0, 0x4a525a);
    b.box(10, 8, 18, 0, 8.5f, -8, 0x7e8892).box(8, 5, 10, 0, 14, -8, 0x6b747d).box(9, 1.2f, 10, 0, 16.9f, -8, 0x2a3a4a).box(.8f, 10, .8f, 0, 22, -8, 0x3a4046).box(7, .6f, .6f, 0, 24, -8, 0x3a4046);
    for (float z : {22.f, -26.f}) { b.cyl(3.2f, 3.2f, 3.2f, 10, 0, 6.6f, z, 0x59626b); b.cyl(.55f, .55f, 9, 6, 0, 7.2f, z + (z > 0 ? 5.f : -5.f), 0x2a2f36, PI_ / 2); }
    b.box(3, 3, 5, 0, 10.5f, 8, 0x59626b).box(.4f, .4f, 7, 0, 12.5f, 8, 0x2a2f36);
  }
  return b.local;
}
struct Dim { float w, d, h; };
static const Dim SHIP_DIM[3] = {{18, 64, 22}, {16, 78, 20}, {14, 70, 25}};
// a destructible prop in final units (the generator's WK scaling is applied by Gen::flush)
static Target* propTarget(Gen& G, Rng& rnd, const std::vector<Vert>& mesh, float x, float z, float ry, Dim dm, int hp, const char* nm, bool mission, bool beacon, float y) {
  Target* t = G.newTarget(x / WK, z / WK); t->nm = nm; t->deco = !mission; t->tilt = (rnd() - .5f) * 2;
  Part m; m.own = makeMesh(mesh); m.owns = true; m.mat = Mat(); m.mat.vc = true; m.local = mul(mTrans(0, y / WK, 0), mRotY(ry)); t->parts.push_back(m);
  float c = std::fabs(std::cos(ry)), s = std::fabs(std::sin(ry)), hw = (dm.w * c + dm.d * s) * .45f, hd = (dm.w * s + dm.d * c) * .45f;
  t->h = dm.h / WK; t->w = dm.w / WK; t->d = dm.d / WK; t->hp = t->maxHp = hp;
  t->b = {(x - hw) / WK, (x + hw) / WK, y / WK, (y + dm.h) / WK, (z - hd) / WK, (z + hd) / WK}; t->center = V3(x / WK, (y + dm.h * .55f) / WK, z / WK);
  if (beacon) G.addBeaconRing(t, dm.w / WK, dm.d / WK, (y + dm.h) / WK, false);
  return t;
}
static void islandLayout(Gen& G, Rng& rnd, const Isl& isl) {
  G.setCell(0); islandTerrain(G, rnd, isl);
  auto u = [](float v) { return v / WK; }; VC b(&G, rnd, false);
  static const float CITY[6][2] = {{60, -170}, {160, -170}, {60, -70}, {160, -70}, {110, 30}, {-10, -120}};
  auto rd = [&](float x, float z, float w, float d, float ry) { b.box(w, .5f, d, x, ISL_GRASS, z, 0x3a3d42, .06f, ry); };
  auto dash = [&](float x0, float z0, float x1, float z1, int n) { float ry = std::atan2(-(z1 - z0), x1 - x0); for (int k = 0; k < n; k++) { float t = (k + .5f) / n; b.box(7, .15f, .9f, x0 + (x1 - x0) * t, ISL_GRASS + .28f, z0 + (z1 - z0) * t, 0xe8e2c0, 0, ry); } };
  rd(110, -70, 18, 260, 0); rd(110, -120, 240, 18, 0); rd(110, -20, 240, 18, 0); rd(110, 60, 18, 100, 0);
  dash(110, -200, 110, 70, 15); dash(-10, -120, 230, -120, 15); dash(-10, -20, 230, -20, 15);
  for (int i = 0; i < 6; i++) { bool mis = i == 2 || i == 1; G.city(u(CITY[i][0]), u(CITY[i][1]), mis, mis); }
  for (int k = 0; k < 14; k++) {   // cars on the city roads
    bool vert = k % 2 == 0; float t = rnd(), x = vert ? 110 + (rnd() < .5f ? -4.f : 4.f) : -10 + t * 240, z = vert ? -200 + t * 270 : (rnd() < .5f ? -120.f : -20.f) + (rnd() < .5f ? -4.f : 4.f);
    propTarget(G, rnd, carMesh(rnd), x, z, vert ? 0.f : PI_ / 2, {6, 9, 6}, 1, "Car", false, false, 1.45f);
  }
  rd(105, 150, 260, 34, 0); dash(-10, 150, 220, 150, 12);   // airfield
  G.bigHouse(u(200), u(100), false); G.bigHouse(u(140), u(100), false);
  static const float PX[4] = {-5, 45, 95, 150};
  for (int i = 0; i < 4; i++) { bool pm = i == 1 || i == 3; propTarget(G, rnd, planeMeshV(rnd, i), PX[i], 112, (rnd() - .5f) * .3f, {30, 20, 8}, 2, "Plane", pm, pm, ISL_GRASS); }
  for (int k = 0; k < 3; k++) propTarget(G, rnd, planeMeshV(rnd, k + 1), 20.f + k * 70, 190, PI_ + (rnd() - .5f) * .3f, {30, 20, 8}, 2, "Plane", false, false, ISL_GRASS);
  { float rc = coastR(isl, PI_ / 2), px = isl.cx, pz0 = isl.cz + rc - 46, pl = 130;   // harbour: pier running out to sea on the south coast
    b.box(16, 2, pl, px, 1.2f, pz0 + pl / 2, 0x8a6a44, .1f);
    for (int k = 0; k < 7; k++) for (float sx : {-7.f, 7.f}) b.box(1.4f, 5, 1.4f, px + sx, -1, pz0 + 8 + k * 19.f, 0x5a4228);
    b.box(30, .5f, 22, px, ISL_GRASS, pz0 - 12, 0x6a6d72, .06f);
    float dockZ = pz0 + pl * .55f;
    propTarget(G, rnd, shipMeshV(rnd, 0), px - 26, dockZ, 0, SHIP_DIM[0], 2, "Ship", false, false, 0);
    propTarget(G, rnd, shipMeshV(rnd, 2), px + 26, dockZ + 10, 0, SHIP_DIM[2], 2, "Ship", false, false, 0); }
  { float lr = coastR(isl, 2.5f), lx = isl.cx + std::cos(2.5f) * (lr - 34), lz = isl.cz + std::sin(2.5f) * (lr - 34);   // lighthouse
    b.cyl(7, 10, 46, 10, lx, 24, lz, 0xeeeeee).cyl(8, 8, 4, 10, lx, 48, lz, 0xd9402e).box(10, 8, 10, lx, 53, lz, 0xffe9a0).cyl(0, 8, 6, 10, lx, 60, lz, 0xd9402e);
    obFinal(G, lx - 9, lx + 9, 0, 62, lz - 9, lz + 9); }
  const float gy = ISL_GRASS / WK;
  for (int k = 0; k < 95; k++) { float a = rnd() * 6.283f, r = std::sqrt(rnd()) * 140, x = -150 + std::cos(a) * r, z = 110 + std::sin(a) * r * .9f; if (onLand(isl, x, z, 60) && hillLevel(isl, x, z) == 0) G.oldTrees(u(x), u(z), 1, 0, 1, gy); }
  for (int k = 0; k < 45; k++) { float x = isl.cx + (rnd() - .5f) * 560, z = isl.cz + (rnd() - .5f) * 560;
    if (onLand(isl, x, z, 70) && hillLevel(isl, x, z) == 0 && std::hypot(x - 110, z + 60) > 150 && !(z > 85 && z < 215 && x > -30 && x < 250) && std::hypot(x, z) > 70) G.oldTrees(u(x), u(z), 1, 0, 1, gy); }
  for (int k = 0; k < 38; k++) { const Hill& hx = isl.hills[k % isl.hills.size()]; float a = rnd() * 6.283f, r = std::sqrt(rnd()) * hx.r * .8f, x = hx.x + std::cos(a) * r, z = hx.z + std::sin(a) * r; int l = hillLevel(isl, x, z);
    if (l == 1 || l == 2) G.oldTrees(u(x), u(z), 1, 0, .7f, l * 14.f / WK); }
}
static void seaShips(Gen& G, Rng& rnd, const Isl& isl, int count, int missionN, float avx, float avz) {   // ships anchored in the open water
  std::vector<std::pair<float, float>> pts;
  for (int k = 0, tries = 0; k < count && tries < 200; tries++) {
    float a = rnd() * 6.283f, r = 470 + rnd() * 90, x = isl.cx + std::cos(a) * r, z = isl.cz + std::sin(a) * r;
    if (std::fabs(x) > 540 || std::fabs(z) > 590) continue; if (std::hypot(x - avx, z - avz) < 150) continue;
    bool near = false; for (auto& p : pts) if (std::hypot(p.first - x, p.second - z) < 120) near = true; if (near) continue;
    pts.push_back({x, z}); int kind = (int)(rnd() * 3); bool mis = k < missionN;
    propTarget(G, rnd, shipMeshV(rnd, kind), x, z, rnd() * 6.283f, SHIP_DIM[kind], mis ? 3 : 2, "Ship", mis, mis, 0); k++;
  }
}
static Isl islMake(float cx, float cz, float R, Rng& rnd, bool main) {
  Isl s; s.cx = cx; s.cz = cz; s.R = R; if (main) { s.p[0] = 1.3f; s.p[1] = 4.1f; s.p[2] = 2.2f; s.hills.assign(ISL_HILLS, ISL_HILLS + 3); } else { for (int i = 0; i < 3; i++) s.p[i] = rnd() * 6.28f; } return s;
}
static void buildIslandCampaign(Gen& G, Rng& rnd, int level) {
  Isl isl = islMake(0, 0, 360, rnd, true); islandLayout(G, rnd, isl);
  seaShips(G, rnd, isl, std::min(8, 4 + level) + 3, std::min(8, 3 + level), 0, 561);
}
// streamed chunks (endless / free / houses / race): main island in chunk 0,0, open sea with ships and small islets elsewhere
static void islandChunk(Gen& G, Rng& rnd, int ci, int cj, int mode) {
  if (ci == 0 && cj == 0) { Isl isl = islMake(0, 0, 360, rnd, true); islandLayout(G, rnd, isl); return; }
  float ox = ci * CSIZE, oz = cj * CSIZE; G.setCell(0);
  float ix = ox + (rnd() - .5f) * 120, iz = oz + (rnd() - .5f) * 120;
  if (rnd() < .45f && std::hypot(ix, iz) > 640) {
    Isl isl = islMake(ix, iz, 70 + rnd() * 40, rnd, false); islandTerrain(G, rnd, isl);
    int nh = 2 + (int)(rnd() * 2); for (int k = 0; k < nh; k++) { float a = rnd() * 6.283f, r = rnd() * isl.R * .45f; G.house((isl.cx + std::cos(a) * r) / WK, (isl.cz + std::sin(a) * r) / WK, (int)(rnd() * 3), mode == MD_HOUSES); }
    for (int k = 0; k < 10; k++) { float a = rnd() * 6.283f, r = rnd() * isl.R * .7f, x = isl.cx + std::cos(a) * r, z = isl.cz + std::sin(a) * r; if (onLand(isl, x, z, 25)) G.oldTrees(x / WK, z / WK, 1, 0, 1, ISL_GRASS / WK); }
  }
  int ns = 1 + (int)(rnd() * 3);
  for (int k = 0; k < ns; k++) { int kind = (int)(rnd() * 3); float x = ox + (rnd() - .5f) * CSIZE * .8f, z = oz + (rnd() - .5f) * CSIZE * .8f; if (std::hypot(x, z) < 480) continue;
    propTarget(G, rnd, shipMeshV(rnd, kind), x, z, rnd() * 6.283f, SHIP_DIM[kind], 2, "Ship", mode == MD_ENDLESS, false, 0); }
}

#include "land.inc"
// ---- runtime state shared by world + play
struct State {
  int state = 0;   // 0 menu,1 play,2 dead,3 hangar,4 settings
  bool pause = false; int mode = 0; bool inf = false;
  int score = 0, runCoins = 0, hull = 3, level = 1, combo = 1, kills = 0, ringI = 0, hSel = 0;
  float comboT = 0, energy = 1, speed = 36, yaw = 0, pitch = 0, sx = 0, sy = 0, roll = 0, yawV = 0, pitchV = 0, invuln = 0, dodgeT = 0, dodgeCd = 0, dodgeDir = 1, shake = 0;
  float clearT = 0, deadT = 0, t = 0, spCd = 0, warpT = 0, amb = 0, orbYaw = 0, orbPit = .1f, dist = 0, timeLeft = 90, raceT = 0, slip = 0, prevS = 0, fps = 0;
  float throttle = .6f, thrustNow = 0; bool grounded = false;
  bool boostOn = false, warn = false, snap = true, raceDone = false, hasPrev = false;
  float dmgAcc = 0;   // fractional enemy damage toward the next hull pip
  std::string endKick, endTitle;
};
static State S;
static V3 shipPos, vel, knockV, fwdV, rgtV, upV(0, 1, 0);

static uint32_t worldGen = 0;   // changes whenever chunks go away: a tree job that comes back for an old world is dropped
static void clearWorld() {
  worldGen++;
  for (Chunk* c : chunks) { for (auto& m : c->meshes) m.m.release(); for (TreeCell& q : c->trees) { q.far.release(); q.near.release(); } for (Target* t : c->tg) { t->release(); delete t; } delete c; }
  chunks.clear(); targets.clear(); raceRings.clear(); course.clear();
}
static void rebuildTargets() { targets.clear(); for (Chunk* c : chunks) for (Target* t : c->tg) targets.push_back(t); }
static Chunk* newChunk(const char* id, int ci, int cj) { Chunk* c = new Chunk(); c->id = id; c->ci = ci; c->cj = cj; chunks.push_back(c); return c; }

static void buildLevel() {
  const MapDef& M = MAPS[SAVE.map]; clearWorld(); infActive = false; treesFresh = true;
  Rng rnd(1337 + S.level * 97 + SAVE.map * 1009); Gen G(rnd, M, S.level);
  std::vector<std::pair<int, int>> lanes;
  for (int i = 0; i < GRID; i++) for (int j = 0; j < GRID; j++) { if (i == OFFC && j >= 5) continue; lanes.push_back({i, j}); }
  for (int i = (int)lanes.size() - 1; i > 0; i--) { int j = (int)(rnd() * (i + 1)); std::swap(lanes[i], lanes[j]); }
  if (M.kind == MK_LAND) { buildLandCampaign(G, rnd, S.level); Chunk* lc = newChunk("campaign", 0, 0); G.flush(*lc); rebuildTargets(); return; }
  if (M.kind == MK_ISLAND) { buildIslandCampaign(G, rnd, S.level); Chunk* ic = newChunk("campaign", 0, 0); G.flush(*ic); rebuildTargets(); return; }
  int nT = std::min(7, 3 + S.level), nK = std::min(5, 1 + (S.level + 1) / 2);
  std::vector<int> tset; for (int i = 0; i < nT; i++) tset.push_back(lanes[i].first * 100 + lanes[i].second);
  int cid = 0;
  for (auto& l : lanes) {
    G.setCell(cid++); float a = rnd(), b = rnd();
    float cx = (l.first - OFFC) * CELL + (a - .5f) * 6, cz = (l.second - OFFC) * CELL + (b - .5f) * 6;
    bool isT = std::find(tset.begin(), tset.end(), l.first * 100 + l.second) != tset.end();
    genCell(G, M, cx, cz, rnd, isT ? 1 : 0);
  }
  for (int i = 0; i < nK; i++) {
    bool axisX = rnd() < .5f; float lane = ((int)(rnd() * (GRID - 1)) - OFFC + .5f) * CELL, len = 200 + rnd() * 80, c = (rnd() - .5f) * 120;
    G.tank(lane, std::max(-270.f, c - len / 2), std::min(270.f, c + len / 2), axisX);
  }
  if (M.kind == MK_STD) for (int i = 0; i < 70; i++) { float s = .8f + rnd() * 2.4f; bool dk = rnd() < .5f; float a = rnd(), b = rnd(); G.add(dk ? K_DARK : K_RUST, s * 2, s, s * 1.5f, (a - .5f) * 520, s / 2, (b - .5f) * 520, false); }
  Chunk* ch = newChunk("campaign", 0, 0); G.flush(*ch); rebuildTargets();
}
static uint32_t chunkSeed(int ci, int cj) { return (uint32_t)(((uint32_t)ci * 73856093u) ^ ((uint32_t)cj * 19349663u) ^ ((uint32_t)(SAVE.map + 1) * 83492791u) ^ ((uint32_t)(SAVE.mode + 3) * 2654435u)); }
static bool nearCourse(float x, float z) {
  for (size_t i = 1; i < course.size(); i++) {
    V3 a = course[i - 1], b = course[i]; float dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz; if (l2 < 1e-6f) l2 = 1;
    float t = clampf(((x - a.x) * dx + (z - a.z) * dz) / l2, 0, 1), ex = a.x + dx * t - x, ez = a.z + dz * t - z;
    if (ex * ex + ez * ez < 105 * 105) return true;
  }
  return false;
}
// incremental chunk build: step 0 = first 5 cells, 1 = rest, 2 = tank + flush
struct BuildJob { int ci, cj; int step = 0; Rng* rnd = nullptr; Gen* G = nullptr; std::vector<std::pair<int, int>> cells; ~BuildJob() { delete G; delete rnd; } };
static BuildJob* job = nullptr;
struct NeedC { int pri, ci, cj; }; static std::vector<NeedC> needQ; static int lastCI = 1000000, lastCJ = 1000000;
static bool jobStep() {   // returns true when the job is finished
  const MapDef& M = MAPS[SAVE.map]; int mode = SAVE.mode;
  BuildJob& j = *job;
  if (M.kind == MK_LAND) {   // whole chunk in one step
    Rng rnd(chunkSeed(j.ci, j.cj)); Gen G(rnd, M, 1 + std::min(6, (int)(std::fabs(shipPos.z) / 900))); landChunk(G, rnd, j.ci, j.cj, mode);
    char id[32]; std::snprintf(id, 32, "%d,%d", j.ci, j.cj); Chunk* ch = newChunk(id, j.ci, j.cj); G.flush(*ch); rebuildTargets(); return true;
  }
  if (M.kind == MK_ISLAND) {   // whole chunk in one step
    Rng rnd(chunkSeed(j.ci, j.cj)); Gen G(rnd, M, 1); islandChunk(G, rnd, j.ci, j.cj, mode);
    char id[32]; std::snprintf(id, 32, "%d,%d", j.ci, j.cj); Chunk* ch = newChunk(id, j.ci, j.cj); G.flush(*ch); rebuildTargets(); return true;
  }
  if (j.step == 0) {
    j.rnd = new Rng(chunkSeed(j.ci, j.cj));
    j.G = new Gen(*j.rnd, M, 1 + std::min(6, (int)(std::fabs(shipPos.z) / 900)));
    for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) j.cells.push_back({j.ci * CHK + a, j.cj * CHK + b});
    for (int i = (int)j.cells.size() - 1; i > 0; i--) { int k = (int)((*j.rnd)() * (i + 1)); std::swap(j.cells[i], j.cells[k]); }
  }
  if (j.step <= 1) {
    int nT = mode == MD_ENDLESS ? 2 : mode == MD_FREE ? 1 : 0; int lo = j.step == 0 ? 0 : 5, hi = j.step == 0 ? 5 : 9; Rng& rnd = *j.rnd;
    for (int idx = lo; idx < hi; idx++) {
      int gi = j.cells[idx].first, gj = j.cells[idx].second; j.G->setCell(idx);
      float a = rnd(), b = rnd(); float cx = gi * CELL + (a - .5f) * 6, cz = gj * CELL + (b - .5f) * 6;
      if (gi == 0 && (gj == 0 || gj == 1)) continue;
      if (nearCourse(cx * WK, cz * WK)) continue;
      if (idx < nT) genCell(*j.G, M, cx, cz, rnd, 1);
      else if (mode == MD_HOUSES && rnd() < .6f) genCell(*j.G, M, cx, cz, rnd, 2);
      else genCell(*j.G, M, cx, cz, rnd, 0);
    }
    j.step++; return false;
  }
  Rng& rnd = *j.rnd; Gen& G = *j.G;
  if (mode != MD_HOUSES && mode != MD_CAMPAIGN && rnd() < (mode == MD_RACE ? .35f : .5f)) {
    bool axisX = rnd() < .5f; int s = j.ci * CHK - 1 + (int)(rnd() * 3), s2 = j.cj * CHK - 1 + (int)(rnd() * 3);
    if (axisX) G.tank((s2 + .5f) * CELL, (j.ci * CHK - 1.5f) * CELL + 20, (j.ci * CHK + 1.5f) * CELL - 20, true);
    else G.tank((s + .5f) * CELL, (j.cj * CHK - 1.5f) * CELL + 20, (j.cj * CHK + 1.5f) * CELL - 20, false);
  }
  char id[32]; std::snprintf(id, 32, "%d,%d", j.ci, j.cj); Chunk* ch = newChunk(id, j.ci, j.cj); G.flush(*ch); rebuildTargets();
  return true;
}
static void unloadChunk(Chunk* c) {
  worldGen++;
  for (auto& m : c->meshes) m.m.release(); for (TreeCell& q : c->trees) { q.far.release(); q.near.release(); } for (Target* t : c->tg) { t->release(); delete t; }
  chunks.erase(std::find(chunks.begin(), chunks.end(), c)); delete c;
}
static double nowMs();
static void updateChunks(bool force) {
  int ci = (int)std::lround(shipPos.x / CSIZE), cj = (int)std::lround(shipPos.z / CSIZE);
  if (force || ci != lastCI || cj != lastCJ) {
    lastCI = ci; lastCJ = cj;
    for (size_t i = chunks.size(); i-- > 0;) if (std::abs(chunks[i]->ci - ci) > 1 || std::abs(chunks[i]->cj - cj) > 1) unloadChunk(chunks[i]);
    rebuildTargets(); needQ.clear();
    for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) {
      bool have = false; for (Chunk* c : chunks) if (c->ci == ci + di && c->cj == cj + dj) have = true;
      if (job && job->ci == ci + di && job->cj == cj + dj) have = true;
      if (!have) needQ.push_back({std::abs(di) + std::abs(dj), ci + di, cj + dj});
    }
    std::stable_sort(needQ.begin(), needQ.end(), [](const NeedC& a, const NeedC& b) { return a.pri < b.pri; });
    if (force) { delete job; job = nullptr; for (auto& n : needQ) { job = new BuildJob(); job->ci = n.ci; job->cj = n.cj; while (!jobStep()) {} delete job; job = nullptr; } needQ.clear(); return; }
  }
  if (!job && !needQ.empty()) { NeedC n = needQ.front(); needQ.erase(needQ.begin()); job = new BuildJob(); job->ci = n.ci; job->cj = n.cj; }
  if (job) { if (jobStep()) { delete job; job = nullptr; } }
}
static void makeCourse() {
  terrainSetMap(SAVE.map); Rng rnd(4242 + SAVE.map * 17); course.clear(); course.push_back(V3(0, 45, 0)); float a = 0;
  for (int k = 1; k <= RACE_N; k++) {
    a = clampf(a + (rnd() - .5f) * 1.2f, -.95f, .95f); V3 p = course[k - 1]; float step = 330 + rnd() * 90, dy = (rnd() - .5f) * 60;
    bool isl = MAPS[SAVE.map].kind == MK_ISLAND;   // island: stay above the skyline
    { float nx = p.x + std::sin(a) * step, nz = p.z - std::cos(a) * step; course.push_back(V3(nx, std::max(clampf(p.y + dy, 30.f, 100.f), gH(nx, nz) + 48.f), nz)); }   // rings float above the terrain
  }
}
static void paintRings() {
  for (size_t i = 0; i < raceRings.size(); i++) { RaceRing& r = raceRings[i]; r.vis = (int)i >= S.ringI && (int)i < S.ringI + 4; bool cur_ = (int)i == S.ringI; r.col = cur_ ? 0xffb21e : 0x2ad0ff; r.alpha = cur_ ? 1.f : .5f; }
}
static void initInfinite() {
  clearWorld(); infActive = true; treesFresh = true; lastCI = lastCJ = 1000000; delete job; job = nullptr; needQ.clear();
  if (SAVE.mode == MD_RACE) {
    makeCourse();
    for (size_t k = 1; k < course.size(); k++) {
      RaceRing r; r.pos = course[k]; V3 q = course[k - 1]; r.dir = V3(r.pos.x - q.x, 0, r.pos.z - q.z).norm(); raceRings.push_back(r);
    }
    S.ringI = 0; S.hasPrev = false; paintRings();
  }
  if (MAPS[SAVE.map].kind == MK_LAND) landInfinite();
  updateChunks(true);
}
