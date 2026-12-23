// ---- bosses: twenty bosses, one at the end of every third campaign stage (chapters.inc), each a rigged 3D model with one big cartoon eye.
// Chapter 1 flies the owner's five orb models (orbdata.inc, made by tools/make_orbs.py); chapters 2-4 fly the generated models of
// bossmodels.inc (tools/make_bosses.py; a model that is not there yet borrows an orb). Included from enemy.inc.
// Every model is cut into rigid pieces ("bones"): rings and axles spin, arms swing and extend, flaps hinge open, pistons slide,
// orbit pieces circle the heart and can be shot off as sub-parts. Behaviour is in bossai.inc, the boss table in bosstab.inc.
// Local boss frame: x right, y up, nose toward -z, so world = p + rgt*x + up*y - fwd*z.
#include "orbdata.inc"
#include "bossmodels.inc"   // assets: generated models of the chapter 2-4 bosses
#include "bosstab.inc"      // bosses: the 20 boss definitions
struct BsSph { V3 c; float r, mul; int sub; };                 // world-space hit sphere: damage multiplier, sub-part index (-1 = the hull itself)
struct BsBeam { V3 a, b; float w, al; uint32_t col; };         // laser, drawn in the particle pass
enum { OB_MAX = 40, BS_SUB = 6, BS_DEC = 3, BS_SPH = 24 };
struct BsDecoy { V3 p, fwd = V3(0, 0, -1); float al = 0, ph = 0; bool on = false; };   // AK_CLONES: a copy that fires weak orbs and pops from one hit
struct Boss {
  bool on = false, dead = false, stun = false;
  int id = 0, tier = 0, phase = 0, nsub = 0, cnt[3] = {0, 0, 0};
  V3 p, v, fwd = V3(0, 0, -1), rgt = V3(1, 0, 0), up = V3(0, 1, 0), aux;
  float hp = 1, maxHp = 1, t = 0, flashT = 0, bank = 0, deadT = 0, rate = 1, god = 0, subMax = 1;
  float cd[5] = {0, 0, 0, 0, 0}, st[6] = {0, 0, 0, 0, 0, 0}, sub[BS_SUB] = {0, 0, 0, 0, 0, 0};
  // abilities, movement and pose
  int act = -1, last = -1, mode = 0, nAb = 2, nMode = 1, lvl = 1;   // act: running ability (0-5 own, 6 shared laser), mode: movement style
  float actT = 0, gap = 3.f, modeT = 0, spd = 1, range = 1, chg = 0, opn = 0, spinK = 0, fade = 1, mvT = 0, mvA = 0, pull = 0; int mvS = 0; V3 mvP;   // mvS/mvP: state and target of the current movement style
  float ang[OB_MAX] = {0}; M4 bm[OB_MAX];                       // per-bone spin angle and pose matrix (model units)
  // campaign scaling (PLAN 2.3): chapter, block, ability strength, laser beams
  int ch = 0, slot = 0, ex = 0, nBeam = 1, lasN = 0, rel = 0;   // rel: the running ability already played its release sound
  float lowY = 70.f, flinch = 0;                                // lowY: lowest height above the ground this frame (terrain huggers go lower)
  int nsat = 0, satB[BS_SUB] = {-1, -1, -1, -1, -1, -1}; float satDT[BS_SUB] = {0, 0, 0, 0, 0, 0};   // AK_SATELLITES: bone of each satellite (-1 = drawn as a ball), time since it fell
  BsDecoy dec[BS_DEC]; int ndec = 0, realHits = 0;              // AK_CLONES
  float mirT = 0; int mirN = 0, mirEvery = 3; float mirSpd = 90;   // AK_MIRROR: time left, cannon rounds caught, how many per reflected orb, its speed
};
static Boss bs; static std::vector<BsBeam> beams;
static bool bossActive() { return bs.on; }
static std::string bossName() { std::string n = BOSSD[bs.id].name; if (bs.tier > 0) n += " MK" + std::to_string(bs.tier + 1); return n; }
static void bossReset() { bs = Boss(); beams.clear(); }
static V3 bsW(float x, float y, float z) { return bs.p + bs.rgt * x + bs.up * y - bs.fwd * z; }
static float bsS() { return BOSSD[bs.id].R * 2.f; }                // model units -> world units
static V3 bsXf(const M4& m, V3 q) { return V3(m.m[0] * q.x + m.m[4] * q.y + m.m[8] * q.z + m.m[12], m.m[1] * q.x + m.m[5] * q.y + m.m[9] * q.z + m.m[13], m.m[2] * q.x + m.m[6] * q.y + m.m[10] * q.z + m.m[14]); }

