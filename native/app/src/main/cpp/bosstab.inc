// ---- bosstab.inc (owner: bosses): the 20 bosses as data. Every boss: its own colour (= laser), personality, three movement styles,
// six abilities (AbSpec rows read by the kind library in bossai.inc) plus the shared laser, an eye style and two calm phase lines.
// Chapter 1 rows reproduce the five orb bosses exactly; the kinds AK_TORNADO .. AK_DIVEBOMB (but not CLONES / MIRROR) are played
// by bossnew.inc (bosses-B), which may read the running row through gAb.
enum { ORB_N = 5 };   // the five orb models of chapter 1

// movement kinds (bossai.inc bsMove): today's fifteen styles, then the seven new ones
enum { MV_CIRCLE, MV_SLIDE, MV_SWEEP, MV_FIG8, MV_DART, MV_CORKSCREW, MV_STALK, MV_HAMMER, MV_LOWORBIT, MV_FARHOVER, MV_BLINK, MV_STRAFE,
       MV_LISSAJOUS, MV_PHASEHOP, MV_SPIRALDIVE,
       MV_ZIGZAG, MV_PENDULUM, MV_SHADOW, MV_ANCHOR, MV_HUG, MV_WEAVE, MV_HUNT, MV_N };
enum { EYE_ROUND, EYE_SLY, EYE_BROW, EYE_WIDE };
enum { BF_GHOST = 1 };   // drawn slightly see-through

