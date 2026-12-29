// ---- pvp.inc: the fight between players (transport and packets: net.inc, screens: pvpui.inc).
// Every phone flies its own plane and reports it 30 times a second. The host passes everybody's report on and is the only one that counts health, kills and time.
// A hit is judged on the phone of the one who fires, because that is where the aim was right; the host checks that it is possible and takes the health off.
// The other planes live in the list of enemies (type EN_PLAYER, var = seat), so lock-on, cannon, missile, lightning, radar and HUD work on them unchanged.
struct NHit { uint16_t id; uint8_t to; uint8_t dmg; };   // dmg in quarters of a point
struct Seat {
  bool used = false, here = false, alive = false, gone = false; uint32_t cid = 0; NAddr a; double heard = 0, helloT = -1e9; std::string name; int af = 0, wing = 0, decal = 0; uint32_t body = 0, acc = 0, flame = 0, glass = 0;
  float hp = 0, maxHp = 1, resp = 0, prot = 0, budget = 0; int kills = 0, deaths = 0, ready = 0, life = 0, spawn = 0, ping = 0, lastBy = -1; double lastByT = -1e9; uint16_t hitAck = 0; Mot m; bool fresh = false;   // host's books
  NetTrack tr; bool shown = false; float gunT = 0, lateK = 0; int evSeen = -1; bool mslOn = false; V3 mslP, mslD; uint32_t mslTr = 0; V3 seenP, seenV, seenF, seenU, seenR;   // what this phone shows
};
static Seat ST[NP]; static int pvMe = -1, pvPhase = PH_LOBBY, pvRound = 0, pvMap = 0, pvLimit = 10; static float pvTime = 0; static bool pvHost = false; static uint32_t pvSes = 0, pvCid = 0;
static int pvConn = 0;   // 0 off, 1 looking for a match, 2 asking to join, 3 in
static NAddr pvHostA; static double pvJoinT = 0, pvSnapT = 0, pvTickT = -1e9, pvInfoT = -1e9; static uint32_t pvSeq = 0, pvSeqIn = 0; static int pvReady = 0, pvLifeMe = 0; static float pvLoadT = 0, pvDownT = 0, pvOverT = 0; static bool pvReenter = false; static int pvWorld = -1, pvEpoch = -1;
static std::vector<NHit> pvHits; static uint16_t pvHitNext = 0, pvHitSent = 0;   // hits the host has not confirmed yet; the last number given out; the last one sent
static int pvKillSeq = 0, pvKillSeen = 0; static uint8_t pvKill[4][2] = {}; static uint8_t pvEvId = 0, pvEvType = 0; static V3 pvEvP; static float pvCrashCd = 0; static int pvHurtBy = -1;
static std::string pvNote; static double pvNoteT = -1e9; static float pvSpT[8] = {}; static V3 pvCk; static int16_t pvCks[8] = {};
struct Found { NAddr a; uint32_t ses = 0; std::string name; int map = 0, n = 0, max = NP, phase = 0, ver = 0; double t = 0; }; static std::vector<Found> pvFound;
static const uint32_t SEAT_COL[NP] = {0x4ac8ff, 0xff6a50, 0xffc83a, 0x6ee06a, 0xd07aff, 0xff8ad0}; static const int PV_LIMITS[4] = {5, 10, 15, 25}; static const float PV_SECS = 300.f, PV_AWAY = 2.5f, PV_LOST = 20.f;
static void pvEnter(); static void pvLeave(const char* why); static void previewLevel(); static void letGo(); static bool hasThrottle(); static void settingsOpenOff(); static void resizeFbo(); static void applyLookNow(int ri);
static void pvSay(const std::string& s) { pvNote = s; pvNoteT = netNow(); }
static float pvMaxHp(int af) { return 28.f + 6.f * RK[std::max(0, std::min(RK_N - 1, af))].hull; }
static std::string cleanName(const std::string& s) { std::string o; for (char c : s) { if (c >= 'a' && c <= 'z') c -= 32; if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == ' ') o += c; if (o.size() >= 12) break; } while (!o.empty() && o.back() == ' ') o.pop_back(); return o; }
static const std::string& myName() { SAVE.pname = cleanName(SAVE.pname); if (SAVE.pname.empty()) { SAVE.pname = "PILOT-" + std::to_string(10 + netRand() % 90); saveGame(); } return SAVE.pname; }
static int pvCount(bool here) { int n = 0; for (const Seat& s : ST) n += s.used && !s.gone && (!here || s.here); return n; }

// ---------- looks: a player brings plane, paint and wing shape along, but no bought advantages (see cur(), look() and the upgrade factors in world.inc)
static void myLook(Seat& s) { const Look L = composeLook(SAVE.rocket); s.name = myName(); s.af = SAVE.rocket % RK_N; s.body = L.R.body; s.acc = L.R.acc; s.flame = L.flame; s.glass = L.glass; s.wing = L.wing; s.decal = L.decal; }
static void putLook(WBuf& w, const Seat& s) { w.str(s.name); w.u8(s.af); w.u32(s.body); w.u32(s.acc); w.u32(s.flame); w.u32(s.glass); w.u8(s.wing); w.u8(s.decal); }
static bool getLook(RBuf& r, Seat& s) { Seat q; q.name = cleanName(r.str()); q.af = r.u8(); q.body = r.u32(); q.acc = r.u32(); q.flame = r.u32(); q.glass = r.u32(); q.wing = r.u8(); q.decal = r.u8(); if (r.bad || q.af >= RK_N || q.wing > 6 || q.decal > 12) return false;
  if (q.name.empty()) q.name = "PILOT"; s.name = q.name; s.af = q.af; s.body = q.body & 0xffffff; s.acc = q.acc & 0xffffff; s.flame = q.flame & 0xffffff; s.glass = q.glass & 0xffffff; s.wing = q.wing; s.decal = q.decal; return true; }
