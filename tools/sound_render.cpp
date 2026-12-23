// sound_render: listens for us. Drives the game's mixer headless (gameAudioMix -> sfxMix -> audioMix, exactly the phone's path, in 1024-sample
// buffers) and writes 16-bit 44.1 kHz mono WAVs:
//   oneshots/  every sAbility kind (wind-up, then release after the kind's telegraph time), boss intro for all 20 bosses, boss phase 1/2, boss down,
//              chapter cards 1-4, chapter clear, the five UI sounds, and the older audio.inc one-shots (legacy_*) for comparison
//   loops/     the four sLoop layers: fade in, hold, half gain, full gain, then no more calls (the 0.2 s watchdog fades them out)
//   songs/     every MU_* song for 30 s (sSetSong + aMusic; the music worker's sequencer picks the song from gSong)
//   mixes/     3 scripted gameplay mixes, each as full mix + fx stem (music off) + music stem (effects and engine silenced):
//              stage  = the real game, campaign stage 1, a simple aiming bot (engine, guns, hits, explosions, pickups as the game makes them)
//              boss   = the real game on the first boss stage + the boss hooks a fight makes (intro, abilities with loops, phases, down)
//              menu   = menu -> taps -> chapter card -> stage list -> chapter clear -> ending
//   soundboard.wav  ~2 minutes for the owner's phone: menu theme, 4 chapter cards + themes, boss theme with abilities, 10 key effects, the end
// usage: sound_render OUTDIR [all|oneshots|loops|songs|mixes|board]    (mix STAGE|BOSS|MENU full|fx|music is the internal per-stem run)
// build: g++ -std=c++17 -O2 -w -I tools/glstub -I native/app/src/main/cpp tools/sound_render.cpp -o /tmp/sound_render \
//          /lib/x86_64-linux-gnu/libEGL.so.1 /lib/x86_64-linux-gnu/libGLESv2.so.2 -lpthread       run with EGL_PLATFORM=surfaceless
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <sys/stat.h>
#include <ctime>

static const char* AKN[AK_N] = {"none", "laser", "ring", "podburst", "fan", "shellfan", "seekers", "shield", "lattice", "mines", "lash", "summon", "spiral",
  "rain", "meteors", "ram", "bombs", "sniper", "gravity", "blinkfan", "curtain", "prism", "blackhole", "sawspin", "tornado", "gust", "clones", "mirror",
  "splitter", "chain", "emp", "shockwave", "boomerang", "tether", "divebomb", "satellites"};
static const float AKW[AK_N] = {0, .9f, .5f, .35f, .5f, .3f, .4f, .7f, .45f, .35f, .6f, .8f, .6f, .4f, .85f, .9f, .45f, .8f, .8f, .25f, .6f, .7f, 1.2f, 1.f,
  .9f, .9f, .4f, .6f, .8f, .9f, 1.2f, .8f, .3f, .8f, 1.f, .4f};   // telegraph time before the release, as the plan's tables give it
static const char* MUN[MU_N] = {"menu", "ch1", "ch2", "ch3", "ch4", "boss1", "boss2", "boss3", "boss4", "final", "clear", "ending"};
static const char* LPN[LP_N] = {"beam", "wind", "gravity", "charge"};