// ---------- model data (base64 blobs from orbdata.inc / bossmodels.inc) and the bone rig
struct OrbBone { int kind = 0; V3 pivot, axis, ctr, rad, tan; float size = 0; Mesh body, glow; float h = 0; };
struct OrbModel { bool ok = false; std::vector<OrbBone> b; int pod[2] = {-1, -1}; std::vector<int> orbit; int tris = 0; };   // orbit: OK_ORBIT bones, largest first
static OrbModel OM[BOSS_N];   // one per boss id (model id == boss id)
static std::vector<uint8_t> orbDecode(const char* const* parts) {
  static int8_t T[256]; static bool init = false; if (!init) { init = true; for (int i = 0; i < 256; i++) T[i] = -1; const char* A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; for (int i = 0; i < 64; i++) T[(unsigned char)A[i]] = (int8_t)i; }
  std::vector<uint8_t> o; uint32_t acc = 0; int bits = 0;
  for (; *parts; parts++) for (const char* p = *parts; *p; p++) { int v = T[(unsigned char)*p]; if (v < 0) continue; acc = (acc << 6) | (uint32_t)v; bits += 6; if (bits >= 8) { bits -= 8; o.push_back((uint8_t)((acc >> bits) & 255)); } }
  return o;
}
template <class T> static T rdv(const uint8_t*& p) { T v; std::memcpy(&v, p, sizeof(T)); p += sizeof(T); return v; }
static float bsHash(int i) { uint32_t x = (uint32_t)i * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (x & 0xffff) / 65535.f; }
static void buildBossMesh(int id) {
  id = bossClampId(id); OrbModel& m = OM[id]; if (m.ok) return; m.ok = true;
  static const char* const* SRC[ORB_N] = {ORB_B64_0, ORB_B64_1, ORB_B64_2, ORB_B64_3, ORB_B64_4};
  const int mid = BOSSD[id].model; const char* const* src = mid < ORB_MODELS ? SRC[mid] : BOSSM_B64[mid - ORB_MODELS]; if (!src) src = SRC[mid % ORB_N];   // not generated yet: borrow an orb
  std::vector<uint8_t> d = orbDecode(src); if (d.size() < 9) return;
  const uint8_t* p = d.data(); const uint8_t* end = d.data() + d.size(); p += 4; int nV = rdv<uint16_t>(p), nT = rdv<uint16_t>(p), nB = rdv<uint8_t>(p);
  if ((size_t)(end - p) < (size_t)nB * 45 + (size_t)nV * 12 + (size_t)nT * 6) return;   // truncated blob: no model rather than a crash
  std::vector<int> nbody(nB), nglow(nB);
  for (int b = 0; b < nB; b++) {
    OrbBone B; B.kind = rdv<uint8_t>(p); B.pivot = V3(rdv<float>(p), rdv<float>(p), rdv<float>(p)); B.axis = V3(rdv<float>(p), rdv<float>(p), rdv<float>(p)); B.ctr = V3(rdv<float>(p), rdv<float>(p), rdv<float>(p));
    B.size = rdv<float>(p); nbody[b] = rdv<uint16_t>(p); nglow[b] = rdv<uint16_t>(p);
    float r = B.ctr.len(); B.rad = r > .05f ? B.ctr * (1.f / r) : V3(0, 1, 0); V3 t = B.rad.cross(V3(0, 1, 0)); if (t.len() < .3f) t = B.rad.cross(V3(1, 0, 0)); B.tan = t.norm(); B.axis = B.axis.len() > .1f ? B.axis.norm() : V3(0, 1, 0);
    B.h = bsHash(b * 7 + id * 131 + 3); if (b < OB_MAX) m.b.push_back(B);
  }
  std::vector<int16_t> Pv(nV * 3); memcpy(Pv.data(), p, nV * 6); const int16_t* P = Pv.data(); p += nV * 6;   // copied out so the reads are aligned
  const int8_t* N = (const int8_t*)p; p += nV * 3; const uint8_t* C = p; p += nV * 3; std::vector<uint16_t> Iv(nT * 3); memcpy(Iv.data(), p, (size_t)nT * 6); const uint16_t* I = Iv.data();
  auto vert = [&](int i) { Vert v; if (i >= nV) i = 0; v.x = P[i * 3] * (.5f / 32000.f); v.y = P[i * 3 + 1] * (.5f / 32000.f); v.z = P[i * 3 + 2] * (.5f / 32000.f); V3 n(N[i * 3] / 127.f, N[i * 3 + 1] / 127.f, N[i * 3 + 2] / 127.f); n = n.len() > .01f ? n.norm() : V3(0, 1, 0);
    v.nx = n.x; v.ny = n.y; v.nz = n.z; v.u = v.v = 0; auto lift = [](uint8_t c) { float f = c / 255.f; return (uint8_t)(255.f * std::min(1.f, std::pow(f, .8f) * 1.12f)); }; v.r = lift(C[i * 3]); v.g = lift(C[i * 3 + 1]); v.b = lift(C[i * 3 + 2]); v.a = 255; return v; };
  int t0 = 0;
  for (int b = 0; b < nB; b++) {
    std::vector<Vert> vb, vg; for (int k = 0; k < nbody[b] * 3 && t0 * 3 + k < nT * 3; k++) vb.push_back(vert(I[t0 * 3 + k])); t0 += nbody[b];
    for (int k = 0; k < nglow[b] * 3 && t0 * 3 + k < nT * 3; k++) vg.push_back(vert(I[t0 * 3 + k])); t0 += nglow[b];
    if (b < OB_MAX) { m.b[b].body = makeMesh(vb); m.b[b].glow = makeMesh(vg); m.tris += (int)(vb.size() + vg.size()) / 3; }
  }
  nB = (int)m.b.size();
  for (int s = 0; s < 2; s++) { float bs_ = 0; int bi = -1; for (int b = 0; b < nB; b++) { const OrbBone& B = m.b[b]; if (B.kind != OK_ARM || B.ctr.len() < .22f || B.size < .1f || (s == 1 && b == m.pod[0])) continue; if (B.size > bs_) { bs_ = B.size; bi = b; } } m.pod[s] = bi; }
  for (int b = 0; b < nB; b++) if (m.b[b].kind == OK_ORBIT) m.orbit.push_back(b);
  std::sort(m.orbit.begin(), m.orbit.end(), [&](int a, int c) { return m.b[a].size > m.b[c].size; });
}
static void bossForgetGl() { for (int i = 0; i < BOSS_N; i++) OM[i] = OrbModel(); }
static void bossPrefetch(int id) { buildBossMesh(id); }   // campaign may call this during the stage before a boss stage so the arrival does not hitch