struct PvMesh { Mesh a, r, la, lr; std::vector<EngPt> eng; WreckSet wr; std::string key; int epoch = -1; }; static PvMesh pvMesh[NP];
static void pvForgetGl() { for (PvMesh& m : pvMesh) { m.a = m.r = m.la = m.lr = Mesh(); for (Mesh& q : m.wr.m) q = Mesh(); m.wr.epoch = -1; m.epoch = -1; } pvWorld = -1; }
static PvMesh& pvBuild(int i) {
  const Seat& s = ST[i]; PvMesh& M = pvMesh[i]; char k[96]; std::snprintf(k, 96, "%d %x %x %x %x %d %d", s.af, s.body, s.acc, s.flame, s.glass, s.wing, s.decal); if (M.epoch == glEpoch && M.key == k) return M;
  if (M.epoch == glEpoch) for (Mesh* m : {&M.a, &M.r, &M.la, &M.lr}) m->release(); M.epoch = glEpoch; M.key = k; const std::vector<EngPt> se = shipEng; const float a0 = mntX, b0 = mntY, c0 = mntZ; std::vector<Vert> va, vr;
  Look L; L.R = RK[s.af]; L.R.body = s.body; L.R.acc = s.acc; L.flame = s.flame; L.glass = s.glass; L.wing = s.wing; L.decal = s.decal; buildPlaneMesh(s.af, L, va, vr); M.eng = shipEng; shipEng = se; mntX = a0; mntY = b0; mntZ = c0;
  M.a = makeMesh(va); M.r = makeMesh(vr); M.la = makeMesh(plLod(va, .17f)); M.lr = makeMesh(plLod(vr, .17f)); va.insert(va.end(), vr.begin(), vr.end()); wreckTear(M.wr, va); return M;
}
static M4 pvModel(const Enemy& e) { return mul(mul(mTrans(e.p.x, e.p.y, e.p.z), basisM(e.rgt, e.up, e.fwd)), mul(mScale(SHIP_S, SHIP_S, SHIP_S), mRotX(-PI_ / 2))); }
static void drawRival(const Enemy& e) {
  const Seat& s = ST[e.var]; PvMesh& M = pvBuild(e.var); if (!inShadow && (s.m.fl & MF_SAFE || s.prot > 0) && std::fmod(S.t, .16f) < .06f) return;   // blinks while nothing can hurt it, like your own plane
  const M4 m = pvModel(e); const bool lo = inShadow || e.p.dist(camPos) > 110.f; Mat a; a.vc = a.metal = a.skin = true; a.emis = V3(.6f, .12f, .08f) * (e.flashT * 5.f); setMat(a); drawMesh(lo ? M.la : M.a, m); Mat r; r.vc = r.metal = r.skin = true; r.emis = rgbV(s.acc) * .05f + V3(.6f, .12f, .08f) * (e.flashT * 3.f); setMat(r); drawMesh(lo ? M.lr : M.r, m);
  if (inShadow) return; const float thr = s.m.thr / 255.f; const bool bo = s.m.fl & MF_BOOST; const V3 c = rgbV(s.flame); for (const EngPt& en : M.eng) { const float len = (.55f + .4f * en.r / .5f * .85f) * (.4f + thr * .9f + (bo ? 1.1f : 0.f)) * (.95f + .15f * std::sin(S.t * 50.f + e.var)); addPlume(m, en.x, en.y - .05f, en.z, en.r * .62f, len * 1.7f, c, bo ? .8f : .3f); }
}
static void drawRivalMissiles() {
  for (int i = 0; i < NP; i++) { const Seat& s = ST[i]; if (i == pvMe || !s.used || !s.mslOn || !clipVisible(s.mslP, 8.f)) continue; const V3 d = s.mslD; const M4 mm = mul(mul(mTrans(s.mslP.x, s.mslP.y, s.mslP.z), mul(mEulerYXZ(std::asin(clampf(d.y, -1.f, 1.f)), std::atan2(-d.x, -d.z), 0), mScale(.95f, .95f, .95f))), mRotX(-PI_ / 2));
    Mat a; a.vc = a.metal = a.skin = true; a.tint = V3(1.f, .6f, .55f); setMat(a); drawMesh(msA, mm); Mat r; r.vc = r.metal = r.skin = true; r.emis = V3(.45f, .08f, .05f); setMat(r); drawMesh(msR, mm); addPlume(mm, 0, -3.7f, 0, .42f, 3.8f, rgbV(0xff7040), .8f); }
}

