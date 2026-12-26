// ---- bosses: five orb bosses, one per fifth stage (blue AEGIS, green THORN, orange FORGE, red TYRANT, purple ORACLE),
// then they come back stronger as MK2, MK3 ... Included from enemy.inc.
// Each orb is a real 3D model cut into rigid pieces ("bones": rings spin, spikes and arms extend and swing, the core stays) by tools/make_orbs.py.
// Local boss frame: x right, y up, nose toward -z, so world = p + rgt*x + up*y - fwd*z.
#include "orbdata.inc"
struct BsSph { V3 c; float r, mul; int sub; };                 // world-space hit sphere: damage multiplier, sub-part index (-1 = the hull itself)
struct BsBeam { V3 a, b; float w, al; uint32_t col; };         // laser, drawn in the particle pass
enum { OB_MAX = 40, ORB_N = 5 };
struct Boss {
  bool on = false, dead = false, stun = false;
  int id = 0, tier = 0, phase = 0, nsub = 0, cnt[3] = {0, 0, 0};
  V3 p, v, fwd = V3(0, 0, -1), rgt = V3(1, 0, 0), up = V3(0, 1, 0), aux;
  float hp = 1, maxHp = 1, t = 0, flashT = 0, bank = 0, deadT = 0, rate = 1, god = 0, subMax = 1;
  float cd[5] = {0, 0, 0, 0, 0}, st[6] = {0, 0, 0, 0, 0, 0}, sub[6] = {0, 0, 0, 0, 0, 0};
  // abilities, movement and pose
  int act = -1, last = -1, mode = 0, nAb = 2, nMode = 1, lvl = 1;   // act: running ability (0-5 own, 6 shared laser), mode: movement style
  float actT = 0, gap = 3.f, modeT = 0, spd = 1, range = 1, chg = 0, opn = 0, spinK = 0, fade = 1, mvT = 0, mvA = 0, pull = 0; int mvS = 0; V3 mvP;   // mvS/mvP: state and target of the current movement style
  float ang[OB_MAX] = {0}; M4 bm[OB_MAX];                       // per-bone spin angle and pose matrix (model units)
};
static Boss bs; static std::vector<BsBeam> beams;
struct BossDef { const char* name; float hp, R; int pts; uint32_t col; };
static const BossDef BOSSD[ORB_N] = {
  {"AEGIS", 320, 30, 4000, 0x4aa8ff}, {"THORN", 360, 31, 5000, 0x8aff40}, {"FORGE", 400, 31, 6000, 0xffa02a}, {"TYRANT", 440, 34, 7500, 0xff3050}, {"ORACLE", 500, 33, 9000, 0xc060ff}};
static bool bossActive() { return bs.on; }
static std::string bossName() { std::string n = BOSSD[bs.id].name; if (bs.tier > 0) n += " MK" + std::to_string(bs.tier + 1); return n; }
static void bossReset() { bs = Boss(); beams.clear(); }
static V3 bsW(float x, float y, float z) { return bs.p + bs.rgt * x + bs.up * y - bs.fwd * z; }
static float bsS() { return BOSSD[bs.id].R * 2.f; }                // model units -> world units
static V3 bsXf(const M4& m, V3 q) { return V3(m.m[0] * q.x + m.m[4] * q.y + m.m[8] * q.z + m.m[12], m.m[1] * q.x + m.m[5] * q.y + m.m[9] * q.z + m.m[13], m.m[2] * q.x + m.m[6] * q.y + m.m[10] * q.z + m.m[14]); }