// rotation by angle a about a unit axis ax, around the point p
static M4 mPivotRot(V3 ax, float a, V3 p) {
  float c = std::cos(a), s = std::sin(a), t = 1.f - c, x = ax.x, y = ax.y, z = ax.z; M4 r;
  r.m[0] = t * x * x + c; r.m[1] = t * x * y + s * z; r.m[2] = t * x * z - s * y; r.m[4] = t * x * y - s * z; r.m[5] = t * y * y + c; r.m[6] = t * y * z + s * x; r.m[8] = t * x * z + s * y; r.m[9] = t * y * z - s * x; r.m[10] = t * z * z + c;
  r.m[12] = p.x - (r.m[0] * p.x + r.m[4] * p.y + r.m[8] * p.z); r.m[13] = p.y - (r.m[1] * p.x + r.m[5] * p.y + r.m[9] * p.z); r.m[14] = p.z - (r.m[2] * p.x + r.m[6] * p.y + r.m[10] * p.z);
  return r;
}
// every bone gets its matrix: idle breathing, ring spin, and the poses the abilities ask for (chg = charge, opn = open, spin);
// ang[] carries the spin angles from frame to frame (a preview passes zeros and dt = t)
struct BsPoseIn { int id; float t, chg, opn, spin, dead; };
static void bsPoseBones(const BsPoseIn& P, float* ang, float dt, M4* out) {
  OrbModel& m = OM[P.id]; int nb = (int)m.b.size(); const BossModelMeta& M = bossMeta(P.id); const bool serpent = M.len > 1.05f; const float hl = std::max(.2f, .5f * M.len);
  for (int b = 0; b < nb; b++) {
    const OrbBone& B = m.b[b]; float h = B.h, f1 = .7f + h * 1.5f, ph = h * 6.28f;
    if (B.kind == OK_RING || B.kind == OK_AXLE) {
      float sp = (.35f + .95f * bsHash(b + 17 + P.id * 31)) * ((b & 1) ? -1.f : 1.f) * (B.kind == OK_AXLE ? .7f : 1.f) * (1.f + 3.2f * P.chg + 4.f * P.spin + P.dead * 3.f); ang[b] += sp * dt;
      out[b] = mPivotRot(B.axis, ang[b], B.pivot);
    } else if (B.kind == OK_ARM && serpent) {   // long bodies: a wave runs from the head to the tail
      float w = clampf((B.ctr.z + hl * .2f) / hl, 0.f, 1.f), s = std::sin(P.t * 2.4f - B.ctr.z * 5.f) * (1.f + .8f * P.spin), x = .07f * w * s + P.dead * P.dead * .03f * w;
      out[b] = mul(mTrans(x, .02f * w * std::sin(P.t * 1.7f - B.ctr.z * 4.f), 0), mPivotRot(V3(0, 1, 0), -.35f * w * std::cos(P.t * 2.4f - B.ctr.z * 5.f), B.ctr));
    } else if (B.kind == OK_ARM) {
      float e = .012f * std::sin(P.t * f1 + ph) + P.opn * .07f * (.6f + .4f * h) - P.chg * .03f + P.dead * P.dead * .05f, sw = .10f * std::sin(P.t * f1 * .8f + ph * 1.7f) * (1.f + 1.5f * P.opn) + (P.spin + P.dead) * .4f * std::sin(P.t * 6.f + ph);
      out[b] = mul(mTrans(B.rad.x * e, B.rad.y * e, B.rad.z * e), mPivotRot(B.tan, sw, B.ctr));
    } else if (B.kind == OK_FLAP) {   // wings, jaws and claws beat slowly and open wide before an attack
      float a = (.09f + .06f * h) * std::sin(P.t * (1.1f + .5f * h) + ph) + P.opn * .55f + P.chg * .12f - P.dead * .3f;
      out[b] = mPivotRot(B.axis, a, B.pivot);
    } else if (B.kind == OK_PISTON) {   // towers, rods and spikes slide out while it charges
      float e = .012f * std::sin(P.t * f1 * 1.6f + ph) + P.chg * .09f + P.spin * .02f + P.dead * .05f;
      out[b] = mTrans(B.axis.x * e, B.axis.y * e, B.axis.z * e);
    } else if (B.kind == OK_ORBIT) {   // satellites circle the heart
      float sp = (.45f + .5f * h) * (1.f + 2.f * P.chg + 3.f * P.spin + 2.f * P.dead); ang[b] += sp * dt; float bob = .01f * std::sin(P.t * f1 + ph);
      out[b] = mul(mTrans(B.axis.x * bob, B.axis.y * bob, B.axis.z * bob), mPivotRot(B.axis, ang[b], B.pivot));
    } else out[b] = M4();
  }
}
static void bossPose(float dt) { buildBossMesh(bs.id); bsPoseBones({bs.id, bs.t, bs.chg, bs.opn, bs.spinK, bs.dead ? bs.deadT : 0.f}, bs.ang, dt, bs.bm); }

