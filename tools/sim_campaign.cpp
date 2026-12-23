// Headless play-test of the whole campaign: a human-like bot flies every stage (missions and bosses) with the upgrades the economy
// gives by then, at a chosen difficulty and skill; no rendering. Also a save test (old save -> migrated values, atomic writes) and a
// flow test (chapter card, chapter clear, ending, credits, back, map + chapter look per stage).
//   sim_campaign run <from> <to> <diffs> <skills> <seeds> [csv]   diffs e.g. "1" or "012", skills "gap" (good/average/poor), seeds = count
//   sim_campaign save                                             save / migration test
//   sim_campaign flow                                             screen-flow test over all 60 stages (objectives forced)
// env: ONLY=<mission ids, e.g. 12 = defend+escort>, LIMIT=<s> stage time limit (default 600), TRACE=1.
// Build: g++ -std=c++17 -O2 -w -I tools/glstub -I native/app/src/main/cpp tools/sim_campaign.cpp -o sim_campaign /lib/x86_64-linux-gnu/libEGL.so.1 /lib/x86_64-linux-gnu/libGLESv2.so.2
// Run with EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1.
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <map>
#include <unistd.h>

static void simFrame(float rawDt) {   // gameFrame without drawing, sound or the camera's render work
  float dt = std::min(.05f, rawDt);
  if (hitStop > 0 && S.state == 1) { hitStop -= dt; dt *= .06f; }
  S.t += dt;
  if (!S.pause) {
    if (S.state == 1) { updatePlay(dt); updateClones(dt); }
    else if (S.state == 2) S.deadT -= dt;
    updateTargets(dt); if (S.state == 1) updateCombat(dt);
    updateDelayed(dt); pFire.update(dt); pSmoke.update(dt); pRing.update(dt); pGlow.update(dt); updateDebris(dt);
    S.shake = std::max(0.f, S.shake - dt * 2.2f); expLightI = std::max(0.f, expLightI - dt * 14);
    flashA = std::max(0.f, flashA - dt * 1.8f); if (toastS.t > 0) toastS.t -= dt;
  }
  updateCamera(dt, 2);
  static float cullT = 0; cullT += dt; if (cullT > .25f) { cullT = 0; distCull(); }
}
static float frandS(uint32_t& s) { return (float)(mulberry(s) / 4294967296.0); }

// ---------- the economy: upgrade levels a player can afford by stage g (PLAN 1.4: ~2 of each by chapter 2, ~4 + electric by chapter 4)
static int econLevel(int g) { return g <= 16 ? (int)std::lround(2.f * (g - 1) / 15.f) : g <= 46 ? 2 + (int)std::lround(2.f * (g - 16) / 30.f) : 4 + (g >= 55); }
static int econCost(int g) { int L = econLevel(g), c = 0; for (int l = 0; l < L; l++) c += 4 * (250 * (l + 1) * (l + 2) / 2); return c + (g >= 46 ? ELEC_COST : 0); }

// ---------- bot skills: reaction delay (frames at 30 fps), stick speed (units/s), aim noise (rad), chance to break away from a threat, missile use
struct Skill { const char* name; int delay; float stickV, noise, evade, tremor; bool mslAir; };
static const Skill SK[3] = {{"good", 4, 7.5f, .012f, 1.f, .035f, true}, {"average", 6, 6.f, .025f, .6f, .05f, false}, {"poor", 10, 4.5f, .05f, 0.f, .08f, false}};

struct RunRes { int g, diff, skill, seed, mission; bool win; std::string why; float t, dmg, ttkJet, bossT; int hullEnd, stars, acc, coins, jetKills, jets; float src[8]; };

