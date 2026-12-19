// ---- bosses: every campaign sector ends with its own boss (ten different ones, then they return stronger as Mk II, Mk III ...)
// Included from enemy.inc. Local boss frame: x right, y up, nose toward -z, so world = p + rgt*x + up*y - fwd*z.
struct BsSph { V3 c; float r, mul; int sub; };                 // world-space hit sphere: damage multiplier, sub-part index (-1 = the hull itself)
struct BsBeam { V3 a, b; float w, al; uint32_t col; };         // laser, drawn in the particle pass
struct Boss {
  bool on = false, dead = false, stun = false;
  int id = 0, tier = 0, phase = 0, nsub = 0, cnt[3] = {0, 0, 0};
  V3 p, v, fwd = V3(0, 0, -1), rgt = V3(1, 0, 0), up = V3(0, 1, 0), aux;
  float hp = 1, maxHp = 1, t = 0, flashT = 0, bank = 0, deadT = 0, rate = 1, cloak = 1, god = 0, subMax = 1;
  float cd[5] = {0, 0, 0, 0, 0}, st[6] = {0, 0, 0, 0, 0, 0}, sub[6] = {0, 0, 0, 0, 0, 0};
};
static Boss bs; static std::vector<BsBeam> beams;
struct BossDef { const char* name; float hp, R; int pts; uint32_t col; };
static const BossDef BOSSD[10] = {
  {"HORNET", 300, 24, 3000, 0xffc018}, {"BASTION", 380, 38, 4000, 0x2ad0c0}, {"SPECTER", 340, 18, 4500, 0xb060ff}, {"HIVE", 420, 28, 5000, 0x80e030},
  {"PRISM", 440, 20, 5500, 0x40e8ff}, {"JUGGERNAUT", 520, 26, 6500, 0xff4a20}, {"PULSAR", 480, 34, 7000, 0xff40c0}, {"LEVIATHAN", 640, 52, 8000, 0xff9020},
  {"TEMPEST", 560, 28, 9000, 0x60b0ff}, {"OVERLORD", 800, 40, 12000, 0xffd040}};
static bool bossActive() { return bs.on; }
static std::string bossName() { std::string n = BOSSD[bs.id].name; if (bs.tier > 0) n += " MK" + std::to_string(bs.tier + 1); return n; }
static void bossReset() { bs = Boss(); beams.clear(); }
static V3 bsW(float x, float y, float z) { return bs.p + bs.rgt * x + bs.up * y - bs.fwd * z; }