static std::string gOut;
static std::vector<short> gBuf;
static double gMixUs = 0; static long long gMixN = 0;
static void mix(float secs) {   // append secs of audio through the phone's path, in the phone's buffer size
  int n = (int)(secs * AR + .5f); short b[1024];
  while (n > 0) { int k = std::min(n, 1024); timespec a, c; clock_gettime(CLOCK_MONOTONIC, &a); gameAudioMix(b, k); clock_gettime(CLOCK_MONOTONIC, &c);
    gMixUs += (c.tv_sec - a.tv_sec) * 1e6 + (c.tv_nsec - a.tv_nsec) / 1e3; gMixN += k; gBuf.insert(gBuf.end(), b, b + k); n -= k; }
}
static void mixUntilQuiet(float minS, float maxS) {   // mix until 0.3 s in a row stays under -66 dBFS
  float t = 0; int quiet = 0;
  while (t < maxS) { size_t s0 = gBuf.size(); mix(.05f); t += .05f; int pk = 0; for (size_t i = s0; i < gBuf.size(); i++) pk = std::max(pk, std::abs((int)gBuf[i]));
    quiet = pk < 16 ? quiet + 1 : 0; if (t >= minS && quiet >= 6) break; }
}
static void writeWav(const std::string& path, const std::vector<short>& v) {
  FILE* f = fopen(path.c_str(), "wb"); if (!f) { printf("cannot write %s\n", path.c_str()); return; }
  auto u32 = [&](uint32_t x) { fwrite(&x, 4, 1, f); }; auto u16 = [&](uint16_t x) { fwrite(&x, 2, 1, f); };
  fwrite("RIFF", 1, 4, f); u32(36 + (uint32_t)v.size() * 2); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(1); u32(44100); u32(88200); u16(2); u16(16);
  fwrite("data", 1, 4, f); u32((uint32_t)v.size() * 2); fwrite(v.data(), 2, v.size(), f); fclose(f);
}
static void silenceAll() {   // stop every voice, loop, scheduled sound and layer, then let the echo and filters ring out
  { std::lock_guard<std::mutex> lk(audMx); for (auto& v : voices) v.on = false; sxQn = 0; for (auto& s : sxSc_) s.on = false; for (auto& l : sxL) { l.on = false; l.level = 0; l.target = 0; } }
  aEngOn = 0; aWind = 0; aBurn = 0; aMusic = 0; gBuf.clear(); mix(3.f); gBuf.clear();
}
static void save(const std::string& rel) { writeWav(gOut + "/" + rel, gBuf); gBuf.clear(); }
static void setChapter(int ch) { S.state = 0; SAVE.stage = ch * STAGES_PER_CH + 1; }   // curChapter() follows SAVE.stage on menus
static void loopFor(int id, float secs, float g0, float g1) {   // call sLoop every 1/60 s like the game, gain ramping g0 -> g1
  int n = (int)(secs * 60); for (int i = 0; i < n; i++) { sLoop(id, g0 + (g1 - g0) * (i + 1) / (float)n); mix(1 / 60.f); }
}
static void songSetup(int m) { sSetSong(m); aMusic = 1; aMusicBpm = m == MU_MENU || m == MU_ENDING ? 96.f : m >= MU_BOSS1 && m <= MU_FINAL ? 142.f : 120.f; }   // bpm: contract stand-in

