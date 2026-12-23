// ---- snddir.inc (owner: sound): once per frame from api.inc. Picks the song for the screen and drives the engine / wind / burner layers.
// Contract version: exactly the old api.inc line (one chiptune, faster while a boss is up).
static void soundDirector(float dt) {
  (void)dt; bool on = S.state == 1 && !S.pause; aEngOn = on ? (SAVE.set.ctrl == 4 ? (S.throttle > .03f || S.boostOn ? 1.f : 0.f) : 1.f) : 0.f; float sp = vel.len();
  aEngFreq = SAVE.set.ctrl == 4 ? 40 + S.throttle * 55 + sp * .4f : 48 + sp * 1.5f;
  aMusic = (SAVE.set.music && SAVE.set.sound) ? (S.state == 1 ? (S.pause ? .25f : 1.f) : .7f) : 0.f; aMusicBpm = bossActive() ? 142.f : S.state == 1 ? 120.f : 96.f;
  aWind = on ? .02f + std::min(1.f, sp / 66) * .05f : 0.f; aBurn = on && S.boostOn ? .9f : 0.f;
}
