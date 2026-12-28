// ---- drive.inc: the plane on the ground. One button folds it into its own vehicle (vehicles.inc) near dry land; the vehicle drives, slides and jumps; in the air,
// high enough, the same button makes it a plane again. Drawing and the folding itself: vehdraw.inc. Included from play.inc before updatePlay.
//   dr.st: DV_PLANE flying, DV_IN folding into the vehicle, DV_ON driving, DV_OUT unfolding (the plane already flies, only the picture is still changing)
enum { DV_PLANE, DV_IN, DV_ON, DV_OUT };
static const float DV_TIN = 1.8f, DV_TOUT = 1.5f, DV_MAXH = 30.f, DV_FLYH = 7.f, DV_G = 20.f;   // seconds each way; how low the plane must be; how high the vehicle must be; gravity
struct VSpec { const char* name; const char* hint; float vmax, acc, mu, steer, mass, noise, rpm; bool awd; };   // vmax m/s, mass: against tanks and trees, noise: how far it is heard, rpm: engine pitch
static const VSpec VSP[RK_N] = {{"RALLY CAR", "Fast and loose on gravel", 68, 18, 1.02f, .60f, 1.f, 1.f, 62, true}, {"ARMOURED TRUCK", "Slow, heavy, rams tanks", 48, 13, .98f, .52f, 4.f, 1.25f, 38, true},
  {"MOUNTAIN BIKE", "Light: jumps and flips", 64, 19, 1.12f, .66f, .4f, .95f, 88, false}, {"SHADOW BIKE", "Fastest and hardest to spot", 84, 22, 1.18f, .60f, .5f, .6f, 120, false}, {"GIANT 4X4", "Climbs anything", 57, 17, 1.06f, .55f, 3.f, 1.15f, 44, true}};
struct VSus { float wp, zp, wr, zr, kp, kr, tr; };   // the springs: how fast (rad/s) and how damped the body pitches and rolls on them, how far it dives / leans per m/s2, wheel travel in model units
static const VSus VSU[RK_N] = {{10.f, .30f, 9.5f, .28f, .0040f, .0048f, .16f}, {7.6f, .30f, 7.f, .28f, .0034f, .0050f, .17f}, {10.f, .36f, 9.f, .80f, .0036f, 0, .12f}, {12.f, .50f, 10.f, .85f, .0026f, 0, .08f}, {6.8f, .22f, 6.2f, .21f, .0046f, .0062f, .22f}};
struct Drive {
  int st = DV_PLANE, kind = 0; float t = 0; float s = 1.75f, cz = 1, wf = 2, wr = 2, tx = 1, len = 4, H = 2, rF = .7f, rR = .7f, tw = .2f, y0b = -3, y1b = 3, hw = 1, lift = 0;   // sizes in world metres; cz: height of shipPos over the ground; rF, rR, tw: tyre radius and half width; y0b .. y1b, hw: the outline of the body; lift: how far the land holds the body up beyond its springs
  V3 p, hv, f = V3(0, 0, -1), r = V3(1, 0, 0), u = V3(0, 1, 0); float vy = 0, hd = 0, w = 0, steer = 0, ax = 0, slopeF = 0, slopeR = 0;   // p: ground point under the middle; hv: horizontal velocity; hd: heading; w: yaw rate (left positive)
  bool air = false, wet = false; float airT = 0, topH = 0, pr = 0, rr = 0, yr = 0, aP = 0, aR = 0, aY = 0, pitO = 0, rolO = 0, pitV = 0, rolV = 0, latA = 0, prevP = 0;   // pitO, rolO: the body on its springs against the ground under the wheels, and how fast it is moving
  float spin[2] = {0, 0}, susp[4] = {0, 0, 0, 0}, rpm = 0, slip = 0, skid = 0, dust = 0; int gear = 1;
  float sinkT = 0, safeCd = 0, safeHd = 0; V3 safeP; bool safeOn = false; float oldS = 0, oldR = 0; float driftT = 0, driftP = 0, y0 = 0, vy0 = 0; V3 f0, u0;
  float expo = 0, seenT = 0; bool seen = false; V3 known, knownV; float gYaw = 0, gPit = 0, rampCd = 0, hurtCd = 0, bumpCd = 0, rest = 0, dt = 0; bool gas = false; bool missed = false, thrown = false, hinted = false, hintFly = false;
};
static Drive dr; static bool btnGas = false, btnBrk = false; static float vScaleK = 1.f;
static float Q_FX() { return Q(); }
struct Ramp { bool on = false, used = false; V3 p, d, r; float g0 = 0, t = 0, end = 0; }; static Ramp ramp;   // p: foot of the ramp, d: the way up
static const float RAMP_L = 17.f, RAMP_W = 5.4f, RAMP_H = 5.6f;
static bool driving() { return dr.st == DV_IN || dr.st == DV_ON; }
static void damagePlayer(float dmg, bool heavy); static void wreckPlayer(); static void vehLoad(int kind); static void driveDust(V3 p, float k, V3 v); static void terrainColor(float h, float ny, float cav, float x, float z, uint8_t* o);
static float rampH(float x, float z) {   // height of the ramp's surface, very low outside it
  if (!ramp.on) return -1e9f; const float dx = x - ramp.p.x, dz = z - ramp.p.z, a = dx * ramp.d.x + dz * ramp.d.z, b = dx * ramp.r.x + dz * ramp.r.z; if (a < 0 || a > RAMP_L || std::fabs(b) > RAMP_W) return -1e9f; const float k = a / RAMP_L, up = clampf(ramp.t / .45f, 0.f, 1.f); return ramp.g0 + RAMP_H * (.30f * k + .70f * k * k) * up; }
#ifdef BR_DBG
static bool dbgFlat = false;   // desktop tests: an endless flat plain
#define VG_FLAT if (dbgFlat) return gTP.wl + 60.f;
#define VG_NONE if (dbgFlat) return;
#else
#define VG_FLAT
#define VG_NONE
#endif
static float vGround(float x, float z) { VG_FLAT const float h = terrainSeen(x, z); return std::max(terrIce ? std::max(h, gTP.wl) : h, rampH(x, z)); }   // what the wheels stand on: the land as it is drawn (the lake bed, not the water)
static V3 vNormal(float x, float z) { const float e = 2.5f; return V3(vGround(x - e, z) - vGround(x + e, z), 2 * e, vGround(x, z - e) - vGround(x, z + e)).norm(); }
// what lies in the way: gathered once a frame, so the wheels can ask for it often. Stones up to about half a wheel high are climbed (they are part of the ground the wheels feel), the rest stop the body
struct NearStone { float x, z, ex, ez, cs, sn, g, h; bool climb; }; static std::vector<NearStone> vStones;
static float stoneH(float x, float z) { float m = -1e9f; for (const NearStone& s : vStones) { if (!s.climb) continue; const float dx = x - s.x, dz = z - s.z, a = (dx * s.cs - dz * s.sn) / s.ex, b = (dx * s.sn + dz * s.cs) / s.ez, q = a * a + b * b; if (q < 1.f) m = std::max(m, s.g + s.h * (1 - q * q)); } return m; }
static float wGround(float x, float z) { return vStones.empty() ? vGround(x, z) : std::max(vGround(x, z), stoneH(x, z)); }
static bool dryAt(float x, float z, float m = .6f) { return terrIce || terrainH(x, z) > gTP.wl + m; }
static float surfGrip(float x, float z) { if (terrIce) return terrainH(x, z) <= gTP.wl + .1f ? .34f : .74f; return landId() == 1 || landId() == 7 ? .88f : 1.f; }   // lake ice, snow, sand, soil
static V3 hdF(float h) { return V3(-std::sin(h), 0, -std::cos(h)); }
static V3 hdR(float h) { return V3(std::cos(h), 0, -std::sin(h)); }

static float driveClear() { return shipPos.y - gH(shipPos.x, shipPos.z); }
static bool canDrive(const char** why = nullptr) {
  const char* w = nullptr; const float h = driveClear(); V3 q = shipPos + V3(vel.x, 0, vel.z) * std::min(1.f, 60.f / std::max(30.f, vel.len()));
  if (dr.st != DV_PLANE || !livePlay() || ms.on || S.warpT > 0) w = ""; else if (h > DV_MAXH) w = "Fly lower"; else if (!dryAt(shipPos.x, shipPos.z) || !dryAt(q.x, q.z)) w = "Needs dry land"; if (why) *why = w; return !w; }