// ---------- model data (base64 blobs from orbdata.inc) and the bone rig
enum { OK_CORE = 0, OK_RING = 1, OK_AXLE = 2, OK_ARM = 3 };
struct OrbBone { int kind = 0; V3 pivot, axis, ctr, rad, tan; float size = 0; Mesh body, glow; float h = 0; };
struct OrbModel { bool ok = false; std::vector<OrbBone> b; int pod[2] = {-1, -1}; };
static OrbModel OM[ORB_N];
static std::vector<uint8_t> orbDecode(const char* const* parts) {
  static int8_t T[256]; static bool init = false; if (!init) { init = true; for (int i = 0; i < 256; i++) T[i] = -1; const char* A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; for (int i = 0; i < 64; i++) T[(unsigned char)A[i]] = (int8_t)i; }
  std::vector<uint8_t> o; uint32_t acc = 0; int bits = 0;
  for (; *parts; parts++) for (const char* p = *parts; *p; p++) { int v = T[(unsigned char)*p]; if (v < 0) continue; acc = (acc << 6) | (uint32_t)v; bits += 6; if (bits >= 8) { bits -= 8; o.push_back((uint8_t)((acc >> bits) & 255)); } }
  return o;
}
template <class T> static T rdv(const uint8_t*& p) { T v; std::memcpy(&v, p, sizeof(T)); p += sizeof(T); return v; }
static float bsHash(int i) { uint32_t x = (uint32_t)i * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (x & 0xffff) / 65535.f; }
static void bossSkin(std::vector<Vert>& v);
static void buildBossMesh(int id) {
  OrbModel& m = OM[id]; if (m.ok) return; m.ok = true;
  static const char* const* SRC[ORB_N] = {ORB_B64_0, ORB_B64_1, ORB_B64_2, ORB_B64_3, ORB_B64_4};
  std::vector<uint8_t> d = orbDecode(SRC[id]); if (d.size() < 9) return;
  const uint8_t* p = d.data(); p += 4; int nV = rdv<uint16_t>(p), nT = rdv<uint16_t>(p), nB = rdv<uint8_t>(p); if (nB > OB_MAX) nB = OB_MAX;
  std::vector<int> nbody(nB), nglow(nB);
  for (int b = 0; b < nB; b++) {
    OrbBone B; B.kind = rdv<uint8_t>(p); B.pivot = V3(rdv<float>(p), rdv<float>(p), rdv<float>(p)); B.axis = V3(rdv<float>(p), rdv<float>(p), rdv<float>(p)); B.ctr = V3(rdv<float>(p), rdv<float>(p), rdv<float>(p));
    B.size = rdv<float>(p); nbody[b] = rdv<uint16_t>(p); nglow[b] = rdv<uint16_t>(p);
    float r = B.ctr.len(); B.rad = r > .05f ? B.ctr * (1.f / r) : V3(0, 1, 0); V3 t = B.rad.cross(V3(0, 1, 0)); if (t.len() < .3f) t = B.rad.cross(V3(1, 0, 0)); B.tan = t.norm(); B.axis = B.axis.len() > .1f ? B.axis.norm() : V3(0, 1, 0);
    B.h = bsHash(b * 7 + id * 131 + 3); m.b.push_back(B);
  }
  std::vector<int16_t> Pv(nV * 3); memcpy(Pv.data(), p, nV * 6); const int16_t* P = Pv.data(); p += nV * 6;   // copied out so the reads are aligned
  const int8_t* N = (const int8_t*)p; p += nV * 3; const uint8_t* C = p; p += nV * 3; std::vector<uint16_t> Iv(nT * 3); memcpy(Iv.data(), p, (size_t)nT * 6); const uint16_t* I = Iv.data();
  auto vert = [&](int i) { Vert v; v.x = P[i * 3] * (.5f / 32000.f); v.y = P[i * 3 + 1] * (.5f / 32000.f); v.z = P[i * 3 + 2] * (.5f / 32000.f); V3 n(N[i * 3] / 127.f, N[i * 3 + 1] / 127.f, N[i * 3 + 2] / 127.f); n = n.len() > .01f ? n.norm() : V3(0, 1, 0);
    v.nx = n.x; v.ny = n.y; v.nz = n.z; v.u = v.v = 0; auto lift = [](uint8_t c) { float f = c / 255.f; return (uint8_t)(255.f * std::min(1.f, std::pow(f, .8f) * 1.12f)); }; v.r = lift(C[i * 3]); v.g = lift(C[i * 3 + 1]); v.b = lift(C[i * 3 + 2]); v.a = 255; return v; };
  int t0 = 0;
  for (int b = 0; b < nB; b++) {
    std::vector<Vert> vb, vg; for (int k = 0; k < nbody[b] * 3; k++) vb.push_back(vert(I[t0 * 3 + k])); t0 += nbody[b];
    for (int k = 0; k < nglow[b] * 3; k++) vg.push_back(vert(I[t0 * 3 + k])); t0 += nglow[b];
    bossSkin(vb); m.b[b].body = makeMesh(vb); m.b[b].glow = makeMesh(vg);
  }
  (void)nT;
  for (int s = 0; s < 2; s++) { float bs_ = 0; int bi = -1; for (int b = 0; b < nB; b++) { const OrbBone& B = m.b[b]; if (B.kind != OK_ARM || B.ctr.len() < .22f || B.size < .1f || (s == 1 && b == m.pod[0])) continue; if (B.size > bs_) { bs_ = B.size; bi = b; } } m.pod[s] = bi; }
}
static void bossForgetGl() { for (int i = 0; i < ORB_N; i++) OM[i] = OrbModel(); }

