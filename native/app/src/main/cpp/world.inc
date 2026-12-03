// ---- game data tables, save data, procedural world generation (port of makeGen/genCell), targets, chunks
enum { SP_NONE, SP_CLONE, SP_NOVA, SP_WARP };
struct Rocket { const char* id; const char* name; const char* perk; int cost; uint32_t body, acc; float speed, boost, turn; int hull; float use, regen, dcd, hit, girth, flame, nose; int special; const char* sname; float cd; bool aoe; int st[3]; };
static const Rocket RK[] = {
  {"striker", "Striker", "Balanced all-rounder. A good first rocket.", 0, 0x9097a0, 0xe23b2e, 36, 66, 1, 3, .4f, .18f, 1.3f, 1.15f, 1, 1, 1, SP_NONE, "", 0, false, {3, 3, 3}},
  {"bulwark", "Bulwark", "Armored hull (5). Slower turns. Each kill blasts nearby targets too.", 300, 0x5d646c, 0xd09a1c, 33, 60, .8f, 5, .4f, .18f, 1.3f, 1.15f, 1.3f, 1, 1, SP_NONE, "", 0, true, {2, 2, 5}},
  {"turbo", "Turbo", "Boost is 35% faster, burns 40% less energy and refills quicker.", 500, 0xc9ced4, 0xff7a1a, 36, 90, 1, 3, .24f, .32f, 1.3f, 1.15f, 1, 1.5f, 1, SP_NONE, "", 0, false, {5, 3, 2}},
  {"phantom", "Phantom", "Tiny hitbox. Dodge is ready again in 0.6 seconds.", 700, 0x2a2d38, 0x7a5cff, 36, 66, 1.1f, 3, .4f, .18f, .6f, .7f, .78f, 1, 1, SP_NONE, "", 0, false, {3, 5, 2}},
  {"replicator", "Replicator", "SPECIAL: launches 3 homing clones that blast what they hit.", 1000, 0xaab4a0, 0x2fd08a, 36, 66, 1, 3, .4f, .18f, 1.3f, 1.15f, 1, 1, 1, SP_CLONE, "CLONE", 12, false, {3, 3, 3}},
  {"nova", "Nova", "SPECIAL: shockwave destroys every target close to you, tanks from farther.", 1300, 0xd8d8e0, 0xff3f9a, 36, 66, 1, 3, .4f, .18f, 1.3f, 1.15f, 1, 1, 1, SP_NOVA, "NOVA", 18, false, {3, 3, 3}},
  {"lightspeed", "Lightspeed", "SPECIAL: 2.5 seconds at light speed. Phase through buildings, unhurt.", 1800, 0xeef6ff, 0x2aa8ff, 38, 66, 1, 3, .4f, .18f, 1.3f, 1.15f, 1, 1, 1.5f, SP_WARP, "WARP", 15, false, {4, 4, 2}}};
static const int RK_N = 7;

enum { MK_STD, MK_BLOCKY, MK_METRO, MK_CITY, MK_GAUNT, MK_MAZE };
enum { GK_NONE, GK_GRASS, GK_SAND, GK_SNOW, GK_LAVA, GK_ROAD };
enum { WX_DUST, WX_SAND, WX_SNOW, WX_SPARK, WX_LEAF, WX_EMBER };
struct MapDef { const char* name; const char* sub; int kind; uint32_t sky[5]; uint32_t fog; float fd; uint32_t hemiS, hemiG; float hemiI; uint32_t sunC; float sunI;
  uint32_t ground; int gk; uint32_t walls[4]; uint32_t conc, dark, rust, lit, wdark, tank; float mix[5]; int wx; float wr; };
