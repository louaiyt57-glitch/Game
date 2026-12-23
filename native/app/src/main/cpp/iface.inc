// ---- iface.inc: the contract between the workers of the "4 chapters x 5 bosses" update. FROZEN: only the coordinator changes this file.
// Shared constants and enums, plus forward declarations of every function that one worker calls in a file another worker owns.
// Owners of the definitions:  campaign -> chapters.inc   bosses -> bosstab.inc / boss.inc   graphics -> bossvfx.inc / chlook.inc
//                             sound -> sfx.inc / snddir.inc   assets -> bossmodels.inc / credits.inc (generated)
// Included right after base.inc, so only V3 / M4 / uint32_t are known here.

// ---------- campaign shape: 4 chapters, 5 bosses each, every boss block = 2 normal stages + 1 boss stage
enum { CH_N = 4, BOSSES_PER_CH = 5, STAGES_PER_BOSS = 3, STAGES_PER_CH = BOSSES_PER_CH * STAGES_PER_BOSS, CAMP_STAGES = CH_N * STAGES_PER_CH, BOSS_N = CH_N * BOSSES_PER_CH };

// ---------- bosses (ids in campaign order) and their models
enum { B_AEGIS, B_THORN, B_FORGE, B_TYRANT, B_ORACLE,              // chapter 1: the owner's five orb models
       B_SIROCCO, B_MIRAGE, B_GLACIER, B_TEMPEST, B_BOREAS,        // chapter 2: Storm Wastes
       B_MAGMAW, B_HYDRA, B_SCORPIO, B_WARDEN, B_COLOSSUS,         // chapter 3: Fire Ring
       B_SPECTRE, B_ECLIPSE, B_NEXUS, B_LEVIATHAN, B_OMEGA };      // chapter 4: Night Citadel
enum { ORB_MODELS = 5, BOSSM_N = 15, BOSS_MODELS = ORB_MODELS + BOSSM_N };   // model id 0-4: orbdata.inc, 5-19: bossmodels.inc (BOSSM_B64[id - 5]); model id == boss id
// bone kinds stored in the ORB1 blob (boss.inc poses them; a kind the pose code does not know stays rigid)
enum { OK_CORE = 0, OK_RING = 1, OK_AXLE = 2, OK_ARM = 3,
       OK_FLAP = 4,     // hinge: rotates about `axis` through `pivot` (wings, jaws, claws); opens with the "open" pose
       OK_PISTON = 5,   // slides along `axis` (towers, rods, spikes); extends with the "charge" pose
       OK_ORBIT = 6 };  // satellite: circles the model centre about `axis`; can be a destructible sub-part (hidden once destroyed)
// per generated model, in model units (the model is about 1 unit across, centred, nose toward -z)
struct BossModelMeta { float eyeF, eyeU, eyeR;      // cartoon eye: forward and up offset of its centre, radius
                       float hitCore, hitMid, hitOut; // the three hit spheres around the centre (weak point x1.8, heart x1, armour x0.3)
                       float len; };                 // half length along z (1 = round body); long bodies get extra hit spheres along z

// ---------- ability kinds (bosses implement them; sound and graphics may key off them). Every boss has 6 own abilities + AK_LASER
enum { AK_NONE, AK_LASER,
       // the chapter-1 abilities, rewritten as reusable kinds
       AK_RING, AK_PODBURST, AK_FAN, AK_SHELLFAN, AK_SEEKERS, AK_SHIELD, AK_LATTICE, AK_MINES, AK_LASH, AK_SUMMON, AK_SPIRAL,
       AK_RAIN, AK_METEORS, AK_RAM, AK_BOMBS, AK_SNIPER, AK_GRAVITY, AK_BLINKFAN, AK_CURTAIN, AK_PRISM, AK_BLACKHOLE, AK_SAWSPIN,
       // new kinds for chapters 2-4
       AK_TORNADO, AK_GUST, AK_CLONES, AK_MIRROR, AK_SPLITTER, AK_CHAIN, AK_EMP, AK_SHOCKWAVE, AK_BOOMERANG, AK_TETHER, AK_DIVEBOMB, AK_SATELLITES,
       AK_N };

// ---------- music, loops, UI sounds, campaign screens, camera cues
enum { MU_SILENT = -1, MU_MENU = 0, MU_CH1, MU_CH2, MU_CH3, MU_CH4, MU_BOSS1, MU_BOSS2, MU_BOSS3, MU_BOSS4, MU_FINAL, MU_CLEAR, MU_ENDING, MU_N };
enum { LP_BEAM, LP_WIND, LP_GRAVITY, LP_CHARGE, LP_N };
enum { UI_TAP, UI_BACK, UI_LOCKED, UI_STAR, UI_PAGE };
enum { CS_NONE, CS_CHAPTERS, CS_STAGES, CS_CARD, CS_CLEAR, CS_ENDING, CS_CREDITS };
enum { CC_NONE, CC_BOSS_INTRO, CC_BOSS_DOWN, CC_FINALE };