// ---------------------------------------------------------------- one-shots
static void renderAbility(int k) {
  sAbility(k, 0); mix(AKW[k]); sAbility(k, 1); mixUntilQuiet(1.f, 6.f);
}
static void renderOneshots() {
  mkdir((gOut + "/oneshots").c_str(), 0755); char nm[128];
  int ch = getenv("CH") ? atoi(getenv("CH")) : 0;
  for (int k = 1; k < AK_N; k++) { silenceAll(); setChapter(ch); renderAbility(k); snprintf(nm, sizeof nm, "oneshots/ab_%02d_%s.wav", k, AKN[k]); save(nm); }
  for (int id = 0; id < BOSS_N; id++) { silenceAll(); sBossIntro(id); mixUntilQuiet(1.f, 6.f); snprintf(nm, sizeof nm, "oneshots/boss_intro_%02d.wav", id); save(nm); }
  for (int p = 1; p <= 2; p++) { silenceAll(); setChapter(0); sBossPhase(p); mixUntilQuiet(1.f, 4.f); snprintf(nm, sizeof nm, "oneshots/boss_phase_%d.wav", p); save(nm); }
  for (int id : {0, 9, 14, 19}) { silenceAll(); sBossDown(id); mixUntilQuiet(1.f, 7.f); snprintf(nm, sizeof nm, "oneshots/boss_down_%02d.wav", id); save(nm); }
  for (int c = 0; c < CH_N; c++) { silenceAll(); sChapterCard(c); mixUntilQuiet(1.f, 6.f); snprintf(nm, sizeof nm, "oneshots/chapter_card_%d.wav", c + 1); save(nm); }
  silenceAll(); sChapterClear(); mixUntilQuiet(1.f, 6.f); save("oneshots/chapter_clear.wav");
  static const char* UIN[5] = {"tap", "back", "locked", "star", "page"};
  for (int u = 0; u < 5; u++) { silenceAll(); sUi(u); mixUntilQuiet(.3f, 3.f); snprintf(nm, sizeof nm, "oneshots/ui_%s.wav", UIN[u]); save(nm); }
  struct L { const char* n; void (*f)(); } legacy[] = {{"gun", [] { sGun(); }}, {"enemy_gun", [] { sEnemyGun(); }}, {"shell", [] { sShell(); }}, {"boom1", [] { sBoom(1); }},
    {"boom3", [] { sBoom(3); }}, {"alarm", [] { sAlarm(); }}, {"boss_warn", [] { sBossWarn(); }}, {"laser", [] { sLaser(); }}, {"ping", [] { sPing(); }},
    {"win", [] { sWin(); }}, {"fail", [] { sFail(); }}, {"whoosh", [] { sWhoosh(); }}};
  for (auto& l : legacy) { silenceAll(); l.f(); mixUntilQuiet(.3f, 4.f); snprintf(nm, sizeof nm, "oneshots/legacy_%s.wav", l.n); save(nm); }
}
// ---------------------------------------------------------------- loops
static void renderLoops() {
  mkdir((gOut + "/loops").c_str(), 0755); char nm[128];
  for (int id = 0; id < LP_N; id++) { silenceAll(); setChapter(0);
    loopFor(id, .5f, 0, 1); loopFor(id, 2.5f, 1, 1); loopFor(id, 1.f, .5f, .5f); loopFor(id, 1.f, 1, 1); mixUntilQuiet(.5f, 3.f);   // last: no more calls
    snprintf(nm, sizeof nm, "loops/loop_%s.wav", LPN[id]); save(nm); }
}
// ---------------------------------------------------------------- songs
static void renderSongs() {
  mkdir((gOut + "/songs").c_str(), 0755); char nm[128];
  for (int m = 0; m < MU_N; m++) { silenceAll(); for (int i = 0; i < 30 * 30; i++) { songSetup(m); mix(1 / 30.f); } snprintf(nm, sizeof nm, "songs/song_%02d_%s.wav", m, MUN[m]); save(nm); }
}
// ---------------------------------------------------------------- the real game, for the gameplay mixes
static bool gEgl = false;
static void eglUp() {
  if (gEgl) return; gEgl = true;
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, 64, EGL_HEIGHT, 36, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  remove("/tmp/br_sound_render.dat"); gameSetSavePath("/tmp/br_sound_render.dat"); gameGlInit(320, 144); gDbgNoDraw = true;
}
static float bsx = 0, bsy = 0;
static void botStep(float dt) {   // a plain aiming pilot (the core of sim_play): steer at the nearest enemy, the boss, or a tank; fire when lined up
  V3 tp, tv; bool have = false; float best = 1e9f;
  for (const Enemy& e : enemies) if (e.alive) { V3 to = e.p - shipPos; float dl = to.len(), cs = to.dot(fwdV) / std::max(dl, 1.f), sc = dl * (1.6f - cs); if (sc < best) { best = sc; tp = e.p; tv = e.v; have = true; } }
  if (!have && bossActive()) { tp = bossAimPoint(); have = true; }
  if (!have) for (Target* t : targets) if (t->alive) { float dl = (t->center - shipPos).len(); if (dl < best) { best = dl; tp = t->center; have = true; } }
  V3 want = fwdV; float dist = 1e9f;
  if (have) { dist = (tp - shipPos).len(); want = (tp + tv * (dist / PB_SPD) - shipPos).norm(); }
  float lx = want.dot(rgtV), ly = want.dot(upV), lz = want.dot(fwdV), tsx, tsy;
  if (lz > .96f) { tsx = clampf(lx * 4.f, -.6f, .6f); tsy = clampf(-ly * 5.f, -1.f, 1.f); }
  else { float rel = std::atan2(lx, ly); tsx = clampf(rel * .7f, -1.f, 1.f); float off = std::acos(clampf(lz, -1.f, 1.f)); tsy = std::fabs(rel) < .6f ? -clampf(off * 1.6f, 0.f, 1.f) : 0.f; }
  float clr = std::min(shipPos.y - gH(shipPos.x, shipPos.z), terrClear(shipPos, vel.len2() > 1 ? vel.norm() : fwdV, 60.f));
  if (clr < 45.f && fwdV.y < .25f) { float phi = std::atan2(-rgtV.y, upV.y); tsx = clampf(-phi * .6f, -.5f, .5f); tsy = -1.f; }
  float mx = 6.f * dt; bsx += clampf(tsx - bsx, -mx, mx); bsy += clampf(tsy - bsy, -mx, mx);
  stick.id = 5; stick.x = clampf(bsx, -1, 1); stick.y = clampf(bsy, -1, 1);
  btnGun = have && dist < 460.f && lz > .95f;
}
enum { STEM_FULL, STEM_FX, STEM_MUSIC };
static int gStem = STEM_FULL;
static void frameMix(float dt) {   // one game frame's worth of audio; the music stem bypasses the effects entirely
  if (gStem == STEM_MUSIC) { aEngOn = 0; aWind = 0; aBurn = 0; int n = (int)(dt * AR + .5f); short b[2048];
    while (n > 0) { int k = std::min(n, 1024); { std::lock_guard<std::mutex> lk(audMx); for (auto& v : voices) v.on = false; sxQn = 0; for (auto& s : sxSc_) s.on = false; for (auto& l : sxL) l.on = false; }
      audioMixRaw(b, k); gBuf.insert(gBuf.end(), b, b + k); n -= k; }
  } else mix(dt);
}
static void gameStep(float dt, bool bot) { if (bot && S.state == 1) botStep(dt); gameFrame(dt); if (S.state == 1) S.hull = std::max(S.hull, 3); }
static void runMix(const std::string& which) {
  eglUp(); srand(7); gfxSeed = 4242u; aSeed = 777;
  SAVE.set.sound = true; SAVE.set.music = gStem != STEM_FX; aMuted = false; SAVE.set.ctrl = 4; SAVE.coins = 0; SAVE.diff = 1; SAVE.rocket = 0;
  const float dt = 1 / 30.f;
  if (which == "stage") {   // the real game: campaign stage 1, 40 s
    SAVE.mode = MD_CAMPAIGN; SAVE.stage = 1; setMap(campMap(1)); startRun(); S.throttle = .85f;
    for (int i = 0; i < 40 * 30; i++) { gameStep(dt, true); frameMix(dt); }
  } else if (which == "boss") {   // the real game on the first boss stage, plus the hooks a boss fight calls (bosses-a wires them into bossai.inc)
    SAVE.mode = MD_CAMPAIGN; SAVE.stage = 3; setMap(campMap(3)); startRun(); S.throttle = .85f;
    struct Cue { float t; int what, a; };   // what: 0 intro, 1 wind-up, 2 release, 3 phase, 4 down
    std::vector<Cue> cues = {{1.f, 0, 0}};
    int seq[] = {AK_LASER, AK_RING, AK_SEEKERS, AK_TORNADO, AK_SHIELD, AK_EMP, AK_GRAVITY, AK_SHOCKWAVE, AK_CHAIN, AK_LASER, AK_CLONES, AK_DIVEBOMB};
    float t = 4.f; for (int k : seq) { cues.push_back({t, 1, k}); cues.push_back({t + AKW[k], 2, k}); t += AKW[k] + 3.2f; }
    cues.push_back({16.f, 3, 1}); cues.push_back({30.f, 3, 2}); cues.push_back({t + .5f, 4, 0});
    float end = t + 6.f, now = 0; int beamUntil = -1; float beamEnd = 0, windEnd = 0, gravEnd = 0, chargeEnd = 0;
    for (int i = 0; now < end; i++) { now = i * dt;
      for (auto& c : cues) if (c.t > now - dt && c.t <= now) {
        if (c.what == 0) sBossIntro(B_AEGIS); else if (c.what == 3) sBossPhase(c.a); else if (c.what == 4) sBossDown(B_AEGIS);
        else { sAbility(c.a, c.what == 1 ? 0 : 1);
          if (c.what == 1 && c.a == AK_EMP) chargeEnd = now + AKW[c.a];
          if (c.what == 2 && c.a == AK_LASER) beamEnd = now + 1.8f; if (c.what == 2 && c.a == AK_TORNADO) windEnd = now + 5.f; if (c.what == 2 && c.a == AK_GRAVITY) gravEnd = now + 2.2f; } }
      if (now < beamEnd) sLoop(LP_BEAM, 1.f); if (now < windEnd) sLoop(LP_WIND, .9f); if (now < gravEnd) sLoop(LP_GRAVITY, 1.f); if (now < chargeEnd) sLoop(LP_CHARGE, .8f);
      (void)beamUntil; gameStep(dt, true); if (gStem != STEM_FX) { sSetSong(MU_BOSS1); aMusic = 1; aMusicBpm = 142; } frameMix(dt); }
  } else {   // menu -> chapter card -> stages -> chapter clear -> ending
    SAVE.mode = MD_CAMPAIGN; SAVE.stage = 1; S.state = 0;
    struct Cue { float t; int ui; int ev; } cues[] = {{2.f, UI_TAP, -1}, {3.2f, UI_PAGE, -1}, {4.f, UI_TAP, -1}, {4.8f, UI_LOCKED, -1}, {5.6f, UI_BACK, -1},
      {6.5f, UI_TAP, -1}, {7.f, -1, 0}, {12.f, UI_PAGE, -1}, {12.6f, UI_STAR, -1}, {13.f, UI_STAR, -1}, {13.4f, UI_STAR, -1}, {14.5f, -1, 1}, {21.f, UI_TAP, -1}, {21.5f, -1, 2}};
    float now = 0;
    for (int i = 0; now < 32.f; i++) { now = i * dt;
      for (auto& c : cues) if (c.t > now - dt && c.t <= now) { if (c.ui >= 0) sUi(c.ui); else if (c.ev == 0) { campOpen(CS_CARD); sChapterCard(0); } else if (c.ev == 1) { campOpen(CS_CLEAR); sChapterClear(); } else { campOpen(CS_ENDING); } }
      gameStep(dt, false);
      if (gStem != STEM_FX) { int song = now >= 21.5f ? MU_ENDING : now >= 14.5f ? MU_CLEAR : MU_MENU; sSetSong(song); aMusic = .7f; aMusicBpm = song == MU_CLEAR ? 120.f : 96.f; }
      frameMix(dt); }
  }
}
static void renderMixes(const char* self) {
  mkdir((gOut + "/mixes").c_str(), 0755);
  for (const char* w : {"stage", "boss", "menu"}) for (const char* st : {"full", "fx", "music"}) {
    std::string cmd = std::string(self) + " " + gOut + " mix " + w + " " + st; if (system(cmd.c_str()) != 0) printf("mix %s %s failed\n", w, st); }
}
// ---------------------------------------------------------------- the sound board for the owner (~2 minutes)
static FILE* gIdx = nullptr;
static void mark(const char* what) { float t = gBuf.size() / AR; if (gIdx) fprintf(gIdx, "%d:%04.1f  %s\n", (int)t / 60, std::fmod(t, 60.f), what); printf("%5.1fs  %s\n", t, what); }
static void gap(float s) { mix(s); }
static void musicFor(int m, float secs) { for (int i = 0; i < (int)(secs * 30); i++) { songSetup(m); mix(1 / 30.f); } aMusic = 0; }
static void renderBoard() {
  gIdx = fopen((gOut + "/soundboard.txt").c_str(), "w"); silenceAll(); setChapter(0);
  mark("menu theme, with a few menu taps, a page turn and a star"); for (int i = 0; i < 14 * 30; i++) { songSetup(MU_MENU); aMusic = .8f;
    if (i == 90 || i == 120) sUi(UI_TAP); if (i == 180) sUi(UI_PAGE); if (i == 240) sUi(UI_STAR); if (i == 300) sUi(UI_BACK); mix(1 / 30.f); } aMusic = 0; gap(1.6f);
  static const char* CHN[CH_N] = {"chapter 1 GOLDEN FRONTIER", "chapter 2 STORM WASTES", "chapter 3 FIRE RING", "chapter 4 NIGHT CITADEL"};
  for (int c = 0; c < CH_N; c++) { char b[96]; snprintf(b, sizeof b, "%s: card, then its theme", CHN[c]); mark(b); setChapter(c); sChapterCard(c); mix(3.4f); musicFor(MU_CH1 + c, 9.f); gap(1.4f); }
  mark("boss fight: boss arrives, boss theme, laser (wind-up, beam), tornado, phase sting, EMP"); setChapter(1);
  sBossIntro(B_SIROCCO); for (int i = 0; i < 16 * 30; i++) { songSetup(MU_BOSS2); float t = i / 30.f;
    if (i == 75) sAbility(AK_LASER, 0); if (i == 102) sAbility(AK_LASER, 1); if (t > 3.4f && t < 5.2f) sLoop(LP_BEAM, 1);
    if (i == 190) sAbility(AK_TORNADO, 0); if (i == 217) sAbility(AK_TORNADO, 1); if (t > 7.2f && t < 11.f) sLoop(LP_WIND, .9f);
    if (i == 345) sBossPhase(1); if (i == 400) sAbility(AK_EMP, 0); if (t > 13.3f && t < 14.5f) sLoop(LP_CHARGE, .8f); if (i == 436) sAbility(AK_EMP, 1); mix(1 / 30.f); }
  aMusic = 0; gap(2.f);
  struct E { const char* n; void (*f)(); float len; } fx[] = {
    {"player cannon burst + hits", [] { for (int i = 0; i < 8; i++) { sGun(); mix(.09f); } sCrackle(); }, 1.2f},
    {"jet explodes", [] { sBoom(1.5f); }, 2.f},
    {"boss seekers (lock beeps, launch)", [] { sAbility(AK_SEEKERS, 0); mix(.4f); sAbility(AK_SEEKERS, 1); }, 1.6f},
    {"boss shield (glass swell, chime)", [] { sAbility(AK_SHIELD, 0); mix(.7f); sAbility(AK_SHIELD, 1); }, 2.f},
    {"shockwave (ground rumble, slam)", [] { sAbility(AK_SHOCKWAVE, 0); mix(.8f); sAbility(AK_SHOCKWAVE, 1); }, 2.4f},
    {"storm chain (pylons, lightning)", [] { sAbility(AK_CHAIN, 0); mix(.9f); sAbility(AK_CHAIN, 1); }, 2.2f},
    {"clones (fade, decoys pop in)", [] { sAbility(AK_CLONES, 0); mix(.4f); sAbility(AK_CLONES, 1); }, 1.4f},
    {"mirror veil (glass, ping)", [] { sAbility(AK_MIRROR, 0); mix(.6f); sAbility(AK_MIRROR, 1); }, 1.6f},
    {"gust (inhale, wind)", [] { sAbility(AK_GUST, 0); mix(.9f); sAbility(AK_GUST, 1); }, 2.2f},
    {"dive bomb (climb, whistle, impact)", [] { sAbility(AK_DIVEBOMB, 0); mix(1.f); sAbility(AK_DIVEBOMB, 1); }, 2.6f},
    {"black hole (deep pull, burst)", [] { sAbility(AK_BLACKHOLE, 0); for (int i = 0; i < 36; i++) { sLoop(LP_GRAVITY, 1); mix(1 / 30.f); } sAbility(AK_BLACKHOLE, 1); }, 1.8f}};
  setChapter(0);
  for (auto& e : fx) { mark(e.n); e.f(); mix(e.len); gap(.6f); }
  mark("boss phase sting, then the boss goes down"); sBossPhase(2); mix(1.6f); sBossDown(B_AEGIS); mix(4.f); gap(.6f);
  mark("chapter clear"); sChapterClear(); musicFor(MU_CLEAR, 5.f); gap(1.f);
  mark("ending theme"); musicFor(MU_ENDING, 11.f); mix(2.5f);
  mark("end"); fclose(gIdx); gIdx = nullptr;
  writeWav(gOut + "/soundboard.wav", gBuf); printf("soundboard %.1f s\n", gBuf.size() / AR); gBuf.clear();
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  gOut = argc > 1 ? argv[1] : "/tmp/sound"; std::string what = argc > 2 ? argv[2] : "all"; mkdir(gOut.c_str(), 0755);
  SAVE.set.sound = true; SAVE.set.music = true; aMuted = false; aMaster = .7f;
  if (what == "mix") { gStem = argc > 4 && !strcmp(argv[4], "fx") ? STEM_FX : argc > 4 && !strcmp(argv[4], "music") ? STEM_MUSIC : STEM_FULL;
    runMix(argv[3]); writeWav(gOut + "/mixes/mix_" + argv[3] + "_" + (argc > 4 ? argv[4] : "full") + ".wav", gBuf); return 0; }
  if (what == "all" || what == "oneshots") renderOneshots();
  if (what == "all" || what == "loops") renderLoops();
  if (what == "all" || what == "songs") renderSongs();
  if (what == "all" || what == "board") renderBoard();
  if (what == "all" || what == "mixes") renderMixes(argv[0]);
  if (gMixN) printf("mixer cost: %.2f us per 1024-sample buffer (%.3f%% of real time)\n", gMixUs / gMixN * 1024, gMixUs / gMixN * AR / 1e4);
  return 0;
}
