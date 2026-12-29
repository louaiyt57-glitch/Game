// ---- public API (game.h)
static void forgetGl() {   // the EGL context is gone: drop every GL id without deleting
  for (Chunk* c : chunks) { for (auto& m : c->meshes) m.m.forget(); for (TreeCell& q : c->trees) { q.far.forget(); q.near.forget(); } for (Target* t : c->tg) for (auto& p : t->parts) if (p.owns) p.own.forget(); }
  clearWorld(); delete job; job = nullptr; needQ.clear(); lastCI = lastCJ = 1000000;
  for (int t = 0; t < 3; t++) for (int l = 0; l < 2; l++) cityMesh[t][l] = Mesh(); cityBuilt = false;
  for (auto& r : houseGeos) for (auto& h : r) { h.m = Mesh(); h.built = false; }
  tankBody = Mesh(); tankTurret = Mesh(); beaconTall = Mesh(); beaconSmall = Mesh(); ringMesh = Mesh(); allyMesh[0] = Mesh(); allyMesh[1] = Mesh(); allyProp = Mesh(); shipA = Mesh(); shipR = Mesh(); shipSurf.clear(); cubeMesh = Mesh(); shipLookIdx = -1;
  for (int i = 0; i < 4; i++) texWallT[i] = 0; texConcT = texDarkT = texRustT = texGroundT = texHazT = 0; for (int i = 0; i < K_N; i++) matK[i] = Mat(); matGround = Mat();
  owForgetGl(); curMapIdx = -1; tFlora = 0; enemyForgetGl(); vehForgetGl();
}
void gameSetSavePath(const char* path) { savePath = path ? path : ""; loadGame(); initRows(); }
void gameGlInit(int w, int h) {
  SW = w; SH = h; U = SH / 100.0f;
  initGfx();
  { std::vector<Vert> v; emitCol(v, V3(-.5f, -.5f, -.5f), V3(.5f, .5f, .5f), 0xffffff); cubeMesh = makeMesh(v); }
  glReady = true; initRows();
  if (S.state == 1 || S.state == 2) { S.state = 0; S.pause = false; settingsOpen = false; } pvReenter = pvOn;   // back from another app in the middle of a fight: netTick puts the plane back in
  applyLookNow(SAVE.rocket); shipVisible = false; previewLevel(); resizeFbo();
}
void gameGlLost() { bgWait(); tJobOn = false; nearJobOn = false; owJobsDrop(); glReady = false; gfxLost(); forgetGl(); }
void gameSetPlatform(const GamePlatform& p) { gPlat = p; }
bool gameKeepAwake() { return pvConn != 0; }
void gameQuit() { if (pvConn) { pvBye(); pvOffNet(); pvConn = 0; } }
bool gameMaxRate() { return SAVE.set.rate != 0; }
void gameScreenRate(float highest, float current) { if (highest > 1) scrMax = highest; if (current > 1) scrNow = current; }
void gameResize(int w, int h) { SW = w; SH = h; U = SH / 100.0f; if (glReady) resizeFbo(); }
bool gameBack() {
  if (settingsOpen) { toggleSettings(false); return true; }
  if (S.state == 3) { if (wsOpen) wsCloseNow(); else closeHangar(); return true; }
  if (S.state == 0 && pvScr) { friendsTap(rBack().x + U, rBack().y + U); return true; }
  if (S.state == 1) { toggleSettings(true); return true; }
  if (S.state == 2) { S.state = 0; shipVisible = false; previewLevel(); return true; }
  return false;
}
void gameTouch(int action, int id, float x, float y) { if (glReady) handleTouch(action, id, x, y); }
void gameFrame(float rawDt, float realDt) {
  if (!glReady) return; if (realDt <= 0) realDt = rawDt;
  netTick(realDt); float dt = std::min(.05f, rawDt);
  if (hitStop > 0 && S.state == 1) { hitStop -= dt; dt *= .06f; }   // impact frame
  if (S.state == 1 && !S.pause) perfTick(realDt);
  S.t += dt; frameDt = dt; postT = std::fmod(S.t, 64.f); bool paused = S.pause || (settingsOpen && !pvOn);
  if (owOn && !paused) owTick(dt);
  if (!paused) {
    if (S.state == 1) { throttleTick(dt); updatePlay(dt); updateClones(dt); }
    else if (S.state == 2) S.deadT -= dt;
    else if (S.state == 3) { shipBasisOn = false; shipScale = (wsOpen ? 1.15f : .95f) * clampf(SAVE.size / 100.f, .7f, 1.25f); shipPitch = .15f; shipYaw = S.t * .9f; shipBodyRoll = std::sin(S.t) * .15f; flameLen = (1 + .22f * std::sin(S.t * 55)) * RK[S.hSel].flame; S.boostOn = false; S.warpT = 0; }
    updateTargets(dt); if (S.state == 1) updateCombat(dt);   // after updateTargets: the tank guns own the turret angle
    updateDelayed(dt); pFire.update(dt); pSmoke.update(dt); pRing.update(dt); pGlow.update(dt); pDust.update(dt); updateDebris(dt); updateWreck(dt); updateVfx(dt);
    updateSurfaces(dt); updateJetFx(dt); S.shake = std::max(0.f, S.shake - dt * 2.2f); expLightI = std::max(0.f, expLightI - dt * 14);
    flashA = std::max(0.f, flashA - dt * 1.8f); if (toastS.t > 0) toastS.t -= dt;
  }
  bool on = S.state == 1 && !S.pause && !pvDead; aEngOn = on ? (SAVE.set.ctrl == 4 ? (S.throttle > .03f || S.boostOn ? 1.f : 0.f) : 1.f) : 0.f; float sp = vel.len(); aEngFreq = SAVE.set.ctrl == 4 ? 40 + S.throttle * 55 + sp * .4f : 48 + sp * 1.5f; aMusic = (SAVE.set.music && SAVE.set.sound) ? (S.state == 1 ? (S.pause ? .25f : 1.f) : .7f) : 0.f; aMusicBpm = bossActive() ? 142.f : S.state == 1 ? 120.f : 96.f; aWind = on ? .02f + std::min(1.f, sp / 66) * .05f : 0.f; aBurn = on && S.boostOn ? .9f : 0.f; aRain = owOn && on ? oe.rain : 0.f; if (owOn && on) aWind = aWind + .05f * oe.wind;
  { const bool dv = on && driving(); aVeh = dv ? (dr.st == DV_IN ? .75f * tsm(.55f, .95f, dr.t) : .62f + .38f * (btnGas ? 1.f : dr.rpm * .4f)) : 0.f; aVehEl = dr.kind == VK_FUTURE; if (dv) { aVehF = VSP[dr.kind].rpm * (.42f + 1.75f * dr.rpm); aVehLoad = btnGas ? 1.f : .15f; } aSkid = dv ? clampf(dr.skid + (dr.air || dr.st != DV_ON ? 0.f : std::min(.16f, dr.hv.len() * .003f)), 0.f, 1.f) : 0.f; if (driving()) { aEngOn = dr.st == DV_IN && dr.t < .5f && on ? 1.f : 0.f; aBurn = 0; } }
  if (S.state == 0 || S.state == 4) updateCamera(dt, 0); else if (S.state == 3) updateCamera(dt, 1); else if (!paused || S.state == 1) updateCamera(dt, 2);
  static float cullT = 0; cullT += dt; if (cullT > .25f) { cullT = 0; distCull(); }
  { static int n = 0; static float t = 0, top = 0; n++; t += realDt; top = std::max(top, realDt); if (t >= 1.f) { S.fps = n / t; fpsWorst = top * 1000.f; n = 0; t = top = 0; } }
  renderScene();
  drawUI();
}

void gameAudioMix(short* out, int n) { audioMix(out, n); }