static RunRes playStage(int g, int diff, int sk, int seed, float limit) {
  const Skill& K = SK[sk];
  // a fresh player with the economy's upgrades at this stage
  SAVE.coins = 0; SAVE.diff = diff; SAVE.mode = MD_CAMPAIGN; SAVE.rocket = 0; SAVE.set.ctrl = 4; SAVE.set.cam = 0; SAVE.top = CAMP_STAGES; SAVE.sel = g; SAVE.stage = g;
  for (int i = 0; i < 4; i++) SAVE.up[i] = econLevel(g); SAVE.elec = g >= 46; lkDirty = true;
  gDbg = DbgStat(); srand(seed); gfxSeed = 12345u + 7919u * seed + 31u * g;
  S.state = 0; startRun(); if (gCampScreen == CS_CARD) campNextFromCard();
  const int hull0 = S.hull; uint32_t rs = 977u * seed + 13u * g + 7u * sk + 1;
  RunRes R{}; R.g = g; R.diff = diff; R.skill = sk; R.seed = seed; R.mission = gMission;
  const float dt = 1 / 30.f; float tNow = 0, bossT0 = -1, evT = 0; V3 evW; std::vector<V3> seen; float sxC = 0, syC = 0; V3 noiseV;
  std::map<float, std::pair<float, float>> jt; int jetKills = 0;   // jet key -> (engaged, died)
  Target* mslTgt = nullptr; bool mslBoss = false;
  S.throttle = .85f;
  while (S.state == 1 && !resultsOpen && tNow < limit) {
    tNow += dt;
    if (bossActive() && bossT0 < 0) bossT0 = tNow;
    // ---- what to go for: enemies (those after the ally first), the boss, then the mission objective
    V3 tp, tv; bool have = false, gunIt = false; float bestS = 1e9f; Target* gt = nullptr; bool mission = S.mode == MD_CAMPAIGN;
    for (const Enemy& e : enemies) if (e.alive) { V3 to = e.p - shipPos; float dl = to.len(), cs = to.dot(fwdV) / std::max(dl, 1.f); float sc = dl * (1.6f - cs) * (e.tgtAlly ? .45f : 1.f); if (sc < bestS) { bestS = sc; tp = e.p; tv = e.v; have = true; gunIt = true; } }
    if (bossActive() && !bs.dead && (!have || bestS > 700.f)) { tp = bossAimPoint(); tv = V3(); have = true; gunIt = true; }
    if (!have && mission && gMission == MS_STRIKE) {
      for (Target* t : targets) if (t->alive && !t->deco && t->visible) { float dl = (t->center - shipPos).len(); if (dl < bestS) { bestS = dl; gt = t; } }
      if (gt) { tp = gt->center + V3(0, gt->tank ? 1.6f : 2.f, 0); tv = gt->tank ? (gt->axisX ? V3(gt->dir * gt->sp, 0, 0) : V3(0, 0, gt->dir * gt->sp)) : V3(); have = true; gunIt = gt->tank; }
    }
    V3 want = fwdV; float dist = 1e9f;
    if (have) { dist = (tp - shipPos).len(); V3 lp = tp + tv * (dist / PB_SPD); want = (lp - shipPos).norm(); }
    bool atBoss = have && bossActive() && tp.dist(bossAimPoint()) < 1.f;
    if (atBoss) {   // like a player: keep a safe distance from the boss, pass beside it rather than into it
      static bool brk = false; float rr = bossROf(bs.id); if (dist < 120.f + rr) brk = true; else if (dist > 330.f + rr) brk = false;
      if (brk) { V3 aw = (shipPos - tp).norm(); V3 sd = aw.cross(V3(0, 1, 0)).norm(); want = (aw * .7f + sd * .7f + V3(0, .15f, 0)).norm(); gunIt = false; }
    }
    else if (mission && gMission == MS_RACE && S.ringI < (int)raceRings.size()) {   // ring run: line up on the ring's axis, then through its middle
      const RaceRing& r = raceRings[S.ringI]; float sd = (shipPos - r.pos).dot(r.dir), side = sd < 0 ? -1.f : 1.f;
      V3 aimP = r.pos + r.dir * (side * clampf(std::fabs(sd) * .55f, 0.f, 110.f)); want = (aimP - shipPos).norm(); dist = (aimP - shipPos).len();
    } else if (ally.on && ally.alive) {   // guard the base / transport: circle it
      V3 rel = shipPos - ally.p; rel.y = 0; float rl = rel.len(); V3 rn = rl > 1 ? rel * (1.f / rl) : V3(1, 0, 0), tan = V3(0, 1, 0).cross(rn);
      V3 aimP = ally.p + rn * 220.f + tan * 160.f; aimP.y = ally.p.y + 70.f; want = (aimP - shipPos).norm();
    } else { V3 h(-shipPos.x, 0, -shipPos.z); want = h.len() > 50 ? (h.norm() + V3(0, .05f, 0)).norm() : fwdV; }
    // aim noise: a slowly wandering error, bigger for weaker pilots
    if ((int)(tNow * 30) % 15 == 0) noiseV = V3(frandS(rs) - .5f, frandS(rs) - .5f, frandS(rs) - .5f) * (2.f * K.noise);
    want = (want + noiseV).norm();
    seen.push_back(want); V3 w = (int)seen.size() > K.delay ? seen[seen.size() - 1 - K.delay] : want;
    float lx = w.dot(rgtV), ly = w.dot(upV), lz = w.dot(fwdV);
    float phi = std::atan2(-rgtV.y, upV.y), tsx, tsy;
    const float fine = racing() ? .6f : 1.f;   // ring runs need a gentler hand than a dogfight
    if (lz > .96f) { tsx = clampf(lx * 4.f * fine, -.6f, .6f); tsy = clampf(-ly * 5.f * fine, -1.f, 1.f); }
    else {
      V3 fh(fwdV.x, 0, fwdV.z), wh(w.x, 0, w.z); float br = -std::atan2(fh.cross(wh).y, fh.dot(wh));
      bool bm = std::fabs(phi) < 1.6f && std::fabs(fwdV.y) < .85f && fh.len() > .3f && wh.len() > .2f;
      if (bm) { float phw = clampf(br * 2.2f, -1.25f, 1.25f); tsx = phw / 1.3f * .85f; float pe = std::asin(clampf(w.y, -1.f, 1.f)) - std::asin(clampf(fwdV.y, -1.f, 1.f));
        tsy = -clampf(pe * 2.5f * std::cos(phi) + std::fabs(br) * 1.2f * clampf(std::fabs(phi) / .8f, 0.f, 1.f), -.5f, 1.f); }
      else { float rel = std::atan2(lx, ly); tsx = clampf(rel * .7f, -1.f, 1.f); float off = std::acos(clampf(lz, -1.f, 1.f)); tsy = std::fabs(rel) < .6f ? -clampf(off * 1.6f, 0.f, 1.f) : 0.f; } }
    if (!have && mission && gMission == MS_RACE && S.ringI < (int)raceRings.size()) {   // ring run: fly it like a pilot - bank for heading, pitch for the ring's height
      const RaceRing& r = raceRings[S.ringI]; float sd = (shipPos - r.pos).dot(r.dir), side = sd < 0 ? -1.f : 1.f;
      V3 P = r.pos + r.dir * (side * clampf(std::fabs(sd) * .55f, 0.f, 110.f)); V3 to = P - shipPos; V3 fh(fwdV.x, 0, fwdV.z), th(to.x, 0, to.z);
      float eh = std::atan2(fh.cross(th).y, fh.dot(th)), hd = th.len();
      float phd = clampf(-eh * 2.6f, -1.2f, 1.2f), gd = clampf(std::atan2(to.y, std::max(hd, 30.f)), -.3f, .3f), g = std::asin(clampf(fwdV.y, -1.f, 1.f));
      S.throttle = hd < 260.f ? .55f : .8f; tsx = clampf((phd - phi) * .9f + phd / 1.3f * .85f, -.9f, .9f); tsy = -clampf((gd - g) * 3.2f * std::cos(phi) + std::fabs(phi) * .45f, -.6f, 1.f);
    }
    // threats: a homing missile or a diving drone makes a skilled pilot break hard across its line
    if (evT <= 0 && frandS(rs) < K.evade * .25f) {
      for (const EMsl& m : emsls) if (m.life > 0 && !m.lost && m.p.dist(shipPos) < 260.f && m.d.dot((shipPos - m.p).norm()) > .8f) { V3 th = (shipPos - m.p).norm(); evW = th.cross(V3(0, 1, 0)).norm(); if (evW.dot(fwdV) < 0) evW = evW * -1.f; evT = 1.3f; break; }
      for (const Enemy& e : enemies) if (evT <= 0 && e.alive && e.type == EN_DRONE && !e.tgtAlly && (e.state == 1 || e.state == 2) && e.p.dist(shipPos) < 240.f && e.fwd.dot((shipPos - e.p).norm()) > .9f) { V3 th = (shipPos - e.p).norm(); evW = th.cross(V3(0, 1, 0)).norm(); if (evW.dot(fwdV) < 0) evW = evW * -1.f; evT = 1.f; }
    }
    if (evT > 0) { evT -= dt; float ex = evW.dot(rgtV), ey = evW.dot(upV); float rel = std::atan2(ex, ey); tsx = std::fabs(phi) < 1.6f ? clampf(phi + rel, -1.25f, 1.25f) / 1.3f * .85f : clampf(rel, -1.f, 1.f); tsy = -1.f; }
    float clr = std::min(shipPos.y - gH(shipPos.x, shipPos.z), terrClear(shipPos, vel.len2() > 1 ? vel.norm() : fwdV, 60.f));
    if (clr < (racing() ? 18.f : 45.f) && fwdV.y < .25f) { tsx = clampf(-phi * .6f, -.5f, .5f); tsy = -1.f; }
    tsx += K.tremor * std::sin(tNow * 7.3f + seed); tsy += K.tremor * std::sin(tNow * 5.1f + 2 * seed);
    float mx = K.stickV * dt; sxC += clampf(tsx - sxC, -mx, mx); syC += clampf(tsy - syC, -mx, mx);
    stick.id = 5; stick.x = clampf(sxC, -1, 1); stick.y = clampf(syC, -1, 1);
    btnGun = have && gunIt && dist < 460.f && lz > .95f;
    // missiles: outposts always (the only way to break them), the boss for everyone, jets for good pilots
    if (!ms.on) { mslTgt = nullptr; mslBoss = false;
      bool okT = gt && !gt->tank && dist < 620.f && dist > 90.f && lz > .8f, okB = bossActive() && !bs.dead && dist < 520.f && lz > .96f && gunIt && !(have && bestS < 700.f && !enemies.empty() && liveEnemies() > 0 && tv.len2() > 1.f);
      bool okJ = K.mslAir && gunIt && !bossActive() && dist < 380.f && dist > 120.f && lz > .97f;
      if ((okT || okB || okJ) && ammoLeft() > 0 && fireCd <= 0 && reloadT <= 0) { mslTgt = okT ? gt : nullptr; mslBoss = okB; fireMissile(); }
    } else {   // steer the missile onto the target
      V3 mt = mslTgt && targetExists(mslTgt) && mslTgt->alive ? mslTgt->center + V3(0, 2.f, 0) : mslBoss && bossActive() ? bossAimPoint() : V3(1e9f, 0, 0);
      if (mt.x < 1e8f) { V3 mw = (mt - ms.p).norm(); float ye = angDiff(std::atan2(-mw.x, -mw.z) - ms.yaw), pe = std::asin(clampf(mw.y, -1.f, 1.f)) - ms.pitch;
        stick.x = clampf(-ye * 1.6f, -1.f, 1.f); stick.y = clampf(-pe * 1.8f, -1.f, 1.f); if ((mt - ms.p).len() < 7.f) fireMissile(); }
      else { stick.x = stick.y = 0; }
    }
    if (SAVE.elec) btnZap = gunIt && have && dist < 400.f && lz > .97f && !ms.on;
    simFrame(dt);
    for (const Enemy& e : enemies) if (e.alive && e.type == EN_JET) { auto& j = jt[e.ph]; if (j.first <= 0 && e.p.dist(shipPos) < 450.f) j.first = tNow; }
    for (auto& kv : jt) if (kv.second.second <= 0) { bool alive = false; for (const Enemy& e : enemies) if (e.alive && e.ph == kv.first) { alive = true; break; } if (!alive) kv.second.second = tNow; }
    if (getenv("TRACE") && ((int)(tNow * 30)) % 300 == 0) printf("  t %.0f hull %d enemies %d boss %d hp %.0f/%.0f ally %.1f mission %d ring %d\n", tNow, S.hull, liveEnemies(), (int)bs.on, bs.hp, bs.maxHp, ally.hp, gMission, S.ringI);
    if (getenv("TRACE") && gMission == MS_RACE && S.ringI < (int)raceRings.size() && ((int)(tNow * 30)) % 30 == 0) { const RaceRing& r = raceRings[S.ringI]; V3 d = shipPos - r.pos; float sd = d.dot(r.dir); printf("    ring d %.0f sd %.0f lat %.0f alt %.0f fy %.2f spd %.0f\n", d.len(), sd, std::sqrt(std::max(0.f, d.len2() - sd * sd)), shipPos.y - r.pos.y, fwdV.y, S.speed); }
  }
  R.t = tNow; R.win = resultsOpen; R.why = R.win ? "clear" : S.state == 2 ? S.endKick : "timeout";
  static const char* SRC[8] = {"jetgun", "shell", "orb", "jetram", "droneram", "missile", "boss", "?"};
  if (!R.win && S.state == 2 && S.endKick == "Hull breached") R.why = std::string("crash:") + SRC[std::max(0, std::min(7, gDbgSrc))];
  float dmg = 0; for (int i = 0; i < 8; i++) { R.src[i] = gDbg.dmg[i]; dmg += gDbg.dmg[i]; } R.dmg = dmg; R.hullEnd = S.hull; (void)hull0;
  R.stars = R.win ? stStars : 0; R.acc = stAccuracy(); R.coins = S.runCoins; R.bossT = bossT0 >= 0 ? tNow - bossT0 : 0;
  float tsum = 0; int tn = 0; for (auto& kv : jt) { if (kv.second.first > 0 && kv.second.second > 0) { tsum += kv.second.second - kv.second.first; tn++; } } R.ttkJet = tn ? tsum / tn : 0; R.jets = (int)jt.size(); R.jetKills = tn; (void)jetKills;
  resultsOpen = false; S.pause = false; S.state = 0; gCampScreen = CS_NONE;
  return R;
}