// ---------- hit spheres (world space); the shape depends on the boss and on its animation
static V3 bsSat(int k) {   // Pulsar satellites orbit the core
  float a = bs.t * .9f + k * PI_ / 2; return bsW(std::cos(a) * 34.f, std::sin(a * .7f + k) * 10.f, std::sin(a) * 34.f);
}
static int bossSpheres(BsSph* o) {
  int n = 0;
  auto add = [&](float x, float y, float z, float r, float mul, int sub = -1) { if (sub >= 0 && bs.sub[sub] <= 0) return; o[n++] = {bsW(x, y, z), r, mul, sub}; };
  switch (bs.id) {
    case 0: add(0, .3f, -1, 13, 1.f); add(0, .8f, 15, 7, .7f); break;
    case 1: for (int k = 0; k < 4; k++) add((k & 1) ? 20.f : -20.f, 8, (k & 2) ? 20.f : -20.f, 6.5f, 1.f, k); add(0, 22, 0, 9, 1.f); add(0, -1, 0, 30, .35f); break;
    case 2: add(0, 0, 0, 10, 1.f); add(-11, 0, 3, 5.5f, .8f); add(11, 0, 3, 5.5f, .8f); break;
    case 3: add(0, 0, 0, 24, 1.f); break;
    case 4: add(0, 0, 0, 14, 1.f); break;
    case 5: add(0, 0, -16, 14, .1f); add(0, 0, 0, 15, .5f); add(0, 1, 17, 10, 1.6f); break;
    case 6: { bool any = false; for (int k = 0; k < 4; k++) if (bs.sub[k] > 0) { any = true; o[n++] = {bsSat(k), 7.5f, 1.f, k}; } add(0, 0, 0, 11, any ? .35f : 1.f); break; }
    case 7: add(0, 0, -32, 16, 1.f); add(0, 0, -6, 20, 1.f); add(0, 0, 22, 17, 1.f); break;
    case 8: add(0, 0, 0, 15, 1.f); add(-17, 0, 2, 9, .6f); add(17, 0, 2, 9, .6f); break;
    case 9: add(0, 0, 0, 16, 1.f); add(-17, 17, 0, 9, .4f); add(17, 17, 0, 9, .4f); add(-17, -17, 0, 9, .4f); add(17, -17, 0, 9, .4f); break;
  }
  return n;
}
static V3 bossAimPoint() {   // where the auto-aim looks: the weakest live part
  BsSph w[10]; int n = bossSpheres(w), bi = -1; float bm = -1;
  for (int i = 0; i < n; i++) if (w[i].sub < 0 && w[i].mul > bm) { bm = w[i].mul; bi = i; }
  return bi >= 0 ? w[bi].c : bs.p;
}
static void bossKill();
static bool bossApply(const BsSph& w, float dmg, V3 pos, bool blast) {
  if (bs.dead) return false;
  if (w.sub >= 0) {
    float& h = bs.sub[w.sub]; if (h <= 0) return false; h -= dmg; bs.flashT = .08f; sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 4);
    if (h <= 0) { h = 0; explode(w.c, 2.f); spawnDebris(w.c, 8, 30); S.score += 400; toast(bs.id == 1 ? "Turret destroyed" : "Satellite destroyed", "+400", 1.f); }
    return true;
  }
  float m = w.mul * (bs.stun ? 1.5f : 1.f); if (bs.god > 0) m = 0; if (blast) m = std::max(m, .35f);
  if (m < .02f) { sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 3); addFlare(pos, 3.2f, 0xc8d0d8, .06f); return true; }   // armour pings
  bs.hp -= dmg * m; bs.flashT = .09f; if (!blast) sparkBurst(pos, frand() - .5f, frand(), frand() - .5f, 3);
  if (bs.hp <= 0) bossKill();
  return true;
}
static bool bsSegT(V3 a, V3 b, V3 c, float r, float& t) { V3 d = b - a; float l2 = d.len2(); t = l2 > 1e-8f ? clampf((c - a).dot(d) / l2, 0.f, 1.f) : 0.f; return (a + d * t).dist(c) < r; }
static bool bossHitSeg(V3 p0, V3 p1, float r, float dmg) {   // a player round or missile moving p0 -> p1
  if (!bs.on || bs.dead) return false;
  BsSph w[10]; int n = bossSpheres(w), bi = -1; float bt = 2.f;
  for (int i = 0; i < n; i++) { float t; if (bsSegT(p0, p1, w[i].c, w[i].r + r, t) && t < bt) { bt = t; bi = i; } }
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
  int n = S.level / 5, id = (n - 1) % 10, tier = (n - 1) / 10;   // boss number n: Hornet, Bastion, ... Overlord, then the MK2 round
  float dm = SAVE.diff == 0 ? .85f : SAVE.diff == 2 ? 1.2f : 1.f;
  bossReset(); bs.on = true; bs.id = id; bs.tier = tier; bs.rate = 1.2f + .05f * std::min(n - 1, 9) + .14f * tier;
  bs.maxHp = bs.hp = BOSSD[id].hp * 1.9f * dm * (1.f + .5f * tier);   // "very strong": nearly double the old hull
  if (id == 1) { bs.nsub = 4; bs.subMax = 34; } else if (id == 6) { bs.nsub = 4; bs.subMax = 22; }
  for (int k = 0; k < bs.nsub; k++) bs.sub[k] = bs.subMax * 1.5f * dm * (1.f + .5f * tier);
  static const float alt[10] = {125, 150, 140, 135, 185, 130, 150, 165, 150, 160};
  V3 hd(fwdV.x, 0, fwdV.z); hd = hd.len() > .1f ? hd.norm() : V3(0, 0, -1); V3 c;
  for (int k = 0; k < 8; k++) {
    c = shipPos + rotAxis(hd, V3(0, 1, 0), k * PI_ / 4) * 560.f; c.x = clampf(c.x, -300 * WK, 300 * WK); c.z = clampf(c.z, -330 * WK, 330 * WK);
    if (std::sqrt((c.x - shipPos.x) * (c.x - shipPos.x) + (c.z - shipPos.z) * (c.z - shipPos.z)) > 380.f) break;
  }
  c.y = std::max(alt[id], gH(c.x, c.z) + 80.f); bs.p = c; V3 f = shipPos - c; f.y = 0; bs.fwd = f.len() > 1.f ? f.norm() : V3(0, 0, -1); bs.rgt = bs.fwd.cross(V3(0, 1, 0)).norm(); bs.up = bs.rgt.cross(bs.fwd).norm();
  toast("WARNING", bossName() + " approaching", 3.2f); sBossWarn(); flash(0xff2a1a, .35f);
  return true;
}
static void bossKill() {
  if (bs.dead) return; bs.dead = true; bs.deadT = 0; bs.st[0] = 0; bs.stun = false;
  int pts = BOSSD[bs.id].pts * (1 + bs.tier); S.score += pts; award(pts); S.kills++;
  toast(bossName() + " DESTROYED", "+" + std::to_string(pts), 3.f); flash(0xffffff, .5f);
  for (size_t i = shots.size(); i-- > 0;) if (shots[i].kind != 0) shots.erase(shots.begin() + i);
  for (EMsl& m : emsls) if (m.life > 0) { m.life = 0; explode(m.p, 1.2f); }
  for (Enemy& e : enemies) if (e.alive) killEnemy(e, false);
  beams.clear();
}