// ---------- the host's books
static void pvDown(int i, int by) {   // a plane is lost; by: who gets the point (-1 nobody)
  Seat& s = ST[i]; if (!s.alive) return; s.alive = false; s.hp = 0; s.deaths = std::min(255, s.deaths + 1); s.resp = 3.f; if (by >= 0 && by < NP && by != i && ST[by].used) ST[by].kills = std::min(255, ST[by].kills + 1); else by = i;
  pvKillSeq = (pvKillSeq + 1) & 255; for (int k = 3; k > 0; k--) { pvKill[k][0] = pvKill[k - 1][0]; pvKill[k][1] = pvKill[k - 1][1]; } pvKill[0][0] = (uint8_t)by; pvKill[0][1] = (uint8_t)i;
}
static void pvTakeHit(int from, int to, float dmg) {   // host only
  if (pvPhase != PH_PLAY || from < 0 || from >= NP || to < 0 || to >= NP || !ST[from].used || !ST[to].used || !ST[to].alive || !(dmg > 0)) return; Seat &f = ST[from], &t = ST[to]; dmg = std::min(dmg, 40.f);
  if (from != to) { if (t.prot > 0 || (t.m.fl & MF_SAFE) || f.m.p.dist(t.m.p) > 1500.f) return; dmg = std::min(dmg, f.budget); if (dmg <= 0) return; f.budget -= dmg; t.lastBy = from; t.lastByT = netNow(); }   // the budget: nobody can deal more than the weapons can
  else if (t.prot > 0) return; t.hp -= dmg; if (t.hp <= .01f) pvDown(to, netNow() - t.lastByT < 8 ? t.lastBy : -1);   // flown into a hill with somebody on the tail: the point is theirs
}
static void pvHit(int slot, float dmg) {   // on the phone of the one who hit (or crashed)
  if (!pvOn || pvPhase != PH_PLAY || pvDead || pvMe < 0) return; if (pvHost) { pvTakeHit(pvMe, slot, dmg); return; }
  if (!pvHits.empty() && pvHits.back().to == slot && pvHits.back().dmg + dmg * 4 < 24 && (int16_t)(pvHits.back().id - pvHitSent) > 0) { pvHits.back().dmg += (uint8_t)std::lround(dmg * 4); return; }   // cannon rounds between two packets travel together
  if (pvHits.size() >= 40) return; NHit h; h.to = (uint8_t)slot; h.dmg = (uint8_t)clampf(std::round(dmg * 4), 1, 255); h.id = ++pvHitNext; pvHits.push_back(h);
}
static void pvCrash(float speed) {
  if (pvCrashCd > 0 || pvDead || pvOver) return; pvCrashCd = 1.f; if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + .9f); sThud(); if (S.warpT <= 0) pvHit(pvMe, clampf(speed * .35f, 5.f, 40.f));
}
static int pvPickSpawn() {   // the corner of the sky farthest from everybody who is flying
  int best = 0; float bs = -1e9f; for (int k = 0; k < 8; k++) { const float a = k * PI_ / 4; const V3 q(std::sin(a) * 430.f, 0, std::cos(a) * 430.f); float d = 900.f; for (const Seat& s : ST) if (s.used && s.alive) { V3 e = s.m.p - q; e.y = 0; d = std::min(d, e.len()); } d -= pvSpT[k] * 200.f; d += frand() * 30.f; if (d > bs) { bs = d; best = k; } } pvSpT[best] = 4.f; return best;
}
static void pvRoundStart() {
  pvRound = pvRound % 250 + 1; pvPhase = PH_LOAD; pvLoadT = 0; pvTime = PV_SECS; pvKillSeq = pvKillSeen = 0; for (float& t : pvSpT) t = 0; for (int i = 0; i < NP; i++) { Seat& s = ST[i]; if (s.used && s.gone) s = Seat(); s.alive = false; s.kills = s.deaths = 0; s.hp = 0; s.resp = 0; s.lastBy = -1; s.ready = 0; }
}
static void pvToLobby() { pvPhase = PH_LOBBY; for (Seat& s : ST) { if (s.gone) s = Seat(); s.alive = false; s.kills = s.deaths = s.ready = 0; } pvInfoT = -1e9; }
static void pvHostTick(float dt) {
  const double t = netNow(); for (int i = 0; i < NP; i++) { Seat& s = ST[i]; if (!s.used) continue; s.budget = std::min(60.f, s.budget + 45.f * dt); s.prot = std::max(0.f, s.prot - dt); s.resp = std::max(0.f, s.resp - dt); if (i == pvMe) { s.here = true; continue; }
    const double q = t - s.heard; s.here = !s.gone && q < PV_AWAY; if (!s.here && s.alive && pvPhase == PH_PLAY) { s.alive = false; s.resp = 1; } if (q > PV_LOST && !s.gone) { s.gone = true; pvInfoT = -1e9; if (pvPhase == PH_LOBBY) s = Seat(); } }
  for (float& q : pvSpT) q = std::max(0.f, q - dt);
  if (pvPhase == PH_LOAD) { pvLoadT += dt; bool all = true; for (const Seat& s : ST) if (s.used && s.here && s.ready != pvRound) all = false; if ((all || pvLoadT > 20) && ST[pvMe].ready == pvRound) pvPhase = PH_PLAY; }
  if (pvPhase != PH_PLAY) return; pvTime -= std::min(dt, .25f); int top = 0; for (const Seat& s : ST) if (s.used) top = std::max(top, s.kills); if (pvTime <= 0 || top >= pvLimit) { pvTime = std::max(0.f, pvTime); pvPhase = PH_OVER; return; }
  for (int i = 0; i < NP; i++) { Seat& s = ST[i]; if (!s.used || !s.here || s.alive || s.ready != pvRound || s.resp > 0) continue; s.spawn = pvPickSpawn(); s.life = s.life % 250 + 1; s.maxHp = pvMaxHp(s.af); s.hp = s.maxHp; s.alive = true; s.prot = 3.f; s.lastBy = -1; s.fresh = false; const float a = s.spawn * PI_ / 4; s.m.p = V3(std::sin(a) * 430.f, 0, std::cos(a) * 430.f); s.m.fl = 0; }
}