static const MapDef MAPS[] = {
  {"Industrial Quarter", "Concrete · smog", MK_STD, {0x06070a, 0x1b1c20, 0x5a3a26, 0x201c1b, 0x0e1012}, 0x231f1f, .0058f, 0x8f99a6, 0x1b1612, .95f, 0xffc690, .85f, 0x24272a, GK_NONE, {0x6d7176, 0x3f4246, 0x5c534b, 0x48505a}, 0x5b5f64, 0x17191c, 0x7a3f22, 0xc98a2a, 0x161b21, 0x4d5640, {.26f, .62f, .76f, .86f, .91f}, WX_DUST, 14},
  {"Sahara Outpost", "Sandstone · heat haze", MK_STD, {0x2f5a8a, 0x8fb0cc, 0xf2cf94, 0xc99a5e, 0x7b5530}, 0xcfa879, .0046f, 0xffe2b0, 0x6a4a28, 1.05f, 0xfff0c0, 1.1f, 0xb48a55, GK_SAND, {0xb99565, 0xa37f52, 0xc8a574, 0x8f7048}, 0xa58a64, 0x3a2e22, 0x8a4a22, 0xffe0a0, 0x2c2016, 0x6f6a45, {.14f, .58f, .76f, .88f, .93f}, WX_SAND, 40},
  {"Arctic Port", "Ice · containers · snow", MK_STD, {0x0f2238, 0x5f8bb0, 0xc9e2f2, 0x9cc0d8, 0x5d7f99}, 0xa9c4d6, .0052f, 0xcfe4ff, 0x5a6a78, 1.05f, 0xe8f4ff, .9f, 0xc3d0da, GK_SNOW, {0x8e9aa6, 0x5b6c7c, 0x7b8fa3, 0xb0bcc7}, 0x9aa7b3, 0x2a3540, 0x9a4a30, 0xffdca0, 0x1b2a3a, 0x3f5f7a, {.2f, .5f, .66f, .82f, .94f}, WX_SNOW, 55},
  {"Neon District", "Night · synth glow", MK_STD, {0x050011, 0x1a0b3a, 0xff2f9e, 0x2a0a4a, 0x0a0418}, 0x1c0b36, .0056f, 0x7f6bff, 0x1a0a30, .95f, 0xff66cc, .6f, 0x120d22, GK_NONE, {0x2a2350, 0x1d2a55, 0x40235a, 0x233a66}, 0x3a3560, 0x0f0b1f, 0xc0307a, 0x22e8ff, 0x0b0b25, 0x5a2a8a, {.34f, .5f, .62f, .76f, .88f}, WX_SPARK, 18},
  {"Ember Foundry", "Slag · lava glow", MK_STD, {0x120404, 0x3a0e0a, 0xff6a1a, 0x4a1208, 0x1a0806}, 0x2a0f0a, .006f, 0xff8a60, 0x2a0e08, .9f, 0xff7a30, .8f, 0x2a1714, GK_LAVA, {0x4a3a36, 0x3a2a28, 0x5a3a30, 0x33292a}, 0x4f403b, 0x1a1110, 0xb04a1a, 0xff7a1a, 0x140a08, 0x6a2a1a, {.3f, .42f, .62f, .8f, .95f}, WX_EMBER, 30},
  {"Metropolis", "Skyscrapers · neon night", MK_METRO, {0x060a1c, 0x152a52, 0xe86a8a, 0x2a2040, 0x0a0d16}, 0x1a2038, .0048f, 0x9db8ff, 0x1a1c2a, .95f, 0xffb0a0, .7f, 0x1c1f26, GK_ROAD, {0x26364f, 0x1d2a40, 0x34425e, 0x2c3a54}, 0x4a5266, 0x12151c, 0x7a3050, 0xffe08a, 0x0c1220, 0x3a4a5a, {.6f, .76f, .88f, .95f, 1}, WX_SPARK, 12},
  {"The Gauntlet", "Pillars - beams - hardest", MK_GAUNT, {0x02070a, 0x0a2a30, 0x2fd0b0, 0x0b2024, 0x04090b}, 0x0a2a30, .0062f, 0x6fd0c0, 0x0a1a1c, 1.f, 0xa0fff0, .7f, 0x0c1416, GK_NONE, {0x2a4a4e, 0x1f3a40, 0x35585c, 0x28464a}, 0x3a5258, 0x0f1a1d, 0xe05a1a, 0x30ffd0, 0x0a1416, 0x2a4a3a, {.5f, .6f, .7f, .8f, .9f}, WX_SPARK, 20},
  {"Razor Maze", "Walls - slits - extreme", MK_MAZE, {0x120006, 0x3a0a1c, 0xff2a4a, 0x2a0612, 0x0c0206}, 0x2a0a16, .0068f, 0xff8aa0, 0x1a0610, 1.f, 0xff6a7a, .75f, 0x120408, GK_NONE, {0x4a1e2c, 0x3a1622, 0x5a2a38, 0x40202c}, 0x5a3a44, 0x1a0a10, 0xffb020, 0xff3a5a, 0x10060a, 0x6a2a3a, {.5f, .6f, .7f, .8f, .9f}, WX_EMBER, 26}};
static const int MAPS_N = 8;
struct ModeDef { const char* id; const char* name; const char* sub; bool inf; };
static const ModeDef MODES[] = {{"campaign", "Campaign", "Sectors · clear targets", false}, {"endless", "Endless", "Infinite map · survive", true}, {"free", "Free flight", "No goal · no damage", true},
  {"houses", "House strike", "90 s · hit the houses", true}, {"race", "Race", "10 rings · beat the clock", true}};
