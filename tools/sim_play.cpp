// Headless gameplay sim: a human-like bot flies campaign stages (pilot controls), no rendering.
// Logs hit rate, time to kill, damage by source, enemy crashes, idle time and camera smoothness.
// usage: sim_play STAGE MAP SECONDS SEED   (env: Q=1 one CSV line, EVADE=1 bot dodges missiles / flashing drones, LOW=1 low-level free flight
//   with LOWALT=m, TANK=1 tanks only, DIFF=0..2, TRACE=1 / TR2=1 / JERK=1 / JUMP=1 debug prints). Build like the other tools; run with EGL_PLATFORM=surfaceless.
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <map>
static float frandS() { return rand() / (float)RAND_MAX; }
static void simFrame(float rawDt) {
  float dt = std::min(.05f, rawDt);
  if (hitStop > 0 && S.state == 1) { hitStop -= dt; dt *= .06f; }
  S.t += dt;
  if (!S.pause) {
    if (S.state == 1) { updatePlay(dt); updateClones(dt); }
    updateTargets(dt); if (S.state == 1) updateCombat(dt);
    updateDelayed(dt); pFire.update(dt); pSmoke.update(dt); pRing.update(dt); pGlow.update(dt); updateDebris(dt);
    S.shake = std::max(0.f, S.shake - dt * 2.2f); expLightI = std::max(0.f, expLightI - dt * 14);
    flashA = std::max(0.f, flashA - dt * 1.8f); if (toastS.t > 0) toastS.t -= dt;
  }
  updateCamera(dt, 2);
  static float cullT = 0; cullT += dt; if (cullT > .25f) { cullT = 0; distCull(); }
}
struct Track { float born = 0, engaged = -1, died = -1; int type = 0; bool byPlayer = false; };
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  int stage = argc > 1 ? atoi(argv[1]) : 1, map = argc > 2 ? atoi(argv[2]) : 0; float secs = argc > 3 ? atof(argv[3]) : 90; int seed = argc > 4 ? atoi(argv[4]) : 1;
  bool quiet = getenv("Q") != nullptr;
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, 64, EGL_HEIGHT, 36, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  remove("/tmp/br_sim_play.dat"); gameSetSavePath("/tmp/br_sim_play.dat"); gameGlInit(640, 288);
  srand(seed); SAVE.coins = 0; SAVE.mode = getenv("LOW") ? MD_FREE : MD_CAMPAIGN; SAVE.diff = getenv("DIFF") ? atoi(getenv("DIFF")) : 1; SAVE.stage = stage; SAVE.map = map; SAVE.rocket = 0; SAVE.set.ctrl = 4; SAVE.set.cam = 0; setMap(map);
  startRun(); S.level = stage; if (S.level != stage) { buildLevel(); missionInit(); }
  gfxSeed = 12345u + 7919u * seed;   // the game's own randomness differs per seed too
  const int hull0 = S.hull; S.hull = 999;   // keep flying: damage is counted, not fatal
  const float dt = 1 / 30.f; const int N = (int)(secs / dt);
  std::map<float, Track> tr; float tNow = 0, idle = 0, farT = 0; int camUnder = 0, occl = 0;
  std::vector<float> camJerk, camJump; int shellN = 0; float camRollSum = 0; int camRollBig = 0, camRollN = 0; V3 pf = camFwd, prevRel = camPos - shipPos; float prevW = 0; bool first = true;
  // human-like inputs: the bot sees the world 0.2 s late, moves the stick at most 6 units/s, with a small tremor
  std::vector<V3> seen; float sxC = 0, syC = 0; int lockFrames = 0, gunFrames = 0; float lowAlt = 1e9f; int stalls = 0;
  S.throttle = .85f;
  for (int i = 0; i < N && S.state == 1; i++) {
    tNow += dt;
    if (getenv("TANK")) { waveT = 1e9f; for (Enemy& e : enemies) e.alive = false; }   // ground-attack scenario: tanks only
    // ---- pick a target (nearest enemy, angle-weighted); else tanks; else the boss
    V3 tp, tv; bool have = false; float bestS = 1e9f;
    for (const Enemy& e : enemies) if (e.alive) { V3 to = e.p - shipPos; float dl = to.len(), cs = to.dot(fwdV) / std::max(dl, 1.f); float sc = dl * (1.6f - cs) * (e.tgtAlly ? .5f : 1.f); if (sc < bestS) { bestS = sc; tp = e.p; tv = e.v; have = true; } }
    if (!have && bossActive()) { tp = bossAimPoint(); tv = V3(); have = true; }
    if (!have) for (Target* t : targets) if (t->alive && t->tank) { V3 to = t->center - shipPos; float dl = to.len(); if (dl < bestS) { bestS = dl; tp = t->center + V3(0, 1.6f, 0); tv = t->axisX ? V3(t->dir * t->sp, 0, 0) : V3(0, 0, t->dir * t->sp); have = true; } }
    V3 want = fwdV; float dist = 1e9f;
    if (have) { dist = (tp - shipPos).len(); V3 lp = tp + tv * (dist / PB_SPD); want = (lp - shipPos).norm(); }
    else { V3 h(-shipPos.x, 0, -shipPos.z); want = h.len() > 50 ? (h.norm() + V3(0, .05f, 0)).norm() : fwdV; }
    if (getenv("LOW")) {   // low-level scenic flight: terrain following at ~18 m with a heading change every 5 s
      static float hdg = 0; static int seg = -1; int sg = (int)(tNow / 5.f); if (sg != seg) { seg = sg; hdg += (frandS() < .5f ? -1.f : 1.f) * (.8f + frandS() * .9f); }
      V3 h(-std::sin(hdg), 0, -std::cos(hdg)); if (!S.inf && (std::fabs(shipPos.x) > 260 || std::fabs(shipPos.z) > 280)) { h = V3(-shipPos.x, 0, -shipPos.z).norm(); hdg = std::atan2(-h.x, -h.z); }
      V3 ah = shipPos + h * 90.f; float da = std::max(gH(ah.x, ah.z), gH(shipPos.x, shipPos.z)) + (getenv("LOWALT") ? atof(getenv("LOWALT")) : 18.f) - shipPos.y; want = (h + V3(0, clampf(da / 70.f, -.5f, .8f), 0)).norm(); have = false; dist = 1e9f; }
    seen.push_back(want); V3 w = seen.size() > 6 ? seen[seen.size() - 7] : want;
    float lx = w.dot(rgtV), ly = w.dot(upV), lz = w.dot(fwdV);
    float phi = std::atan2(-rgtV.y, upV.y), tsx, tsy;
    if (lz > .96f) { tsx = clampf(lx * 4.f, -.6f, .6f); tsy = clampf(-ly * 5.f, -1.f, 1.f); }
    else {   // like a pilot: bank in proportion to the heading error, pull to bring the nose round and onto the target's height
      V3 fh(fwdV.x, 0, fwdV.z), wh(w.x, 0, w.z); float br = -std::atan2(fh.cross(wh).y, fh.dot(wh));
      bool bm = std::fabs(phi) < 1.6f && std::fabs(fwdV.y) < .85f && fh.len() > .3f && wh.len() > .2f;
      if (bm) { float phw = clampf(br * 2.2f, -1.25f, 1.25f); tsx = phw / 1.3f * .85f; float pe = std::asin(clampf(w.y, -1.f, 1.f)) - std::asin(clampf(fwdV.y, -1.f, 1.f));
        tsy = -clampf(pe * 2.5f * std::cos(phi) + std::fabs(br) * 1.2f * clampf(std::fabs(phi) / .8f, 0.f, 1.f), -.5f, 1.f); }
      else { float rel = std::atan2(lx, ly); tsx = clampf(rel * .7f, -1.f, 1.f); float off = std::acos(clampf(lz, -1.f, 1.f)); tsy = std::fabs(rel) < .6f ? -clampf(off * 1.6f, 0.f, 1.f) : 0.f; } }
    // evasion (EVADE=1): like a player reacting to the missile alarm or a flashing drone - break hard across the threat's line for a moment
    static float evT = 0; static V3 evW;
    if (getenv("EVADE")) {
      if (evT <= 0) { for (const EMsl& m : emsls) if (m.life > 0 && m.p.dist(shipPos) < 260.f && m.d.dot((shipPos - m.p).norm()) > .8f) { V3 th = (shipPos - m.p).norm(); evW = th.cross(V3(0, 1, 0)).norm(); if (evW.dot(fwdV) < 0) evW = evW * -1.f; evT = 1.3f; break; }
        for (const Enemy& e : enemies) if (evT <= 0 && e.alive && e.type == EN_DRONE && !e.tgtAlly && (e.state == 1 || e.state == 2) && e.p.dist(shipPos) < 240.f && e.fwd.dot((shipPos - e.p).norm()) > .9f) { V3 th = (shipPos - e.p).norm(); evW = th.cross(V3(0, 1, 0)).norm(); if (evW.dot(fwdV) < 0) evW = evW * -1.f; evT = 1.f; } }
      if (evT > 0) { evT -= dt; float ex = evW.dot(rgtV), ey = evW.dot(upV); float rel = std::atan2(ex, ey); tsx = std::fabs(phi) < 1.6f ? clampf(phi + rel, -1.25f, 1.25f) / 1.3f * .85f : clampf(rel, -1.f, 1.f); tsy = -1.f; }
    }
    // terrain: pull up when the ground comes close ahead
    float clr = std::min(shipPos.y - gH(shipPos.x, shipPos.z), terrClear(shipPos, vel.len2() > 1 ? vel.norm() : fwdV, 60.f));
    lowAlt = std::min(lowAlt, shipPos.y - gH(shipPos.x, shipPos.z));
    if (clr < 45.f && fwdV.y < .25f) { tsx = clampf(-phi * .6f, -.5f, .5f); tsy = -1.f; }
    tsx += .05f * std::sin(tNow * 7.3f + seed); tsy += .05f * std::sin(tNow * 5.1f + 2 * seed);
    float mx = 6.f * dt; sxC += clampf(tsx - sxC, -mx, mx); syC += clampf(tsy - syC, -mx, mx);
    stick.id = 5; stick.x = clampf(sxC, -1, 1); stick.y = clampf(syC, -1, 1);
    btnGun = have && dist < 460.f && lz > .95f;
    if (btnGun) gunFrames++; if (lockOn && btnGun) lockFrames++;
    if (S.speed < .32f * 38 * 1.45f) stalls++;
    if (getenv("TRACE") && i % 15 == 0) printf("t %.1f d %.0f lz %.2f lx %.2f ly %.2f phi %.2f sx %.2f sy %.2f spd %.0f alt %.0f fy %.2f\n", tNow, dist, lz, lx, ly, phi, stick.x, stick.y, S.speed, shipPos.y - gH(shipPos.x, shipPos.z), fwdV.y);
    if (getenv("TR2") && i % 60 == 0) { int ja = 0, jp = 0, da = 0; for (const Enemy& e : enemies) if (e.alive) { if (e.type == EN_JET) (e.tgtAlly ? ja : jp)++; else if (e.tgtAlly) da++; } printf("t %.0f allyhp %.1f jetsAlly %d jetsMe %d dronesAlly %d jg %.1f\n", tNow, ally.hp, ja, jp, da, gDbg.ally[1]); }
    // ---- step
    simFrame(dt);
    // ---- bookkeeping
    for (const Shot& sh : shots) if (sh.kind == 2 && sh.age <= dt * 1.01f) shellN++;
    bool anyNear = false; int live = 0;
    for (const Enemy& e : enemies) { if (!e.alive) continue; live++; Track& t = tr[e.ph]; if (t.born == 0) { t.born = tNow; t.type = e.type; } if (t.engaged < 0 && e.p.dist(shipPos) < 450.f) t.engaged = tNow; if (e.p.dist(shipPos) < 600.f) anyNear = true; }
    for (auto& kv : tr) if (kv.second.died < 0) { bool found = false; for (const Enemy& e : enemies) if (e.alive && e.ph == kv.first) { found = true; break; } if (!found) kv.second.died = tNow; }
    if (live == 0 && !bossActive()) idle += dt; if (!anyNear && !bossActive()) farT += dt;
    if (camPos.y < gH(camPos.x, camPos.z) + 1.f) camUnder++;
    { bool oc = false; for (int k = 1; k < 8; k++) { V3 q = camPos + (shipPos - camPos) * (k / 8.f); if (q.y < gH(q.x, q.z)) oc = true; } if (oc) occl++; }
    float ang = std::acos(clampf(pf.dot(camFwd), -1.f, 1.f)), wv = ang / dt; V3 rel = camPos - shipPos;
    float cr; { V3 cr_r = camFwd.cross(camUp).norm(), cr_u = cr_r.cross(camFwd); cr = std::fabs(std::atan2(-cr_r.y, cr_u.y)); }
    if (tNow > 1.f) { camRollSum += cr; if (cr > 1.05f) camRollBig++; camRollN++; }
    if (!first && tNow > 1.f) { camJerk.push_back(std::fabs(wv - prevW) / dt); camJump.push_back((rel - prevRel).len()); if (getenv("JUMP") && (rel - prevRel).len() > 3.f) printf("jump %.2f t %.2f alt %.1f camAlt %.1f spd %.0f fy %.2f phi %.2f hitStop %.3f\n", (rel - prevRel).len(), tNow, shipPos.y - gH(shipPos.x, shipPos.z), camPos.y - gH(camPos.x, camPos.z), S.speed, fwdV.y, phi, hitStop); if (getenv("JERK") && std::fabs(wv - prevW) / dt > 60) printf("jerk %.0f at t %.2f hitStop %.3f ms %d\n", std::fabs(wv - prevW) / dt, tNow, hitStop, (int)ms.on); }
    first = false; prevW = wv; pf = camFwd; prevRel = rel;
    if (resultsOpen || S.clearT > 0) break;
  }
  int kJ = 0, kD = 0, cJ = gDbg.crash[0], cD = gDbg.crash[1], nJ = 0, nD = 0; float ttkJ = 0, ttkD = 0; int nttkJ = 0, nttkD = 0;
  for (auto& kv : tr) { const Track& t = kv.second; if (t.type == EN_JET) nJ++; else nD++; }
  // kills by the player: S.kills counts them; time-to-kill: engaged -> died, for enemies that died near the player
  for (auto& kv : tr) { const Track& t = kv.second; if (t.died > 0 && t.engaged > 0) { float k = t.died - t.engaged; if (t.type == EN_JET) { ttkJ += k; nttkJ++; } else { ttkD += k; nttkD++; } } }
  std::sort(camJerk.begin(), camJerk.end()); std::sort(camJump.begin(), camJump.end());
  auto pct = [](std::vector<float>& v, float p) { return v.empty() ? 0.f : v[std::min(v.size() - 1, (size_t)(v.size() * p))]; };
  float dmgT = 0; for (float x : gDbg.dmg) dmgT += x;
  if (quiet) { printf("%s%d,%d,%d,%.0f,%d,%d,%d,%d,%d,%d,%d,%d,%.0f,%.1f,%.1f,%.1f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.0f,%.1f,%.1f,%.0f,%d\n", getenv("EVADE") ? "E" : "", stage, map, seed, tNow, nJ, nD, S.kills, cJ, cD, gDbg.rams[1], stShots, stHits, stShots ? 100.f * stHits / stShots : 0.f, gunFrames * dt, nttkJ ? ttkJ / nttkJ : 0.f, nttkD ? ttkD / nttkD : 0.f, dmgT * 60 / tNow, gDbg.dmg[0] * 60 / tNow, gDbg.dmg[1] * 60 / tNow, gDbg.dmg[4] * 60 / tNow, (gDbg.dmg[3] + gDbg.dmg[5]) * 60 / tNow, (gDbg.dmg[2] + gDbg.dmg[6]) * 60 / tNow, 100 * idle / tNow, pct(camJerk, .99f), camJump.empty() ? 0 : camJump.back(), camRollN ? 57.3f * camRollSum / camRollN : 0.f, camRollBig); return 0; }
  printf("end: %s / %s  ally dmg: drone %.1f jetgun %.1f shell %.1f jetram %.1f (hp %.1f/%.1f)\n", S.endKick.c_str(), S.endTitle.c_str(), gDbg.ally[0], gDbg.ally[1], gDbg.ally[2], gDbg.ally[3], ally.hp, ally.maxHp); printf("stage %d map %d seed %d: %.0fs  mission %d  hull0 %d | spawned J%d D%d  playerKills %d  crashes J%d D%d  rams J%d D%d\n", stage, map, seed, tNow, gMission, hull0, nJ, nD, S.kills, cJ, cD, gDbg.rams[0], gDbg.rams[1]);
  printf("  miss hist <7 %d <10 %d <15 %d <25 %d <50 %d more %d  (far misses: expired %d ground %d other %d)\n", gDbg.miss[0], gDbg.miss[1], gDbg.miss[2], gDbg.miss[3], gDbg.miss[4], gDbg.miss[5], gDbg.why[0], gDbg.why[1], gDbg.why[2]);
  printf("  shots %d hits %d acc %.0f%%  gun-held %.1fs locked %.0f%%  ttk jet %.1fs drone %.1fs (n %d/%d)\n", stShots, stHits, stShots ? 100.f * stHits / stShots : 0.f, gunFrames * dt, gunFrames ? 100.f * lockFrames / gunFrames : 0.f, nttkJ ? ttkJ / nttkJ : 0.f, nttkD ? ttkD / nttkD : 0.f, nttkJ, nttkD);
  printf("  damage taken %.2f hull/min (jetgun %.2f shell %.2f orb %.2f jetram %.2f droneram %.2f msl %.2f boss %.2f)\n", dmgT * 60 / tNow, gDbg.dmg[0] * 60 / tNow, gDbg.dmg[1] * 60 / tNow, gDbg.dmg[2] * 60 / tNow, gDbg.dmg[3] * 60 / tNow, gDbg.dmg[4] * 60 / tNow, gDbg.dmg[5] * 60 / tNow, gDbg.dmg[6] * 60 / tNow);
  printf("  tank shells fired %d\n", shellN);
  printf("  idle (no enemy alive) %.0f%%  no enemy within 600 m %.0f%%  min alt %.1f  stall frames %d\n", 100 * idle / tNow, 100 * farT / tNow, lowAlt, stalls);
  printf("  camera: jerk p50 %.1f p99 %.1f max %.1f rad/s^2  offset jump p99 %.2f max %.2f m  under %d occluded %d  roll avg %.0f deg, >60deg %d frames\n", pct(camJerk, .5f), pct(camJerk, .99f), camJerk.empty() ? 0 : camJerk.back(), pct(camJump, .99f), camJump.empty() ? 0 : camJump.back(), camUnder, occl, camRollN ? 57.3f * camRollSum / camRollN : 0.f, camRollBig);
  return 0;
}