// ---------- campaign (chapters.inc). g = global campaign stage 1..60 (S.level in a campaign run)
static int campCh(int g);              // chapter 0..3
static int campSlot(int g);            // boss block 0..4 inside the chapter
static int campStageInCh(int g);       // 1..15
static bool campIsBoss(int g);         // this stage ends with its block's boss
static int campBoss(int g);            // boss id 0..19 of the block
static int campMap(int g);             // map index 0..8 the stage is flown on
static int campMission(int g);         // MS_* mission of the stage
static float campEff(int g);           // effective difficulty level: every enemy / boss scaling formula reads this, not the raw stage number
static int curChapter();               // chapter of the run in progress (menus: the selected chapter)
static const char* chName(int c);      // "GOLDEN FRONTIER" ...
static const char* chSub(int c);       // one calm line under the name
static uint32_t chAccent(int c);       // chapter accent colour (cards, select screen)
static int campScreen();               // CS_* shown right now
static bool campBack();                // Android back on a campaign screen: true when handled (api.inc asks first)

// campaign <-> menus (10-worker split): chapters.inc (campaign) keeps the state and the rules, ui.inc (menus) draws every screen and handles taps
static void campOpen(int cs);          // show a campaign screen (CS_*), CS_NONE closes it
static int campChapterOpen();          // highest chapter index the player may enter (0..3)
static bool campUnlocked(int g);       // stage g may be started from the stage list
static int campStars(int g);           // best stars 0..3 earned on stage g
static float campBestTime(int g);      // best clear time in seconds, 0 = never cleared
static int campSelChapter();           // chapter shown on the Stages screen
static void campSetSelChapter(int c);
static void campStartStage(int g);     // start a campaign run at stage g (from the Stages screen)
static void campNextFromCard();        // the player tapped through a chapter card / chapter clear / ending: go on
// ---------- bosses (bosstab.inc / boss.inc)
static const char* bossNameOf(int id); // "AEGIS"
static const char* bossTitleOf(int id);// "THE GUARDIAN"
static uint32_t bossColOf(int id);     // its colour (laser, glow, HUD)
static float bossROf(int id);          // radius in metres
static const char* bossAbNameOf(int id, int k);   // k 0..5 own abilities, 6 laser
static void bossDrawPreview(int id, const M4& world, float t);   // idle pose with the current GL state (portraits, title cards); may build the mesh

// bosses-B (bossnew.inc): the nine new ability kinds AK_TORNADO, AK_GUST, AK_SPLITTER, AK_CHAIN, AK_EMP, AK_SHOCKWAVE, AK_BOOMERANG, AK_TETHER, AK_DIVEBOMB.
// bossai.inc (bosses-A) calls it from its ability dispatcher every frame while such an ability runs; t = seconds since the ability began (0 on the
// first call, so it may reset its own state then), ex = strength 0..3, col = the boss colour. Returns true when the ability is finished.
static bool bsNewKind(int kind, float t, float dt, V3 dir, float dist, float ex, uint32_t col);
// ---------- graphics (bossvfx.inc): called every frame while an effect lives, from update code (like the boss beams)
static void vfxTelegraph(V3 c, float r, uint32_t col, float k);              // warning disc / ring where something will land, k 0..1 = time to impact
static void vfxTornado(V3 base, float r, float h, uint32_t col, float spin, float al);
static void vfxShockRing(V3 c, float r, uint32_t col, float al);             // expanding ring hugging the ground, current radius r
static void vfxBolt(V3 a, V3 b, uint32_t col, float w, float al);            // jagged lightning segment
static void vfxBubble(V3 c, float r, uint32_t col, float al);                // shield / mirror bubble
static void vfxGust(V3 p, V3 dir, float w, uint32_t col, float al);          // wind band: dust and leaves moving along dir (no comic speed lines)
static void vfxGhost(V3 p, float r, uint32_t col, float al);                 // shimmer around a decoy, or its pop when al < 0
static void vfxBurst(V3 p, float r, uint32_t col);                           // one-shot burst in a colour
static void vfxBossArena(float k, uint32_t col);                             // fight atmosphere, k 0..1 (0 = no boss)
static void camCue(int cue, V3 at, float dur);                               // CC_*: short camera moment (boss intro, boss down, finale)
// graphics (chlook.inc)
static void chapterLook(int ch);                                             // after applyMap(): the chapter's own light / haze / grade on top of the map
static void drawChapterCard(int ch, float t, float a);                       // full-screen painted background for chapter title / clear cards (text drawn by campaign); ch == CH_N: ending + credits
static unsigned bossPortrait(int id);                                        // GL texture with the boss portrait, 0 = not ready (draw a disc in bossColOf)
static void chlookForgetGl();                                                // GL context lost: drop portrait textures without deleting (api.inc forgetGl)

// ---------- sound (sfx.inc / snddir.inc)
static void sSetSong(int song);              // MU_*: cross-fades to that song
static void sAbility(int kind, int stage);   // AK_* sound, stage 0 = wind-up / telegraph, 1 = release
static void sBossIntro(int id);
static void sBossPhase(int phase);
static void sBossDown(int id);
static void sChapterCard(int ch);
static void sChapterClear();
static void sUi(int k);                      // UI_*
static void sLoop(int id, float gain);       // LP_*: continuous layer, gain 0 stops it; call every frame while it should play
static void soundDirector(float dt);         // once per frame from api.inc: engine, wind, burner and the song for the current screen
