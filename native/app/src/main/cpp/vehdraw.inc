// ---- vehdraw.inc: how the ground vehicle looks. Meshes of the plane's own vehicle, the folding between plane and vehicle, wheels on their springs, dust, tyre
// tracks, the ramp, and the camera that drives along. The numbers come from drive.inc.
static WreckSet wreckVeh; static Mesh rampMesh; static int rampEpoch = -1;
static void mSplit(const std::vector<Vert>& in, int axis, float at, std::vector<Vert>& lo, std::vector<Vert>& hi) {   // cut the triangles at a plane
  auto g = [&](const Vert& v) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }; auto mix = [&](const Vert& p, const Vert& q) { const float t = (at - g(p)) / (g(q) - g(p)); Vert m = p; m.x = lerpf(p.x, q.x, t); m.y = lerpf(p.y, q.y, t); m.z = lerpf(p.z, q.z, t); m.nx = lerpf(p.nx, q.nx, t); m.ny = lerpf(p.ny, q.ny, t); m.nz = lerpf(p.nz, q.nz, t); m.u = lerpf(p.u, q.u, t); m.v = lerpf(p.v, q.v, t); return m; };
  for (size_t i = 0; i + 2 < in.size(); i += 3) { const Vert* v = &in[i]; int n = 0; for (int k = 0; k < 3; k++) n += g(v[k]) > at; if (n == 0 || n == 3) { std::vector<Vert>& o = n ? hi : lo; o.push_back(v[0]); o.push_back(v[1]); o.push_back(v[2]); continue; }
    int s = 0; for (int k = 0; k < 3; k++) if ((g(v[k]) > at) == (n == 1)) s = k; const Vert &a = v[s], &b = v[(s + 1) % 3], &c = v[(s + 2) % 3], p = mix(a, b), q = mix(a, c); std::vector<Vert>&one = n == 1 ? hi : lo, &two = n == 1 ? lo : hi; for (const Vert& w : {a, p, q}) one.push_back(w); for (const Vert& w : {p, b, c, p, c, q}) two.push_back(w); }
}
#include "morph.inc"
static void vehFree() { for (Mesh* m : {&vm.a, &vm.r, &vm.glow, &vm.gun, &vm.fork, &vm.wheel[0], &vm.wheel[1], &vm.wglow, &vm.glass, &vm.inr, &vm.swh, &vm.axle[0], &vm.axle[1], &vm.link[0], &vm.link[1], &vm.link[2], &vm.link[3]}) m->release(); morphFree(); }
static void vehForgetGl() { vm = VMesh(); mParts.clear(); for (Mesh& m : wreckVeh.m) m = Mesh(); wreckVeh.epoch = -1; rampMesh = Mesh(); }
static void vehPrepare(int kind) {   // built when a run starts, together with the wreck pieces, so pressing the key costs nothing
  const int key = (int)((uint32_t)lookKeyX(kind, -1, -1) * 31u + (uint32_t)SAVE.size); if (vm.key == key && vm.epoch == glEpoch) return; vehFree(); for (WreckBit& b : wreck) if (b.set == &wreckVeh) b.life = 0; vm = VMesh(); vm.key = key; vm.epoch = glEpoch;
  const Look L = composeLook(kind); VehGeo G; buildVehicle(kind, L, G); const float k = clampf(shipK(), .7f, 1.4f); vm.s = G.s * k; vm.H = G.H * vm.s; vm.gunP = G.gunP; vm.forkO = G.forkO; vm.forkAx = G.forkAx; vm.muzzle = G.muzzle; vm.bike = G.bike; vm.wh = G.wh;
  vm.a = makeMesh(G.a); vm.r = makeMesh(G.r); vm.glow = makeMesh(G.glow); vm.gun = makeMesh(G.gun); vm.fork = makeMesh(G.fork); vm.wheel[0] = makeMesh(G.wheel[0]); vm.wheel[1] = makeMesh(G.wheel[1]); vm.wglow = makeMesh(G.wglow); vm.glass = makeMesh(G.glass); vm.inr = makeMesh(G.inr); vm.swh = makeMesh(G.swh); for (int i = 0; i < 2; i++) vm.axle[i] = makeMesh(G.axle[i]); for (int i = 0; i < 4; i++) vm.link[i] = makeMesh(G.link[i]); vm.swP = G.swP; vm.swAx = G.swAx; vm.bay = G.bay;
  {   // the outline that touches the land and things: the lowest point of the body in each part of its length, left, middle and right, and four points of the roof
    float y0 = 1e9f, y1 = -1e9f; const auto each = [&](const std::function<void(V3)>& f) { for (auto* o : {&G.a, &G.r, &G.fork}) for (const Vert& q : *o) f(V3(q.x, q.y, q.z) * vm.s); }; float hx = 0, top = 0; each([&](V3 q) { y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); hx = std::max(hx, std::fabs(q.x)); top = std::max(top, q.z); });
    const int NY = vm.bike ? 7 : 9, NX = vm.bike ? 1 : 3; std::vector<V3> lo(NY * NX, V3(0, 0, 1e9f)); std::vector<float> wx(NY * NX, 0.f); each([&](V3 q) { const int j = std::min(NY - 1, (int)((q.y - y0) / (y1 - y0) * NY)), i = NX == 1 ? 0 : std::min(2, (int)((q.x + hx) / (2 * hx) * 3)); V3& l = lo[j * NX + i]; if (q.z < l.z) l = q; if (q.z < vm.H * .6f) wx[j * NX + i] = std::max(wx[j * NX + i], std::fabs(q.x)); });
    vm.hull.clear(); for (int k = 0; k < NY * NX; k++) { V3 q = lo[k]; if (q.z > 1e8f) continue; if (k / NX == 0) q.y = y0; if (k / NX == NY - 1) q.y = y1; if (NX == 3 && k % 3 != 1) q.x = (k % 3 ? 1.f : -1.f) * wx[k]; if (vm.bike) q.x = 0; vm.hull.push_back(q); } for (int i = 0; i < 4; i++) vm.hull.push_back(V3((i & 1 ? .6f : -.6f) * hx, i & 2 ? y1 * .4f : y0 * .4f, top * .97f)); vm.tw = 0; for (const Vert& q : G.wheel[0]) vm.tw = std::max(vm.tw, std::fabs(q.x) * vm.s); }
  for (auto* o : {&G.axle[0], &G.axle[1], &G.link[0], &G.link[1], &G.link[2], &G.link[3]}) G.a.insert(G.a.end(), o->begin(), o->end()); for (Vert& q : G.swh) { q.x += G.swP.x; q.y += G.swP.y; q.z += G.swP.z; } G.inr.insert(G.inr.end(), G.swh.begin(), G.swh.end());   // from here on one solid body, for the wreck and the change
  // everything of the vehicle in world metres round its centre; everything of the plane too
  const float cz = .45f * vm.H; std::vector<Vert> v; for (auto* o : {&G.a, &G.r, &G.fork, &G.glass}) v.insert(v.end(), o->begin(), o->end()); for (Vert q : G.gun) { q.x += G.gunP.x; q.y += G.gunP.y; q.z += G.gunP.z; v.push_back(q); }
  { std::vector<Vert> w = v; for (const VWheel& h : G.wh) for (Vert q : G.wheel[h.mesh]) { q.x += h.x; q.y += h.y; q.z += h.r; w.push_back(q); } for (Vert& q : w) q.z -= cz / vm.s; wreckTear(wreckVeh, w); }
  morphBuild(kind, L, G);
}
static void vehLoad(int kind) {   // sizes for the driving, from the model
  vehPrepare(kind); dr.s = vm.s; dr.H = vm.H; dr.cz = .45f * vm.H; float yf = -1e9f, yb = 1e9f, x = 0; for (const VWheel& w : vm.wh) { yf = std::max(yf, w.y); yb = std::min(yb, w.y); x = std::max(x, w.x); } dr.wf = yf * vm.s; dr.wr = -yb * vm.s; dr.tx = std::max(.55f, x * vm.s); dr.len = (yf - yb) * vm.s * 1.6f; dr.rF = vm.wh.front().r * vm.s; dr.rR = vm.wh.back().r * vm.s; dr.tw = vm.bike ? 0.f : vm.tw * .8f;
  dr.y0b = 1e9f; dr.y1b = -1e9f; dr.hw = vm.bike ? .80f : dr.tx + vm.tw; for (const V3& q : vm.hull) { dr.y0b = std::min(dr.y0b, q.y); dr.y1b = std::max(dr.y1b, q.y); } dr.y0b = std::min(dr.y0b, -dr.wr - dr.rR); dr.y1b = std::max(dr.y1b, dr.wf + dr.rF);
}
static void vGlassOn() { Mat g; g.vc = g.metal = g.skin = true; g.alpha = .20f; g.blend = true; g.cullBack = true; setMat(g); glEnable(GL_CULL_FACE); glCullFace(GL_BACK); }   // clear panes with the sky and the sun lying on them
static void vGlassOff() { glDisable(GL_CULL_FACE); }
static void drawVehicle(bool lights) {
  const M4 M = mul(vehBody(), mul(mTrans(0, 0, -dr.cz), mScale(vm.s, vm.s, vm.s))); Mat a; a.vc = a.metal = a.skin = true; setMat(a); drawMesh(vm.a, M);
  const float st = -dr.steer * (vm.bike ? 1.f : 1.15f); const M4 F = vm.bike ? plHinge(vm.forkAx, st, vm.forkO) : M4(); if (vm.fork.vbo) drawMesh(vm.fork, mul(M, F));
  std::vector<M4> wm; for (size_t i = 0; i < vm.wh.size(); i++) { const VWheel& w = vm.wh[i]; const int sd = w.x > 0 ? 1 : 0; const float fr = clampf((w.y * vm.s + dr.wr) / (dr.wf + dr.wr), 0.f, 1.f), sus = lerpf(dr.susp[2 + sd], dr.susp[sd], fr); M4 W = mTrans(w.x, w.y, w.r + sus); if (w.steer) W = vm.bike ? mul(F, W) : mul(W, mRotZ(st)); W = mul(M, mul(W, mRotX(-dr.spin[w.steer ? 0 : 1] / w.r))); drawMesh(vm.wheel[w.mesh], W); wm.push_back(W); }
  { const float py = vm.bike ? 0.f : dr.gYaw; drawMesh(vm.gun, mul(M, mul(mTrans(vm.gunP.x * (vm.bike ? 0.f : 1.f), vm.gunP.y, vm.gunP.z), mul(mRotZ(-py), mRotX(dr.gPit * (vm.bike ? .35f : 1.f)))))); }
  if (vm.axle[0].vbo) for (int q = 0; q < 2; q++) { const float l = dr.susp[q * 2], c = dr.susp[q * 2 + 1], zc = .86f, w = dr.tx / vm.s; drawMesh(vm.axle[q], mul(M, mul(mTrans(0, 0, zc + (l + c) * .5f), mul(mRotY(-std::atan2(c - l, 2 * w)), mTrans(0, 0, -zc))))); for (int k = 0; k < 2; k++) drawMesh(vm.link[q * 2 + k], mul(M, mul(mTrans(0, 0, 1.62f), mul(mScale(1, 1, (.74f - (k ? c : l)) / .74f), mTrans(0, 0, -1.62f))))); }   // the live axles tilt with their wheels, the springs shorten and stretch
  const V3 toCam = camPos - shipPos; const bool blind = dr.kind == VK_TRUCK && -toCam.dot(dr.f) > .92f * std::sqrt(toCam.dot(dr.f) * toCam.dot(dr.f) + toCam.dot(dr.r) * toCam.dot(dr.r));   // the truck has no rear window: from straight behind nobody sees in
  if (vm.inr.vbo && !inShadow && !blind && toCam.len() < 60) { drawMesh(vm.inr, M); drawMesh(vm.swh, mul(M, mul(mTrans(vm.swP.x, vm.swP.y, vm.swP.z), plHinge(vm.swAx, -dr.steer * 4.2f, V3())))); }
  Mat r; r.vc = r.metal = r.skin = true; r.emis = rgbV(shipAccC) * .05f; setMat(r); drawMesh(vm.r, M);
  if (lights && !inShadow) { Mat g; g.vc = g.unlit = true; setMat(g); drawMesh(vm.glow, M); if (vm.wglow.vbo) for (const M4& W : wm) drawMesh(vm.wglow, W); setMat(a); }
  if (vm.glass.vbo && !inShadow) { vGlassOn(); drawMesh(vm.glass, M); vGlassOff(); setMat(a); }
}
static bool vehShown() { return dr.st != DV_PLANE && (S.state == 1 || S.state == 2); }
static void drawPlayer(const M4& base, float flameL, bool on) {   // the player, whatever shape it has just now
  if (dr.st != DV_PLANE && vm.epoch != glEpoch) vehPrepare(dr.kind);
  if (dr.st == DV_PLANE || S.state == 3) { drawShipModel(base, flameL, on); return; }
  if (dr.st == DV_ON) { drawVehicle(on); return; }
  if (dr.st == DV_OUT) { dr.f = fwdV; dr.r = rgtV; dr.u = upV; if (dr.t > .999f) { drawShipModel(base, flameL, on); return; } drawMorph(1.f - dr.t, on); return; }
  drawMorph(dr.t, on);
}
static void wreckVehicle() { wreckSpawn(wreckVeh, mul(vehBody(), mScale(vm.s, vm.s, vm.s)), vel + V3(0, 9, 0), false, 1.f); }
// ---------- dust, spray, tracks
static void driveDust(V3 p, float k, V3 v) {   // lit puffs in the colour of the ground they were torn from; spray in water, powder on snow
  const float q = Q(); if (q <= 0) return; const float g = gH(p.x, p.z); const bool wet = !terrIce && terrainH(p.x, p.z) < gTP.wl; const uint32_t c0 = wet ? 0xeaf4fa : groundTint(p, .55f); PEmit e;
  e.life = (wet ? .6f : .9f) + vr() * .9f; e.s0 = 1.5f * k; e.s1 = (6.f + 4.f * vr()) * k; e.ease = true; e.spin = .8f; e.c0 = c0; e.c1 = wet ? 0xd6e6f0 : plMix(c0, 0xd8d0c4, .30f); e.a = std::min(.8f, (wet ? .6f : .46f) * k); e.g = wet ? -10.f : .4f; e.drag = 1.9f; if (wet) e.stretch = .8f;
  pSmoke.emit(V3(p.x, std::max(p.y, g + .3f), p.z), v.x + vr() * 2 - 1, v.y + 1.4f + vr() * 2.2f, v.z + vr() * 2 - 1, e);
  if (!wet && vr() < .30f) { PEmit s; s.life = .5f + vr() * .3f; s.s0 = s.s1 = .16f + .12f * vr(); s.c0 = s.c1 = plMix(c0, 0x2a241c, .6f); s.a = .95f; s.pw = .4f; s.g = -20; pSmoke.emit(p, v.x * .8f + vr() * 6 - 3, 4 + vr() * 6, v.z * .8f + vr() * 6 - 3, s); }   // clods
}
struct TrackPt { V3 p, s; float a, age; bool brk; }; static std::vector<TrackPt> vTracks[2];
static void vehFxReset() { pDust.p.clear(); vTracks[0].clear(); vTracks[1].clear(); }
static void updateVehFx(float dt) {
  for (auto& T : vTracks) { size_t w = 0; for (size_t i = 0; i < T.size(); i++) { T[i].age += dt; if (T[i].age < 7.f) T[w++] = T[i]; } T.resize(w); }
  if (ramp.on && !driving()) { ramp.t += dt; if (ramp.t > 14.f || (ramp.used && ramp.t > ramp.end)) ramp.on = false; }
  if (S.state == 1 && dr.st == DV_PLANE && !dr.hinted && S.t > 0) { static float near = 0; near = canDrive() ? near + dt : 0; if (near > .4f) { dr.hinted = true; toast("PRESS DRIVE", std::string("Your plane becomes a ") + VSP[SAVE.rocket % RK_N].name, 2.4f); } }
  if (S.state != 1 || dr.st == DV_PLANE) return; const float v = dr.hv.len(), q = Q();
  if (dr.st == DV_IN || dr.st == DV_OUT) {   // while it folds: hydraulic steam from the joints, a few sparks where metal slides on metal
    if (dr.t > .06f && dr.t < .80f) { const V3 X = rgtV, F = fwdV, U_ = upV, at = shipPos + X * ((vr() - .5f) * 5.f) + F * ((vr() - .5f) * 6.f) + U_ * (.4f * vr());
      if (vr() < dt * 22.f * q) { const V3 d = (X * (vr() * 2 - 1) + U_ * .5f).norm(); PEmit s; s.life = .5f + .3f * vr(); s.s0 = .3f; s.s1 = 2.4f; s.ease = true; s.spin = 1.f; s.c0 = 0xe8ecf0; s.c1 = 0xc8ced4; s.a = .34f; s.drag = 3.f; pSmoke.emit(at, vel.x * .85f + d.x * 6, vel.y * .85f + d.y * 6, vel.z * .85f + d.z * 6, s); }
      if (vr() < dt * 9.f * q) for (int i = 0; i < 4; i++) { const V3 d = vDir(-.3f); PEmit s; s.life = .2f + .25f * vr(); s.s0 = .15f; s.s1 = .05f; s.stretch = .03f; s.c0 = 0xffe2a0; s.c1 = 0xff6a20; s.g = -20; s.drag = 1.f; pGlow.emit(at, vel.x + d.x * 14, vel.y + d.y * 14, vel.z + d.z * 14, s); } }
    return; }
  if (dr.st != DV_ON) return; const V3 f = hdF(dr.hd), r = hdR(dr.hd); static bool gap = true; if (dr.air || dr.sinkT > 0) { gap = true; return; }
  const V3 rear = dr.p - f * dr.wr; const float tx = vm.bike ? 0.f : dr.tx, sl = clampf((dr.slip - .12f) * 3.f, 0.f, 1.f); static float acc = 0; acc += dt * q * (v > 3 ? 5.f + v * .42f + sl * 34.f : 0.f) * (terrIce ? .5f : 1.f) + (btnGas && v < 10 ? dt * q * 14 : 0); while (acc >= 1) { acc -= 1; const float s = frand() < .5f ? -1.f : 1.f; const V3 p = rear + r * (s * tx) - f * (frand() * v * dt); driveDust(V3(p.x, vGround(p.x, p.z) + .25f, p.z), .55f + .35f * sl + v * .006f + (dr.kind == VK_MONSTER || dr.kind == VK_TRUCK ? .3f : 0.f), dr.hv * .48f - f * (btnGas ? 4.f : 1.f)); }
  static float dist = 0; dist += v * dt; if (dist > 1.1f + v * .02f && !dr.wet && rampH(dr.p.x, dr.p.z) < -1e8f) { dist = 0; for (int k = 0; k < (vm.bike ? 1 : 2); k++) { const V3 p = rear + r * ((k ? 1.f : -1.f) * tx); if (vTracks[k].size() > 110) vTracks[k].erase(vTracks[k].begin()); vTracks[k].push_back({V3(p.x, vGround(p.x, p.z) + .16f, p.z), r, .34f + .42f * sl, 0, gap}); } gap = false; }
}
static void drawTracks() {   // two dark lines pressed into the ground behind the wheels. Runs inside the particle pass.
  if (vTracks[0].size() < 2) return; static std::vector<PVert> v; static GLuint vb = 0; static int ep = -1; if (ep != glEpoch) { vb = 0; ep = glEpoch; } v.clear(); const uint32_t c = landId() == 2 ? 0x6a7c90 : landId() == 1 || landId() == 7 ? 0x5a4028 : 0x1c1610; const uint8_t R = c >> 16, G = (c >> 8) & 255, B = c & 255; const float hw = (vm.bike ? .22f : dr.kind == VK_MONSTER ? .62f : dr.kind == VK_TRUCK ? .46f : .30f);
  for (auto& T : vTracks) for (size_t i = 0; i + 1 < T.size(); i++) { const TrackPt &a = T[i], &b = T[i + 1]; if (b.brk || a.p.dist(b.p) > 9) continue; auto al = [&](const TrackPt& t) { return (uint8_t)(255 * t.a * clampf((7.f - t.age) / 3.f, 0.f, 1.f) * clampf(1.4f - t.p.dist(camPos) / 130.f, 0.f, 1.f)); }; const uint8_t A0 = al(a), A1 = al(b); if (!A0 && !A1) continue; const V3 s0 = a.s * hw, s1 = b.s * hw, lift(0, .03f, 0);
    PVert p0{a.p.x - s0.x, a.p.y, a.p.z - s0.z, 0, .5f, R, G, B, A0}, p1{a.p.x + s0.x, a.p.y, a.p.z + s0.z, 1, .5f, R, G, B, A0}, p2{b.p.x + s1.x, b.p.y, b.p.z + s1.z, 1, .5f, R, G, B, A1}, p3{b.p.x - s1.x, b.p.y, b.p.z - s1.z, 0, .5f, R, G, B, A1}; for (const PVert& q : {p0, p1, p2, p0, p2, p3}) v.push_back(q); }
  if (v.empty()) return; if (!vb) glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(PVert), v.data(), GL_STREAM_DRAW); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PVert), (void*)20);
  glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-3.f, -12.f); glBindTexture(GL_TEXTURE_2D, tGlow); sceneBlend(false); glUniform1f(uLoc(progP, "u_gain"), 1.f); glDrawArrays(GL_TRIANGLES, 0, (int)v.size()); drawCalls++; glDisable(GL_POLYGON_OFFSET_FILL);
}
static void drawRamp() {
  if (!ramp.on) return; if (rampEpoch != glEpoch || !rampMesh.vbo) { rampEpoch = glEpoch; std::vector<Vert> v; const int N = 14; auto H = [](float a) { const float k = a / RAMP_L; return RAMP_H * (.30f * k + .70f * k * k); };   // along +Y, up +Z
      for (int i = 0; i < N; i++) { const float a = RAMP_L * i / N, b = RAMP_L * (i + 1) / N, za = H(a), zb = H(b); const uint32_t c = 0x5c636b; { Finish f(PF_BARE); pushTri(v, V3(-RAMP_W, a, za), V3(RAMP_W, a, za), V3(RAMP_W, b, zb), c); pushTri(v, V3(-RAMP_W, a, za), V3(RAMP_W, b, zb), V3(-RAMP_W, b, zb), c); } Finish g(PF_PAINT); for (int s = -1; s <= 1; s += 2) { const uint32_t h = i & 1 ? 0xf0b020 : 0x17181a; plBox(v, s * (RAMP_W - .55f), a, za + .02f, s * RAMP_W, b, zb + .16f, h); pushTri(v, V3(s * RAMP_W, a, -2), V3(s * RAMP_W, b, -2), V3(s * RAMP_W, b, zb), 0x3a4047); pushTri(v, V3(s * RAMP_W, a, -2), V3(s * RAMP_W, b, zb), V3(s * RAMP_W, a, za), 0x3a4047); }
        { Finish m(PF_MATT); for (int k = -1; k <= 1; k++) plBox(v, k * 2.4f - .5f, a + .2f, za + .03f, k * 2.4f + .5f, a + .42f, za + .10f, 0x23272b); } }
      for (int k = 0; k < 3; k++) { const float y = 5.f + k * 3.4f, z = H(y) + .12f; emitSlab(v, Poly{{0, y + 1.5f}, {1.5f, y}, {1.5f, y - .8f}, {0, y + .7f}}, z, z + .05f, 0, 0xffc838, 0); emitSlab(v, Poly{{0, y + 1.5f}, {-1.5f, y}, {-1.5f, y - .8f}, {0, y + .7f}}, z, z + .05f, 0, 0xffc838, 0); }
      { Finish f(PF_BARE); for (int s = -1; s <= 1; s++) { vTube(v, V3(s * (RAMP_W - .4f), RAMP_L - .5f, -2), V3(s * (RAMP_W - .4f), RAMP_L - .5f, RAMP_H - .3f), .22f, 12, 0x8a9097); vTube(v, V3(s * (RAMP_W - .4f), RAMP_L * .55f, -2), V3(s * (RAMP_W - .4f), RAMP_L - .5f, RAMP_H - .5f), .16f, 10, 0x6a7077); } vTube(v, V3(-RAMP_W, RAMP_L - .1f, RAMP_H - .15f), V3(RAMP_W, RAMP_L - .1f, RAMP_H - .15f), .18f, 12, 0xc82a1c); }
      plFinish(v); rampMesh = makeMesh(v); }
  const float up = clampf(ramp.t / .45f, 0.f, 1.f) * (ramp.used ? clampf((ramp.end - ramp.t) / .5f, 0.f, 1.f) : clampf((14.f - ramp.t) / .5f, 0.f, 1.f)); M4 m; m.m[0] = ramp.r.x; m.m[2] = ramp.r.z; m.m[4] = ramp.d.x; m.m[5] = 0; m.m[6] = ramp.d.z; m.m[8] = 0; m.m[9] = std::max(.02f, up); m.m[10] = 0; m.m[12] = ramp.p.x; m.m[13] = ramp.g0; m.m[14] = ramp.p.z; Mat a; a.vc = a.metal = a.skin = true; setMat(a); drawMesh(rampMesh, m);
}
// ---------- camera
static V3 vCamP, vCamL, vCamD(0, 0, -1); static float vCamK = 0;
static void driveCamera(float dt) {
  const float L = clampf(dr.len, 5.5f, 13.f), v = dr.hv.len(); if (dr.st == DV_IN && dr.t < .02f) { vCamP = camPos; vCamL = camLook; vCamD = V3(camFwd.x, 0, camFwd.z).norm(); vCamK = 0; } vCamK = std::min(1.f, vCamK + dt * .8f);
  V3 want = hdF(dr.hd); if (v > 5) want = (want * (dr.air ? .1f : .55f) + dr.hv.norm() * (dr.air ? .9f : .45f)).norm(); if (S.snap) { vCamD = want; vCamK = 1; } vCamD = (vCamD + (want - vCamD) * (1 - std::exp(-dt * (dr.air ? 1.8f : 4.2f)))); vCamD.y = 0; vCamD = vCamD.norm();
  int cm = SAVE.set.cam; const V3 Y(0, 1, 0), p = shipPos; float back = 5.2f + L * 1.02f + v * .035f, up = 2.1f + L * .29f, look = 9.f + v * .10f; V3 tp, tl; float fov = 60 + v * .20f; if (dr.st == DV_IN) { back += 4 * (1 - dr.t); up += 2 * (1 - dr.t); }
  if (cm == 1) { back *= 1.6f; up *= 1.7f; } if (dr.air) { up += 1.2f; }
  if (cm == 2) { tp = p + dr.u * (dr.H * .62f) + dr.f * (vm.bike ? .15f : dr.len * .10f); tl = tp + dr.f * 40.f; camUp = (Y * .5f + dr.u * .5f).norm(); fov = 74; } else if (cm == 3) { tp = p - vCamD * 13.f + Y * 38.f; tl = p + vCamD * 4.f; } else if (cm == 4) { const float a = dr.hd + S.orbYaw, pt = .22f + S.orbPit; tp = p + V3(std::sin(a) * std::cos(pt), std::sin(pt), std::cos(a) * std::cos(pt)) * (back + 3); tl = p + Y; }
  else { tp = p - vCamD * back + Y * up; tl = p + vCamD * look + Y * (.9f + dr.H * .22f); if (!dr.air) { const float a = gH(p.x + vCamD.x * 24, p.z + vCamD.z * 24) - gH(p.x, p.z); tl.y += clampf(a * .35f, -5.f, 6.f); } }
  if (cm < 2) for (Chunk* ch : chunks) for (const TreeCell& c : ch->trees) { if (std::hypot(c.c.x - tp.x, c.c.z - tp.z) > c.r + 8) continue;   // stay out of the tree tops
      for (const TInst& t : c.t) { if (t.kind == TR_BUSH || tp.y > t.pos.y + t.h || tp.y < t.pos.y + t.h * .12f) continue; const float dx = tp.x - t.pos.x, dz = tp.z - t.pos.z, d = std::hypot(dx, dz), Rr = std::min(7.f, t.w * .46f); if (d < Rr && d > .01f) { const float sd = dx * vCamD.z - dz * vCamD.x > 0 ? 1.f : -1.f, m = Rr - d; tp.x += vCamD.z * sd * m; tp.z -= vCamD.x * sd * m; } } }
  if (S.snap) { vCamP = tp; vCamL = tl; S.snap = false; } const float k = cm == 2 ? 1.f : 1 - std::exp(-dt * (4.f + 6.f * vCamK)), k2 = cm == 2 ? 1.f : 1 - std::exp(-dt * (4.f + 8.f * vCamK)); const V3 mv = cm == 2 ? V3() : dr.hv * dt * vCamK * .92f; vCamP = (vCamP + mv) * (1 - k) + tp * k; vCamL = (vCamL + mv) * (1 - k2) + tl * k2;
  camPos = vCamP; camLook = vCamL; if (cm != 2) { for (int q = 0; q <= 3; q++) { const V3 c = camPos + (p - camPos) * (q * .25f); const float def = vGround(c.x, c.z) + 1.7f - .3f * q - c.y; if (def > 0) camPos.y += def / (1 - q * .25f); } if (!terrIce) camPos.y = std::max(camPos.y, gTP.wl + 1.4f);
    for (int it = 0; it < 6; it++) { bool in = false; for (Chunk* ch : chunks) { for (const AABB& b : ch->ob) if (camPos.x > b.x0 - .6f && camPos.x < b.x1 + .6f && camPos.y > b.y0 - .6f && camPos.y < b.y1 + .6f && camPos.z > b.z0 - .6f && camPos.z < b.z1 + .6f) { in = true; break; } if (in) break; } if (!in) break; camPos = p + (camPos - p) * .6f; } }
  if (!S.pause) cameraRumble(dt, dr.air ? .05f : .06f + clampf(v / 90.f, 0.f, 1.f) * .55f + dr.skid * .15f); camFwd = (camLook - camPos).norm(); camFov = lerpf(camFov, fov, std::min(1.f, dt * 4)); chP = camPos; chL = camLook; chF = (vCamD + V3(0, .1f, 0)).norm(); chU = V3(0, 1, 0);   // the flying camera takes over from here
}