static const char* MSN[5] = {"strike", "defend", "escort", "race", "boss"};
static int runMode(int g0, int g1, const char* diffs, const char* skills, int nSeeds, const char* csvPath) {
  FILE* csv = csvPath ? fopen(csvPath, "a") : nullptr;
  if (csv && ftell(csv) == 0) fprintf(csv, "stage,label,chapter,mission,diff,skill,seed,win,why,time,dmg,hull_end,stars,acc,coins,jet_ttk,jets,jet_kills,boss_time,d_jetgun,d_shell,d_orb,d_jetram,d_droneram,d_missile,d_boss\n");
  float limit = getenv("LIMIT") ? atof(getenv("LIMIT")) : 600.f; const char* only = getenv("ONLY");
  struct Agg { int n = 0, w = 0, stars = 0; float t = 0, dmg = 0, acc = 0, ttk = 0; int ttkN = 0, coins = 0; int nED = 0, wED = 0, nB = 0, wB = 0; float bossT = 0; int bossTN = 0; };
  std::map<std::string, Agg> agg;
  for (const char* dp = diffs; *dp; dp++) for (const char* sp = skills; *sp; sp++) for (int g = g0; g <= g1; g++) {
    int diff = *dp - '0', sk = *sp == 'g' ? 0 : *sp == 'a' ? 1 : 2; int ms = campMission(g); if (only && !strchr(only, '0' + ms)) continue;
    for (int seed = 1; seed <= nSeeds; seed++) {
      RunRes r = playStage(g, diff, sk, seed, limit);
      printf("%-5s %-6s d%d %-7s s%d  %-4s %-18s %5.0fs  dmg %4.1f  hull %d  stars %d  acc %3d%%  coins %5d  jetTTK %4.1f (%d/%d)  boss %4.0fs\n", campLabel(g).c_str(), MSN[ms], diff, SK[sk].name, seed, r.win ? "WIN" : "fail", r.why.c_str(), r.t, r.dmg, r.hullEnd, r.stars, r.acc, r.coins, r.ttkJet, r.jetKills, r.jets, r.bossT);
      if (csv) { fprintf(csv, "%d,%s,%d,%s,%d,%s,%d,%d,%s,%.1f,%.2f,%d,%d,%d,%d,%.2f,%d,%d,%.1f", g, campLabel(g).c_str(), campCh(g) + 1, MSN[ms], diff, SK[sk].name, seed, (int)r.win, r.why.c_str(), r.t, r.dmg, r.hullEnd, r.stars, r.acc, r.coins, r.ttkJet, r.jets, r.jetKills, r.bossT); for (int k = 0; k < 7; k++) fprintf(csv, ",%.2f", r.src[k]); fprintf(csv, "\n"); fflush(csv); }
      char key[64]; snprintf(key, 64, "ch%d d%d %s", campCh(g) + 1, diff, SK[sk].name); Agg& a = agg[key];
      a.n++; a.w += r.win; a.stars += r.stars; a.t += r.t; a.dmg += r.dmg; a.acc += r.acc; a.coins += r.coins; if (r.jetKills) { a.ttk += r.ttkJet; a.ttkN++; }
      if (ms == MS_ESCORT || ms == MS_DEFEND) { a.nED++; a.wED += r.win; } if (ms == MS_BOSS) { a.nB++; a.wB += r.win; if (r.win) { a.bossT += r.bossT; a.bossTN++; } }
    }
  }
  printf("\n%-22s %5s %6s %7s %6s %6s %6s %7s %9s %9s %8s %8s\n", "chapter diff skill", "runs", "win%", "time", "stars", "acc%", "dmg", "jetTTK", "esc/def%", "boss win%", "bossTTK", "coins");
  for (auto& kv : agg) { const Agg& a = kv.second; printf("%-22s %5d %5.0f%% %6.0fs %6.2f %5.0f%% %6.1f %6.1fs %8.0f%% %8.0f%% %7.0fs %8.0f\n", kv.first.c_str(), a.n, 100.f * a.w / a.n, a.t / a.n, (float)a.stars / a.n, a.acc / a.n, a.dmg / a.n, a.ttkN ? a.ttk / a.ttkN : 0.f, a.nED ? 100.f * a.wED / a.nED : -1.f, a.nB ? 100.f * a.wB / a.nB : -1.f, a.bossTN ? a.bossT / a.bossTN : 0.f, (float)a.coins / a.n); }
  if (csv) fclose(csv);
  return 0;
}