// ---------- sub-parts (satellites), decoys
static V3 bsBoneW(int b, V3 local) { OrbModel& m = OM[bs.id]; if (b < 0 || b >= (int)m.b.size()) return bs.p; V3 q = bsXf(bs.bm[b], local) * bsS(); return bsW(q.x, q.y, q.z); }
static V3 bsPod(int i) { OrbModel& m = OM[bs.id]; int b = m.pod[i & 1]; return b >= 0 ? bsBoneW(b, m.b[b].ctr) : bs.p; }
static bool bsHasPod(int i) { return OM[bs.id].pod[i & 1] >= 0; }
static bool bsSatLive(int i) { return bs.nsub > 0 && i < bs.nsat && bs.sub[i] > 0; }
static bool bsSatsUp() { for (int i = 0; i < bs.nsat; i++) if (bsSatLive(i)) return true; return false; }
static V3 bsSatP(int i) {   // a satellite bone, or a ball circling the heart when the model has too few orbit pieces
  if (bs.satB[i] >= 0) return bsBoneW(bs.satB[i], OM[bs.id].b[bs.satB[i]].ctr);
  float a = bs.t * .8f + i * 6.2832f / std::max(1, bs.nsat), S = bsS(); return bs.p + (bs.rgt * std::cos(a) - bs.fwd * std::sin(a)) * (S * .62f) + bs.up * (S * .1f * std::sin(bs.t * 1.3f + i));
}
static float bsSatR(int i) { return bs.satB[i] >= 0 ? bsS() * std::max(.07f, OM[bs.id].b[bs.satB[i]].size * .9f) : bsS() * .1f; }
static bool bsBoneHidden(int b) { for (int i = 0; i < bs.nsat; i++) if (bs.satB[i] == b && bs.nsub > 0 && bs.sub[i] <= 0) return true; return false; }
static void bsSatBreak(int i) {
  V3 q = bsSatP(i); const uint32_t bc = BOSSD[bs.id].col; explode(q, 1.6f); vfxBurst(q, bsSatR(i) * 3.f, bc); sBoom(1.4f); bs.satDT[i] = 0; flash(bc, .1f);
  bool any = bsSatsUp(); if (!any) toast(BOSSD[bs.id].name, "Its shield is down", 1.6f);
}
static void bsDecoyPop(int i) { BsDecoy& d = bs.dec[i]; if (!d.on) return; d.on = false; vfxGhost(d.p, bsS() * .5f, BOSSD[bs.id].col, -1.f); addFlare(d.p, bsS() * .6f, BOSSD[bs.id].col, .2f); sAbility(AK_CLONES, 1); bs.ndec = 0; for (const BsDecoy& o : bs.dec) bs.ndec += o.on; }
static void bsDecoysClear() { for (int i = 0; i < BS_DEC; i++) bsDecoyPop(i); bs.ndec = 0; }