// One ability. The meaning of the numbers depends on the kind (see the kind functions in bossai.inc); as a rule
// n = volleys / waves / count, m = items per volley, style = variant, spd = projectile speed, spread = angle step or distance,
// per = time between volleys, k = start delay or duration. ex (chapter strength 0..3) adds to the counts inside each kind.
struct AbSpec { uint8_t kind, n, m, style; float spd, spread, per, k; const char* name; };
struct BossDef {
  const char* name; const char* title; float hp, R; int pts; uint32_t col, col2; int model;
  AbSpec ab[6]; uint8_t mv[3];
  float aggro, prefRange, laserW;   // personality: gap between abilities (x), distances of its movement (x), weight of the laser in the pick
  uint8_t eyeStyle, fl; const char* ph1; const char* ph2;   // eye, flags, the calm lines shown when it loses its first and second third
};
static const float BT_EB = 215.f, BT_SH = 140.f;   // enemy bullet and shell speeds (enemy.inc EB_SPD / SHELL_SPD)
static const BossDef BOSSD[BOSS_N] = {
  // ======================= chapter 1: GOLDEN FRONTIER (the owner's five orb bosses, behaviour as before)
  {"AEGIS", "THE GUARDIAN", 320, 30, 4000, 0x4aa8ff, 0x1e5aa8, 0,
   {{AK_RING, 2, 22, 0, 60, 0, .95f, .8f, "PULSE RING"}, {AK_PODBURST, 10, 0, 0, BT_EB, .012f, .14f, .5f, "TWIN PODS"}, {AK_FAN, 3, 4, 0, 62, .11f, .42f, .6f, "FROST FAN"},
    {AK_SEEKERS, 2, 0, 0, 70, 0, .65f, .5f, "SEEKERS"}, {AK_SHIELD, 1, 28, 0, 64, .25f, 0, 2.3f, "AEGIS SHIELD"}, {AK_LATTICE, 5, 3, 0, 50, 26, .2f, .7f, "LATTICE"}},
   {MV_CIRCLE, MV_SLIDE, MV_SWEEP}, 1, 1, 1, EYE_ROUND, 0, "The guardian tightens its watch", "The guardian makes its last stand"},
  {"THORN", "THE TRICKSTER", 360, 31, 5000, 0x8aff40, 0x3a8a1a, 1,
   {{AK_SHELLFAN, 3, 3, 0, BT_SH, .07f, .5f, .5f, "THORN VOLLEY"}, {AK_MINES, 8, 0, 0, 7, 95, .14f, .5f, "SPORE MINES"}, {AK_LASH, 9, 3, 0, 110, .3f, .07f, .95f, "VINE LASH"},
    {AK_SUMMON, 3, 0, 0, 0, 22, .6f, 0, "SWARM"}, {AK_SPIRAL, 2, 2, 0, 72, 7, .065f, 2.5f, "SPIRAL BLOOM"}, {AK_RAIN, 14, 0, 0, 55, 125, .1f, .8f, "POISON RAIN"}},
   {MV_FIG8, MV_DART, MV_CORKSCREW}, 1, 1, 1, EYE_ROUND, 0, "Thorn grows restless", "Thorn is cornered"},
  {"FORGE", "THE BRUTE", 400, 31, 6000, 0xffa02a, 0x9a4a10, 2,
   {{AK_SHELLFAN, 2, 2, 1, BT_SH, .15f, .7f, .5f, "BLADE FAN"}, {AK_METEORS, 12, 0, 0, 88, 120, .12f, .7f, "METEORS"}, {AK_RING, 2, 26, 1, 58, 0, .8f, .7f, "FLAME WHEEL"},
    {AK_RAM, 0, 0, 0, 205, 0, 1.8f, .95f, "RAM"}, {AK_SAWSPIN, 3, 0, 0, 68, 9, .09f, 2.6f, "SAW SPIN"}, {AK_BOMBS, 2, 3, 0, 52, .14f, .85f, .8f, "MAGMA BOMBS"}},
   {MV_STALK, MV_HAMMER, MV_LOWORBIT}, 1, 1, 1, EYE_BROW, 0, "Forge heats up", "Forge runs white hot"},
  {"TYRANT", "THE SNIPER", 440, 34, 7500, 0xff3050, 0x8a1426, 3,
   {{AK_SNIPER, 1, 0, 0, 320, 0, .3f, 1.15f, "SNIPER"}, {AK_FAN, 2, 6, 1, 80, .14f, .8f, .6f, "CRESCENTS"}, {AK_SEEKERS, 4, 0, 1, 68, 0, .32f, .5f, "HOMING BARRAGE"},
    {AK_GRAVITY, 0, 26, 0, 66, 520, 0, 70, "GRAVITY WELL"}, {AK_BLINKFAN, 2, 4, 0, BT_EB, .09f, .6f, .8f, "BLINK STRIKE"}, {AK_CURTAIN, 2, 6, 0, 64, 14, .95f, .7f, "CRIMSON CURTAIN"}},
   {MV_FARHOVER, MV_BLINK, MV_STRAFE}, 1, 1, 1, EYE_SLY, 0, "Tyrant takes aim", "Tyrant fights for the high ground"},
  {"ORACLE", "THE MYSTIC", 500, 33, 9000, 0xc060ff, 0x5a2a8a, 4,
   {{AK_SPIRAL, 2, 1, 0, 76, 6.5f, .055f, 2.7f, "ORB SPIRAL"}, {AK_RAIN, 13, 0, 1, 105, 110, .09f, .7f, "CRYSTAL RAIN"}, {AK_PRISM, 2, 0, 0, 0, .85f, 1.2f, 1.9f, "PRISM BEAMS"},
    {AK_SHIELD, 3, 18, 1, 54, .5f, .85f, 2.6f, "VOID SHIELD"}, {AK_SUMMON, 3, 0, 1, 0, 26, .7f, 0, "SUMMON"}, {AK_BLACKHOLE, 0, 24, 0, 34, 330, .8f, 4.2f, "BLACK HOLE"}},
   {MV_LISSAJOUS, MV_PHASEHOP, MV_SPIRALDIVE}, 1, 1, 1, EYE_ROUND, 0, "Oracle sees further", "Oracle draws on the void"},
  // ======================= chapter 2: STORM WASTES (the elementals)
  {"SIROCCO", "THE WHIRLWIND", 560, 32, 10000, 0xffd27a, 0x9a6a2a, 5,
   {{AK_TORNADO, 1, 0, 0, 0, 0, 0, 0, "DUST DEVIL"}, {AK_SHELLFAN, 3, 3, 0, 150, .08f, .45f, .5f, "SAND FAN"}, {AK_SPIRAL, 3, 2, 0, 74, 7.5f, .06f, 2.4f, "DUST SPIRAL"},
    {AK_GUST, 1, 0, 0, 0, 0, 0, 0, "DESERT GUST"}, {AK_METEORS, 14, 0, 0, 92, 130, .11f, .7f, "DUNE METEORS"}, {AK_SUMMON, 3, 0, 0, 0, 24, .6f, 0, "SAND SWARM"}},
   {MV_CORKSCREW, MV_ZIGZAG, MV_SWEEP}, .9f, 1, 1, EYE_ROUND, 0, "The whirlwind gathers speed", "The sandstorm rises"},
  {"MIRAGE", "THE ILLUSIONIST", 580, 31, 10500, 0x40f0e0, 0x1a7a80, 6,
   {{AK_CLONES, 2, 4, 0, 70, .12f, 1.2f, 6.5f, "MIRAGE"}, {AK_MIRROR, 3, 0, 0, 90, 0, .6f, 2.6f, "MIRROR VEIL"}, {AK_CURTAIN, 2, 6, 0, 66, 14, .9f, .7f, "SHIMMER WALL"},
    {AK_BLINKFAN, 2, 4, 0, BT_EB, .09f, .55f, .8f, "FLICKER STRIKE"}, {AK_LATTICE, 5, 3, 0, 54, 26, .2f, .7f, "GLASS LATTICE"}, {AK_BOOMERANG, 1, 0, 0, 0, 0, 0, 0, "RETURNING LIGHT"}},
   {MV_PHASEHOP, MV_LISSAJOUS, MV_SHADOW}, 1, 1.15f, .8f, EYE_SLY, 0, "Reflections multiply", "The illusion wears thin"},
  {"GLACIER", "THE ICE FORTRESS", 680, 36, 11000, 0xb8f0ff, 0x4a7a9a, 7,
   {{AK_SATELLITES, 6, 0, 0, 150, .05f, .55f, 3.5f, "ICE SHELL"}, {AK_SPLITTER, 1, 0, 0, 0, 0, 0, 0, "ICICLE BURST"}, {AK_FAN, 3, 5, 0, 60, .1f, .45f, .6f, "FROST FAN"},
    {AK_RAIN, 16, 0, 0, 60, 120, .09f, .8f, "HAIL"}, {AK_RING, 2, 24, 2, 42, 0, 1.f, .8f, "FREEZE RING"}, {AK_LATTICE, 6, 3, 0, 48, 24, .18f, .7f, "CRYSTAL GRID"}},
   {MV_ANCHOR, MV_SLIDE, MV_CIRCLE}, 1.15f, .9f, 1, EYE_BROW, 0, "The ice thickens", "The fortress cracks"},
  {"TEMPEST", "THE STORM", 620, 33, 11500, 0xfff23a, 0x8a7a10, 8,
   {{AK_CHAIN, 1, 0, 0, 0, 0, 0, 0, "STORM CHAIN"}, {AK_SNIPER, 1, 0, 0, 360, 0, .25f, 1.f, "THUNDERBOLT"}, {AK_SPIRAL, 2, 1, 0, 80, 8, .05f, 2.4f, "STORM SPIRAL"},
    {AK_EMP, 1, 0, 0, 0, 0, 0, 0, "BLACKOUT"}, {AK_RAIN, 16, 0, 1, 115, 115, .08f, .6f, "LIGHTNING RAIN"}, {AK_SEEKERS, 4, 0, 1, 74, 0, .3f, .5f, "BALL LIGHTNING"}},
   {MV_DART, MV_ZIGZAG, MV_PENDULUM}, .85f, 1, 1.2f, EYE_WIDE, 0, "The storm charges up", "The storm breaks"},
  {"BOREAS", "THE NORTH WIND", 760, 38, 13000, 0xd8e0ff, 0x6a6aa0, 9,
   {{AK_GUST, 2, 0, 0, 0, 0, 0, 0, "NORTH WIND"}, {AK_FAN, 2, 6, 1, 84, .13f, .75f, .6f, "FROST CRESCENTS"}, {AK_SEEKERS, 2, 0, 0, 74, 0, .6f, .5f, "SNOW HAWKS"},
    {AK_TORNADO, 2, 0, 0, 0, 0, 0, 0, "TWIN CYCLONE"}, {AK_PRISM, 2, 0, 0, 0, .95f, 1.1f, 2.f, "AURORA"}, {AK_DIVEBOMB, 1, 0, 0, 0, 0, 0, 0, "ICE DIVE"}},
   {MV_SWEEP, MV_PENDULUM, MV_HUNT}, 1, 1.1f, 1, EYE_ROUND, 0, "The north wind howls", "The king of winter rises"},
  // ======================= chapter 3: FIRE RING (the war machines)
  {"MAGMAW", "THE DRILL", 780, 35, 14000, 0xff5a14, 0x8a2a0a, 10,
   {{AK_SHOCKWAVE, 1, 0, 0, 0, 0, 0, 0, "LAVA QUAKE"}, {AK_RAM, 0, 0, 0, 220, 0, 1.6f, .9f, "DRILL CHARGE"}, {AK_SHELLFAN, 2, 2, 1, 150, .14f, .65f, .5f, "MOLTEN FAN"},
    {AK_BOMBS, 2, 3, 0, 56, .14f, .8f, .8f, "MAGMA BOMBS"}, {AK_METEORS, 14, 0, 0, 96, 130, .1f, .7f, "ASH METEORS"}, {AK_SPLITTER, 1, 0, 0, 0, 0, 0, 0, "GEYSER"}},
   {MV_STALK, MV_HAMMER, MV_HUG}, .95f, .9f, .9f, EYE_BROW, 0, "The drill spins faster", "Magma floods the vents"},
  {"HYDRA", "THE MANY-HEADED", 820, 38, 14500, 0x3dffb0, 0x167a50, 11,
   {{AK_SATELLITES, 3, 0, 0, 160, .06f, .45f, 4.f, "THREE HEADS"}, {AK_PODBURST, 12, 0, 0, BT_EB, .014f, .12f, .5f, "HEAD VOLLEY"}, {AK_FAN, 3, 5, 0, 66, .1f, .4f, .6f, "VENOM FAN"},
    {AK_SEEKERS, 4, 0, 1, 70, 0, .28f, .5f, "HEAD SEEKERS"}, {AK_CURTAIN, 2, 7, 0, 68, 13, .85f, .7f, "ACID CURTAIN"}, {AK_SUMMON, 2, 0, 2, 0, 24, .7f, 0, "CALL THE PACK"}},
   {MV_CIRCLE, MV_FARHOVER, MV_STRAFE}, .9f, 1, 1, EYE_ROUND, 0, "The heads grow angry", "The last heads rage"},
  {"SCORPIO", "THE STINGER", 800, 35, 15000, 0xffb81c, 0x8a5a0a, 12,
   {{AK_SNIPER, 2, 0, 0, 340, 0, .28f, 1.f, "STINGER"}, {AK_FAN, 2, 6, 1, 84, .13f, .7f, .6f, "VENOM SPRAY"}, {AK_TETHER, 1, 0, 0, 0, 0, 0, 0, "PINCER BEAM"},
    {AK_MINES, 9, 0, 0, 8, 100, .12f, .5f, "VENOM MINES"}, {AK_DIVEBOMB, 1, 0, 0, 0, 0, 0, 0, "TAIL DIVE"}, {AK_SPLITTER, 1, 0, 0, 0, 0, 0, 0, "VENOM SHELL"}},
   {MV_HUG, MV_STRAFE, MV_HUNT}, 1, 1, 1, EYE_SLY, 0, "The stinger rises", "Scorpio strikes from every side"},
  {"WARDEN", "THE FORTRESS", 900, 40, 15500, 0xff6a8a, 0x8a2a40, 13,
   {{AK_PODBURST, 12, 0, 0, BT_EB, .012f, .12f, .5f, "TURRET BURSTS"}, {AK_MIRROR, 3, 0, 0, 95, 0, .6f, 3.f, "MIRROR WALL"}, {AK_LATTICE, 6, 3, 0, 56, 24, .18f, .7f, "FIRING GRID"},
    {AK_CURTAIN, 2, 7, 0, 66, 13, .9f, .7f, "BATTLEMENT"}, {AK_SHIELD, 3, 20, 1, 58, .5f, .8f, 2.6f, "BASTION"}, {AK_SUMMON, 3, 0, 2, 0, 26, .7f, 0, "GARRISON"}},
   {MV_ANCHOR, MV_SLIDE, MV_FARHOVER}, 1.1f, 1, .9f, EYE_BROW, 0, "The fortress closes its gates", "The fortress opens fire"},
  {"COLOSSUS", "THE IRON TITAN", 1000, 42, 17000, 0xffe8a0, 0x8a7040, 14,
   {{AK_SHOCKWAVE, 2, 0, 0, 0, 0, 0, 0, "GROUND POUND"}, {AK_RAM, 0, 0, 0, 230, 0, 1.6f, .9f, "SHOULDER CHARGE"}, {AK_BOMBS, 2, 4, 0, 56, .13f, .8f, .8f, "FURNACE BOMBS"},
    {AK_SEEKERS, 5, 0, 1, 72, 0, .26f, .5f, "MISSILE STORM"}, {AK_BOOMERANG, 1, 0, 0, 0, 0, 0, 0, "ROCKET FISTS"}, {AK_GRAVITY, 0, 28, 0, 68, 560, 0, 76, "MAGNET CORE"}},
   {MV_STALK, MV_HAMMER, MV_PENDULUM}, 1.05f, .95f, 1, EYE_BROW, 0, "The titan stirs", "The titan's furnace roars"},
  // ======================= chapter 4: NIGHT CITADEL (the void)
  {"SPECTRE", "THE PHANTOM", 960, 34, 18000, 0xb0ffd8, 0x4a8a70, 15,
   {{AK_CLONES, 3, 4, 0, 74, .11f, 1.1f, 7.f, "PHANTOMS"}, {AK_BLINKFAN, 3, 4, 0, BT_EB, .085f, .55f, .8f, "HAUNT"}, {AK_SPIRAL, 3, 2, 0, 78, 7, .055f, 2.6f, "SPECTRAL SPIRAL"},
    {AK_MINES, 10, 0, 0, 8, 100, .12f, .5f, "GHOST LANTERNS"}, {AK_TETHER, 1, 0, 0, 0, 0, 0, 0, "SOUL CHAIN"}, {AK_EMP, 1, 0, 0, 0, 0, 0, 0, "WAIL"}},
   {MV_PHASEHOP, MV_SHADOW, MV_LISSAJOUS}, 1, 1.1f, .9f, EYE_SLY, BF_GHOST, "The phantom fades in and out", "The phantom wails"},
  {"ECLIPSE", "THE DARK SUN", 1040, 40, 19000, 0xff3cd0, 0x7a1a6a, 16,
   {{AK_PRISM, 3, 0, 0, 0, .9f, 1.2f, 2.1f, "CORONA"}, {AK_RING, 2, 28, 2, 56, 0, .9f, .8f, "SOLAR RING"}, {AK_BLACKHOLE, 0, 28, 0, 36, 360, .8f, 4.4f, "ECLIPSE"},
    {AK_RAIN, 16, 0, 1, 110, 130, .08f, .7f, "STARFALL"}, {AK_GRAVITY, 0, 30, 0, 68, 560, 0, 74, "DARK GRAVITY"}, {AK_SPIRAL, 3, 1, 0, 80, 6.5f, .05f, 2.8f, "SUN SPIRAL"}},
   {MV_SWEEP, MV_CIRCLE, MV_ANCHOR}, 1, 1.1f, 1.1f, EYE_WIDE, 0, "The dark sun brightens", "Totality"},
  {"NEXUS", "THE LATTICE", 1080, 38, 20000, 0x7a6aff, 0x2a2a8a, 17,
   {{AK_CHAIN, 1, 0, 0, 0, 0, 0, 0, "GRID LIGHTNING"}, {AK_SATELLITES, 6, 0, 0, 170, .045f, .5f, 4.f, "CUBE SHIELD"}, {AK_LATTICE, 7, 3, 0, 58, 22, .16f, .7f, "DATA LATTICE"},
    {AK_SNIPER, 2, 0, 0, 360, 0, .26f, 1.f, "TRACE"}, {AK_TETHER, 1, 0, 0, 0, 0, 0, 0, "LINK BEAM"}, {AK_SUMMON, 4, 0, 0, 0, 24, .6f, 0, "SPAWN NODES"}},
   {MV_BLINK, MV_ZIGZAG, MV_FIG8}, .95f, 1, 1, EYE_ROUND, 0, "The lattice rearranges", "The lattice overloads"},
  {"LEVIATHAN", "THE SKY SERPENT", 1150, 44, 21000, 0x28d8ff, 0x0a5a8a, 18,
   {{AK_RAM, 0, 0, 0, 240, 0, 1.4f, .85f, "LUNGE"}, {AK_CURTAIN, 3, 7, 0, 70, 13, .8f, .7f, "TAIL SWEEP"}, {AK_TORNADO, 1, 0, 0, 0, 0, 0, 0, "WATERSPOUT"},
    {AK_GRAVITY, 0, 28, 0, 70, 560, 0, 76, "WHIRLPOOL"}, {AK_SPIRAL, 3, 1, 0, 82, 7, .05f, 2.6f, "SCALE SPIRAL"}, {AK_BOOMERANG, 1, 0, 0, 0, 0, 0, 0, "RETURNING SCALES"}},
   {MV_WEAVE, MV_CORKSCREW, MV_DART}, .95f, 1.05f, .9f, EYE_SLY, 0, "The serpent coils", "The serpent rises from the deep"},
  {"OMEGA", "THE HEART OF THE STORM", 1400, 46, 30000, 0xffffff, 0x8a8aa0, 19,
   {{AK_RING, 3, 24, 0, 66, 0, .85f, .8f, "ORB COUNCIL"}, {AK_TORNADO, 2, 0, 0, 0, 0, 0, 0, "STORM CALL"}, {AK_SHOCKWAVE, 2, 0, 0, 0, 0, 0, 0, "WAR DRUM"},
    {AK_CLONES, 3, 5, 0, 78, .1f, 1.f, 7.f, "PHANTOM HOST"}, {AK_BLACKHOLE, 0, 30, 0, 38, 380, .8f, 4.4f, "FINAL DARK"}, {AK_PRISM, 3, 0, 0, 0, .95f, 1.1f, 2.2f, "PRISM CROWN"}},
   {MV_CIRCLE, MV_BLINK, MV_SPIRALDIVE}, .9f, 1.05f, 1.2f, EYE_WIDE, 0, "The storm answers its heart", "The heart of the storm holds nothing back"}};
static int bossClampId(int id) { return std::max(0, std::min(BOSS_N - 1, id)); }
static const char* bossNameOf(int id) { return BOSSD[bossClampId(id)].name; }
static const char* bossTitleOf(int id) { return BOSSD[bossClampId(id)].title; }
static uint32_t bossColOf(int id) { return BOSSD[bossClampId(id)].col; }
static float bossROf(int id) { return BOSSD[bossClampId(id)].R; }
static bool bossKindIsNew(int kind) { return kind >= AK_TORNADO && kind <= AK_DIVEBOMB && kind != AK_CLONES && kind != AK_MIRROR; }   // played by bossnew.inc (bosses-B)
static const BossModelMeta& bossMeta(int id) {   // eye spot, hit radii and body length of the boss's model (orb models: the numbers they always had)
  static const BossModelMeta ORB_META = {.36f, 0, .13f, .11f, .24f, .5f, 1};
  int m = BOSSD[bossClampId(id)].model; return m >= ORB_MODELS && m < BOSS_MODELS && BOSSM_B64[m - ORB_MODELS] ? BOSSM_META[m - ORB_MODELS] : ORB_META;
}