static const int MODES_N = 5;
enum { MD_CAMPAIGN, MD_ENDLESS, MD_FREE, MD_HOUSES, MD_RACE };

struct Settings { int px = 0, fx = 2, weather = 1, shake = 1, sound = 1, sens = 100, ctrl = 4, cam = 0, cull = 1, fps = 0; };
struct Save { int coins = 0; uint32_t owned = 1; int rocket = 0, map = 0, mode = 0; int size = 100; int best[3] = {0, 0, 0}; float raceBest[8] = {0, 0, 0, 0, 0, 0, 0, 0}; Settings set; };
static Save SAVE; static std::string savePath;
static void saveGame() {
  if (savePath.empty()) return;
  FILE* f = std::fopen(savePath.c_str(), "w"); if (!f) return;
  std::fprintf(f, "coins %d\nowned %u\nrocket %d\nmap %d\nmode %d\nbest %d %d %d\n", SAVE.coins, SAVE.owned, SAVE.rocket, SAVE.map, SAVE.mode, SAVE.best[0], SAVE.best[1], SAVE.best[2]);
  std::fprintf(f, "size %d\n", SAVE.size); std::fprintf(f, "race"); for (int i = 0; i < 8; i++) std::fprintf(f, " %.1f", SAVE.raceBest[i]);
  const Settings& s = SAVE.set; std::fprintf(f, "\nset %d %d %d %d %d %d %d %d %d %d\n", s.px, s.fx, s.weather, s.shake, s.sound, s.sens, s.ctrl, s.cam, s.cull, s.fps);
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
    else if (!std::strcmp(k, "best")) std::fscanf(f, "%d %d %d", &SAVE.best[0], &SAVE.best[1], &SAVE.best[2]);
    else if (!std::strcmp(k, "size")) std::fscanf(f, "%d", &SAVE.size);
    else if (!std::strcmp(k, "race")) for (int i = 0; i < 8; i++) std::fscanf(f, "%f", &SAVE.raceBest[i]);
    else if (!std::strcmp(k, "set")) { Settings& s = SAVE.set; std::fscanf(f, "%d %d %d %d %d %d %d %d %d %d", &s.px, &s.fx, &s.weather, &s.shake, &s.sound, &s.sens, &s.ctrl, &s.cam, &s.cull, &s.fps); }
  }
  std::fclose(f);
  SAVE.rocket = std::max(0, std::min(RK_N - 1, SAVE.rocket)); SAVE.map = std::max(0, std::min(MAPS_N - 1, SAVE.map)); SAVE.mode = std::max(0, std::min(MODES_N - 1, SAVE.mode)); SAVE.owned |= 1;
  SAVE.size = std::max(50, std::min(200, SAVE.size)); SAVE.set.sens = std::max(50, std::min(200, SAVE.set.sens)); aMuted = !SAVE.set.sound;
}
static const Rocket& cur() { return RK[SAVE.rocket]; }
struct Perf { int lvl = 0; float ema = 16, slow = 0, warm = 0; };
static Perf perf;
static float Q() { static const float b[3] = {0, .5f, 1}; float q = b[std::max(0, std::min(2, SAVE.set.fx))]; return perf.lvl >= 2 ? std::min(q, .5f) : q; }

// ---- constants
static const int GRID = 7, OFFC = 3, CHK = 3, RACE_N = 10; static const float CELL = 84, WK = 1.7f, RING_R = 26, LODD = 260;
static const float CSIZE = CELL * WK * CHK;

// ---- materials per generation key
enum { K_W0, K_W1, K_W2, K_W3, K_CONC, K_DARK, K_RUST, K_TLEAF, K_TTRUNK, K_RMARK, K_ROOFC, K_N };
static Mat matK[K_N], matHaz, matTower, matHouseT, matRoofT, matGround, matCityTint[5];
static GLuint texWallT[4] = {0, 0, 0, 0}, texConcT = 0, texHazT = 0, texGroundT = 0, texDarkT = 0, texRustT = 0; static int curMapIdx = -1;
static Mesh tankBody, tankTurret, beaconTall, beaconSmall; static bool tankBuilt = false;