// ---------- hit spheres (world space), listed by priority: a shot that passes near the heart counts as a heart hit, farther out it only scratches the armour
static int bossSpheres(BsSph* o) {
  buildBossMesh(bs.id); int n = 0; float S = bsS(); const BossModelMeta& M = bossMeta(bs.id);
  o[n++] = {bs.p, S * M.hitCore, 1.8f, -1};
  o[n++] = {bs.p, S * M.hitMid, 1.f, -1};
  for (int i = 0; i < bs.nsat && n < BS_SPH - 6; i++) if (bsSatLive(i)) o[n++] = {bsSatP(i), bsSatR(i), 1.f, i};
  for (int i = 0; i < 2; i++) if (bsHasPod(i)) o[n++] = {bsPod(i), S * OM[bs.id].b[OM[bs.id].pod[i]].size * .8f, .55f, -1};
  if (M.len > 1.05f) { float hl = .5f * M.len, step = std::max(.06f, M.hitMid * 1.5f); for (float z = M.hitOut * .7f; z < hl - M.hitMid * .3f && n < BS_SPH - 1; z += step) { o[n++] = {bsW(0, 0, z), S * M.hitMid * .9f, .55f, -1}; if (z < hl * .45f && n < BS_SPH - 1) o[n++] = {bsW(0, 0, -z), S * M.hitMid * .9f, .55f, -1}; } }
  o[n++] = {bs.p, S * M.hitOut, .3f, -1};
  return n;
}
static V3 bossAimPoint() { return bs.p; }   // auto-aim looks at the heart
static void bossKill();
static bool bossApply(const BsSph& w, float dmg, V3 pos, bool blast) {
  if (bs.dead) return false;
  if (w.sub >= 0) {   // a satellite takes the hit itself
    int i = w.sub; if (!bsSatLive(i)) return false; bs.sub[i] -= dmg; bs.flashT = .06f; sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 3); if (bs.sub[i] <= 0) { bs.sub[i] = 0; bsSatBreak(i); } return true;
  }
  float m = w.mul * (bs.stun ? 1.5f : 1.f); if (bs.god > 0) m = 0; if (blast) m = std::max(m, .35f);
  if (m > 0 && bsSatsUp()) m *= .35f;   // living satellites shield the core
  if (m < .02f) { sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 3); addFlare(pos, 3.2f, 0xc8d0d8, .06f); return true; }   // shield / armour pings
  bs.hp -= dmg * m; bs.flashT = .09f; if (!blast) sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 3);
  if (bs.ndec > 0 && !blast) { bs.realHits++; bs.flinch = .35f; }   // the real one flinches when it is hit among its copies
  if (bs.hp <= 0) bossKill();
  return true;
}
static bool bsSegT(V3 a, V3 b, V3 c, float r, float& t) { V3 d = b - a; float l2 = d.len2(); t = l2 > 1e-8f ? clampf((c - a).dot(d) / l2, 0.f, 1.f) : 0.f; return (a + d * t).dist(c) < r; }
// what hit us: the steered missile passes a point (p0 == p1, 14 damage), the zap a long 3 m wide segment, cannon rounds short thin segments
static bool bsIsCannon(V3 p0, V3 p1, float r, float dmg) { return p0.dist(p1) > 1e-3f && r < 2.9f && dmg < 6.f; }
static bool bossHitSeg(V3 p0, V3 p1, float r, float dmg) {   // a player round or missile moving p0 -> p1
  if (!bs.on || bs.dead) return false;
  float t; const float S = bsS();
  for (int i = 0; i < BS_DEC; i++) if (bs.dec[i].on && bsSegT(p0, p1, bs.dec[i].p, S * .32f + r, t)) { bsDecoyPop(i); return true; }   // a copy pops from one hit
  if (bs.mirT > 0 && bsIsCannon(p0, p1, r, dmg) && bsSegT(p0, p1, bs.p, S * .62f + r, t)) {   // the mirror bubble catches cannon rounds and sends some back
    V3 q = p0 + (p1 - p0) * t; bs.mirN++; addFlare(q, 4.f, BOSSD[bs.id].col, .08f);
    if (bs.mirN % std::max(1, bs.mirEvery) == 0) { bsFire(q, (shipPos - q).norm(), bs.mirSpd, 3, .5f, 2.6f, BOSSD[bs.id].col, 5.f); sAbility(AK_MIRROR, 1); }
    return true;
  }
  BsSph w[BS_SPH]; int n = bossSpheres(w), bi = -1;
  for (int i = 0; i < n && bi < 0; i++) if (bsSegT(p0, p1, w[i].c, w[i].r + r, t)) bi = i;   // the list is in priority order: heart first, armour last
  if (bi < 0) return false;
  bossApply(w[bi], dmg, p1, false); return true;
}
static void bossBlast(V3 p, float r, float dmg) {   // explosions hurt the nearest part once
  if (!bs.on || bs.dead) return;
  for (int i = 0; i < BS_DEC; i++) if (bs.dec[i].on && bs.dec[i].p.dist(p) < r + bsS() * .32f) bsDecoyPop(i);
  BsSph w[BS_SPH]; int n = bossSpheres(w), bi = -1; float bd = 1e9f;
  for (int i = 0; i < n; i++) { float d = w[i].c.dist(p) - w[i].r; if (d < r && d < bd) { bd = d; bi = i; } }
  if (bi >= 0) bossApply(w[bi], dmg * (1.f - .5f * clampf(bd / r, 0.f, 1.f)), w[bi].c, true);
}