static bool canFly() { return dr.st == DV_ON && dr.air && dr.airT > .12f && dr.sinkT <= 0 && dr.p.y - gH(dr.p.x, dr.p.z) > DV_FLYH; }
static void setAtt(V3 f, V3 u) { dr.f = f.norm(); dr.r = dr.f.cross(u).norm(); dr.u = dr.r.cross(dr.f).norm(); }
static void driveSync() { fwdV = dr.f; rgtV = dr.r; upV = dr.u; shipPos = dr.p + V3(0, dr.lift, 0) + dr.u * dr.cz; vel = V3(dr.hv.x, dr.vy, dr.hv.z); S.speed = vel.len(); S.yaw = std::atan2(-fwdV.x, -fwdV.z); S.pitch = std::asin(clampf(fwdV.y, -1.f, 1.f)); shipYaw = S.yaw; shipPitch = S.pitch; shipBodyRoll = 0; AIM = fwdV; }
static void driveReset() { const bool h1 = dr.hinted, h2 = dr.hintFly; dr = Drive(); dr.hinted = h1; dr.hintFly = h2; ramp = Ramp(); btnGas = btnBrk = false; }

static void sClank(float k) { noiseHit(2600 * k, 500, .09f, .34f, true); toneHit(320 * k, 120, .10f, .22f); }
static void sServo(float a, float b, float d) { toneHit(a, b, d, .11f); noiseHit(1500, 2600, d, .07f, true); }
static void driveIn() {
  dr.kind = SAVE.rocket % RK_N; vehLoad(dr.kind); dr.st = DV_IN; dr.t = 0; dr.hd = std::atan2(-fwdV.x, -fwdV.z); dr.hv = V3(vel.x, 0, vel.z); dr.vy = vel.y; dr.w = dr.steer = 0; dr.f0 = fwdV; dr.u0 = upV; dr.f = fwdV; dr.r = rgtV; dr.u = upV; dr.y0 = shipPos.y; dr.vy0 = clampf(vel.y, -30.f, 6.f); dr.p = shipPos - upV * dr.cz;
  dr.air = false; dr.airT = 0; dr.sinkT = 0; dr.safeOn = false; dr.expo = 0; dr.known = shipPos; dr.knownV = vel; dr.gYaw = dr.gPit = 0; dr.driftT = dr.driftP = 0; dr.rampCd = 0; dr.pitO = dr.rolO = 0; dr.lift = 0; vStones.clear(); ramp.on = false; knockV = V3(); btnZap = false; btnBoost = false; S.boostOn = false; S.dodgeT = 0; S.throttle = std::max(S.throttle, .6f);
  sWhoosh(); sClank(1.f); sServo(240, 620, .7f); toast(VSP[dr.kind].name, VSP[dr.kind].hint, 2.f);
}
static void driveOut() {
  V3 h = dr.hv.len() > 4 ? dr.hv.norm() : hdF(dr.hd); const float sp = std::max(50.f, dr.hv.len()); fwdV = (h + V3(0, .30f, 0)).norm(); rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); vel = fwdV * sp; S.speed = sp; S.yaw = std::atan2(-fwdV.x, -fwdV.z); S.pitch = std::asin(fwdV.y); S.yawV = S.pitchV = S.roll = 0; gRollV = gPitchV = 0; S.sx = S.sy = 0;
  S.throttle = std::max(S.throttle, .9f); S.energy = std::max(S.energy, .6f); S.grounded = false; dr.st = DV_OUT; dr.t = 0; btnGas = btnBrk = false; mountAnim[0] = mountAnim[1] = 1; knockV = V3(); sWhoosh(); sClank(1.2f); sServo(420, 980, .6f); toast(cur().name, "Airborne", 1.3f);
}
// ---------- a ramp on call, so there is always a high place to jump from: it unfolds ahead where the ground allows it and throws the vehicle up at any speed.
// Where nothing fits (a pit, a beach, a cliff edge) the charge goes off right under the wheels instead.
static void driveLaunch(float up) { dr.thrown = true; dr.vy = std::max(dr.vy, up); dr.air = true; dr.airT = 0; dr.pr = .25f; dr.rr = dr.yr = dr.aP = dr.aR = dr.aY = 0; dr.p.y += .3f; sBoom(.7f); sWhoosh(); if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + .5f); for (int i = 0; i < 12; i++) driveDust(dr.p + V3(frand() * 4 - 2, .3f, frand() * 4 - 2), 1.5f, V3(frand() * 16 - 8, 2, frand() * 16 - 8)); }
static void callRamp() {
  if (dr.st != DV_ON || dr.air || dr.rampCd > 0 || dr.sinkT > 0) return; dr.rampCd = 4.f; const float v = dr.hv.len(), D = clampf(v * 1.0f, 16.f, 62.f); const V3 mv = v > 8 ? dr.hv.norm() : hdF(dr.hd); const float h0 = std::atan2(-mv.x, -mv.z);
  const bool again = dr.missed || (ramp.on && !ramp.used); dr.missed = false; if (!again) for (float off : {0.f, .16f, -.16f, .34f, -.34f}) { const V3 d = hdF(h0 + off), r = hdR(h0 + off), a = dr.p + d * D; bool ok = true; float prev = vGround(dr.p.x, dr.p.z); const float ga = terrainSeen(a.x, a.z);
    for (float q = 4; q <= D + RAMP_L + 6 && ok; q += 4) { const V3 c = dr.p + d * q; const float g = vGround(c.x, c.z); if (!dryAt(c.x, c.z, .3f) || g - prev > 2.2f || (q > D && std::fabs(g - ga) > 2.6f)) ok = false; prev = g; for (float s : {-RAMP_W, RAMP_W}) if (q > D - 2 && std::fabs(terrainSeen(c.x + r.x * s, c.z + r.z * s) - g) > 2.4f) ok = false; }
    if (ok) for (Chunk* ch : chunks) for (const AABB& b : ch->ob) { const float cx = clampf(a.x, b.x0, b.x1), cz = clampf(a.z, b.z0, b.z1); if (b.y1 > ga + 1.2f && b.y0 < ga + 9 && std::hypot(cx - a.x - d.x * 8, cz - a.z - d.z * 8) < 14) { ok = false; break; } }
    if (!ok) continue; ramp = Ramp(); ramp.on = true; ramp.p = V3(a.x, ga, a.z); ramp.d = d; ramp.r = r; ramp.g0 = std::min(ga, std::min(terrainSeen(a.x + r.x * 4, a.z + r.z * 4), terrainSeen(a.x - r.x * 4, a.z - r.z * 4))) - .15f; sClank(.8f); sServo(180, 520, .5f); toast("RAMP AHEAD", "Drive up it, then press FLY", 1.8f); return; }
  toast("JUMP CHARGE", "Press FLY in the air", 1.6f); driveLaunch(24.f);
}
static void driveButton() {   // the one key: DRIVE in the air near the ground, FLY in a high jump, RAMP on the ground
  if (!livePlay()) return; if (dr.st == DV_PLANE) { const char* why; if (canDrive(&why)) driveIn(); else if (why && *why) toast(why, std::string(VSP[SAVE.rocket % RK_N].name) + (std::strcmp(why, "Fly lower") ? "" : " needs less than " + std::to_string((int)DV_MAXH) + " m"), 1.2f); }
  else if (dr.st == DV_ON) { if (canFly()) driveOut(); else if (!dr.air) callRamp(); }
}

// ---------- staying unseen: from the air a vehicle is hard to spot. Enemies only find it from close by, or for a moment after it fires; otherwise they search where they last saw it.
static float tgtRange(float base) { const float mv = .55f + .45f * clampf(dr.hv.len() / 45.f, 0.f, 1.f); return base * (dr.expo > 0 ? 2.6f : mv * VSP[dr.kind].noise); }
static bool foeSees(V3 from, float base) { if (!driving() || dr.st == DV_IN) return true; if (from.dist(shipPos) < tgtRange(base)) { dr.seen = true; dr.seenT = .6f; return true; } return false; }
static V3 tgtP() { if (dr.st != DV_ON || dr.seenT > 0) return shipPos; const float a = S.t * .23f; return dr.known + V3(std::sin(a) * 95.f, 45.f, std::cos(a * 1.3f) * 95.f); }   // where the enemy believes you are
static V3 tgtV() { return dr.st != DV_ON || dr.seenT > 0 ? vel : V3(); }