// ---------- packets
static void sendInfo(NAddr to) { WBuf w; netHead(w, PK_INFO); w.u32(pvSes); int m = 0; for (int i = 0; i < NP; i++) m |= ST[i].used << i; w.u8(m); for (int i = 0; i < NP; i++) if (ST[i].used) putLook(w, ST[i]); netSend(to, w); }
static void sendSnap(int i) {
  WBuf w; netHead(w, PK_SNAP); w.u32(pvSes); w.u32(pvSeq); w.u8(pvPhase); w.u8(pvRound); w.u8(pvMap); w.u8(pvLimit); w.u16((int)(pvTime * 10)); w.u16(ST[i].hitAck); w.u32(ST[i].m.ms); w.u8(pvKillSeq); for (auto& k : pvKill) { w.u8(k[0]); w.u8(k[1]); }
  int m = 0; for (int k = 0; k < NP; k++) m |= ST[k].used << k; w.u8(m); for (int k = 0; k < NP; k++) { const Seat& s = ST[k]; if (!s.used) continue; const bool mv = s.alive && k != i && s.fresh; w.u8(s.here | s.alive << 1 | mv << 2 | (s.prot > 0) << 3 | s.gone << 4); w.u8((int)std::ceil(clampf(s.hp, 0.f, 250.f))); w.u8((int)s.maxHp); w.u8(s.kills); w.u8(s.deaths); w.u8(s.life); w.u8(s.spawn); w.u8(std::min(255, s.ping / 4)); w.u8(s.ready); if (mv) putMot(w, s.m); }
  netSend(ST[i].a, w);
}
static Mot myMot() {
  Mot m; m.ms = (uint32_t)(int64_t)(netNow() * 1000.0) + 1; m.life = (uint8_t)pvLifeMe; m.p = shipPos; m.v = vel + knockV; m.f = fwdV; m.u = upV; if (!shipBasisOn) { const M4 r = mEulerYXZ(S.pitch, S.yaw, 0); m.f = mDir(r, V3(0, 0, -1)); m.u = mDir(r, V3(0, 1, 0)); }
  if (S.dodgeT > 0) m.u = rotAxis(m.u, m.f, -shipBodyRoll); m.thr = (uint8_t)(clampf(hasThrottle() ? S.throttle : .7f, 0, 1) * 255); const bool gun = btnGun && !gunHot && !ms.on; m.fl = (gun ? MF_GUN : 0) | (S.boostOn ? MF_BOOST : 0) | (ms.on ? MF_MSL : 0) | (S.warpT > 0 || S.dodgeT > 0 ? MF_SAFE : 0);
  if (lockOn) for (const Enemy& e : enemies) if (e.alive && e.p.dist(lockPos) < 1.f) m.aim = (uint8_t)e.var; if (ms.on) { m.mp = ms.p; m.md = ms.d; } m.evId = pvEvId; m.evType = pvEvType; m.evP = pvEvP; return m;
}
static void sendState() {
  WBuf w; netHead(w, PK_STATE); w.u32(pvSes); w.u32(pvCid); w.u8(pvReady); w.u8(pvReady == pvRound && pvRound > 0); for (int16_t h : pvCks) w.u16(h); const double age = netNow() - pvSnapT; w.u16((int)std::min(60000.0, age * 1000)); w.u32(pvSeqIn); putMot(w, myMot()); const int n = std::min(16, (int)pvHits.size()); w.u8(n); for (int i = 0; i < n; i++) { w.u16(pvHits[i].id); w.u8(pvHits[i].to); w.u8(pvHits[i].dmg); pvHitSent = pvHits[i].id; } netSend(pvHostA, w);
}
static void sendHello() { WBuf w; netHead(w, PK_HELLO); w.u32(pvSes); w.u32(pvCid); Seat me; myLook(me); putLook(w, me); netSend(pvHostA, w); pvJoinT = netNow(); }
static void sendDeny(NAddr to, int why) { WBuf w; netHead(w, PK_DENY); w.u8(why); netSend(to, w); }
static double pvSentT[64]; static void hostPacket(NAddr a, int type, int ver, RBuf& r) {
  if (type == PK_FIND) { const uint32_t nonce = r.u32(); if (r.bad) return; WBuf w; netHead(w, PK_HERE); w.u32(nonce); w.u32(pvSes); w.str(ST[pvMe].name); w.u8(pvMap); w.u8(pvCount(false)); w.u8(NP); w.u8(pvPhase); netSend(a, w); return; }
  if (type == PK_HELLO) {
    if (ver != NET_VER) { sendDeny(a, DN_VERSION); return; } const uint32_t ses = r.u32(), cid = r.u32(); Seat q; if (!getLook(r, q) || !cid || (ses && ses != pvSes)) return; int k = -1; for (int i = 0; i < NP; i++) if (i != pvMe && ST[i].used && ST[i].cid == cid) k = i;
    if (k < 0) { for (int i = 0; i < NP && k < 0; i++) if (!ST[i].used) k = i; for (int i = 0; i < NP && k < 0; i++) if (ST[i].gone) k = i; if (k < 0) { sendDeny(a, DN_FULL); return; } ST[k] = Seat(); ST[k].used = true; ST[k].cid = cid; pvInfoT = -1e9; }
    Seat& s = ST[k]; s.a = a; s.heard = netNow(); if (s.gone) { s.gone = false; s.ready = 0; } const std::string nm = s.name; const uint32_t c0 = s.body ^ s.acc * 3 ^ (uint32_t)s.af; s.name = q.name; if (pvPhase == PH_LOBBY || nm.empty()) { s.af = q.af; s.body = q.body; s.acc = q.acc; s.flame = q.flame; s.glass = q.glass; s.wing = q.wing; s.decal = q.decal; }
    for (int n = 2; n < 9; n++) { bool twin = false; for (int i = 0; i < NP; i++) twin |= i != k && ST[i].used && ST[i].name == s.name; if (!twin) break; s.name = q.name.substr(0, 10) + "-" + std::to_string(n); }
    if (nm != s.name || c0 != (s.body ^ s.acc * 3 ^ (uint32_t)s.af)) pvInfoT = -1e9; WBuf w; netHead(w, PK_WELCOME); w.u32(pvSes); w.u32(cid); w.u8(k); netSend(a, w); return; }
  if (ver != NET_VER || r.u32() != pvSes) return; const uint32_t cid = r.u32(); int k = -1; for (int i = 0; i < NP; i++) if (i != pvMe && ST[i].used && !ST[i].gone && ST[i].cid == cid && ST[i].a == a) k = i; if (r.bad || k < 0) return; Seat& s = ST[k];
  if (type == PK_BYE) { if (pvPhase == PH_LOBBY) s = Seat(); else { s.gone = true; s.here = s.alive = false; } pvInfoT = -1e9; return; }
  if (type != PK_STATE) return; const int rd = r.u8(), hasCk = r.u8(); int16_t ck[8]; for (int16_t& h : ck) h = (int16_t)r.i16(); const int held = r.u16(); const uint32_t sq = r.u32(); const Mot m = getMot(r); const int n = r.u8(); if (r.bad || n > 16) return; NHit h[16]; for (int i = 0; i < n; i++) { h[i].id = (uint16_t)r.u16(); h[i].to = (uint8_t)r.u8(); h[i].dmg = (uint8_t)r.u8(); } if (r.bad) return;
  s.heard = netNow(); if (rd == pvRound && s.ready != rd && pvPhase != PH_LOBBY && ST[pvMe].ready == pvRound) { bool same = true; if (hasCk) for (int i = 0; i < 8; i++) same &= std::abs(ck[i] - pvCks[i]) <= 20; if (!same) { sendDeny(a, DN_WORLD); s = Seat(); pvInfoT = -1e9; return; } s.ready = rd; }   // both phones must stand in the same landscape
  if (pvSeq - sq < 64 && sq) { const int p = (int)((netNow() - pvSentT[sq & 63]) * 1000) - held; s.ping += (int)((clampf((float)p, 0, 1000) - s.ping) * .1f); }
  if ((int32_t)(m.ms - s.m.ms) > 0 || !s.fresh) { if (m.life == s.life) { s.m = m; s.fresh = true; s.tr.push(m, netNow()); } else s.m.ms = m.ms; }
  for (int i = 0; i < n; i++) { if ((int16_t)(h[i].id - s.hitAck) <= 0) continue; s.hitAck = h[i].id; if (rd == pvRound) pvTakeHit(k, h[i].to, h[i].dmg * .25f); }
}
static void clientPacket(NAddr a, int type, int ver, RBuf& r) {
  if (type == PK_HERE) { const uint32_t nonce = r.u32(); Found f; f.a = a; f.ses = r.u32(); f.name = cleanName(r.str()); f.map = r.u8(); f.n = r.u8(); f.max = r.u8(); f.phase = r.u8(); f.ver = ver; f.t = netNow(); if (r.bad || nonce != nNonce || f.map >= MAPS_N || !nSearch) return; if (f.name.empty()) f.name = "PILOT"; for (Found& q : pvFound) if (q.ses == f.ses) { const NAddr keep = q.a; q = f; q.a = keep; return; } if (pvFound.size() < 8) { pvFound.push_back(f); sPing(); } return; }
  if (pvConn < 2 || !(a == pvHostA)) return; if (type == PK_DENY) { const int w = r.u8(); if (r.bad) return; pvLeave(w == DN_FULL ? "THAT MATCH IS FULL" : "DIFFERENT GAME VERSIONS - INSTALL THE SAME ONE ON BOTH PHONES"); return; }
  if (ver != NET_VER) return; const uint32_t ses = r.u32(); if (r.bad) return;
  if (type == PK_WELCOME) { const uint32_t cid = r.u32(); const int k = r.u8(); if (r.bad || cid != pvCid || k >= NP) return; if (pvConn == 2) { for (Seat& s : ST) s = Seat(); pvSes = ses; pvConn = 3; pvMe = k; pvSnapT = netNow(); pvSeqIn = 0; pvPhase = PH_LOBBY; pvRound = pvReady = 0; nSearch = false; sPing(); } else if (ses == pvSes) pvMe = k; return; }
  if (pvConn != 3 || ses != pvSes) return; if (type == PK_BYE) { pvLeave("THE HOST CLOSED THE MATCH"); return; }
  if (type == PK_INFO) { const int m = r.u8(); Seat q[NP]; for (int i = 0; i < NP; i++) if (m >> i & 1) if (!getLook(r, q[i])) return; for (int i = 0; i < NP; i++) if (m >> i & 1) { Seat& s = ST[i]; s.name = q[i].name; s.af = q[i].af; s.body = q[i].body; s.acc = q[i].acc; s.flame = q[i].flame; s.glass = q[i].glass; s.wing = q[i].wing; s.decal = q[i].decal; } return; }
  if (type != PK_SNAP) return; const uint32_t sq = r.u32(); if (pvSeqIn && (int32_t)(sq - pvSeqIn) <= 0) return; const int ph = r.u8(), rd = r.u8(), mp = r.u8(), li = r.u8(), tm = r.u16(), ack = r.u16(); r.u32(); const int ks = r.u8(); uint8_t kl[4][2]; for (auto& k : kl) { k[0] = (uint8_t)r.u8(); k[1] = (uint8_t)r.u8(); if (k[0] >= NP || k[1] >= NP) return; }
  const int m = r.u8(); if (r.bad || ph > PH_OVER || mp >= MAPS_N || mp == MAP_GONE || !(m >> pvMe & 1)) return; struct Q { int fl, hp, mx, k, d, life, sp, ping, rdy; Mot m; } q[NP]; for (int i = 0; i < NP; i++) if (m >> i & 1) { Q& e = q[i]; e.fl = r.u8(); e.hp = r.u8(); e.mx = r.u8(); e.k = r.u8(); e.d = r.u8(); e.life = r.u8(); e.sp = r.u8(); e.ping = r.u8(); e.rdy = r.u8(); if (e.fl & 4) e.m = getMot(r); if (r.bad || e.sp > 7 || !e.mx) return; }
  pvSeqIn = sq; pvSnapT = netNow(); pvPhase = ph; pvRound = rd; pvMap = mp; pvLimit = std::max(1, li); pvTime = tm * .1f; pvKillSeq = ks; std::memcpy(pvKill, kl, sizeof pvKill); while (!pvHits.empty() && (int16_t)(pvHits.front().id - (uint16_t)ack) <= 0) pvHits.erase(pvHits.begin());
  for (int i = 0; i < NP; i++) { Seat& s = ST[i]; if (!(m >> i & 1)) { if (s.used) s = Seat(); continue; } const Q& e = q[i]; s.used = true; s.here = e.fl & 1; s.alive = e.fl & 2; s.prot = e.fl & 8 ? .1f : 0.f; s.gone = e.fl & 16; s.hp = (float)e.hp; s.maxHp = (float)e.mx; s.kills = e.k; s.deaths = e.d; s.spawn = e.sp; s.ping = e.ping * 4; s.ready = e.rdy; s.life = e.life; if ((e.fl & 4) && e.m.life == e.life) { s.m = e.m; s.fresh = true; s.tr.push(e.m, pvSnapT); } }
}
static void netPacket(NAddr a, const uint8_t* b, int n) { RBuf r(b, n); if (r.u32() != NET_MAGIC) return; const int type = r.u8(), ver = r.u8(); if (r.bad) return; if (pvHost) hostPacket(a, type, ver, r); else clientPacket(a, type, ver, r); }
static void netPump() {
#ifdef BR_DBG
  for (size_t i = 0; i < dbgQ.size();) { if (dbgQ[i].t <= netNow()) { DbgPkt q = dbgQ[i]; dbgQ.erase(dbgQ.begin() + i); netRaw(q.a, q.d.data(), (int)q.d.size()); } else i++; }
#endif
  uint8_t b[1500]; for (int k = 0; k < 2; k++) for (int c = 0; c < 400; c++) { const int fd = k ? nWifi : nSock; if (fd < 0) break; sockaddr_in f{}; socklen_t l = sizeof f; const int n = (int)recvfrom(fd, b, sizeof b, MSG_DONTWAIT, (sockaddr*)&f, &l); if (n < 0) { if (errno == EINTR || errno == ECONNREFUSED) continue; break; } if (n >= 6 && f.sin_family == AF_INET) { NAddr a; a.ip = f.sin_addr.s_addr; a.port = f.sin_port; netPacket(a, b, n); } }
}