// rotation by angle a about a unit axis ax, around the point p
static M4 mPivotRot(V3 ax, float a, V3 p) {
  float c = std::cos(a), s = std::sin(a), t = 1.f - c, x = ax.x, y = ax.y, z = ax.z; M4 r;
  r.m[0] = t * x * x + c; r.m[1] = t * x * y + s * z; r.m[2] = t * x * z - s * y; r.m[4] = t * x * y - s * z; r.m[5] = t * y * y + c; r.m[6] = t * y * z + s * x; r.m[8] = t * x * z + s * y; r.m[9] = t * y * z - s * x; r.m[10] = t * z * z + c;
  r.m[12] = p.x - (r.m[0] * p.x + r.m[4] * p.y + r.m[8] * p.z); r.m[13] = p.y - (r.m[1] * p.x + r.m[5] * p.y + r.m[9] * p.z); r.m[14] = p.z - (r.m[2] * p.x + r.m[6] * p.y + r.m[10] * p.z);
  return r;
}
static void bossPose(float dt) {   // every bone gets its matrix: idle breathing, ring spin, and the poses the abilities ask for (charge, open, spin)
  buildBossMesh(bs.id); OrbModel& m = OM[bs.id]; int nb = (int)m.b.size(); float dead = bs.dead ? bs.deadT : 0.f;
  for (int b = 0; b < nb; b++) {
    const OrbBone& B = m.b[b]; float h = B.h, f1 = .7f + h * 1.5f, ph = h * 6.28f;
    if (B.kind == OK_RING || B.kind == OK_AXLE) {
      float sp = (.35f + .95f * bsHash(b + 17 + bs.id * 31)) * ((b & 1) ? -1.f : 1.f) * (B.kind == OK_AXLE ? .7f : 1.f) * (1.f + 3.2f * bs.chg + 4.f * bs.spinK + dead * 3.f); bs.ang[b] += sp * dt;
      bs.bm[b] = mPivotRot(B.axis, bs.ang[b], B.pivot);
    } else if (B.kind == OK_ARM) {
      float e = .012f * std::sin(bs.t * f1 + ph) + bs.opn * .07f * (.6f + .4f * h) - bs.chg * .03f + dead * dead * .05f, sw = .10f * std::sin(bs.t * f1 * .8f + ph * 1.7f) * (1.f + 1.5f * bs.opn) + (bs.spinK + dead) * .4f * std::sin(bs.t * 6.f + ph);
      bs.bm[b] = mul(mTrans(B.rad.x * e, B.rad.y * e, B.rad.z * e), mPivotRot(B.tan, sw, B.ctr));
    } else bs.bm[b] = M4();
  }
}

// ---------- hit spheres (world space)
static V3 bsBoneW(int b, V3 local) { OrbModel& m = OM[bs.id]; if (b < 0 || b >= (int)m.b.size()) return bs.p; V3 q = bsXf(bs.bm[b], local) * bsS(); return bsW(q.x, q.y, q.z); }
static V3 bsPod(int i) { OrbModel& m = OM[bs.id]; int b = m.pod[i & 1]; return b >= 0 ? bsBoneW(b, m.b[b].ctr) : bs.p; }
static bool bsHasPod(int i) { return OM[bs.id].pod[i & 1] >= 0; }
static int bossSpheres(BsSph* o) {   // listed by priority: a shot that passes near the heart counts as a core hit, farther out it only scratches the armour
  buildBossMesh(bs.id); int n = 0; float S = bsS();
  o[n++] = {bs.p, S * .11f, 1.8f, -1};
  o[n++] = {bs.p, S * .24f, 1.f, -1};
  for (int i = 0; i < 2; i++) if (bsHasPod(i)) o[n++] = {bsPod(i), S * OM[bs.id].b[OM[bs.id].pod[i]].size * .8f, .55f, -1};
  o[n++] = {bs.p, S * .5f, .3f, -1};
  return n;
}
static V3 bossAimPoint() { return bs.p; }   // auto-aim looks at the heart
static void bossKill();
static bool bossApply(const BsSph& w, float dmg, V3 pos, bool blast) {
  if (bs.dead) return false;
  float m = w.mul * (bs.stun ? 1.5f : 1.f); if (bs.god > 0) m = 0; if (blast) m = std::max(m, .35f);
  if (m < .02f) { sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 3); addFlare(pos, 3.2f, 0xc8d0d8, .06f); return true; }   // shield / armour pings
  bs.hp -= dmg * m; bs.flashT = .09f; if (!blast) sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 3);
  if (bs.hp <= 0) bossKill();
  return true;
}
static bool bsSegT(V3 a, V3 b, V3 c, float r, float& t) { V3 d = b - a; float l2 = d.len2(); t = l2 > 1e-8f ? clampf((c - a).dot(d) / l2, 0.f, 1.f) : 0.f; return (a + d * t).dist(c) < r; }
static bool bossHitSeg(V3 p0, V3 p1, float r, float dmg) {   // a player round or missile moving p0 -> p1
  if (!bs.on || bs.dead) return false;
  BsSph w[10]; int n = bossSpheres(w), bi = -1;
  for (int i = 0; i < n && bi < 0; i++) { float t; if (bsSegT(p0, p1, w[i].c, w[i].r + r, t)) bi = i; }   // the list is in priority order: heart first, armour last
  if (bi < 0) return false;
  bossApply(w[bi], dmg, p1, false); return true;
}
static void bossBlast(V3 p, float r, float dmg) {   // explosions hurt the nearest part once
  if (!bs.on || bs.dead) return;
  BsSph w[10]; int n = bossSpheres(w), bi = -1; float bd = 1e9f;
  for (int i = 0; i < n; i++) { float d = w[i].c.dist(p) - w[i].r; if (d < r && d < bd) { bd = d; bi = i; } }
  if (bi >= 0) bossApply(w[bi], dmg * (1.f - .5f * clampf(bd / r, 0.f, 1.f)), w[bi].c, true);
}