// ---------- points for jumps, flips, spins and slides
static void stunt(const std::string& name, int pts) { S.score += pts; if (S.mode != MD_FREE) award(pts); sPing(); toast(name, "+" + std::to_string(pts), 1.5f); }
static void landStunt() {
  const auto turns = [](float a) { return (int)std::floor(std::fabs(a) / (2 * PI_) + .22f); }; const int fl = turns(dr.aP), ro = turns(dr.aR), sp = turns(dr.aY); std::string n; int pts = 0; auto add = [&](const std::string& s) { n += (n.empty() ? "" : " + ") + s; };
  if (fl) { add((fl > 1 ? std::to_string(fl) + "x " : std::string()) + (dr.aP > 0 ? "BACKFLIP" : "FRONT FLIP")); pts += 400 * fl * fl; } if (ro) { add((ro > 1 ? std::to_string(ro) + "x " : std::string()) + "BARREL ROLL"); pts += 400 * ro * ro; } if (sp) { add(std::to_string(sp * 360) + " SPIN"); pts += 300 * sp * sp; }
  if (dr.airT > 1.1f) { pts += (int)(dr.airT * 10) * 10; if (n.empty()) { char b[32]; std::snprintf(b, 32, "BIG AIR %.1f S", dr.airT); add(b); } } if (pts >= 100) stunt(n, pts);
}
static void driveCrash(const char* what, float dmg, float keep = .35f) { dr.hv = dr.hv * keep; sparkBurst(shipPos, 0, 1, 0, 22); sThud(); noiseHit(1500, 200, .4f, .6f, false); toast(what, "", 1.1f); if (dr.hurtCd <= 0) { dr.hurtCd = 1.2f; if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + .8f); damagePlayer(dmg / std::max(.2f, (.6f + .4f * clampf((S.level - 1) / 6.f, 0.f, 1.f))), true); } }
static void driveRescue() {   // under water: a hull point is gone, and the vehicle is back on the last dry ground, facing away from the water
  if (S.mode != MD_FREE) { S.hull--; S.invuln = 1.5f; flash(0x2a6ab0, .55f); sThud(); if (S.hull <= 0) { die(); return; } } else flash(0x2a6ab0, .4f);
  V3 q = dr.safeOn ? dr.safeP : dr.p; if (!dryAt(q.x, q.z)) { bool ok = false; for (float R = 10; R < 900 && !ok; R += 10) for (int k = 0; k < 20; k++) { const float a = k * .314f; const V3 c = dr.p + V3(std::cos(a) * R, 0, std::sin(a) * R); if (dryAt(c.x, c.z, 1.5f) && terrainN(c.x, c.z).y > .85f) { q = c; ok = true; break; } } if (!ok) { dr.p.y = gTP.wl + 2; driveLaunch(26); dr.sinkT = 0; return; } }
  float best = -1e9f, bh = dr.safeHd; for (int k = 0; k < 12; k++) { const float h = k * PI_ / 6; const V3 d = hdF(h); float m = 1e9f, st = 0, pv = terrainH(q.x, q.z); for (float s = 8; s <= 56; s += 8) { const float g = terrainH(q.x + d.x * s, q.z + d.z * s); m = std::min(m, g - gTP.wl); st = std::max(st, std::fabs(g - pv)); pv = g; } const float sc = std::min(m, 12.f) - st * 1.5f; if (sc > best) { best = sc; bh = h; } }
  dr.p = V3(q.x, vGround(q.x, q.z) + .4f, q.z); dr.hv = V3(); dr.vy = 0; dr.w = 0; dr.hd = bh; dr.sinkT = 0; dr.air = false; dr.airT = 0; setAtt(hdF(bh), V3(0, 1, 0)); S.snap = true; toast(gTPal.lava ? "BURNED" : "SUNK", S.mode == MD_FREE ? "Back on dry land" : "Hull -1, back on dry land", 1.8f);
}
static const std::vector<V3>& vHull();   // the lowest points of the body, metres, z up from the ground
static void driveNear() {   // the stones around the vehicle, with their real size, measured against the drawn land
  vStones.clear(); VG_NONE const float R = dr.y1b - dr.y0b + 4.f, cl = (dr.kind == VK_MONSTER ? .95f : .58f) * std::min(dr.rF, dr.rR);
  for (Chunk* ch : chunks) for (const Stone& s : ch->stones) { const float dx = s.x - dr.p.x, dz = s.z - dr.p.z, q = R + std::max(s.ex, s.ez); if (dx * dx + dz * dz > q * q) continue; const float g = vGround(s.x, s.z), h = s.top - g; if (h < .08f || std::fabs(g - dr.p.y) > 12.f + h) continue; vStones.push_back({s.x, s.z, s.ex, s.ez, s.cs, s.sn, g, h, h < cl}); }
}
// ---------- hitting things: the whole outline of the vehicle counts, nose, sides and tail. A blow acts where it lands: head on it stops the vehicle, on a corner it turns it, along the side it only scrapes.
struct BoxHit { V3 n, at; float d; };   // n: out of the obstacle, d: how deep, at: where
static bool boxVsRound(float cx, float cz, float R, BoxHit& H) {
  const V3 f = hdF(dr.hd), r = hdR(dr.hd); const float dx = cx - dr.p.x, dz = cz - dr.p.z, a = dx * f.x + dz * f.z, b = dx * r.x + dz * r.z, qa = clampf(a, dr.y0b, dr.y1b), qb = clampf(b, -dr.hw, dr.hw); float ea = qa - a, eb = qb - b, e = std::hypot(ea, eb); if (e >= R) return false;
  if (e > .01f) { H.n = f * (ea / e) + r * (eb / e); H.d = R - e; H.at = dr.p + f * qa + r * qb; return true; }
  const float t = dr.y1b - a, k = a - dr.y0b, s = dr.hw - std::fabs(b); if (s < std::min(t, k)) { H.n = r * (b > 0 ? -1.f : 1.f); H.d = s + R; } else { H.n = f * (t < k ? -1.f : 1.f); H.d = std::min(t, k) + R; } H.at = V3(cx, dr.p.y, cz); return true; }
static bool boxVsBox(const AABB& b, BoxHit& H) {   // separating axes: the two sides of the box and the two of the vehicle
  const V3 f = hdF(dr.hd), r = hdR(dr.hd), c = dr.p + f * ((dr.y0b + dr.y1b) * .5f); const float hl = (dr.y1b - dr.y0b) * .5f, hx = (b.x1 - b.x0) * .5f, hz = (b.z1 - b.z0) * .5f; const V3 o((b.x0 + b.x1) * .5f, 0, (b.z0 + b.z1) * .5f), D(c.x - o.x, 0, c.z - o.z); H.d = 1e9f;
  for (int i = 0; i < 4; i++) { const V3 n = i == 0 ? V3(1, 0, 0) : i == 1 ? V3(0, 0, 1) : i == 2 ? f : r; const float s = D.x * n.x + D.z * n.z, e = std::fabs(f.x * n.x + f.z * n.z) * hl + std::fabs(r.x * n.x + r.z * n.z) * dr.hw + std::fabs(n.x) * hx + std::fabs(n.z) * hz - std::fabs(s); if (e <= 0) return false; if (e < H.d) { H.d = e; H.n = n * (s < 0 ? -1.f : 1.f); } }
  V3 q; int m = 0; for (int i = 0; i < 4; i++) { const V3 p = c + f * (i < 2 ? hl : -hl) + r * (i & 1 ? dr.hw : -dr.hw); if (p.x > b.x0 - .05f && p.x < b.x1 + .05f && p.z > b.z0 - .05f && p.z < b.z1 + .05f) { q += p; m++; } }   // the corners that are in it, or its corners that are in the vehicle
  for (int i = 0; i < 4; i++) { const V3 p(i & 1 ? b.x1 : b.x0, 0, i & 2 ? b.z1 : b.z0); const float a = (p.x - c.x) * f.x + (p.z - c.z) * f.z, e = (p.x - c.x) * r.x + (p.z - c.z) * r.z; if (std::fabs(a) < hl + .05f && std::fabs(e) < dr.hw + .05f) { q += p; m++; } }
  H.at = m ? q * (1.f / m) : c; H.at.y = dr.p.y; return true; }