// ---------- save test: old save -> migrated values, corrupted lines, atomic write, kill between write and rename, per-stage checkpoint
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } else { printf("  ok: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void writeFile(const std::string& p, const char* txt) { FILE* f = fopen(p.c_str(), "w"); fputs(txt, f); fclose(f); }
static int saveMode() {
  std::string p = "/tmp/br_simc_save_" + std::to_string(getpid()) + ".dat"; savePath = p; remove((p + ".tmp").c_str());
  auto reset = [&]() { SAVE = Save(); };
  printf("old save, beat stage 15 boss (stage 16 16):\n");
  writeFile(p, "coins 4321\nowned 3\nrocket 1\nmap 4\nmode 0\ndiff 2\nbest 100 0 0\nstage 16 16\nsize 110\nupg 2 1 3 0 1\n");
  reset(); loadGame(); CHECK(SAVE.top == 10 && SAVE.sel == 10, "top %d sel %d (expected 10 10: 3 bosses)", SAVE.top, SAVE.sel);
  CHECK(SAVE.coins == 4321 && SAVE.rocket == 1 && SAVE.diff == 2 && SAVE.up[2] == 3 && SAVE.elec == 1 && SAVE.map == 4 && SAVE.size == 110, "coins/plane/diff/upgrades/map/size kept");
  CHECK(campStars(9) == 1 && campStars(10) == 0, "beaten boss stages credited 1 star");
  printf("old save, all five bosses and MK2 rounds (stage 46 41):\n");
  writeFile(p, "coins 10\nstage 46 41\n"); reset(); loadGame(); CHECK(SAVE.top == 16 && SAVE.sel == 16 && campChapterOpen() == 1, "top %d sel %d chapter open %d (expected 16 16 1)", SAVE.top, SAVE.sel, campChapterOpen());
  printf("old fresh save (stage 1 1):\n");
  writeFile(p, "coins 0\nstage 1 1\n"); reset(); loadGame(); CHECK(SAVE.top == 1 && SAVE.sel == 1, "top %d sel %d", SAVE.top, SAVE.sel);
  printf("new save round trip:\n");
  reset(); SAVE.coins = 777; SAVE.top = 37; SAVE.sel = 35; SAVE.cardsSeen = 5; SAVE.ending = 0; SAVE.cstars[0] = 3; SAVE.cstars[34] = 2; SAVE.ctime[34] = 154; SAVE.map = 6; saveGame();
  { FILE* f = fopen((p + ".tmp").c_str(), "r"); CHECK(!f, "no temp file left after the save"); if (f) fclose(f); }
  { FILE* f = fopen(p.c_str(), "r"); char b[4096] = {}; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); CHECK(strstr(b, "camp 37 35 5 0") && !strstr(b, "\nstage ") && n > 0 && strstr(b, "\nend\n"), "file has the camp line, no old stage line, ends complete"); }
  reset(); loadGame(); CHECK(SAVE.top == 37 && SAVE.sel == 35 && SAVE.cardsSeen == 5 && campStars(1) == 3 && campStars(35) == 2 && campBestTime(35) == 154 && SAVE.coins == 777 && SAVE.map == 6, "values back (top %d sel %d stars %d %d time %.0f)", SAVE.top, SAVE.sel, campStars(1), campStars(35), campBestTime(35));
  printf("corrupted lines are ignored:\n");
  writeFile(p, "coins 55\ncamp x y\ngarbage 1 2 3\ncstars 3x9\nctime 5 -3 abc\nfoo\ncamp 12 99 0 0\n"); reset(); loadGame();
  CHECK(SAVE.coins == 55 && SAVE.top == 12 && SAVE.sel == 12 && campStars(1) == 3 && campStars(3) == 3 && campBestTime(1) == 5 && campBestTime(2) == 0, "coins %d top %d sel %d (sel clamped to top)", SAVE.coins, SAVE.top, SAVE.sel);
  printf("app killed between the write and the rename of the very first save:\n");
  remove(p.c_str()); writeFile(p + ".tmp", "coins 9\ncamp 4 4 0 0\nend\n"); reset(); loadGame(); CHECK(SAVE.top == 4 && SAVE.coins == 9, "temp file used (top %d)", SAVE.top); remove((p + ".tmp").c_str());
  printf("per-stage checkpoint survives an app kill:\n");
  reset(); SAVE.mode = MD_CAMPAIGN; SAVE.top = 7; SAVE.sel = 7; saveGame(); startRun(); if (gCampScreen == CS_CARD) campNextFromCard();
  CHECK(S.level == 7, "run starts at sel 7 (level %d)", S.level);
  stStars = 0; stTime = 83; stShots = 10; stHits = 5; openResults(); Save mem = SAVE; reset(); loadGame();
  CHECK(SAVE.top == 8 && SAVE.sel == 8 && campStars(7) >= 1 && campBestTime(7) == 83, "after clearing 1-7: top %d sel %d stars %d time %.0f", SAVE.top, SAVE.sel, campStars(7), campBestTime(7));
  CHECK(mem.coins == SAVE.coins, "coins of the stage saved with the checkpoint");
  resultsOpen = false; S.pause = false; S.state = 0;
  printf("legacy writers (old boss code moving SAVE.cp / SAVE.stage) fold in:\n");
  reset(); SAVE.top = 9; SAVE.sel = 9; saveGame(); SAVE.cp = 10; SAVE.stage = 10; saveGame(); CHECK(SAVE.top == 10 && SAVE.sel == 9 && SAVE.stage == 9, "top %d sel %d (cp raises top, sel stays ours)", SAVE.top, SAVE.sel);
  remove(p.c_str()); printf("SAVE TEST FAILS %d\n", fails); return fails ? 1 : 0;
}

// ---------- flow test: every stage's objective is forced; checks screens, maps, chapter looks, checkpoints and bonuses
static int flowMode() {
  std::string p = "/tmp/br_simc_flow_" + std::to_string(getpid()) + ".dat"; savePath = p; remove(p.c_str()); SAVE = Save(); SAVE.mode = MD_CAMPAIGN; SAVE.map = 7;
  S.state = 0; previewLevel(); CHECK(curMapIdx == campMap(1) && SAVE.map == campMap(1) && freeMapChoice() == 7, "menu backdrop: stage 1-1's map %d (free map kept %d)", curMapIdx, freeMapChoice());
  campOpen(CS_CHAPTERS); CHECK(campSelChapter() == 0, "chapters screen opens on chapter 1"); campSetSelChapter(2); CHECK(campSelChapter() == 0, "locked chapter 3 cannot be selected");
  campOpen(CS_STAGES); CHECK(campBack() && campScreen() == CS_CHAPTERS, "back: stages -> chapters"); CHECK(campBack() && campScreen() == CS_NONE, "back: chapters -> menu"); CHECK(!campBack(), "back on the plain menu is not ours");
  campStartStage(5); CHECK(S.state == 0, "locked stage 5 does not start");
  campStartStage(1); CHECK(S.state == 1 && S.level == 1 && campScreen() == CS_CARD && S.pause, "LAUNCH on 1-1: chapter card over the paused stage");
  campNextFromCard(); CHECK(campScreen() == CS_NONE && !S.pause, "tap: fly");
  int coins0 = SAVE.coins;
  for (int g = 1; g <= CAMP_STAGES; g++) {
    if (S.level != g) { printf("  FAIL: expected stage %d, at %d\n", g, S.level); fails++; break; }
    bool mapOk = curMapIdx == campMap(g) && gLookCh == campCh(g) && gMission == campMission(g);
    if (!mapOk) { fails++; printf("  FAIL %s: map %d (want %d) look %d mission %d (want %d)\n", campLabel(g).c_str(), curMapIdx, campMap(g), gLookCh, gMission, campMission(g)); }
    S.hull = cur().hull; S.invuln = 1e9f;
    if (gMission == MS_STRIKE) { for (Target* t : targets) if (t->alive && !t->deco) destroyTarget(t); }
    else if (gMission == MS_BOSS) {
      int nT = 0; for (Target* t : targets) if (t->alive && !t->deco) nT++; if (nT) { fails++; printf("  FAIL %s: boss stage has %d targets\n", campLabel(g).c_str(), nT); }
      for (int i = 0; i < 30 * 30 && !bs.on; i++) { for (Enemy& e : enemies) e.alive = false; simFrame(1 / 30.f); }
      if (!bs.on || bs.id != campBoss(g)) { fails++; printf("  FAIL %s: boss %d (want %d)\n", campLabel(g).c_str(), bs.on ? bs.id : -1, campBoss(g)); }
      bossKill(); for (int i = 0; i < 200 && bs.on; i++) simFrame(1 / 20.f);
    } else missionComplete("done");
    for (int i = 0; i < 200 && !resultsOpen; i++) simFrame(1 / 20.f);
    if (!resultsOpen) { fails++; printf("  FAIL %s: no results\n", campLabel(g).c_str()); break; }
    if (SAVE.top != std::min<int>(CAMP_STAGES, g + 1) || campStars(g) < 1) { fails++; printf("  FAIL %s: checkpoint top %d stars %d\n", campLabel(g).c_str(), SAVE.top, campStars(g)); }
    int c0 = SAVE.coins; resultsNext();
    if (campStageInCh(g) == STAGES_PER_CH && g < CAMP_STAGES) {
      CHECK(campScreen() == CS_CLEAR && SAVE.coins - c0 == CH_BONUS * (campCh(g) + 1), "%s: chapter clear, bonus %d", campLabel(g).c_str(), SAVE.coins - c0);
      campNextFromCard(); CHECK(S.level == g + 1 && campScreen() == CS_CARD && curChapter() == campCh(g + 1), "next chapter: card of chapter %d", curChapter() + 1); campNextFromCard();
    } else if (g == CAMP_STAGES) {
      CHECK(campScreen() == CS_ENDING && SAVE.ending == 1 && SAVE.coins - c0 == ENDING_BONUS + CH_BONUS * CH_N, "OMEGA: ending, bonus %d", SAVE.coins - c0);
      campNextFromCard(); CHECK(campScreen() == CS_CREDITS, "ending -> credits"); campNextFromCard(); CHECK(campScreen() == CS_NONE && S.state == 0, "credits -> menu");
    } else if (campScreen() != CS_NONE) { fails++; printf("  FAIL %s: unexpected screen %d\n", campLabel(g).c_str(), campScreen()); }
  }
  printf("  coins over the forced campaign: %d\n", SAVE.coins - coins0);
  CHECK(SAVE.top == CAMP_STAGES && campChapterOpen() == CH_N - 1 && SAVE.sel == CAMP_STAGES, "all chapters open after the ending");
  // replay of a chapter's last stage pays no second bonus; RETRY after a crash restarts the stage without the card
  SAVE.sel = 15; S.state = 0; startRun(); campNextFromCard(); for (Target* t : targets) (void)t; bossBegin(); bossKill(); for (int i = 0; i < 200 && !resultsOpen; i++) simFrame(1 / 20.f);
  int c0 = SAVE.coins; resultsNext(); CHECK(campScreen() == CS_CLEAR && SAVE.coins == c0, "replay of 1-15: chapter clear again, no second bonus"); CHECK(campBack() && S.state == 0, "back on chapter clear: menu");
  SAVE.sel = 16; startRun(); CHECK(campScreen() == CS_CARD, "run from 2-1 opens with the card"); campNextFromCard(); die(); startRun(); CHECK(campScreen() == CS_NONE && S.level == 16 && S.hull == cur().hull, "RETRY after a crash: same stage, full hull, no card");
  S.state = 0; SAVE.mode = MD_FREE; previewLevel(); CHECK(SAVE.map == 7 && curMapIdx == 7 && gLookCh < 0, "free flight: the player's own map %d", SAVE.map);
  remove(p.c_str()); printf("FLOW TEST FAILS %d\n", fails); return fails ? 1 : 0;
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
  EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, 64, EGL_HEIGHT, 36, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
  EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  gDbgNoDraw = true;
  std::string p = "/tmp/br_simc_" + std::to_string(getpid()) + ".dat"; remove(p.c_str()); gameSetSavePath(p.c_str()); gameGlInit(640, 288);
  std::string mode = argc > 1 ? argv[1] : "run"; int rc = 0;
  if (mode == "save") rc = saveMode();
  else if (mode == "flow") rc = flowMode();
  else if (mode == "econ") { int c = 0; for (int g = 1; g <= CAMP_STAGES; g++) { if (econCost(g) != c) printf("stage %s: upgrades L%d%s cost so far %d\n", campLabel(g).c_str(), econLevel(g), g >= 46 ? " + electric" : "", econCost(g)); c = econCost(g); } }
  else rc = runMode(argc > 2 ? atoi(argv[2]) : 1, argc > 3 ? atoi(argv[3]) : CAMP_STAGES, argc > 4 ? argv[4] : "1", argc > 5 ? argv[5] : "a", argc > 6 ? atoi(argv[6]) : 1, argc > 7 ? argv[7] : nullptr);
  remove(p.c_str()); remove((p + ".tmp").c_str());
  return rc;
}