// ---------- spawning and defeat
static bool bossBegin() {   // the last target fell on a boss stage: the boss arrives
  if (S.mode != MD_CAMPAIGN || bs.on || !bossStage(S.level)) return false;
  int n = S.level / 5, id = (n - 1) % ORB_N, tier = (n - 1) / ORB_N, L = S.level;   // boss number n: blue, green, orange, red, purple, then the MK2 round
  float dm = SAVE.diff == 0 ? .85f : SAVE.diff == 2 ? 1.2f : 1.f;
  bossReset(); bs.on = true; bs.id = id; bs.tier = tier; bs.lvl = L;
  bs.rate = std::min(2.2f, 1.1f + .02f * L + .1f * tier);                       // how fast abilities follow each other
  bs.spd = std::min(2.4f, (1.f + .03f * (L - 5) + .15f * tier) * (SAVE.diff == 2 ? 1.1f : 1.f));   // movement speed grows with the stage
  bs.range = clampf(.65f + .015f * L + .08f * tier, .65f, 1.35f);              // so does how far it roams
  bs.maxHp = bs.hp = BOSSD[id].hp * 1.9f * dm * (1.f + .5f * tier);              // "very strong": nearly double the old hull
  bs.nAb = std::min(6, 2 + (L - 1) / 6 + tier); bs.nMode = std::min(3, 1 + (L - 1) / 10 + tier);   // abilities and movement styles unlocked at the start
  bs.gap = 3.5f; bs.modeT = 8.f; bs.mvT = 0;
  V3 hd(fwdV.x, 0, fwdV.z); hd = hd.len() > .1f ? hd.norm() : V3(0, 0, -1); V3 c;
  for (int k = 0; k < 8; k++) {
    c = shipPos + rotAxis(hd, V3(0, 1, 0), k * PI_ / 4) * 560.f; c.x = clampf(c.x, -300 * WK, 300 * WK); c.z = clampf(c.z, -330 * WK, 330 * WK);
    if (std::sqrt((c.x - shipPos.x) * (c.x - shipPos.x) + (c.z - shipPos.z) * (c.z - shipPos.z)) > 380.f) break;
  }
  c.y = std::max(170.f, gH(c.x, c.z) + 90.f); bs.p = c; V3 f = shipPos - c; f.y = 0; bs.fwd = f.len() > 1.f ? f.norm() : V3(0, 0, -1); bs.rgt = bs.fwd.cross(V3(0, 1, 0)).norm(); bs.up = bs.rgt.cross(bs.fwd).norm();
  buildBossMesh(id); bossPose(0.f);
  toast("WARNING", bossName() + " approaching", 3.2f); sBossWarn(); flash(0xff2a1a, .35f);
  return true;
}
static void bossKill() {
  if (bs.dead) return; bs.dead = true; bs.deadT = 0; bs.st[0] = 0; bs.stun = false; bs.act = -1; bs.fade = 1;
  int pts = BOSSD[bs.id].pts * (1 + bs.tier); S.score += pts; award(pts); S.kills++;
  toast(bossName() + " DESTROYED", "+" + std::to_string(pts), 3.f); flash(0xffffff, .5f);
  for (size_t i = shots.size(); i-- > 0;) if (shots[i].kind != 0) shots.erase(shots.begin() + i);
  for (EMsl& m : emsls) if (m.life > 0) { m.life = 0; explode(m.p, 1.2f); }
  for (Enemy& e : enemies) if (e.alive) killEnemy(e, false);
  beams.clear();
}