static void driveHit(const BoxHit& H, float bounce, float soft) {   // out of it, and the blow: soft < 1 = it gives way
  Drive& d = dr; d.p.x += H.n.x * (H.d + .01f); d.p.z += H.n.z * (H.d + .01f); const float rx = H.at.x - d.p.x, rz = H.at.z - d.p.z, k2 = d.wf * d.wr * 1.6f, c = H.n.x * rz - H.n.z * rx; float w = d.air ? 0.f : d.w; 
  const V3 f = hdF(d.hd), r = hdR(d.hd); if (d.gas && d.hv.len() < 6 && rx * f.x + rz * f.z > 0) { const float b = rx * r.x + rz * r.z, s = std::fabs(stick.x) > .2f ? (stick.x > 0 ? -1.f : 1.f) : b >= 0 ? 1.f : -1.f; d.hd += s * 1.3f * d.dt; d.p.x -= r.x * s * 2.6f * d.dt; d.p.z -= r.z * s * 2.6f * d.dt; }   // nose against it and still on the gas: it works its way round
  const float vx = d.hv.x + w * rz, vz = d.hv.z - w * rx, vn = -(vx * H.n.x + vz * H.n.z); if (vn <= 0) return;
  const float j = (1.f + bounce) * vn * soft / (1 + c * c / k2); d.hv += H.n * j; w += c * j / k2; const V3 t(-H.n.z, 0, H.n.x); const float ct = t.x * rz - t.z * rx, vt = d.hv.dot(t) + w * ct, jt = clampf(-vt / (1 + ct * ct / k2), -.22f * j, .22f * j); d.hv += t * jt; w += ct * jt / k2; if (d.air) d.yr += w; else d.w = clampf(w, -3.6f, 3.6f);
  if (vn > 3.5f) { const V3 at(H.at.x, d.p.y + d.H * .3f, H.at.z); sparkBurst(at, H.n.x, .35f, H.n.z, (int)std::min(18.f, vn * .9f)); if (vn > 7) for (int i = 0; i < 4; i++) driveDust(at, .8f, H.n * (vn * .25f)); if (d.bumpCd <= 0 || vn > 14) { d.bumpCd = .16f; sThud(); noiseHit(1900 - 25.f * std::min(40.f, vn), 260, .10f + .004f * std::min(30.f, vn), clampf(vn * .022f, .08f, .55f), false); } if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + std::min(.7f, vn * .016f)); }
  else if (d.hv.len() > 6 && d.bumpCd <= 0) { d.bumpCd = .12f; noiseHit(3200, 1500, .10f, .10f, true); }   // scraping along
  if (vn * soft > 28) driveCrash("CRASH", .5f, .75f);
}
static void pushOut(float cx, float cz, float R, float bounce, float soft) { BoxHit H; if (boxVsRound(cx, cz, R, H)) driveHit(H, bounce, soft); }
static void driveCollide(float dt) {
  VG_NONE
  Drive& d = dr; const float R = std::max(-d.y0b, d.y1b) + 1.f, heavy = VSP[d.kind].mass; V3& p = d.p; BoxHit H; static float rustle = 0; d.dt = dt; d.gas = btnGas; rustle -= dt;
  for (Chunk* ch : chunks) { const float top = p.y + d.H * .9f;
    for (const AABB& b : ch->ob) { if (p.x < b.x0 - R || p.x > b.x1 + R || p.z < b.z0 - R || p.z > b.z1 + R || b.y1 < p.y + .9f || b.y0 > top) continue; if (boxVsBox(b, H)) { driveHit(H, .22f, 1.f); if (S.state != 1) return; } }
    if (p.y - vGround(p.x, p.z) < 5.f) for (const TreeCell& c : ch->trees) { if (std::fabs(c.c.x - p.x) > c.r + R || std::fabs(c.c.z - p.z) > c.r + R) continue; for (const TInst& t : c.t) { const float dx = t.pos.x - p.x, dz = t.pos.z - p.z; if (dx * dx + dz * dz > R * R * 1.3f || std::fabs(t.pos.y - p.y) > 7.f) continue;
        if (t.kind >= TR_BUSH) { if (boxVsRound(t.pos.x, t.pos.z, t.w * .30f, H)) { const float v = d.hv.len(); d.hv = d.hv * std::exp(-dt * (heavy > 2 ? .5f : 1.3f)); if (v > 6 && rustle <= 0) { rustle = .09f; noiseHit(2600, 1100, .12f, clampf(v * .006f, .05f, .22f), true); const V3 lc = t.leafA * .8f; PEmit e; e.life = .9f; e.s0 = .22f; e.s1 = .16f; e.spin = 5; e.c0 = e.c1 = (uint32_t)(clampf(lc.x, 0.f, 1.f) * 255) << 16 | (uint32_t)(clampf(lc.y, 0.f, 1.f) * 255) << 8 | (uint32_t)(clampf(lc.z, 0.f, 1.f) * 255); e.a = .95f; e.pw = .4f; e.g = -7; e.drag = 1.4f; for (int i = 0; i < 5; i++) pSmoke.emit(t.pos + V3(vr() * 3 - 1.5f, .8f + vr() * 1.6f, vr() * 3 - 1.5f), d.hv.x * .5f + vr() * 6 - 3, 2 + vr() * 4, d.hv.z * .5f + vr() * 6 - 3, e); } } continue; }   // straight through a bush, with a rustle
        pushOut(t.pos.x, t.pos.z, (t.kind == TR_PINE ? .021f : .040f) * t.h + .12f, .12f, heavy > 2 ? .6f : 1.f); if (S.state != 1) return; } } }
  if (p.y - vGround(p.x, p.z) < 5.f) for (size_t i = 0; i < vStones.size(); i++) { const NearStone s = vStones[i]; if (s.climb || p.y > s.g + s.h - .2f) continue;   // boulders: an oval, as they are drawn
      const V3 f = hdF(d.hd), r = hdR(d.hd); const float dx = s.x - p.x, dz = s.z - p.z, qa = clampf(dx * f.x + dz * f.z, d.y0b, d.y1b), qb = clampf(dx * r.x + dz * r.z, -d.hw, d.hw), ex = f.x * qa + r.x * qb - dx, ez = f.z * qa + r.z * qb - dz, a = ex * s.cs - ez * s.sn, b = ex * s.sn + ez * s.cs, l = std::hypot(a, b);
      const float rr = (l < .01f ? std::min(s.ex, s.ez) : l / std::sqrt(a * a / (s.ex * s.ex) + b * b / (s.ez * s.ez))) * clampf(1.05f - .1f * d.rF / s.h, .7f, 1.f); pushOut(s.x, s.z, rr, .15f, 1.f); if (S.state != 1) return; }
  for (Target* t : targets) { if (!t->alive || !t->visible || t->hitCd > 0) continue; const float v = d.hv.len();
    if (t->tank) { if (!boxVsRound(t->center.x, t->center.z, 5.2f, H) || p.y > t->gy + 7) continue; if (v > 12) { destroyTarget(t); if (heavy < 2) driveCrash("RAMMED A TANK", .5f); else d.hv = d.hv * .7f; } else driveHit(H, .2f, 1.f); }
    else { const AABB& b = t->b; if (b.y1 < p.y + .4f || b.y0 > p.y + d.H || p.x < b.x0 - R || p.x > b.x1 + R || p.z < b.z0 - R || p.z > b.z1 + R || !boxVsBox(b, H)) continue; if (v > 9) { t->hitCd = .55f; damageTarget(t, heavy > 2 ? 2 : 1, shipPos); } if (t->alive) driveHit(H, .3f, 1.f); }
    if (S.state != 1) return; }
}
// ---------- driving: two axles with real slip angles. The front tyres pull the nose round, the rear ones hold the tail; both share their grip between turning and pushing,
// so gas in a corner, or braking into one, lets the tail slide. Springs carry the body; when the ground falls away faster than the car can follow, it flies.
static float tyreG(V3 at, V3 f, V3 r, float R, float w) {   // the height a round, wide tyre comes to rest at: it rides on whatever its tread meets first, not only on the point under the hub
  const float sF = dr.slopeF, sR = dr.slopeR, a = .62f * R, k = .215f * R; float g = wGround(at.x, at.z); g = std::max(g, std::max(wGround(at.x + f.x * a, at.z + f.z * a) - sF * a, wGround(at.x - f.x * a, at.z - f.z * a) + sF * a) - k);
  if (w > .18f) g = std::max(g, std::max(wGround(at.x + r.x * w, at.z + r.z * w) - sR * w, wGround(at.x - r.x * w, at.z - r.z * w) + sR * w)); return g; }