// ---------- meshes
struct BsMesh { Mesh a, r, x0, x1; bool ok = false; };
static BsMesh BM[10];
static V3 bsXf(const M4& m, V3 q) { return V3(m.m[0] * q.x + m.m[4] * q.y + m.m[8] * q.z + m.m[12], m.m[1] * q.x + m.m[5] * q.y + m.m[9] * q.z + m.m[13], m.m[2] * q.x + m.m[6] * q.y + m.m[10] * q.z + m.m[14]); }
static void bsEll(std::vector<Vert>& o, V3 c, V3 rad, uint32_t col) {   // ellipsoid
  std::vector<std::pair<float, float>> prof; for (int k = 0; k <= 8; k++) { float a = -PI_ / 2 + k * PI_ / 8; prof.push_back({std::cos(a), std::sin(a)}); }
  std::vector<Vert> t; emitLathe(t, prof, 12, col);
  for (size_t i = 0; i + 2 < t.size(); i += 3) { V3 p[3]; for (int k = 0; k < 3; k++) p[k] = V3(t[i + k].x * rad.x, t[i + k].y * rad.y, t[i + k].z * rad.z) + c; pushTri(o, p[0], p[1], p[2], col); }
}
static void bsSlab(std::vector<Vert>& o, const std::vector<std::pair<float, float>>& P, float y0, float y1, uint32_t col) {   // flat polygon in (x,z), extruded between y0 and y1
  int n = (int)P.size(); float cx = 0, cz = 0; for (auto& q : P) { cx += q.first; cz += q.second; } cx /= n; cz /= n;
  auto tri = [&](V3 a, V3 b, V3 c, V3 hint) { if ((b - a).cross(c - a).dot(hint) < 0) std::swap(b, c); pushTri(o, a, b, c, col); };
  for (int i = 1; i + 1 < n; i++) { tri(V3(P[0].first, y1, P[0].second), V3(P[i].first, y1, P[i].second), V3(P[i + 1].first, y1, P[i + 1].second), V3(0, 1, 0)); tri(V3(P[0].first, y0, P[0].second), V3(P[i].first, y0, P[i].second), V3(P[i + 1].first, y0, P[i + 1].second), V3(0, -1, 0)); }
  for (int i = 0; i < n; i++) {
    int j = (i + 1) % n; V3 a0(P[i].first, y0, P[i].second), b0(P[j].first, y0, P[j].second), b1(P[j].first, y1, P[j].second), a1(P[i].first, y1, P[i].second);
    V3 h((P[i].first + P[j].first) * .5f - cx, 0, (P[i].second + P[j].second) * .5f - cz); tri(a0, b0, b1, h); tri(a0, b1, a1, h);
  }
}
static void bsTor(std::vector<Vert>& o, float R, float rr, int rs, int ts, uint32_t col) {   // ring in the x-y plane
  std::vector<Vert> t; emitTorus(t, R, rr, rs, ts); for (size_t i = 0; i + 2 < t.size(); i += 3) pushTri(o, V3(t[i].x, t[i].y, t[i].z), V3(t[i + 1].x, t[i + 1].y, t[i + 1].z), V3(t[i + 2].x, t[i + 2].y, t[i + 2].z), col);
}
struct BsMB {
  std::vector<Vert> a, r;
  std::vector<Vert>& o(bool acc) { return acc ? r : a; }
  void B(V3 lo, V3 hi, uint32_t c, bool acc = false) { emitCol(o(acc), lo, hi, c); }
  void X(V3 s, const M4& xf, uint32_t c, bool acc = false) { emitBoxXf(o(acc), s.x, s.y, s.z, xf, c); }
  void Y(float r0, float r1, float h, int seg, uint32_t c, const M4& xf, bool acc = false) { emitCyl(o(acc), r0, r1, h, seg, c, true, xf); }
  void E(V3 ctr, V3 rad, uint32_t c, bool acc = false) { bsEll(o(acc), ctr, rad, c); }
  void W(const std::vector<std::pair<float, float>>& P, float y0, float y1, uint32_t c, bool acc = false) { bsSlab(o(acc), P, y0, y1, c); }
  void WM(std::vector<std::pair<float, float>> P, float y0, float y1, uint32_t c, bool acc = false) {   // a wing and its mirror image
    W(P, y0, y1, c, acc); for (auto& q : P) q.first = -q.first; std::reverse(P.begin(), P.end()); W(P, y0, y1, c, acc);
  }
};
static const M4 BS_ALONG_Z = mRotX(PI_ / 2);   // cylinder axis y -> z; the narrow end (r0) points forward (-z)
static void buildBossMesh(int id) {
  BsMesh& m = BM[id]; if (m.ok) return; m.ok = true; BsMB b; std::vector<Vert> x0, x1;
  auto AZ = [&](float x, float y, float z) { return mul(mTrans(x, y, z), BS_ALONG_Z); };
  switch (id) {
    case 0: {   // HORNET: quad-rotor gunship
      const uint32_t DK = 0x33363d, MD = 0x3f434b, YL = 0xffc018, BK = 0x16181c;
      b.B(V3(-3.4f, -2.6f, -9), V3(3.4f, 3.2f, 8), DK); b.B(V3(-2.4f, -2.f, -14), V3(2.4f, 2.2f, -9), YL); b.B(V3(-3.5f, 3.2f, -3), V3(3.5f, 3.7f, 5), YL);
      b.B(V3(-2.f, 2.2f, -9.5f), V3(2.f, 4.f, -4.5f), 0x1a2a38, true);
      b.B(V3(-1.1f, -.2f, 8), V3(1.1f, 1.8f, 26), DK); b.B(V3(-.3f, 1.8f, 21), V3(.3f, 8.f, 26), YL); b.B(V3(-6, .8f, 22), V3(6, 1.2f, 26), DK);
      b.B(V3(-14, -.2f, -3), V3(14, .8f, 4), MD); b.B(V3(-14, .8f, -3), V3(14, 1.1f, -1.4f), YL); b.B(V3(-14, .8f, 2.4f), V3(14, 1.1f, 4), YL);
      b.B(V3(-13, 3, -7), V3(13, 4, -6), DK); b.B(V3(-13, 3, 5), V3(13, 4, 6), DK);
      for (int sx = -1; sx <= 1; sx += 2) {
        b.Y(.95f, .95f, 7, 10, BK, AZ(sx * 10.f, -1.1f, -1)); b.Y(0, .95f, 1.4f, 8, 0xff4020, AZ(sx * 10.f, -1.1f, -5.2f), true);
        b.B(V3(sx * 3.5f - .1f, .4f, -2), V3(sx * 3.5f + .1f, 2.2f, 2), 0xff6a20, true);
        for (int sz = -1; sz <= 1; sz += 2) b.Y(1.f, 1.f, 1.6f, 8, BK, mTrans(sx * 13.f, 3.8f, sz * 6.f));
      }
      b.Y(1.8f, 1.8f, 2.4f, 10, BK, mTrans(0, -3.2f, -8)); b.Y(.45f, .45f, 6, 8, 0x0e1014, AZ(0, -3.2f, -12.5f));
      for (int k = 0; k < 2; k++) { std::vector<Vert>& o = x0; emitCol(o, k ? V3(-.35f, -.08f, -5.5f) : V3(-5.5f, -.08f, -.35f), k ? V3(.35f, .08f, 5.5f) : V3(5.5f, .08f, .35f), 0x15171a); }
      break; }
    case 1: {   // BASTION: flying fortress, four independent turrets
      b.Y(28, 31, 6, 8, 0x4b5560, mTrans(0, 0, 0)); b.Y(6, 26, 14, 8, 0x2f363d, mTrans(0, -10, 0)); b.Y(20, 20, 3, 8, 0x5c6772, mTrans(0, 4.5f, 0));
      b.B(V3(-6, 6, -6), V3(6, 18, 6), 0x3d464f); b.B(V3(-4, 18, -4), V3(4, 23, 4), 0x2ad0c0); b.E(V3(0, 24.5f, 0), V3(6, 6, 6), 0x40ffe8, true);
      for (int k = 0; k < 8; k++) { float a = k * PI_ / 4 + PI_ / 8; b.B(V3(std::sin(a) * 30.5f - 1.2f, -.6f, std::cos(a) * 30.5f - 1.2f), V3(std::sin(a) * 30.5f + 1.2f, .6f, std::cos(a) * 30.5f + 1.2f), 0x40ffe8, true); }
      for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) b.Y(5, 5, 3, 10, 0x2c333a, mTrans(sx * 20.f, 6.5f, sz * 20.f));
      b.Y(4, 4, 1, 10, 0x40a0ff, mTrans(0, -17.5f, 0), true); b.B(V3(-22, -1, -1), V3(22, 1, 1), 0x39424b); b.B(V3(-1, -1, -22), V3(1, 1, 22), 0x39424b);
      emitCyl(x0, 3.6f, 3.6f, 3.2f, 10, 0x5c6772, true, mTrans(0, 1.6f, 0)); emitCol(x0, V3(-2.4f, 2.6f, -3), V3(2.4f, 5, 3), 0x4b5560);
      for (int s = -1; s <= 1; s += 2) emitCyl(x0, .55f, .55f, 8, 8, 0x14161a, true, mul(mTrans(s * 1.1f, 3.8f, -5.5f), BS_ALONG_Z));
      break; }
    case 2: {   // SPECTER: stealth flying wing
      const uint32_t DK = 0x1a1424, MD = 0x2a1f3a, VI = 0x8a5cff;
      b.E(V3(0, 0, 0), V3(4, 2.2f, 13), DK);
      b.WM({{-3, -6}, {-18, 8}, {-17, 11.5f}, {-3, 9}}, -.4f, .5f, MD); b.WM({{-3, -6}, {-18, 8}, {-17.4f, 8.6f}, {-2.6f, -5.4f}}, -.45f, .55f, VI, true);
      for (int s = -1; s <= 1; s += 2) b.X(V3(.3f, 5, 3.2f), mul(mTrans(s * 3.4f, 2.5f, 8), mRotZ(s * .3f)), DK);
      b.E(V3(0, 1.4f, -4), V3(1.3f, 1.f, 3.2f), VI, true); b.E(V3(-2.2f, 0, 12.6f), V3(1.4f, 1.4f, .8f), 0xff70ff, true); b.E(V3(2.2f, 0, 12.6f), V3(1.4f, 1.4f, .8f), 0xff70ff, true);
      b.Y(0, .9f, 5, 6, MD, AZ(0, 0, -14.5f));
      break; }
    case 3: {   // HIVE: drone carrier
      const uint32_t OL = 0x4a5a2e, DK = 0x2c3620, GR = 0xa0ff40;
      b.E(V3(0, 0, 0), V3(22, 13, 28), OL); b.E(V3(0, 8, -4), V3(14, 6, 16), 0x3a4824); b.E(V3(0, -11, 0), V3(9, 3, 12), 0x90ff30, true);
      for (int s = -1; s <= 1; s += 2) for (int k = -1; k <= 1; k++) { b.B(V3(s * 20.5f - 1, -4, k * 14.f - 3), V3(s * 23.f + 1, 2, k * 14.f + 3), DK); b.B(V3(s * 21.f - .6f, -3, k * 14.f - 2), V3(s * 23.6f + .6f, 1, k * 14.f + 2), GR, true); }
      b.Y(0, 2.5f, 14, 8, DK, mTrans(0, 18, -6)); for (int s = -1; s <= 1; s += 2) b.X(V3(3, 3, 16), mul(mTrans(s * 8.f, -4, -26), mRotY(s * .25f)), DK);
      b.E(V3(0, 2, -26), V3(3, 2, 1.4f), 0xffe040, true); bsTor(x0, 27, 1.2f, 6, 24, 0x6a7a40);
      break; }
    case 4: {   // PRISM: crystal sentinel
      b.Y(8.5f, 0, 15, 6, 0x9fe8f0, mTrans(0, 7.5f, 0)); b.Y(0, 8.5f, 15, 6, 0x6cc8d8, mTrans(0, -7.5f, 0)); b.E(V3(0, 0, 0), V3(4.5f, 4.5f, 4.5f), 0xffffff, true);
      b.Y(3.4f, 3.4f, 2.4f, 8, 0x2a3a44, AZ(0, 0, -8)); b.E(V3(0, 0, -10), V3(2.4f, 2.4f, 2.f), 0x80f0ff, true);
      for (int k = 0; k < 3; k++) { float a = k * 2 * PI_ / 3; b.X(V3(.5f, 1.6f, 8), mul(mTrans(std::sin(a) * 10.f, 0, std::cos(a) * 10.f), mRotY(a)), 0x2a3a44); }
      bsTor(x0, 17, .6f, 5, 32, 0xcff8ff);
      break; }
    case 5: {   // JUGGERNAUT: armoured ram
      const uint32_t RD = 0x5a2020, GM = 0x45484f;
      b.B(V3(-10, -5, -11), V3(10, 6, 15), RD); b.B(V3(-8, 6, -8), V3(8, 8, 10), 0x3a3a40); b.B(V3(-12, -7, -17), V3(12, 8, -11), GM);
      for (int s = -1; s <= 1; s += 2) { b.X(V3(8, 14, 4), mul(mTrans(s * 9.f, .5f, -16), mRotY(s * .5f)), 0x3a3d44); b.Y(4, 4, 14, 10, 0x2f3238, AZ(s * 14.f, -1, 9)); b.Y(3.3f, 3.3f, .8f, 10, 0xffa040, AZ(s * 14.f, -1, 16.2f), true);
        b.B(V3(s * 12.f - 2, 5, -6), V3(s * 12.f + 2, 7.4f, 2), 0x2f3238); b.Y(.5f, .5f, 7, 8, 0x15171a, AZ(s * 12.f, 6.2f, -9)); b.B(V3(s * 9.f - 1.5f, -9, -6), V3(s * 9.f + 1.5f, -5, 8), 0x2f3238); }
      b.Y(0, 3.2f, 12, 8, 0x8a8f99, AZ(0, 0, -23)); b.Y(3.4f, 3.4f, .8f, 8, 0xff5a20, AZ(0, 0, -17.5f), true);
      b.B(V3(-6, -2, 15), V3(6, 4, 16.4f), 0xff7a1c, true); b.B(V3(-3.5f, -.5f, 16.4f), V3(3.5f, 2.5f, 16.8f), 0xfff0a0, true); b.B(V3(-10.1f, -5, -2), V3(10.1f, -3, 0), 0xffc018);
      break; }
    case 6: {   // PULSAR: energy core in gimbal rings with four shield satellites
      b.E(V3(0, 0, 0), V3(8, 8, 8), 0xff60d0, true); b.E(V3(0, 0, 0), V3(5.2f, 5.2f, 5.2f), 0xffffff, true);
      for (int k = 0; k < 4; k++) { float a = k * PI_ / 2 + PI_ / 4; b.X(V3(1.6f, 1.6f, 9), mul(mTrans(std::cos(a) * 9.f, std::sin(a) * 9.f, 0), mRotZ(a)), 0x2a2230); }
      bsTor(x0, 15, .9f, 5, 32, 0x8a4a9a);
      bsEll(x1, V3(0, 0, 0), V3(3.6f, 3.6f, 3.6f), 0x2a2230);
      for (int k = 0; k < 4; k++) { float a = k * PI_ / 2; emitCyl(x1, 0, 1.1f, 3.4f, 6, 0xff40c0, true, mul(mTrans(std::cos(a) * 4.6f, std::sin(a) * 4.6f, 0), mRotZ(a - PI_ / 2))); }
      break; }
    case 7: {   // LEVIATHAN: mine-laying mothership
      const uint32_t NV = 0x2a3b55, OR = 0xff9020;
      b.E(V3(0, 0, 0), V3(10, 9, 46), NV); b.E(V3(0, 7, -8), V3(6, 4, 18), 0x364a68); b.E(V3(0, -6, 2), V3(8, 4, 32), 0x1f2c40); b.B(V3(-3, -10.2f, -14), V3(3, -9.6f, 16), 0xffa030, true);
      b.E(V3(0, 5, -34), V3(3, 2, 6), 0xffd070, true);
      b.WM({{-9, -4}, {-44, 18}, {-42, 27}, {-9, 14}}, -1, 1.2f, 0x2f4363); b.WM({{-43, 19}, {-44, 18}, {-42, 27}, {-41.4f, 26.4f}}, -1.05f, 1.25f, OR, true);
      for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 2; k++) { float x = s * (14.f + k * 12.f), z = 8.f + k * 6.f; b.Y(3.2f, 3.2f, 14, 10, 0x1c2638, AZ(x, -2, z)); b.Y(2.6f, 2.6f, .8f, 10, 0xffa040, AZ(x, -2, z + 7.4f), true); }
      b.B(V3(-.5f, 6, 28), V3(.5f, 22, 42), 0x2f4363); b.WM({{-5, 32}, {-22, 44}, {-20, 47}, {-5, 45}}, 0, 1, 0x2f4363);
      b.Y(4, 4, 4, 10, 0x3b4d6e, mTrans(0, 12, -6)); b.Y(.7f, .7f, 9, 8, 0x15171a, AZ(0, 13, -12));
      break; }
    case 8: {   // TEMPEST: manta missile boat
      b.E(V3(0, 0, 0), V3(6, 3.5f, 14), 0xdfe8f5); b.WM({{-3, -10}, {-27, 4}, {-25, 10}, {-3, 8}}, -.5f, .7f, 0xc8d4e6); b.WM({{-3, -10}, {-27, 4}, {-26.4f, 4.7f}, {-2.6f, -9.2f}}, -.55f, .75f, 0x40a0ff, true);
      b.E(V3(-26, 0, 7), V3(1.8f, 1.8f, 1.8f), 0x80c8ff, true); b.E(V3(26, 0, 7), V3(1.8f, 1.8f, 1.8f), 0x80c8ff, true); b.E(V3(0, 2.2f, -6), V3(2.2f, 1.4f, 3.5f), 0x70b8ff, true);
      for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; k++) { float x = s * (9.f + k * 5.f); b.Y(.9f, .9f, 8, 8, 0x2a3446, AZ(x, -1.6f, -2)); b.Y(0, .9f, 1.2f, 8, 0xff6040, AZ(x, -1.6f, -6.4f), true); }
      b.Y(1.2f, 0, 10, 6, 0xc8d4e6, AZ(0, 0, 19));
      break; }
    case 9: {   // OVERLORD: regal war station
      const uint32_t GD = 0xd8a820, DK = 0x2a2a30, MD = 0x3a3a44;
      b.B(V3(-6, -14, -6), V3(6, 14, 6), DK); b.B(V3(-9, -6, -9), V3(9, 6, 9), MD); b.Y(0, 7, 14, 8, MD, mTrans(0, 21, 0)); b.Y(0, 3, 12, 6, GD, mTrans(0, 30, 0)); b.B(V3(-9.4f, -.5f, -9.4f), V3(9.4f, .5f, 9.4f), GD);
      b.E(V3(0, 0, 0), V3(7, 7, 7), 0xffe060, true);
      for (int k = 0; k < 4; k++) { float a = PI_ / 4 + k * PI_ / 2; b.X(V3(3.2f, 30, 7), mul(mRotZ(a), mTrans(0, 20, 0)), DK); b.X(V3(1.2f, 28, 7.4f), mul(mRotZ(a), mTrans(0, 20, 0)), GD, true); }
      for (int k = 0; k < 6; k++) { float a = k * PI_ / 3; b.Y(1.6f, 1.6f, 6, 8, 0x15171a, AZ(std::cos(a) * 6.f, std::sin(a) * 6.f + 0, -9.f)); }
      bsTor(x0, 27, 1.f, 5, 40, 0xffd040);
      break; }
  }
  m.a = makeMesh(b.a); m.r = makeMesh(b.r); m.x0 = makeMesh(x0); m.x1 = makeMesh(x1);
}
static void bossForgetGl() { for (int i = 0; i < 10; i++) BM[i] = BsMesh(); }