struct AABB { float x0, x1, y0, y1, z0, z1; };
enum { PT_NORMAL, PT_BEACON, PT_RING };
struct Part { Mesh* mesh = nullptr; Mesh own; bool owns = false; Mat mat; M4 local; int type = PT_NORMAL; bool visible = true; float spin = 0, ringY = 0; };
struct Target {
  float px = 0, pz = 0, sc = 1, ysc = 1, rotY = 0, rotZ = 0;
  std::vector<Part> parts; int roofPart = -1;
  bool alive = true, tank = false, house = false, deco = false, visible = true, hasB0 = false, isCity = false, lo = false;
  float cT = -1, dust = 0, tilt = 0, h = 0, w = 0, d = 0, hf = 1, tiltNow = 0, smolder = 0, sm = 0, hitCd = 0, cy0 = 0;
  int hp = 0, maxHp = 0, ty = 0;
  AABB b{}, b0{}; V3 center;
  // tank
  bool axisX = false; float lane = 0, a = 0, b2 = 0, u = 0, sp = 10, ph = 0, puff = 0; int dir = 1; float turAng = 0;
  void release() { for (auto& p : parts) if (p.owns) p.own.release(); parts.clear(); }
};
struct StaticMesh { Mesh m; int key; bool vis = true; };
struct Chunk { int ci = 0, cj = 0; std::string id; std::vector<StaticMesh> meshes; std::vector<AABB> ob; std::vector<Target*> tg; };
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
static void applyMap(int mi) {
  const MapDef& M = MAPS[mi]; buildShared();
  freeTex(tSky); tSky = texSky(M.sky);
  env.fogC = rgbV(M.fog); env.fogD = M.fd * .7f; env.hemiS = rgbV(M.hemiS) * M.hemiI; env.hemiG = rgbV(M.hemiG) * M.hemiI;
  env.sunC = rgbV(M.sunC) * M.sunI; env.sunD = V3(-.7f, 1, .55f).norm();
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
  std::vector<AABB> ob; std::vector<Target*> tg;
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
  void placeTree(float tx, float tz, float sc, float rot, int tree) {
    float c = std::cos(rot), s = std::sin(rot), x0 = 1e9f, x1 = -1e9f, y1 = 0, z0 = 1e9f, z1 = -1e9f;
    for (int pi = treePartStart[tree]; pi < treePartStart[tree + 1]; pi++) {
      const TreePart& tp = TREE_PARTS[pi]; std::vector<Vert>& o = batch(tp.cls == 0 ? K_TLEAF : K_TTRUNK);
      std::vector<V3> pos(tp.nv), nr(tp.nv);
      for (int v = 0; v < tp.nv; v++) {
        float x = tp.p[v * 3] * sc, y = tp.p[v * 3 + 1] * sc, z = tp.p[v * 3 + 2] * sc; float X = tx + x * c - z * s, Z = tz + x * s + z * c;
        pos[v] = V3(X, y, Z); float nx = treeNrm[pi][v * 3], nz = treeNrm[pi][v * 3 + 2]; nr[v] = V3(nx * c - nz * s, treeNrm[pi][v * 3 + 1], nx * s + nz * c);
        x0 = std::min(x0, X); x1 = std::max(x1, X); z0 = std::min(z0, Z); z1 = std::max(z1, Z); y1 = std::max(y1, y);
      }
      for (int i = 0; i < tp.ni; i++) { int ix = tp.i[i]; o.push_back({pos[ix].x, pos[ix].y, pos[ix].z, nr[ix].x, nr[ix].y, nr[ix].z, 0, 0, 255, 255, 255, 255}); }
    }
    if (x1 > x0) { float mx = (x0 + x1) / 2, mz = (z0 + z1) / 2, hw = (x1 - x0) * .3f, hd = (z1 - z0) * .3f; ob.push_back({mx - hw, mx + hw, 0, y1, mz - hd, mz + hd}); }
  }
  void treeCluster(float cx, float cz, int n) {
    for (int i = 0; i < n; i++) { int key = (int)(rnd() * 8); float a = rnd(), b = rnd(), sc = 16 * (.8f + rnd() * .6f), rot = rnd() * PI_ * 2; placeTree(cx + (a - .5f) * 64, cz + (b - .5f) * 64, sc, rot, key); }
  }
  void scatter(float cx, float cz) { treeCluster(cx, cz, 1 + (int)(rnd() * 2)); }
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
    Part b; b.mesh = &beaconTall; b.type = PT_BEACON; b.local = mTrans(0, h + 55, 0); b.mat.unlit = true; b.mat.tint = rgbV(0xffa01c); b.mat.alpha = .34f; b.mat.blendAdd = true; b.mat.depthWrite = false; t->parts.push_back(b);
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
    Part bm; bm.mesh = &beaconSmall; bm.type = PT_BEACON; bm.local = mTrans(0, 38, 0); bm.mat.unlit = true; bm.mat.tint = rgbV(0xffa01c); bm.mat.alpha = .34f; bm.mat.blendAdd = true; bm.mat.depthWrite = false; t->parts.push_back(bm);
    t->u = t->a + rnd() * (t->b2 - t->a); placeTank(*t);
  }
  static void placeTank(Target& t) {
    if (t.axisX) { t.center = V3(t.u, 2.4f, t.lane); t.rotY = t.dir > 0 ? PI_ / 2 : -PI_ / 2; }
    else { t.center = V3(t.lane, 2.4f, t.u); t.rotY = t.dir > 0 ? 0 : PI_; }
    t.px = t.center.x; t.pz = t.center.z;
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
    ch.ob = ob;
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

// ---- runtime state shared by world + play
struct State {
  int state = 0;   // 0 menu,1 play,2 dead,3 hangar,4 settings
  bool pause = false; int mode = 0; bool inf = false;
  int score = 0, runCoins = 0, hull = 3, level = 1, combo = 1, kills = 0, ringI = 0, hSel = 0;
  float comboT = 0, energy = 1, speed = 36, yaw = 0, pitch = 0, sx = 0, sy = 0, roll = 0, yawV = 0, pitchV = 0, invuln = 0, dodgeT = 0, dodgeCd = 0, dodgeDir = 1, shake = 0;
  float clearT = 0, deadT = 0, t = 0, spCd = 0, warpT = 0, amb = 0, orbYaw = 0, orbPit = .1f, dist = 0, timeLeft = 90, raceT = 0, slip = 0, prevS = 0, fps = 0;
  float throttle = .6f, thrustNow = 0; bool grounded = false;
  bool boostOn = false, warn = false, snap = true, raceDone = false, hasPrev = false;
  std::string endKick, endTitle;
};
static State S;
static V3 shipPos, vel, knockV, fwdV, rgtV;

static void clearWorld() {
  for (Chunk* c : chunks) { for (auto& m : c->meshes) m.m.release(); for (Target* t : c->tg) { t->release(); delete t; } delete c; }
  chunks.clear(); targets.clear(); raceRings.clear(); course.clear();
}
static void rebuildTargets() { targets.clear(); for (Chunk* c : chunks) for (Target* t : c->tg) targets.push_back(t); }
static Chunk* newChunk(const char* id, int ci, int cj) { Chunk* c = new Chunk(); c->id = id; c->ci = ci; c->cj = cj; chunks.push_back(c); return c; }

static void buildLevel() {
  const MapDef& M = MAPS[SAVE.map]; clearWorld(); infActive = false;
  Rng rnd(1337 + S.level * 97 + SAVE.map * 1009); Gen G(rnd, M, S.level);
  std::vector<std::pair<int, int>> lanes;
  for (int i = 0; i < GRID; i++) for (int j = 0; j < GRID; j++) { if (i == OFFC && j >= 5) continue; lanes.push_back({i, j}); }
  for (int i = (int)lanes.size() - 1; i > 0; i--) { int j = (int)(rnd() * (i + 1)); std::swap(lanes[i], lanes[j]); }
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
  for (auto& m : c->meshes) m.m.release(); for (Target* t : c->tg) { t->release(); delete t; }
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
  Rng rnd(4242 + SAVE.map * 17); course.clear(); course.push_back(V3(0, 45, 0)); float a = 0;
  for (int k = 1; k <= RACE_N; k++) {
    a = clampf(a + (rnd() - .5f) * 1.2f, -.95f, .95f); V3 p = course[k - 1]; float step = 330 + rnd() * 90, dy = (rnd() - .5f) * 60;
    course.push_back(V3(p.x + std::sin(a) * step, clampf(p.y + dy, 30, 100), p.z - std::cos(a) * step));
  }
}
static void paintRings() {
  for (size_t i = 0; i < raceRings.size(); i++) { RaceRing& r = raceRings[i]; r.vis = (int)i >= S.ringI && (int)i < S.ringI + 4; bool cur_ = (int)i == S.ringI; r.col = cur_ ? 0xffb21e : 0x2ad0ff; r.alpha = cur_ ? 1.f : .5f; }
}
static void initInfinite() {
  clearWorld(); infActive = true; lastCI = lastCJ = 1000000; delete job; job = nullptr; needQ.clear();
  if (SAVE.mode == MD_RACE) {
    makeCourse();
    for (size_t k = 1; k < course.size(); k++) {
      RaceRing r; r.pos = course[k]; V3 q = course[k - 1]; r.dir = V3(r.pos.x - q.x, 0, r.pos.z - q.z).norm(); raceRings.push_back(r);
    }
    S.ringI = 0; S.hasPrev = false; paintRings();
  }
  updateChunks(true);
}