// ---------- spawning and defeat
static bool bossBegin() {   // the stage's escort is down on a boss stage: the boss arrives
  if (S.mode != MD_CAMPAIGN || bs.on || !bossStage(S.level)) return false;
  int id = campBoss(S.level), tier = (S.level - 1) / CAMP_STAGES, L = (int)std::lround(campEff(S.level)), c = campCh(S.level), s = campSlot(S.level);   // MK2 only past stage 60
  float dm = SAVE.diff == 0 ? .85f : SAVE.diff == 2 ? 1.2f : 1.f;
  bossReset(); bs.on = true; bs.id = id; bs.tier = tier; bs.lvl = L; bs.ch = c; bs.slot = s;
  bs.ex = tier > 0 ? std::min(3, (L - 1) / 8) : std::min(3, c + (s >= 3));        // ability strength: grows by chapter, a step more for each chapter's last two
  bs.rate = std::min(2.2f, 1.1f + .12f * c + .03f * s + .1f * tier);            // how fast abilities follow each other
  bs.spd = std::min(2.2f, 1.f + .12f * c + .04f * s + .15f * tier) * (SAVE.diff == 2 ? 1.1f : 1.f);   // movement speed
  bs.range = clampf(.7f + .12f * c + .03f * s + .08f * tier, .7f, 1.35f);       // how far it roams
  bs.maxHp = bs.hp = BOSSD[id].hp * 1.9f * dm * (1.f + .5f * tier);
  bs.nAb = id == B_OMEGA ? 6 : std::min(6, 2 + c + (s >= 3) + tier); bs.nMode = id == B_OMEGA ? 3 : std::min(3, 1 + c + (s == 4) + tier);   // unlocked at the start, +1 ability per phase
  bs.nBeam = std::min(3, (c == 0 ? 1 : c < 3 ? 2 : 3) + tier);                  // laser beams, +1 in the last phase
  bs.gap = 3.5f; bs.modeT = 8.f; bs.mvT = 0;
  V3 hd(fwdV.x, 0, fwdV.z); hd = hd.len() > .1f ? hd.norm() : V3(0, 0, -1); V3 cp;
  for (int k = 0; k < 8; k++) {
    cp = shipPos + rotAxis(hd, V3(0, 1, 0), k * PI_ / 4) * 560.f; cp.x = clampf(cp.x, -300 * WK, 300 * WK); cp.z = clampf(cp.z, -330 * WK, 330 * WK);
    if (std::sqrt((cp.x - shipPos.x) * (cp.x - shipPos.x) + (cp.z - shipPos.z) * (cp.z - shipPos.z)) > 380.f) break;
  }
  cp.y = std::max(170.f, gH(cp.x, cp.z) + 90.f); bs.p = cp; V3 f = shipPos - cp; f.y = 0; bs.fwd = f.len() > 1.f ? f.norm() : V3(0, 0, -1); bs.rgt = bs.fwd.cross(V3(0, 1, 0)).norm(); bs.up = bs.rgt.cross(bs.fwd).norm();
  buildBossMesh(id); bossPose(0.f);
  toast("WARNING", bossName() + " - " + BOSSD[id].title, 3.2f); sBossIntro(id); camCue(CC_BOSS_INTRO, bs.p, 1.6f); flash(BOSSD[id].col, .3f);
  return true;
}
static void bossKill() {
  if (bs.dead) return; bs.dead = true; bs.deadT = 0; bs.st[0] = 0; bs.stun = false; bs.act = -1; bs.fade = 1; bs.mirT = 0; bsDecoysClear();
  int pts = BOSSD[bs.id].pts * (1 + bs.tier); S.score += pts; award(pts); S.kills++;
  toast(bossName() + " DEFEATED", "+" + std::to_string(pts), 3.f); flash(0xffffff, .5f); sBossDown(bs.id); camCue(bs.id == B_OMEGA ? CC_FINALE : CC_BOSS_DOWN, bs.p, bs.id == B_OMEGA ? 3.f : 2.f);
  for (size_t i = shots.size(); i-- > 0;) if (shots[i].kind != 0) shots.erase(shots.begin() + i);
  for (EMsl& m : emsls) if (m.life > 0) { m.life = 0; explode(m.p, 1.2f); }
  for (Enemy& e : enemies) if (e.alive) killEnemy(e, false);
  beams.clear();
}