// ---------- coming and going
static void pvOffNet() { netClose(); if (gPlat.netMode) gPlat.netMode(false); }
static void pvReset() { for (Seat& s : ST) s = Seat(); pvMe = -1; pvPhase = PH_LOBBY; pvRound = pvReady = pvLifeMe = 0; pvHits.clear(); pvHitNext = pvHitSent = 0; pvKillSeq = pvKillSeen = 0; pvEvId = pvEvType = 0; pvSeq = pvSeqIn = 0; pvFound.clear(); pvDead = pvOver = false; pvReenter = false; pvCid = netRand(); }
static bool pvStartHost() { pvReset(); if (!netOpen(true)) { pvSay("THE PHONE DID NOT OPEN A CONNECTION - TRY AGAIN"); return false; } if (gPlat.netMode) gPlat.netMode(true); pvHost = true; pvConn = 3; pvSes = netRand(); pvMe = 0; pvMap = SAVE.map; ST[0].used = ST[0].here = true; ST[0].cid = pvCid; myLook(ST[0]); return true; }
static bool pvStartSearch() { pvReset(); pvHost = false; if (!netOpen(false)) { pvSay("THE PHONE DID NOT OPEN A CONNECTION - TRY AGAIN"); return false; } if (gPlat.netMode) gPlat.netMode(true); pvConn = 1; nSearch = true; nSweep = 0; return true; }
static double pvAskT = 0; static void pvJoin(NAddr a) { pvHostA = a; pvConn = 2; pvSes = 0; pvAskT = netNow(); sendHello(); }
static void pvBye() { if (nSock < 0 || pvConn < 2) return; WBuf w; netHead(w, PK_BYE); w.u32(pvSes); w.u32(pvCid); for (int k = 0; k < 3; k++) { if (pvHost) { for (int i = 0; i < NP; i++) if (i != pvMe && ST[i].used) netRaw(ST[i].a, w.b, w.n); } else netRaw(pvHostA, w.b, w.n); } }
static int pvScr = 0;   // screen: 0 none, 1 start, 2 lobby, 3 list of matches, 4 keyboard (pvpui.inc)
static void pvOutOfWorld() { if (!pvOn) return; pvOn = pvDead = pvOver = false; settingsOpenOff(); if (pvMapKeep >= 0) SAVE.map = pvMapKeep; pvMapKeep = -1; enemies.clear(); shots.clear(); clones.clear(); ms.on = false; letGo(); S.pause = false; S.state = 0; S.dmgAcc = 0; shipVisible = false; pvWorld = -1; toastS.t = 0; mslWarn = false; lkDirty = true; previewLevel(); }
static void pvLeave(const char* why) { if (pvConn) pvBye(); pvOffNet(); const bool in = pvConn >= 2; pvConn = 0; pvHost = false; pvOutOfWorld(); pvReset(); pvScr = in ? 1 : 0; if (why) pvSay(why); }

