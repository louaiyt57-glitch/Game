// ---- snddir.inc (owner: music): once per frame from api.inc (main thread). Picks the song for the screen and the game state, cross-fades
// to it, and drives the engine / wind / burner layers. Reads only S, SAVE, bossActive(), bs, campScreen(), curChapter(), resultsOpen.
static const int8_t SD_MAP_CH[9] = {0, 1, 1, 3, 2, 0, 3, 2, 0};   // free flight: the chapter whose music fits each map (MAPS[] order)
static int sdChapter() {
  if (S.mode == MD_CAMPAIGN) return std::max(0, std::min(CH_N - 1, curChapter()));
  return SD_MAP_CH[std::max(0, std::min(8, SAVE.map))];
}
static int sdWanted() {   // the song this moment asks for (-2 = keep whatever plays)
  const int cs = campScreen();
  if (cs == CS_ENDING || cs == CS_CREDITS) return MU_ENDING;
  if (cs == CS_CLEAR) return MU_CLEAR;
  if (cs == CS_CARD) return MU_CH1 + sdChapter();             // the chapter card already plays the chapter's theme; play carries it on
  if (cs == CS_CHAPTERS || cs == CS_STAGES) return MU_MENU;
  if (S.state == 1) {
    if (resultsOpen) return MU_CLEAR;
    if (bossActive()) return bs.id == B_OMEGA ? MU_FINAL : MU_BOSS1 + sdChapter();
    return MU_CH1 + sdChapter();
  }
  if (S.state == 2) return -2;                                 // run over: the song goes on, quieter
  return MU_MENU;                                              // menu, hangar, settings
}
static float sdFadeFor(int from, int to) {   // cross-fade length: quick into a boss or a fanfare, slow into the ending
  if (to == MU_CLEAR) return .35f;
  if (to >= MU_BOSS1 && to <= MU_FINAL) return .9f;
  if (to == MU_ENDING) return 3.f;
  if (from >= MU_BOSS1 && from <= MU_FINAL) return 2.2f;
  return 1.6f;
}
static void soundDirector(float dt) {
  static int cand = MU_SILENT, played = MU_SILENT; static float candT = 0;
  int want = sdWanted();
  if (want != -2) {
    if (want != cand) { cand = want; candT = 0; } else candT += dt;
    // wait until a wish is steady (no flicker between screens); leaving a boss waits longer, so the boss theme rides out the death fall
    float need = (played >= MU_BOSS1 && played <= MU_FINAL && cand >= MU_CH1 && cand <= MU_CH4) ? 2.5f : played == MU_SILENT ? 0.f : .15f;
    if (cand != played && candT >= need) { musSetSong(cand, sdFadeFor(played, cand)); played = cand; }
  }
  const bool on = S.state == 1 && !S.pause, mus = SAVE.set.music && SAVE.set.sound;
  aMusic = mus ? (S.state == 1 ? (S.pause && !resultsOpen ? .3f : 1.f) : S.state == 2 ? .6f : .85f) : 0.f;
  aEngOn = on ? (SAVE.set.ctrl == 4 ? (S.throttle > .03f || S.boostOn ? 1.f : 0.f) : 1.f) : 0.f; const float sp = vel.len();
  aEngFreq = SAVE.set.ctrl == 4 ? 40 + S.throttle * 55 + sp * .4f : 48 + sp * 1.5f;
  aWind = on ? .02f + std::min(1.f, sp / 66) * .05f : 0.f; aBurn = on && S.boostOn ? .9f : 0.f;
}