// ---------- drawing
// the cartoon eye, in model units (E maps the model to the world): white, pupil looking at lookM (model space), two brows in the boss's style
static void bsDrawEye(int id, const M4& E, float chg, float t, bool stun, float shock, V3 lookM, float alpha) {
  const BossModelMeta& M = bossMeta(id); const int st = BOSSD[id].eyeStyle; uint32_t col = BOSSD[id].col; V3 bc = rgbV(col);
  buildEyeMesh(); float r = (M.eyeR * (1.f + .54f * shock)) * (st == EYE_WIDE ? 1.1f : 1.f);
  float lid = st == EYE_SLY ? .62f : st == EYE_BROW ? .8f : 1.f, sq = chg > .5f ? .45f * (st == EYE_SLY ? .8f : 1.f) : (std::fmod(t, 4.f) < .12f ? .15f : lid);
  V3 c(0, M.eyeU, -(M.eyeF + .12f * shock * M.eyeR / .13f));
  auto mat = [&](Mat& m) { if (alpha < .999f) { m.blend = true; m.alpha = alpha; } setMat(m); };
  Mat w; w.vc = true; w.unlit = true; w.tint = V3(.97f, .96f, .92f); mat(w); drawMesh(eyeMesh, mul(E, mul(mTrans(c.x, c.y, c.z), mScale(r, r * sq, r))));
  if (sq > .3f) { V3 look = lookM; if (stun) { float a = t * 10.f; look = (look + V3(std::cos(a) * .6f, std::sin(a) * .6f, 0)).norm(); }
    float pr = r * (.42f - .27f * shock) * (st == EYE_SLY ? .9f : 1.f); V3 pc = c + look * (r * .8f);
    Mat k; k.vc = true; k.tint = V3(.04f, .03f, .06f) * .65f + bc * .17f; mat(k); drawMesh(eyeMesh, mul(E, mul(mTrans(pc.x, pc.y, pc.z), mScale(pr, pr, pr)))); }
  float tilt = stun ? .5f * std::sin(t * 8.f) : 0.f, lift = st == EYE_WIDE ? 1.35f : st == EYE_BROW ? .92f : st == EYE_SLY ? 1.f : 1.1f, thick = st == EYE_BROW ? .36f : st == EYE_WIDE ? .2f : .24f;
  V3 brc = c + V3(0, r * (lift + .6f * shock), 0); Mat br; br.tint = V3(.08f, .06f, .1f); mat(br);
  for (int sd = -1; sd <= 1; sd += 2) {
    float a = sd * (.38f * (1.f - shock) - .4f * shock) + tilt;
    if (st == EYE_SLY) a = sd < 0 ? .5f * (1.f - shock) + tilt : -.08f + tilt; else if (st == EYE_BROW) a = sd * .24f * (1.f - shock) + tilt; else if (st == EYE_WIDE) a = sd * (.12f - .3f * shock) + tilt;
    V3 bp = brc + V3(sd * r * .55f, st == EYE_SLY && sd > 0 ? r * .2f : 0.f, 0);
    drawMesh(cubeMesh, mul(E, mul(mTrans(bp.x, bp.y, bp.z), mul(mRotZ(a), mScale(r * (st == EYE_BROW ? 1.2f : 1.05f), r * thick, r * .3f)))));
  }
}
static void bsDrawModel(const M4& B, const OrbModel& m, const M4* bm, V3 tint, V3 emis, V3 gemis, float alpha, bool hideDead) {   // body pass then glow pass
  Mat a; a.vc = true; a.metal = true; a.tint = tint; a.emis = emis; if (alpha < .999f) { a.blend = true; a.alpha = clampf(alpha, .08f, 1.f); }
  setMat(a); for (size_t b = 0; b < m.b.size(); b++) if (!hideDead || !bsBoneHidden((int)b)) drawMesh(m.b[b].body, mul(B, bm[b]));
  Mat g; g.vc = true; g.metal = true; g.tint = tint; g.emis = gemis; if (alpha < .999f) { g.blend = true; g.alpha = clampf(alpha + .1f, .1f, 1.f); }
  setMat(g); for (size_t b = 0; b < m.b.size(); b++) if (!hideDead || !bsBoneHidden((int)b)) drawMesh(m.b[b].glow, mul(B, bm[b]));
}
static float bsShock = 0;   // the eye bulges in horror at your missile
static void drawBoss() {
  if (!bs.on || (S.state != 1 && S.state != 2)) return;
  const BossDef& D = BOSSD[bs.id]; buildBossMesh(bs.id); OrbModel& m = OM[bs.id]; float S_ = bsS(); const V3 bc = rgbV(D.col);
  const bool ghost = (D.fl & BF_GHOST) != 0; const float fl = std::min(1.f, bs.flashT * 8.f); V3 tint = bs.tier == 0 ? V3(1, 1, 1) : bs.tier == 1 ? V3(1.2f, .9f, .85f) : V3(.9f, .95f, 1.2f);
  bool scared = ms.on && ms.p.dist(bs.p) < 420.f && ms.d.dot((bs.p - ms.p).norm()) > .8f; bsShock += ((scared ? 1.f : 0.f) - bsShock) * .15f;
  if (clipVisible(bs.p, D.R * 1.7f * std::max(1.f, bossMeta(bs.id).len))) {
    float pulse = 1.f + .015f * std::sin(bs.t * 2.4f) + .03f * bs.chg; V3 fp = bs.p + (bs.rgt * std::sin(bs.t * 61.f) + bs.up * std::cos(bs.t * 47.f)) * (bs.flinch * S_ * .05f);
    M4 B = mul(mTrans(fp.x, fp.y, fp.z), mul(basisM(bs.rgt, bs.up, bs.fwd), mScale(S_ * pulse, S_ * pulse, S_ * pulse)));
    V3 emis = V3(.7f, .16f, .1f) * fl + bc * (.06f * bs.chg) + (bs.stun ? V3(.35f, .05f, .0f) : V3()) + (bs.god > 0 ? bc * .25f : V3());
    V3 gem = bc * (.42f + bs.chg * .7f + fl * .6f + (bs.dead ? .4f : 0.f) + .08f * std::sin(S.t * 5.f));
    float al = ghost ? std::min(bs.fade, .74f) : bs.fade;
    bsDrawModel(B, m, bs.bm, tint, emis, gem, al, true);
    if (bs.nsub > 0) {   // satellites without a bone of their own: glowing balls
      buildEyeMesh(); Mat sm; sm.vc = true; sm.metal = true; sm.tint = rgbV(D.col2) * 1.2f; sm.emis = bc * (.5f + .3f * std::sin(bs.t * 4.f)); setMat(sm);
      for (int i = 0; i < bs.nsat; i++) if (bs.satB[i] < 0 && bsSatLive(i)) { V3 q = bsSatP(i); float r = bsSatR(i); drawMesh(eyeMesh, mul(mTrans(q.x, q.y, q.z), mScale(r, r, r))); }
    }
    if (!bs.dead) { addFlare(bs.p, S_ * (.22f + .35f * bs.chg), D.col, .05f); if (bs.god > 0) addFlare(bs.p, S_ * 1.5f, D.col, .05f); }
    if (!bs.dead && bs.fade > .5f) { V3 d = camPos - bs.p; V3 lm = V3(d.dot(bs.rgt), d.dot(bs.up), -d.dot(bs.fwd)); lm = lm.len() > 1e-3f ? lm.norm() : V3(0, 0, -1);
      bsDrawEye(bs.id, B, bs.chg, bs.t, bs.stun, bsShock, lm, ghost ? .85f : 1.f); }
  }
  for (const BsDecoy& dc : bs.dec) {   // AK_CLONES: paler copies, no shadow
    if (!dc.on || dc.al < .02f || !clipVisible(dc.p, D.R * 1.7f)) continue;
    V3 f = dc.fwd, r = f.cross(V3(0, 1, 0)); if (r.len() < 1e-3f) r = V3(1, 0, 0); r = r.norm(); V3 u = r.cross(f).norm();
    M4 B = mul(mTrans(dc.p.x, dc.p.y, dc.p.z), mul(basisM(r, u, f), mScale(S_, S_, S_)));
    bsDrawModel(B, m, bs.bm, V3(1.15f, 1.15f, 1.2f), bc * .12f, bc * .55f, .72f * dc.al, true);
    V3 d = camPos - dc.p; V3 lm = V3(d.dot(r), d.dot(u), -d.dot(f)); lm = lm.len() > 1e-3f ? lm.norm() : V3(0, 0, -1);
    if (dc.al > .5f) bsDrawEye(bs.id, B, bs.chg, bs.t + dc.ph, false, 0.f, lm, .8f * dc.al);
  }
}
static void bossShadow(float kx, float kz, Mat& sh) {
  if (!bs.on || !clipVisible(bs.p, BOSSD[bs.id].R * 1.7f)) return; OrbModel& m = OM[bs.id]; if (m.b.empty()) return;
  sh.alpha = .4f * clampf(1.f - (bs.p.y - 6.f) / 300.f, 0.f, 1.f) * clampf(bs.fade, 0.f, 1.f) * ((BOSSD[bs.id].fl & BF_GHOST) ? .5f : 1.f); setMat(sh); M4 SM; SM.m[4] = -kx; SM.m[5] = 0; SM.m[6] = -kz; SM.m[13] = .05f;
  float S_ = bsS(); M4 B = mul(SM, mul(mTrans(bs.p.x, bs.p.y, bs.p.z), mul(basisM(bs.rgt, bs.up, bs.fwd), mScale(S_, S_, S_)))); for (size_t b = 0; b < m.b.size(); b++) if (!bsBoneHidden((int)b)) drawMesh(m.b[b].body, mul(B, bs.bm[b]));
}
// the boss at rest (idle breathing, rings turning with t), body, glow and eye, with the caller's GL state; never touches the live boss
static void bossDrawPreview(int id, const M4& world, float t) {
  id = bossClampId(id); buildBossMesh(id); OrbModel& m = OM[id]; if (m.b.empty()) return;
  float ang[OB_MAX] = {0}; M4 bm[OB_MAX]; bsPoseBones({id, t, 0, 0, 0, 0}, ang, t, bm);
  V3 bc = rgbV(bossColOf(id));
  Mat a; a.vc = true; a.metal = true; setMat(a); for (size_t b = 0; b < m.b.size(); b++) drawMesh(m.b[b].body, mul(world, bm[b]));
  Mat g; g.vc = true; g.metal = true; g.emis = bc * (.45f + .06f * std::sin(t * 2.f)); setMat(g); for (size_t b = 0; b < m.b.size(); b++) drawMesh(m.b[b].glow, mul(world, bm[b]));
  bsDrawEye(id, world, 0.f, t + 1.f, false, 0.f, V3(0, -.05f, -1).norm(), 1.f);
}