static float tyre(float a, float peak) { return std::sin(1.4f * std::atan(1.55f * a / peak)); }
static void driveGround(float dt, float ix) {
  Drive& d = dr; const VSpec& Q = VSP[d.kind]; const bool bike = !Q.awd; const float L = d.wf + d.wr; V3 f = hdF(d.hd), r = hdR(d.hd); const float fx = d.p.x, fz = d.p.z;
  auto G = [&](float a, float b) { return vGround(fx + f.x * a + r.x * b, fz + f.z * a + r.z * b); };
  float g4[4]; { auto Y = [&](float a, float b, float R) { return tyreG(V3(fx + f.x * a + r.x * b, 0, fz + f.z * a + r.z * b), f, r, R, d.tw); }; if (bike) { g4[0] = g4[1] = Y(d.wf, 0, d.rF); g4[2] = g4[3] = Y(-d.wr, 0, d.rR); } else { g4[0] = Y(d.wf, -d.tx, d.rF); g4[1] = Y(d.wf, d.tx, d.rF); g4[2] = Y(-d.wr, -d.tx, d.rR); g4[3] = Y(-d.wr, d.tx, d.rR); } }
  const float hf = (g4[0] + g4[1]) * .5f, hb = (g4[2] + g4[3]) * .5f; float sF = (hf - hb) / L, sR = bike ? G(0, .8f) - G(0, -.8f) : (g4[1] + g4[3] - g4[0] - g4[2]) * .5f / (2 * d.tx); if (bike) sR /= 1.6f; const float mid = G(0, 0), hc = std::max(hf * (d.wr / L) + hb * (d.wf / L), mid - .15f);
  d.slopeF = clampf(sF, -3.f, 3.f); d.slopeR = clampf(sR, -2.f, 2.f); sF = d.slopeF; sR = d.slopeR; const float mu = Q.mu * surfGrip(fx, fz), dep = terrIce ? 0.f : std::max(0.f, gTP.wl - mid), cF = 1.f / std::sqrt(1 + sF * sF);
  const bool gas = btnGas && d.sinkT <= 0, brk = btnBrk && d.sinkT <= 0; const int n = std::max(1, (int)std::ceil(dt * 120.f)); const float h = dt / n; const bool wasAir = d.air; float gy = hc, hit = 0; bool touch = false; float axs = 0, sl = 0, lat = 0;
  if (!wasAir) { float vf = d.hv.dot(f); const float vr = d.hv.dot(r), k = std::sqrt((1 + d.oldS * d.oldS) / (1 + sF * sF)); if (vf * sF > 0 || k > 1) vf *= clampf(k, .5f, 1.25f); d.hv = f * vf + r * vr; }   // the speed is kept along the ground: driving into a slope turns forward speed into climb, not into extra energy
  const VSus& U = VSU[d.kind]; const float limP = U.tr * d.s / d.wf * 1.15f, limR = std::min(.24f, U.tr * d.s / d.tx * .95f);
  if (!wasAir) d.pitO -= clampf(std::atan(sF) - std::atan(d.oldS), -.12f, .12f) * .85f;   // the ground tilts at once, the heavy body follows on its springs
  if (!wasAir && !bike) d.rolO += clampf(std::atan(sR) - std::atan(d.oldR), -.10f, .10f) * .85f; d.oldS = sF; d.oldR = sR; float latF = 0;
  // a small crest or dip does not throw it: when the flight ahead would stay close to the ground, the springs hold on to it all the way. Only a real drop is a jump.
  if (wasAir && d.rest > 0) {   // it came down on its belly, nose or tail: what is above the wheels' height is held up by the body, and the wheels work from there
    const float ex = d.p.y - hc; if (d.rest > 1.f || (ex < 1.6f && d.rest > .08f && !d.thrown)) { if (ex > 0) { d.lift = std::min(ex, 2.5f); d.p.y = hc; } d.vy = std::min(d.vy, 0.f); d.rest = 0; } else { const V3 q = vNormal(fx, fz); d.hv += V3(q.x, 0, q.z) * (DV_G * dt); } }
  bool glue = !d.thrown && (!wasAir || d.airT < .10f); if (glue) { const float vg = sF * d.hv.dot(f) + sR * d.hv.dot(r), y = std::max(hc, d.p.y), vy = std::max(vg, d.vy); for (float t : {.14f, .28f, .42f, .56f}) if (y + vy * t - .5f * DV_G * t * t - vGround(fx + d.hv.x * t, fz + d.hv.z * t) > 1.0f + 2.2f * t) { glue = false; break; } }
  for (int i = 0; i < n; i++) {
    float vf = d.hv.dot(f), vr = d.hv.dot(r); const float vg = sF * vf + sR * vr; gy = hc + vg * h * i; const float comp = gy - d.p.y, rel = d.vy - vg; float N = DV_G + 62.f * comp - 8.5f * rel; if (comp < -.34f || N < 0) N = 0; N = std::min(N, 5.f * DV_G); d.vy += (N - DV_G - (glue && comp < 0 ? clampf(-95.f * comp + 15.f * rel, 0.f, 150.f) : N <= 0 && !d.thrown ? (d.airT < .4f && rel > 0 ? 24.f : 12.f) : 0.f)) * h;
    d.p.y += d.vy * h;
    if (gy - d.p.y > U.tr * d.s) { d.p.y = gy - U.tr * d.s;   // on the bump stops
      if (d.vy < vg) { hit = std::max(hit, vg - d.vy); d.vy = vg; } }
    d.vy = std::min(d.vy, std::max(24.f, vg * .6f));
    if (N > 0 || glue || comp > (d.thrown || wasAir ? -.05f : -U.tr * d.s)) {   // hanging springs still press the wheels down
      touch = true; const float Ng = clampf(N, .45f * DV_G, 1.7f * DV_G), v2 = vf * vf + vr * vr, v = std::sqrt(v2);
      const float dmax = std::min(Q.steer, std::atan(L * (bike ? 1.45f : 1.55f) * mu * DV_G / std::max(v2, 1.f)) + (bike ? .015f : .05f)); const float bet = v > 6 && vf > 0 ? std::atan2(vr, vf) : 0.f; d.steer += (clampf(ix * dmax + bet * (bike ? .3f : .72f), -Q.steer, Q.steer) - d.steer) * (1 - std::exp(-h * 10.f));   // the wheels follow the slide by themselves (caster), so a drift can be held
      float a = 0; if (gas) a = vf < -1 ? 20.f : Q.acc * std::max(0.f, 1.f - std::pow(std::max(0.f, vf) / Q.vmax, 2.2f)); if (brk) { if (vf > 1.f) a = -27.f; else if (!gas) a = vf > -13.f ? -9.f : 0.f; } if (!gas && !brk) a = -clampf(vf * 3.f, -1.f, 1.f) * (1.6f + .035f * std::fabs(vf));
      a = clampf(a, -mu * Ng * 1.22f, mu * Ng * 1.05f); if (a > 0) a *= std::sqrt(std::max(.12f, 1 - .92f * lat * lat)); axs = a; const float grav = -DV_G * sF * cF * cF * (gas && sF > 0 ? .62f : 1.f), gravR = -DV_G * sR / (1 + sR * sR); if (!gas && !brk && std::fabs(vf) < .8f && std::fabs(sF) < .45f) { vf *= std::exp(-h * 8); a = 0; } else vf += (a * cF + grav) * h; if (vf > 0 && sF > 1.5f) vf *= std::exp(-h * 5.f * (sF - 1.5f));   // a wall is a wall
      vf -= (.00055f * vf * std::fabs(vf) + dep * .9f * vf + 1.1f * std::max(0.f, vf - Q.vmax)) * h; vr -= dep * 1.5f * vr * h;
      if (v < 5.5f) { d.w += (-vf * std::tan(d.steer) / L - d.w) * (1 - std::exp(-h * 12)); vr *= std::exp(-h * 9); vr += std::fabs(sR) > .6f ? gravR * h : 0.f; }
      else { const float A = d.wf, B = d.wr, cs = std::cos(d.steer), sn = std::sin(d.steer), fl = vr - d.w * A, share = clampf((bike ? B / L : .54f) - (bike ? .16f : d.kind == VK_RALLY ? .05f : .08f) * d.pitO / (U.kp * DV_G), .25f, .75f), roll = bike ? 0.f : std::min(1.f, d.rolO * d.rolO / (U.kr * U.kr * DV_G * DV_G)), Nf = Ng * share * (1 - .04f * roll), Nr = Ng * (1 - share) * (1 - .04f * roll);   // what each axle carries comes from the springs: dive loads the front, squat the rear, leaning on one side costs grip
        const float af = std::atan2(fl * cs - vf * sn, std::fabs(vf) + 1.5f), ar = std::atan2(vr + d.w * B, std::fabs(vf) + 1.5f);
        const float fr = a > 0 ? (Q.awd ? .80f : 1.f) : .55f, xr = clampf(a * fr / std::max(.5f, mu * Nr), -1.f, 1.f), xf = clampf(a * (1 - fr) / std::max(.5f, mu * Nf), -1.f, 1.f), pk = bike ? .10f : .135f, grR = d.kind == VK_ENDURO ? .86f : bike ? 1.0f : d.kind == VK_RALLY ? .93f : .91f; const float Ff = -mu * Nf * std::sqrt(std::max(.35f, 1 - xf * xf)) * tyre(af, pk), Fr = -mu * grR * Nr * std::sqrt(std::max(d.kind == VK_FUTURE ? .5f : .22f, 1 - xr * xr)) * tyre(ar, pk);
        lat = clampf(std::fabs(Ff + Fr) / std::max(.5f, mu * Ng), 0.f, 1.f); vf -= Ff * sn * h; latF = Ff * cs + Fr; vr += (latF + gravR) * h; d.w += (-A * Ff * cs + B * Fr) / (A * B * 1.15f) * h; const float be = std::atan2(vr, std::max(1.f, vf)), lim = bike ? .34f : .50f; d.w *= std::exp(-h * (bike ? 1.2f : 1.0f)); if (std::fabs(be) > lim && vf > 0) d.w -= (be > 0 ? 1.f : -1.f) * (std::fabs(be) - lim) * 26.f * h; d.w = clampf(d.w, -3.2f, 3.2f); sl = std::max(sl, std::fabs(ar)); }
      d.hv = f * vf + r * vr; d.hd += d.w * h; f = hdF(d.hd); r = hdR(d.hd);
    }
    { const float axN = touch ? axs : 0.f, wR = bike ? clampf(std::atan(-d.w * d.hv.dot(f) / DV_G) * .95f, -.82f, .82f) : -U.kr * latF;   // cars lean out of the bend, bikes into it
      d.pitV += (U.wp * U.wp * (U.kp * axN - d.pitO) - 2 * U.zp * U.wp * d.pitV) * h; d.pitO += d.pitV * h; if (std::fabs(d.pitO) > limP) { d.pitO = clampf(d.pitO, -limP, limP); if (d.pitV * d.pitO > 0) d.pitV *= -.15f; }
      d.rolV += (U.wr * U.wr * (wR - d.rolO) - 2 * U.zr * U.wr * d.rolV) * h; d.rolO += d.rolV * h; const float lr = bike ? .85f : limR; if (std::fabs(d.rolO) > lr) { d.rolO = clampf(d.rolO, -lr, lr); if (d.rolV * d.rolO > 0) d.rolV *= -.15f; } }
    d.p.x += d.hv.x * h; d.p.z += d.hv.z * h;
  }
  { const float g = vGround(d.p.x, d.p.z) - .4f; if (d.p.y < g) d.p.y = g; }
  d.ax += (axs - d.ax) * std::min(1.f, dt * 8); d.slip = touch ? sl : 0; d.air = !touch; d.wet = dep > .15f;
  if (d.air && !wasAir) { d.p.y += d.lift; d.lift = 0; if (!d.thrown && d.vy > 5) d.vy = 5 + (d.vy - 5) * .5f; d.airT = 0; d.topH = d.p.y; d.aP = d.aR = d.aY = 0; d.pr = clampf((d.f.y - d.prevP) / std::max(dt, .004f) * .5f, -.7f, .7f); d.rr = d.yr = 0; }
  if (!d.air && wasAir) {   // touchdown
    { const float vf = d.hv.dot(f), v2 = (vf + d.vy * sF) / (1 + sF * sF); if (sF * vf > 0) d.hv += f * (clampf(v2, -std::fabs(vf), std::fabs(vf)) - vf); }   // landing against a slope takes the speed out
    const V3 N = V3(-(f.x * sF + r.x * sR), 1, -(f.z * sF + r.z * sR)).norm(); const float up = d.u.dot(N); { V3 q(d.f.x, 0, d.f.z); if (d.airT > .3f && q.len() > .2f) { d.hd = std::atan2(-q.x, -q.z); } } d.w = 0; d.oldR = sR;
    d.pitO = clampf(std::asin(clampf(d.f.y, -1.f, 1.f)) - std::atan(sF), -limP, limP); if (!bike) d.rolO = clampf(-d.r.dot(N), -limR, limR); d.pitV = d.rolV = 0;   // it comes down the way it hangs in the air, nose or tail first, and settles on its springs
    if (d.airT > .25f) { const float k = clampf(hit / 14.f, .15f, 1.4f); sThud(); if (k > .5f) noiseHit(500, 80, .3f, .5f * k, false); for (int i = 0; i < (int)(10 * k); i++) driveDust(d.p + V3(frand() * 3 - 1.5f, .2f, frand() * 3 - 1.5f), 1.2f * k, d.hv * .4f + V3(frand() * 10 - 5, 1, frand() * 10 - 5)); if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + .25f * k); }
    if (up < .25f) { setAtt(hdF(d.hd), N); driveCrash("CRASH LANDING", 1.f); } else { if (up < .7f) d.hv = d.hv * .8f; if (d.airT > .7f) landStunt(); if (hit > 34) d.hv = d.hv * .7f; } d.airT = 0; d.thrown = false; }
}
static void driveAttitude(float dt) {
  Drive& d = dr; const bool bike = !VSP[d.kind].awd; d.prevP = d.f.y;
  if (!d.air) { const V3 f = hdF(d.hd), r = hdR(d.hd); const V3 N = V3(-(f.x * d.slopeF + r.x * d.slopeR), 1, -(f.z * d.slopeF + r.z * d.slopeR)).norm(); V3 tf = (f + V3(0, d.slopeF, 0)).norm(); V3 tr = tf.cross(N).norm(), tu = tr.cross(tf);
    tf = rotAxis(tf, tr, d.pitO); tu = rotAxis(tu, tr, d.pitO); tu = rotAxis(tu, tf, d.rolO); const float k = 1 - std::exp(-dt * 26.f); setAtt(d.f * (1 - k) + tf * k, d.u * (1 - k) + tu * k); return; }
  // in the air: pull or push for flips, full left / right for a barrel roll (cars) or a spin (bikes); hands off and it turns wheels-down by itself
  d.airT += dt; d.topH = std::max(d.topH, d.p.y); const float sx = stick.x, sy = stick.y, tl = (d.vy + std::sqrt(std::max(0.f, d.vy * d.vy + 2 * DV_G * std::max(0.f, d.p.y - vGround(d.p.x, d.p.z))))) / DV_G; const bool pit = std::fabs(sy) > .5f, rol = std::fabs(sx) > .78f && std::fabs(sx) > std::fabs(sy);
  const float k = 1 - std::exp(-dt * 7.f); const bool ctl = d.st == DV_ON && (pit || rol) && d.airT > .15f; float wp = 0, wr = 0, wy = 0;
  if (ctl) { if (pit && !rol) wp = (sy > 0 ? 1.f : -1.f) * 5.6f; if (rol) { if (bike) wy = -(sx > 0 ? 1.f : -1.f) * 5.4f; else wr = (sx > 0 ? 1.f : -1.f) * 5.6f; } }
  else { const V3 q = d.p + d.hv * tl; V3 N = vNormal(q.x, q.z); if (N.y < .7f) N = V3(0, 1, 0); V3 ax = d.u.cross(N); const float s = ax.len(), c = d.u.dot(N); float an = std::atan2(s, c); if (s < .05f && c < 0) ax = d.r * (d.aP >= 0 ? 1.f : -1.f); ax = ax.norm(); const float g = std::min(an * 5.f, 4.6f); wp = ax.dot(d.r) * g; wr = ax.dot(d.f) * g; wy = ax.dot(d.u) * g; V3 h(d.f.x, 0, d.f.z); if (d.hv.len() > 6 && h.len() > .3f && c > .5f) { const float e = angDiff(std::atan2(-d.hv.x, -d.hv.z) - std::atan2(-h.x, -h.z)); wy += clampf(e * 3.f, -3.f, 3.f); } }
  d.pr += (wp - d.pr) * k; d.rr += (wr - d.rr) * k; d.yr += (wy - d.yr) * k; d.aP += d.pr * dt; d.aR += d.rr * dt; d.aY += d.yr * dt;
  const V3 w = d.r * d.pr + d.f * d.rr + d.u * d.yr; const float a = w.len() * dt; if (a > 1e-6f) { const V3 ax = w.norm(); setAtt(rotAxis(d.f, ax, a), rotAxis(d.u, ax, a)); } { V3 q(d.f.x, 0, d.f.z); if (q.len() > .3f) d.hd = std::atan2(-q.x, -q.z); } d.rolO *= std::exp(-dt * 4); d.pitO *= std::exp(-dt * 4); d.pitV = d.rolV = 0;
}
// the last word on where the body is: no part of it may be under the land. Its lowest points (from the model) and the tyres at the end of their travel are held against the drawn
// ground; what would be under it pushes the body up there, so a nose lifts over a rise and a belly slides over a crest. Returns true when something touched.
static bool drivePose(float dt) {
  Drive& d = dr; const float T = VSU[d.kind].tr * d.s; d.lift = d.air ? 0.f : d.lift * std::exp(-dt * 7.f); const float ky = .55f * (d.wf + d.wr), kx = std::max(.8f, d.tx), iy = 1 / (ky * ky), ix = 1 / (kx * kx); const bool bike = !VSP[d.kind].awd; bool hit = false; const V3 f0 = hdF(d.hd), r0 = hdR(d.hd);
  static std::vector<V3> P; P = vHull(); for (int i = 0; i < 4; i++) if (!bike || !(i & 1)) P.push_back(V3(bike ? 0.f : (i & 1) ? d.tx : -d.tx, i < 2 ? d.wf : -d.wr, T)); const size_t nw = P.size() - (bike ? 2 : 4);
  auto pen = [&](size_t i) { const V3& q = P[i]; const V3 w = d.p + d.r * q.x + d.f * q.y + d.u * q.z; return (i < nw ? vGround(w.x, w.z) : tyreG(w, f0, r0, q.y > 0 ? d.rF : d.rR, d.tw)) - w.y - d.lift; };
  for (int it = 0; it < 4; it++) { bool any = false; for (size_t i = 0; i < P.size(); i++) { const float e = pen(i); if (e < .01f) continue; any = hit = true; const V3& q = P[i]; const float x = bike ? 0.f : q.x, k = std::min(e, 1.5f) / (1 + q.y * q.y * iy + x * x * ix), a = clampf(k * q.y * iy, -.2f, .2f), b = clampf(-k * x * ix, -.2f, .2f); d.lift += k;
      V3 f = rotAxis(d.f, d.r, a), u = rotAxis(d.u, d.r, a); u = rotAxis(u, f, b); setAtt(f, u); } if (!any) break; }
  float m = 0; if (hit) for (size_t i = 0; i < P.size(); i++) m = std::max(m, pen(i)); d.lift += m;
  d.rest = d.air && hit ? d.rest + dt : 0.f; if (d.air && hit) { d.p.y += d.lift; d.lift = 0; const float vg = d.slopeF * d.hv.dot(f0) + d.slopeR * d.hv.dot(r0); d.vy = std::max(d.vy, std::min(vg, 14.f)); } return hit;
}
static void driveWheels(float dt) {   // every wheel on its own spring: it goes to the ground under it as far as its travel lets it, and hangs down in the air
  Drive& d = dr; const bool bike = !VSP[d.kind].awd; const float T = VSU[d.kind].tr;
  for (int i = 0; i < 4; i++) { const float a = i < 2 ? d.wf : -d.wr, b = bike ? 0.f : (i & 1) ? d.tx : -d.tx; const V3 q = d.p + d.f * a + d.r * b; const float want = d.air ? -T * 1.1f : clampf((tyreG(q, hdF(d.hd), hdR(d.hd), i < 2 ? d.rF : d.rR, d.tw) - q.y - d.lift) / (d.s * std::max(.5f, d.u.y)), -T * (bike ? 1.2f : 1.6f), T); d.susp[i] += (want - d.susp[i]) * (want > d.susp[i] && !d.air ? 1.f : 1 - std::exp(-dt * (d.air ? 9.f : 45.f))); }
}
static void drivePlay(float dt) {
  Drive& d = dr; const VSpec& Q = VSP[d.kind]; const Rocket& R = cur(); float ix = clampf(stick.x, -1, 1); ix = (ix < 0 ? -1.f : 1.f) * std::pow(std::fabs(ix), 1.3f) * clampf(SAVE.set.sens / 100.f, .7f, 1.4f); ix = clampf(ix, -1, 1);
  shipBasisOn = true; S.boostOn = false; S.sx = S.sy = 0; fireCd = std::max(0.f, fireCd - dt); for (int i = 0; i < 2; i++) mountAnim[i] = 1; if (reloadT > 0) { reloadT -= dt; if (reloadT <= 0) { mount[0] = mount[1] = true; reloadT = 0; } }   // the missiles wait, folded away
  S.energy = clampf(S.energy + R.regen * dt, 0, 1); S.dodgeCd = std::max(0.f, S.dodgeCd - dt); S.invuln = std::max(0.f, S.invuln - dt); S.comboT = std::max(0.f, S.comboT - dt); S.spCd = std::max(0.f, S.spCd - dt); d.hurtCd = std::max(0.f, d.hurtCd - dt); d.bumpCd = std::max(0.f, d.bumpCd - dt); d.rampCd = std::max(0.f, d.rampCd - dt); S.warn = false; S.slip = 0; gTurnW = 0; gRollV = gPitchV = 0;
  d.expo = std::max(0.f, d.expo - dt); if (btnGun && !d.air && d.st == DV_ON) d.expo = 2.6f; d.seenT = std::max(0.f, d.seenT - dt); if (d.seenT <= 0) d.seen = false; else { d.known = shipPos; d.knownV = vel; }
  if (ramp.on) { ramp.t += dt; const V3 q = d.p - ramp.p; if (!ramp.used && (q.dot(ramp.d) > RAMP_L + 3 || (ramp.t > 1.5f && q.len() > 95) || (ramp.t > 1.f && d.hv.len() > 8 && d.hv.norm().dot(ramp.d) < .2f))) { ramp.t = std::max(ramp.t, 13.5f); d.rampCd = std::min(d.rampCd, .5f); } if (ramp.t > 14.f || (ramp.used && ramp.t > ramp.end)) { d.missed = !ramp.used; ramp.on = false; } }   // drove past it: it folds away at once, and the next press throws the vehicle up right where it is
  if (!S.inf && (std::fabs(d.p.x) > 340 * WK || std::fabs(d.p.z) > 370 * WK)) { S.warn = true; const float da = angDiff(std::atan2(d.p.x, d.p.z) - d.hd) * std::min(1.f, dt * 2.f); d.hd += da; d.hv = rotAxis(d.hv, V3(0, 1, 0), da); }
  if (d.st == DV_IN) {   // the plane folds up while it drops the last metres, following the ground
    d.t = std::min(1.f, d.t + dt / DV_TIN); const float e = tsm(0.f, .82f, d.t), v = d.hv.len(); if (v > 1) { const float vt = std::min(v, Q.vmax * .92f), nv = v + (std::max(vt, 14.f) - v) * (1 - std::exp(-dt * 2.6f)); d.hv = d.hv * (nv / v); d.hd += angDiff(std::atan2(-d.hv.x, -d.hv.z) - d.hd) * std::min(1.f, dt * 5); } d.hd -= ix * dt * .9f; d.hv = rotAxis(d.hv, V3(0, 1, 0), -ix * dt * .9f);
    d.p.x += d.hv.x * dt; d.p.z += d.hv.z * dt; const float gy = std::max(vGround(d.p.x, d.p.z), terrIce ? -1e9f : gTP.wl - .5f), T = d.t * DV_TIN, yb = d.y0 + d.vy0 * T * .5f - 4.f * T * T; const float yn = std::max(lerpf(yb, gy + d.cz, e), gy + d.cz); d.vy = clampf((yn - shipPos.y) / std::max(dt, .004f), -40.f, 40.f);
    const V3 f = hdF(d.hd); const float a = 4.f, sF = (vGround(d.p.x + f.x * a, d.p.z + f.z * a) - vGround(d.p.x - f.x * a, d.p.z - f.z * a)) / (2 * a); d.slopeF = sF; const V3 N = terrainN(d.p.x, d.p.z); const float k = 1 - std::exp(-dt * (3.f + 9.f * e)); setAtt(d.f * (1 - k) + (f + V3(0, sF * e, 0)).norm() * k, d.u * (1 - k) + (V3(0, 1, 0) * (1 - e) + N * e).norm() * k);
    d.p.y = yn - d.cz; driveSync(); shipPos.y = yn; { static const float C[5] = {.16f, .34f, .52f, .70f, .86f}; const float t0 = d.t - dt / DV_TIN; for (int i = 0; i < 5; i++) if (t0 < C[i] && d.t >= C[i]) { sClank(.7f + .16f * i); if (i & 1) sServo(300 + 90 * i, 520 + 120 * i, .22f); } }
    if (d.t >= 1) { d.st = DV_ON; d.t = 0; d.vy = -2.6f; d.p.y = vGround(d.p.x, d.p.z); sThud(); noiseHit(900, 120, .35f, .7f, false); toneHit(160, 60, .3f, .4f); for (int i = 0; i < 16; i++) driveDust(d.p + V3(frand() * 5 - 2.5f, .3f, frand() * 5 - 2.5f), 1.4f, d.hv * .3f + V3(frand() * 18 - 9, 2, frand() * 18 - 9)); if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + .45f); if (!d.hintFly) { d.hintFly = true; toast("TO FLY AGAIN", "Jump off a height, or call a RAMP", 3.2f); } }
  } else {
    if (knockV.len2() > .01f) { d.hv += V3(knockV.x, 0, knockV.z) * .35f; knockV = V3(); }
    if (d.sinkT > 0) { d.sinkT += dt; d.hv = d.hv * std::exp(-dt * 2.2f); d.vy += (-3.2f - d.vy) * std::min(1.f, dt * 2.5f); d.p += V3(d.hv.x, d.vy, d.hv.z) * dt; d.p.y = std::max(d.p.y, terrainH(d.p.x, d.p.z)); setAtt((d.f + V3(0, -.35f * dt, 0)).norm(), d.u); if (Q_FX() > 0 && frand() < dt * 30) { PEmit e; e.life = .8f; e.s0 = .6f; e.s1 = 2.2f; e.c0 = gTPal.lava ? 0xffa040 : 0xf0f8ff; e.c1 = gTPal.lava ? 0xff3000 : 0xb8d8ec; e.a = .6f; e.g = 2; pSmoke.emit(V3(d.p.x + frand() * 4 - 2, gTP.wl + .2f, d.p.z + frand() * 4 - 2), 0, 1.5f, 0, e); }
      driveSync(); if (d.sinkT > 2.0f) { driveRescue(); if (S.state != 1) return; driveSync(); } }
    else { driveNear(); driveGround(dt, ix); driveAttitude(dt); if (S.state != 1) return; driveCollide(dt); if (S.state != 1) return; drivePose(dt); driveWheels(dt); driveSync();
      const float g = terrainH(d.p.x, d.p.z); if (!terrIce && d.p.y + d.H * .42f < gTP.wl && g < gTP.wl) { d.sinkT = .01f; d.air = false; d.driftT = 0; sWhoosh(); noiseHit(1800, 200, .8f, .7f, false); for (int i = 0; i < 6; i++) impactFx(V3(d.p.x + frand() * 6 - 3, gTP.wl, d.p.z + frand() * 6 - 3), 2); toast(gTPal.lava ? "INTO THE LAVA" : "SINKING", "", 1.4f); }
      d.safeCd -= dt; if (!d.air && d.safeCd <= 0 && !d.wet && dryAt(d.p.x, d.p.z, 1.6f) && terrainN(d.p.x, d.p.z).y > .86f) { d.safeCd = .5f; d.safeP = d.p; d.safeHd = d.hd; d.safeOn = true; }
      if (ramp.on && !d.air) { const float a = (d.p - ramp.p).dot(ramp.d), b = (d.p - ramp.p).dot(ramp.r); if (a > RAMP_L * .55f && a < RAMP_L + 3 && std::fabs(b) < RAMP_W + 1 && d.hv.dot(ramp.d) > 1 && !ramp.used) { ramp.used = true; ramp.end = ramp.t + 2.5f; const float al = std::max(30.f, d.hv.dot(ramp.d)); d.hv = ramp.d * al; d.p.y = std::max(d.p.y, ramp.g0 + RAMP_H); driveLaunch(24.f); } else if (a > -6 && a < RAMP_L && std::fabs(b) < RAMP_W && d.hv.dot(ramp.d) > 0 && d.hv.len() < 16) d.hv += ramp.d * (22.f * dt); } }
    // slides that count
    if (!d.air && d.slip > .24f && d.hv.len() > 15 && !d.wet && VSP[d.kind].awd) { d.driftT += dt; d.driftP += dt * (60 + 3 * d.hv.len()); } else { if (d.driftT > 1.1f && !d.air) stunt("DRIFT", (int)(d.driftP / 10) * 10); d.driftT = d.driftP = 0; }
  }
  // what the wheels, engine and gun do
  { const float vf = d.hv.dot(hdF(d.hd)), v = d.hv.len(); const float ws = btnGas && !d.air && std::fabs(d.ax) > 4 && v < 9 ? 9.f : 0; d.spin[0] = std::fmod(d.spin[0] + vf / d.s * dt, 6283.f); d.spin[1] = std::fmod(d.spin[1] + ((d.air && btnGas ? std::max(vf, 34.f) : vf) + ws) / d.s * dt, 6283.f);
    static const float GR[6] = {0, .17f, .33f, .52f, .75f, 1.02f}; const float k = clampf(std::fabs(vf) / Q.vmax, 0.f, 1.f); int g = 1; while (g < 5 && k > GR[g]) g++; if (g < d.gear && k > GR[g] - .035f && d.gear <= 5) g = d.gear; if (d.kind == VK_FUTURE) g = 1; if (g != d.gear) { if (g > d.gear && btnGas) noiseHit(900, 300, .07f, .16f, false); d.gear = g; } const float lo = d.kind == VK_FUTURE ? 0.f : GR[g - 1], hi = d.kind == VK_FUTURE ? 1.f : GR[g]; float want = clampf(.18f + .82f * (k - lo * .55f) / std::max(.05f, hi - lo * .55f), .16f, 1.f); if (d.st == DV_ON && btnGas) want = std::max(want, d.air ? 1.f : .42f); if (!btnGas) want *= .82f; d.rpm += (want - d.rpm) * std::min(1.f, dt * 9);
    d.skid += ((!d.air && d.st == DV_ON ? clampf((d.slip - .16f) * 3.2f, 0.f, 1.f) * clampf(v / 12.f, 0.f, 1.f) : 0.f) - d.skid) * std::min(1.f, dt * 10);
    const V3 aim = lockOn ? (lockPos + lockVel * (lockDist / 360.f) - shipPos).norm() : d.f; const float lx = aim.dot(d.r), ly = aim.dot(d.u), lz = aim.dot(d.f); const float wy = lockOn ? std::atan2(lx, lz) : 0.f, wp = lockOn ? std::asin(clampf(ly, -.25f, .98f)) : 0.f; d.gYaw += clampf(angDiff(wy - d.gYaw), -6 * dt, 6 * dt); d.gPit += clampf(wp - d.gPit, -5 * dt, 5 * dt); }
  if (S.state != 1) return; modeTick(dt); if (S.state != 1) return; S.grounded = !d.air; S.throttle = std::max(S.throttle, .6f);
  shipVisible = SAVE.set.cam != 2 && !(d.st == DV_ON && S.invuln > 0 && (int)std::floor(S.t * 18) % 2 == 0);
  { const float on = nightK > .5f ? 1.f : 0.f; env.pl1 = shipPos + d.f * (d.len * .5f + 11.f) + V3(0, 1.5f, 0); env.pi1 = 1.9f * on; env.pr1 = 40.f; engLightC = V3(1.f, .92f, .74f); }   // headlights on moonlit maps
  if (S.clearT > 0) { S.clearT -= dt; if (S.clearT <= 0) { if (S.mode == MD_CAMPAIGN) openResults(); else nextLevel(); } }
}
static M4 vehBody() { M4 m; m.m[0] = dr.r.x; m.m[1] = dr.r.y; m.m[2] = dr.r.z; m.m[4] = dr.f.x; m.m[5] = dr.f.y; m.m[6] = dr.f.z; m.m[8] = dr.u.x; m.m[9] = dr.u.y; m.m[10] = dr.u.z; m.m[12] = shipPos.x; m.m[13] = shipPos.y; m.m[14] = shipPos.z; return m; }   // x right, y forward, z up, world metres, centred on shipPos
// ---------- the meshes of the vehicle in use (vehdraw.inc builds and draws them)
struct VMesh { Mesh a, r, glow, gun, fork, wheel[2], wglow, glass, inr, swh, axle[2], link[4]; std::vector<VWheel> wh; std::vector<V3> hull; V3 gunP, forkO, forkAx, swP, swAx, bay; float s = 1, muzzle = 1, H = 1; float tw = .2f; bool bike = false; int key = -1, epoch = -1; };
static VMesh vm; static const std::vector<V3>& vHull() { return vm.hull; } static void vehFxReset(); static void updateVehFx(float dt); static void vehPrepare(int kind);
static V3 vehGunAt() { const V3 l((vm.bike ? 0.f : vm.gunP.x) * vm.s, vm.gunP.y * vm.s, vm.gunP.z * vm.s - dr.cz); return shipPos + dr.r * l.x + dr.f * l.y + dr.u * l.z; }   // where the gun sits