// ---------- drawing
struct BsFlame { float x, y, z, s, l; };
static void drawBoss() {
  if (!bs.on || (S.state != 1 && S.state != 2)) return;
  const BossDef& D = BOSSD[bs.id]; if (!clipVisible(bs.p, D.R * 1.7f)) return;
  buildBossMesh(bs.id); BsMesh& m = BM[bs.id];
  M4 B = mul(mTrans(bs.p.x, bs.p.y, bs.p.z), basisM(bs.rgt, bs.up, bs.fwd));
  float fl = std::min(1.f, bs.flashT * 8.f); V3 tint = bs.tier == 0 ? V3(1, 1, 1) : bs.tier == 1 ? V3(1.25f, .85f, .8f) : V3(.85f, .92f, 1.3f);
  Mat a; a.vc = true; a.metal = true; a.tint = tint; a.emis = V3(.7f, .16f, .1f) * fl + (bs.stun ? V3(.35f, .05f, .0f) : V3());
  if (bs.id == 2) { a.blend = true; a.alpha = clampf(bs.cloak, .12f, 1.f); }
  setMat(a); drawMesh(m.a, B);
  Mat r; r.vc = true; r.metal = true; r.emis = rgbV(D.col) * (.32f + fl * .7f + (bs.stun ? 0.f : .06f * std::sin(S.t * 5.f))); if (bs.id == 2) { r.blend = true; r.alpha = clampf(bs.cloak + .2f, .2f, 1.f); } setMat(r); drawMesh(m.r, B);
  Mat g; g.vc = true; g.tint = tint; setMat(g);
  switch (bs.id) {
    case 0: for (int sx = -1; sx <= 1; sx += 2) for (int sz = -1; sz <= 1; sz += 2) drawMesh(m.x0, mul(B, mul(mTrans(sx * 13.f, 4.4f, sz * 6.f), mRotY(S.t * 38.f * (sx * sz)))));
      break;
    case 1: for (int k = 0; k < 4; k++) { if (bs.sub[k] <= 0) continue; V3 mp = bsW((k & 1) ? 20.f : -20.f, 8.f, (k & 2) ? 20.f : -20.f), d = shipPos - mp;
        float lx = d.dot(bs.rgt), lz = -d.dot(bs.fwd); drawMesh(m.x0, mul(B, mul(mTrans((k & 1) ? 20.f : -20.f, 8.f, (k & 2) ? 20.f : -20.f), mRotY(std::atan2(-lx, -lz))))); }
      break;
    case 3: drawMesh(m.x0, mul(B, mul(mRotY(S.t * .5f), mRotX(PI_ / 2)))); break;
    case 4: for (int k = 0; k < 3; k++) drawMesh(m.x0, mul(B, mul(mRotX(k * 1.05f), mul(mRotY(k * .7f), mul(mRotZ(S.t * (.8f + k * .45f) * (k & 1 ? -1.f : 1.f)), mScale(1.f - k * .18f, 1.f - k * .18f, 1.f - k * .18f)))))); break;
    case 6: for (int k = 0; k < 3; k++) drawMesh(m.x0, mul(B, mul(mRotX(k * 1.05f), mul(mRotY(k * .9f), mul(mRotZ(S.t * (.9f + k * .5f) * (k & 1 ? -1.f : 1.f)), mScale(1.f + k * .3f, 1.f + k * .3f, 1.f + k * .3f))))));
      for (int k = 0; k < 4; k++) { if (bs.sub[k] <= 0) continue; V3 q = bsSat(k); drawMesh(m.x1, mul(mTrans(q.x, q.y, q.z), mRotY(S.t * 3 + k))); } break;
    case 9: drawMesh(m.x0, mul(B, mRotZ(S.t * .4f))); break;
  }
  // exhaust flames
  static const BsFlame FL[10][4] = {{}, {{0, -18, 0, 3, 7}}, {{-2.2f, 0, 13, .8f, 4}, {2.2f, 0, 13, .8f, 4}}, {{0, -4, 27, 2.5f, 8}}, {}, {{-14, -1, 16.5f, 2.6f, 6}, {14, -1, 16.5f, 2.6f, 6}}, {},
    {{-14, -2, 16, 2.2f, 6}, {14, -2, 16, 2.2f, 6}, {-26, -2, 22, 2.2f, 6}, {26, -2, 22, 2.2f, 6}}, {{-6, 0, 14, 1.6f, 5}, {6, 0, 14, 1.6f, 5}}, {}};
  if (!bs.dead) for (const BsFlame& f : FL[bs.id]) {
    if (f.s <= 0) continue; float len = f.l * (.85f + .15f * std::sin(S.t * 40 + f.x)); V3 c = rgbV(D.col) * .45f + V3(.55f, .55f, .55f);
    Mat o; o.unlit = true; o.tint = c; o.alpha = .78f; o.blend = true; o.depthWrite = false; setMat(o);
    drawMesh(flameMesh, mul(B, mul(mTrans(f.x, f.y, f.z + 1.2f * len), mul(mRotX(-PI_ / 2), mScale(f.s, len, f.s)))));
  }
}
static void bossShadow(float kx, float kz, Mat& sh) {
  if (!bs.on || BM[bs.id].a.vbo == 0 || !clipVisible(bs.p, BOSSD[bs.id].R * 1.7f)) return;
  sh.alpha = .4f * clampf(1.f - (bs.p.y - 6.f) / 300.f, 0.f, 1.f); setMat(sh); M4 SM; SM.m[4] = -kx; SM.m[5] = 0; SM.m[6] = -kz; SM.m[13] = .05f;
  M4 m = mul(SM, mul(mTrans(bs.p.x, bs.p.y, bs.p.z), basisM(bs.rgt, bs.up, bs.fwd))); drawMesh(BM[bs.id].a, m); drawMesh(BM[bs.id].r, m);
}