// ---------- drawing
static Mesh lensBody, lensDisc, lensGlass; static int lensEpoch = -1;
static void buildLens() {   // looks along -z (the nose direction of basisM)
  if (lensEpoch == glEpoch) return; lensEpoch = glEpoch; std::vector<Vert> v; const M4 X = mRotX(-PI_ / 2);   // built along +y, then turned
  { Finish m(PF_BARE); plEll(v, plSmooth(Poly{{1.05f, -.9f}, {1.18f, -.3f}, {1.22f, .3f}, {1.16f, .62f}, {1.02f, .74f}}, 3), 36, 0x565b62, 1, 1, 0, 0, 0); plEll(v, Poly{{.80f, .30f}, {.92f, .60f}, {1.02f, .74f}}, 36, 0x3a3e44, 1, 1, 0, 0, 0); for (int k = 0; k < 8; k++) { float a = k * PI_ / 4; emitCyl(v, .07f, .07f, .1f, 8, 0xa8acb0, true, mTrans(std::sin(a) * 1.10f, .70f, std::cos(a) * 1.10f)); } }
  { Finish m(PF_MATT); emitCyl(v, .84f, .84f, .04f, 36, 0x0a0b0d, true, mTrans(0, .55f, 0)); for (int k = 0; k < 9; k++) { size_t s0 = v.size(); plBox(v, .66f, .57f, -.10f, .83f, .60f, .10f, 0x24272b); plXform(v, s0, mRotY(k * PI_ * 2 / 9)); } } plXform(v, 0, X); plFinish(v); lensBody = makeMesh(v);
  v.clear(); emitCyl(v, 1, 1, .01f, 32, 0xffffff, true, X); lensDisc = makeMesh(v); v.clear(); { Finish m(PF_GLASS); Poly p; for (int k = 0; k <= 7; k++) { float a = k / 7.f * PI_ / 2; p.push_back({.93f * std::cos(a), .62f + .26f * std::sin(a)}); } plEll(v, p, 30, 0x1a2028, 1, 1, 0, 0, 0); } plXform(v, 0, X); plFinish(v); lensGlass = makeMesh(v);
}
static void bossSkin(std::vector<Vert>& v) { for (size_t i = 0; i + 2 < v.size(); i += 3) { V3 n(v[i].nx + v[i + 1].nx + v[i + 2].nx, v[i].ny + v[i + 1].ny + v[i + 2].ny, v[i].nz + v[i + 1].nz + v[i + 2].nz); const float ax = std::fabs(n.x), ay = std::fabs(n.y), az = std::fabs(n.z); for (int k = 0; k < 3; k++) { Vert& q = v[i + k]; const float K = 2.6f; if (ax > ay && ax > az) { q.u = q.z * K; q.v = q.y * K; } else if (ay > az) { q.u = q.x * K; q.v = q.z * K; } else { q.u = q.x * K; q.v = q.y * K; } } } }   // armour joints and wear over the model, projected from its main sides
static void drawBoss() {
  if (!bs.on || (S.state != 1 && S.state != 2)) return;
  const BossDef& D = BOSSD[bs.id]; if (!clipVisible(bs.p, D.R * 1.7f)) return;
  buildBossMesh(bs.id); OrbModel& m = OM[bs.id]; float S_ = bsS(), pulse = 1.f + .015f * std::sin(bs.t * 2.4f) + .03f * bs.chg;
  M4 B = mul(mTrans(bs.p.x, bs.p.y, bs.p.z), mul(basisM(bs.rgt, bs.up, bs.fwd), mScale(S_ * pulse, S_ * pulse, S_ * pulse)));
  float fl = std::min(1.f, bs.flashT * 8.f); V3 tint = bs.tier == 0 ? V3(1, 1, 1) : bs.tier == 1 ? V3(1.2f, .9f, .85f) : V3(.9f, .95f, 1.2f); V3 bc = rgbV(D.col);
  Mat a; a.vc = true; a.metal = a.skin = true; a.tint = tint; a.emis = V3(.7f, .16f, .1f) * fl + bc * (.06f * bs.chg) + (bs.stun ? V3(.35f, .05f, .0f) : V3()) + (bs.god > 0 ? bc * .25f : V3());
  if (bs.fade < .999f) { a.blend = true; a.alpha = clampf(bs.fade, .08f, 1.f); }
  setMat(a); for (size_t b = 0; b < m.b.size(); b++) drawMesh(m.b[b].body, mul(B, bs.bm[b]));
  Mat g; g.vc = true; g.metal = true; g.tint = tint; g.emis = bc * (.42f + bs.chg * .7f + fl * .6f + (bs.dead ? .4f : 0.f) + .08f * std::sin(S.t * 5.f)); if (bs.fade < .999f) { g.blend = true; g.alpha = clampf(bs.fade + .1f, .1f, 1.f); }
  setMat(g); for (size_t b = 0; b < m.b.size(); b++) drawMesh(m.b[b].glow, mul(B, bs.bm[b]));
  if (!bs.dead) { addFlare(bs.p, S_ * (.22f + .35f * bs.chg), D.col, .05f); if (bs.god > 0) addFlare(bs.p, S_ * 1.5f, D.col, .05f); }
  if (!bs.dead && bs.fade > .5f) {   // its sensor: a dark lens in a steel barrel that turns to follow you. The iris narrows while it charges, flickers when it is stunned, opens wide when your missile is close
    static float wide = 0; bool alarm = ms.on && ms.p.dist(bs.p) < 420.f && ms.d.dot((bs.p - ms.p).norm()) > .8f; wide += ((alarm ? 1.f : 0.f) - wide) * .15f;
    buildEyeMesh(); buildLens(); const float r = S_ * .085f; V3 c = bs.p + bs.fwd * (S_ * .40f), look = (camPos - c).norm(); { float k = look.dot(bs.fwd); if (k < .35f) look = (look + bs.fwd * (.75f - k)).norm(); }
    if (bs.stun) look = (look + bs.rgt * (std::sin(S.t * 31.f) * .12f) + bs.up * (std::sin(S.t * 23.f) * .12f)).norm(); V3 rt = look.cross(V3(0, 1, 0)).norm(), up = rt.cross(look); const float flick = bs.stun ? (bsHash((int)(S.t * 18.f)) > .45f ? .25f : 1.f) : 1.f;
    M4 M = mul(mTrans(c.x, c.y, c.z), mul(basisM(rt, up, look), mScale(r, r, r))); Mat hs; hs.vc = true; hs.metal = hs.skin = true; setMat(hs); drawMesh(lensBody, M);
    const float ir = lerpf(bs.chg > .5f ? .30f : .46f, .66f, wide); auto disc = [&](float z, float rad, V3 col, float gain) { Mat d; d.unlit = true; d.vc = true; d.tint = col * gain; setMat(d); drawMesh(lensDisc, mul(M, mul(mTrans(0, 0, z), mScale(rad, rad, 1)))); };
    disc(-.60f, ir, bc * .75f + V3(.12f, .12f, .12f), (.75f + .5f * bs.chg) * flick); disc(-.63f, ir * .52f, V3(.95f, .97f, 1.f), 1.05f * flick);
    Mat gl; gl.vc = true; gl.metal = gl.skin = true; gl.alpha = .22f; gl.blend = true; setMat(gl); drawMesh(lensGlass, M); setMat(a);
  }
}
static void bossShadow(float kx, float kz, Mat& sh) {
  if (!bs.on || !clipVisible(bs.p, BOSSD[bs.id].R * 1.7f)) return; OrbModel& m = OM[bs.id]; if (m.b.empty()) return;
  sh.alpha = .4f * clampf(1.f - (bs.p.y - 6.f) / 300.f, 0.f, 1.f) * clampf(bs.fade, 0.f, 1.f); setMat(sh); M4 SM; SM.m[4] = -kx; SM.m[5] = 0; SM.m[6] = -kz; SM.m[13] = .05f;
  float S_ = bsS(); M4 B = mul(SM, mul(mTrans(bs.p.x, bs.p.y, bs.p.z), mul(basisM(bs.rgt, bs.up, bs.fwd), mScale(S_, S_, S_)))); for (size_t b = 0; b < m.b.size(); b++) drawMesh(m.b[b].body, mul(B, bs.bm[b]));
}