// ---------- into the arena
static void pvEnter() {
  if (!pvOn) pvMapKeep = SAVE.map; pvOn = true; pvOver = false; pvDead = true; settingsOpenOff(); const bool same = pvWorld == pvMap && pvEpoch == glEpoch; SAVE.map = pvMap; S.mode = MD_PVP; S.inf = false; S.level = 1; S.score = S.runCoins = S.kills = 0; S.combo = 1; S.comboT = S.clearT = S.shake = 0; S.pause = false; resultsOpen = false;
  jetFxReset(); vfxReset(); { const int keep = perf.lvl; perf = Perf(); perf.lvl = keep; perf.warm = 2; } resizeFbo(); delayed.clear(); applyLookNow(SAVE.rocket); letGo(); ally = Ally(); gMission = MS_STRIKE; raceRings.clear();
  if (!same) { applyMap(pvMap); buildLevel(); for (Target* t : targets) { t->alive = t->visible = false; t->cT = -1; } for (int i = 0; i < 8; i++) { const float a = i * .785f + .3f, d = 120.f + 55.f * i; pvCks[i] = (int16_t)clampf(terrainH(std::sin(a) * d, std::cos(a) * d) * 10.f, -32000, 32000); } pvWorld = pvMap; pvEpoch = glEpoch; }
  resetShip(); resetCombat(); for (int i = 0; i < NP; i++) { Seat& s = ST[i]; s.tr.clear(); s.shown = s.mslOn = s.fresh = false; s.evSeen = -1; if (s.used && i != pvMe) pvBuild(i); } shipPos = V3(0, std::max(gH(0, 0), gTP.wl) + 170.f, 250); vel = V3(); S.state = 1; shipScale = SHIP_S; shipBodyRoll = 0; shipVisible = false; pvLifeMe = 0; pvReady = pvRound; if (pvHost) ST[pvMe].ready = pvRound; pvKillSeen = pvKillSeq; pvDownT = 0; pvOverT = 0; pvHits.clear(); S.hull = cur().hull; toast("GET READY", "Waiting for everybody to arrive", 30.f);
}
static void pvAppear() {   // the host has given this phone a new plane
  const Seat& me = ST[pvMe]; pvLifeMe = me.life; pvDead = false; resetShip(); const float a = me.spawn * PI_ / 4; V3 p(std::sin(a) * 430.f, 0, std::cos(a) * 430.f); float g = gTP.wl; for (int i = 0; i <= 5; i++) g = std::max(g, gH(p.x * (1 - i * .12f), p.z * (1 - i * .12f))); p.y = g + 95.f;
  shipPos = p; fwdV = V3(-p.x, 0, -p.z).norm(); upV = V3(0, 1, 0); rgtV = fwdV.cross(upV).norm(); S.yaw = std::atan2(-fwdV.x, -fwdV.z); AIM = fwdV; S.speed = 62; vel = fwdV * 62.f; S.throttle = .8f; S.invuln = 2.8f; shipVisible = true; S.snap = true; gunHeat = 0; gunHot = false; zapCharge = 0; zapCd = 0; S.hull = cur().hull; pvHurtBy = -1; toast(me.deaths ? "BACK IN THE AIR" : "FIGHT", "First to " + std::to_string(pvLimit) + " wins", 1.8f);
}
static void pvFall() {   // this phone's plane is lost
  pvDead = true; pvDownT = 3.f; S.hull = 0; if (S.state == 1) { wreckPlayer(); explode(shipPos, 3.4f); flash(0xff3a1a, .5f); } shipVisible = false; clones.clear(); ms.on = false; btnGun = btnZap = btnBoost = false; vel = V3(); knockV = V3(); S.boostOn = false; S.dmgAcc = 0; lockOn = false; gunHot = false; zapCharge = 0; S.warpT = S.dodgeT = 0; shipBodyRoll = 0;
}
static void pvEvent(int type, V3 p) { if (!pvOn) return; pvEvId++; pvEvType = (uint8_t)type; pvEvP = p; }
static V3 seatPos(int i) { return i == pvMe ? shipPos : ST[i].seenP; }
static void pvSeeEvent(int i, const Mot& o) {
  Seat& s = ST[i]; if (s.evSeen == o.evId) return; const bool first = s.evSeen < 0; s.evSeen = o.evId; if (first || !o.evType) return; const V3 n = s.seenP + s.seenF * 5.f;
  if (o.evType == EV_ZAP) { Bolt b{n, o.evP}; b.seed = (uint32_t)(frand() * 1e6f); bolts.push_back(b); zapHitFx(o.evP, .6f); if (n.dist(shipPos) < 500.f) sZap(.5f); }
  else if (o.evType == EV_NOVA) { addShell(o.evP, 6.f, 130.f, .85f, 0xff4fa4, .95f); addWave(o.evP, 120.f, .7f, .030f); explode(o.evP, 1.5f); }
  else if (o.evType == EV_CLONES) { for (float off : {-.3f, 0.f, .3f}) { Clone c{s.seenP + s.seenF * 2.f, rotAxis(s.seenF, s.seenU, off), 6}; c.ghost = true; c.from = i; clones.push_back(c); } sWhoosh(); }
}
static void pvShow(float dt) {   // move everybody else's plane and missile to where they are now
  const double t = netNow(); mslWarn = false;
  for (int i = 0; i < NP; i++) {
    Seat& s = ST[i]; Enemy* e = nullptr; for (Enemy& q : enemies) if (q.type == EN_PLAYER && q.var == i) e = &q; Mot o; float late = 0; const bool on = i != pvMe && s.used && s.alive && s.tr.n && s.tr.q[s.tr.n - 1].life == s.life && s.tr.at(t, o, late) && late < 3.f;
    if (!on) { if (e) { if (i != pvMe && s.used && s.here && !s.alive && s.shown) { explode(e->p, 3.f); wreckSpawn(pvBuild(i).wr, pvModel(*e), s.seenV, frand() < .45f && e->p.y - gH(e->p.x, e->p.z) > 25.f, 1.f); } e->alive = false; e->var = -1; } if (s.mslOn) { s.mslOn = false; explode(s.mslP, 1.6f); } s.shown = false; continue; }
    if (!e) { Enemy q; q.type = EN_PLAYER; q.var = i; q.R = 6.f; q.hp = 1e9f; enemies.push_back(q); e = &enemies.back(); s.lateK = 0; } s.shown = true;
    { V3 p = o.p; if (late > .25f) o.v = V3(); const float g = gH(p.x, p.z) + 1.f; if (p.y < g) p.y = g; if (s.lateK > 0 && s.seenP.dist(p) < 60.f) { s.lateK = std::max(0.f, s.lateK - dt * 3.f); p = p + (s.seenP + o.v * dt - p) * std::min(.9f, s.lateK); } if (late > .05f) s.lateK = std::min(.9f, late * 4.f); s.seenP = p; }   // after a gap it glides back to the true path instead of jumping
    s.seenV = o.v; s.seenF = o.f; s.seenU = o.u; s.seenR = o.f.cross(o.u).norm(); e->p = s.seenP; e->v = o.v; e->fwd = o.f; e->up = o.u; e->rgt = s.seenR; e->sp = o.v.len(); e->flashT = std::max(0.f, e->flashT - dt); if (!pvHost) { s.m.thr = o.thr; s.m.fl = o.fl; } pvSeeEvent(i, o);
    if (s.maxHp > 0 && s.hp < s.maxHp * .5f && Q() > 0) trailFeed(e->tr, s.hp < s.maxHp * .25f ? TS_BURNING : TS_HURT, e->p - e->fwd * 6.f, e->v * .06f);
    if ((o.fl & MF_GUN) && late < .3f && !pvOver) { s.gunT -= dt; int guard = 0; while (s.gunT <= 0 && guard++ < 3) { s.gunT += 1.f / 11.f; V3 d = o.f; const V3 mz = e->p + o.f * 6.f + s.seenR * ((e->side ^= 1) ? 1.9f : -1.9f); if (o.aim < NP && o.aim != i && (o.aim == pvMe ? !pvDead : ST[o.aim].shown)) { const V3 q = seatPos(o.aim), qv = o.aim == pvMe ? vel : ST[o.aim].seenV; const V3 w = (q + qv * (q.dist(mz) / PB_SPD) - mz).norm(); if (w.dot(o.f) > .8f) d = w; }
        d = (d + V3(frand() - .5f, frand() - .5f, frand() - .5f) * .012f).norm(); Shot h{mz, d * PB_SPD + o.v * .3f, 1.3f, 1.2f, 1}; h.ghost = true; shots.push_back(h); addFlare(mz + d * 1.2f, 3.f, 0xff9a60, .06f, o.v); if (mz.dist(shipPos) < 350.f && frand() < .4f) sEnemyGun(); } } else s.gunT = 0;
    const bool ml = o.fl & MF_MSL; if (ml) { s.mslP = o.mp; s.mslD = o.md; trailFeed(s.mslTr, TS_MSL, o.mp - o.md * 4.6f, o.md * -5.f); PEmit g; g.life = .06f; g.s0 = 3.4f; g.s1 = 4.f; g.c0 = 0xffc090; g.c1 = 0xff3a10; g.a = .75f; pGlow.emit(o.mp - o.md * 2.4f, 0, 0, 0, g); if (!s.mslOn && o.mp.dist(shipPos) < 400.f) sWhoosh(); const V3 to = shipPos - o.mp; if (!pvDead && to.len() < 420.f && to.norm().dot(o.md) > .8f) mslWarn = true; }
    else if (s.mslOn) explode(s.mslP, 2.6f); s.mslOn = ml;
    if (!pvDead && !pvOver && e->p.dist(shipPos) < 7.5f && S.warpT <= 0 && !(o.fl & MF_SAFE) && S.dodgeT <= 0 && pvCrashCd <= 0) { knockV += (shipPos - e->p).norm() * 22.f; pvCrash(60.f); }   // two planes touch: each phone reports its own damage
  }
}
static void pvRespond(float dt) {   // what changed since the last frame, for this phone's own plane and messages
  Seat& me = ST[pvMe]; pvCrashCd = std::max(0.f, pvCrashCd - dt); pvDownT = std::max(0.f, pvDownT - dt);
  if (pvPhase == PH_PLAY) { if (me.alive && me.life != pvLifeMe && pvReady == pvRound) pvAppear(); else if (!me.alive && !pvDead) pvFall(); }
  if (!pvDead && me.alive) { const float f = clampf(me.hp / std::max(1.f, me.maxHp), 0.f, 1.f) * cur().hull; const int h = std::max(1, (int)std::ceil(f - 1e-3f)); static float last = 0; static int lifeL = -1; if (lifeL == pvLifeMe && me.hp < last - .01f) { const bool heavy = last - me.hp > 5.f; hurtT = heavy ? .8f : .45f; flash(0xe23b2e, heavy ? .35f : .12f); if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + (heavy ? .9f : .3f)); sThud(); } last = me.hp; lifeL = pvLifeMe; S.hull = h; S.dmgAcc = clampf(h - f, 0.f, 1.f); }
  int nw = (pvKillSeq - pvKillSeen) & 255; if (nw > 4) nw = nw > 200 ? 0 : 4; for (int k = nw - 1; k >= 0; k--) { const int a = pvKill[k][0], b = pvKill[k][1]; const std::string A = ST[a].name, B = ST[b].name; if (a == b) toast(b == pvMe ? "YOU CRASHED" : B + " CRASHED", "", 1.6f); else if (a == pvMe) { toast("YOU SHOT DOWN " + B, "", 2.f); sWin(); } else if (b == pvMe) { pvHurtBy = a; toast(A + " SHOT YOU DOWN", "", 2.2f); } else toast(A + " SHOT DOWN " + B, "", 1.4f); } pvKillSeen = pvKillSeq;
  if (pvPhase == PH_OVER && !pvOver) { pvOver = true; pvOverT = 0; settingsOpenOff(); letGo(); mslWarn = false; int best = -1; for (int i = 0; i < NP; i++) if (ST[i].used && (best < 0 || ST[i].kills > ST[best].kills || (ST[i].kills == ST[best].kills && ST[i].deaths < ST[best].deaths))) best = i; if (best == pvMe) sWin(); else sFail(); } if (pvOver) pvOverT += dt;
}
static void netTick(float dt) {   // once per frame, whatever screen is open
  if (!pvConn) return; const double t = netNow(); netPump(); if (!pvConn) return; bool silent = pvConn == 3 && !pvHost && t - pvSnapT > 1.5; if (t - nIfT > (pvConn == 3 && pvPhase == PH_PLAY && !silent ? 12.0 : silent ? 4.0 : 2.5)) netIfaces(silent);
  if (pvConn == 1) { netSearchTick(); for (size_t i = pvFound.size(); i-- > 0;) if (t - pvFound[i].t > 6) pvFound.erase(pvFound.begin() + i); return; }
  if (pvConn == 2) { if (t - pvJoinT > .35) sendHello(); if (t - pvAskT > 7) { pvConn = 1; nSearch = true; pvScr = 3; pvSay("NO ANSWER - CHECK THAT YOU ARE ON THE SAME HOTSPOT"); } return; }
  if (pvHost) { pvHostTick(dt); if (pvPhase == PH_LOBBY && pvMe >= 0) { const std::string k = ST[pvMe].name; const int af = ST[pvMe].af; myLook(ST[pvMe]); if (k != ST[pvMe].name || af != ST[pvMe].af) pvInfoT = -1e9; } }
  else { if (t - pvSnapT > PV_LOST) { pvLeave("CONNECTION TO THE HOST WAS LOST"); return; } if (t - pvJoinT > (silent ? .5 : pvPhase == PH_LOBBY ? .8 : 5.0)) sendHello(); }
  if (pvPhase == PH_LOBBY) { if (pvOn) { pvOutOfWorld(); pvScr = 2; } else if (pvScr != 2 && pvScr != 4) pvScr = 2; }
  else if (pvRound && (pvReady != pvRound || pvReenter || !pvOn)) { pvReenter = false; pvScr = 0; pvEnter(); }
  if (t - pvTickT > 1 / 31.0) { pvTickT = t - pvTickT > .1 ? t : pvTickT + 1 / 30.0; pvSeq++; pvSentT[pvSeq & 63] = t; if (pvHost) { Seat& me = ST[pvMe]; me.m = myMot(); me.m.life = (uint8_t)(pvDead ? 0 : pvLifeMe); me.fresh = pvOn && !pvDead && pvLifeMe == me.life; for (int i = 0; i < NP; i++) if (i != pvMe && ST[i].used && !ST[i].gone) sendSnap(i); if (t - pvInfoT > 1) { pvInfoT = t; for (int i = 0; i < NP; i++) if (i != pvMe && ST[i].used && !ST[i].gone) sendInfo(ST[i].a); } } else sendState(); }
}
static void pvPlay(float dt) {   // in place of the enemies' turn: called from updateCombat
  pvShow(dt); pvRespond(dt);
}
static bool cloneHunt(Clone& c, float dt) {   // the three homing rockets go for players; true: it struck
  V3 to; float bd = 420.f; Enemy* be = nullptr; bool any = false; for (Enemy& e : enemies) if (e.alive && e.type == EN_PLAYER && !(c.ghost && e.var == c.from)) { const float d = e.p.dist(c.p); if (d < bd) { bd = d; be = &e; to = e.p + e.v * (d / 130.f); any = true; } }
  if (c.ghost && !pvDead && shipPos.dist(c.p) < bd) { bd = shipPos.dist(c.p); be = nullptr; to = shipPos + vel * (bd / 130.f); any = true; } if (!any) return false; const float k = 1 - std::exp(-dt * 2.4f); c.d = (c.d * (1 - k) + (to - c.p).norm() * k).norm(); c.p += c.d * (58 * dt);   // faster than against buildings: a plane runs away
  if (bd > 8.5f) return false; if (be && !c.ghost) { damageEnemy(*be, 5.f, c.p); hitMarkT = .14f; hitMarkP = c.p; } return true;
}
