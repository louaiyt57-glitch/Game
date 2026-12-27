// ---- jetfx.inc: what high speed does to the air. Engine plumes, wingtip vapour trails, the condensation cone near the speed of sound, speed-dependent lens.
// ---------- exhaust plumes (every jet and missile): collected while the planes are drawn, rendered together afterwards
static const float FIRE_R = 1.75f;   // how far the flame may reach sideways, in nozzle radii
struct Plume { V3 o, ax, col, tail; float r, len, heat, seed; };
static std::vector<Plume> plumes; static Mesh hullMesh, coneMesh; static int jfEpoch = -1;
static V3 fireCol(V3 c) { c = sq3(c); const float l = c.x * .3f + c.y * .59f + c.z * .11f; c = V3(std::max(0.f, l + (c.x - l) * 1.35f), std::max(0.f, l + (c.y - l) * 1.35f), std::max(0.f, l + (c.z - l) * 1.35f)); return c * (1.f / std::max(.05f, std::max(c.x, std::max(c.y, c.z)))); }   // pure colour, full brightness
static V3 fireTail(V3 c) { return V3(c.x * .95f, c.y * .50f, c.z * .55f); }   // cooling gas: deeper and redder
static void addPlume(const M4& m, float x, float y, float z, float r, float len, V3 col, float heat, const V3* tail) {   // nozzle in model space, flame along the model's -Y
  if (plumes.size() >= 48) return; const float k = V3(m.m[4], m.m[5], m.m[6]).len(); Plume p; p.o = V3(m.m[0] * x + m.m[4] * y + m.m[8] * z + m.m[12], m.m[1] * x + m.m[5] * y + m.m[9] * z + m.m[13], m.m[2] * x + m.m[6] * y + m.m[10] * z + m.m[14]);
  p.ax = V3(-m.m[4], -m.m[5], -m.m[6]).norm(); p.r = r * k; p.len = len * k; p.col = fireCol(col); p.tail = tail ? fireCol(*tail) : fireTail(p.col); p.heat = heat; p.seed = std::fmod(std::fabs(x * 1.71f + z * 2.3f + r * 7.3f), 1.f); plumes.push_back(p);
}
static M4 axisM(V3 o, V3 ax, float r, float len) { V3 u = std::fabs(ax.y) < .9f ? V3(0, 1, 0) : V3(1, 0, 0), a = ax.cross(u).norm(), b = a.cross(ax); M4 m; m.m[0] = a.x * r; m.m[1] = a.y * r; m.m[2] = a.z * r; m.m[4] = ax.x * len; m.m[5] = ax.y * len; m.m[6] = ax.z * len; m.m[8] = b.x * r; m.m[9] = b.y * r; m.m[10] = b.z * r; m.m[12] = o.x; m.m[13] = o.y; m.m[14] = o.z; return m; }
static void buildJetMeshes() {
  if (jfEpoch == glEpoch && hullMesh.vbo) return; jfEpoch = glEpoch;
  auto lathe = [](std::initializer_list<std::pair<float, float>> pr, int seg) { std::vector<std::pair<float, float>> P(pr); std::vector<Vert> o;   // smooth normals; u around, v along
    for (size_t i = 0; i + 1 < P.size(); i++) for (int s = 0; s < seg; s++) { auto V = [&](size_t k, int q) { float a = q * 2 * PI_ / seg; size_t k0 = k ? k - 1 : 0, k1 = std::min(P.size() - 1, k + 1); float dr = P[k1].first - P[k0].first, dy = P[k1].second - P[k0].second, l = std::max(1e-5f, std::hypot(dr, dy)); Vert v;
        v.x = std::sin(a) * P[k].first; v.y = P[k].second; v.z = std::cos(a) * P[k].first; v.nx = std::sin(a) * dy / l; v.ny = -dr / l; v.nz = std::cos(a) * dy / l; v.u = q / (float)seg; v.v = P[k].second; v.r = v.g = v.b = v.a = 255; return v; };
      Vert a = V(i, s), b = V(i + 1, s), c = V(i + 1, s + 1), d = V(i, s + 1); for (const Vert& v : {a, b, c, a, c, d}) o.push_back(v); } return makeMesh(o, false); };
  hullMesh = lathe({{0, -.05f}, {FIRE_R, -.05f}, {FIRE_R, 1.05f}, {0, 1.05f}}, 14);
  coneMesh = lathe({{.42f, 0}, {.62f, .12f}, {.8f, .3f}, {.93f, .52f}, {1.f, .76f}, {1.03f, 1.f}}, 28);
}
static void bindPN(const Mesh& m, bool full) { glBindBuffer(GL_ARRAY_BUFFER, m.vbo); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)0); if (full) { glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)12); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)24); } }
static void drawPlumes() {
  if (plumes.empty()) return; buildJetMeshes(); glUseProgram(progJ); glUniformMatrix4fv(uLoc(progJ, "u_vp"), 1, GL_FALSE, gVP.m); glUniform1i(uLoc(progJ, "u_det"), 0); glUniform1f(uLoc(progJ, "u_n"), nightK); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tDet);
  // colour: normal "over" with premultiplied fire. Alpha (distance): pulled to 0 = "near", so motion blur leaves the flame sharp and the bloom pass knows it
  glEnable(GL_BLEND); glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE); glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_REVERSE_SUBTRACT); glDepthMask(GL_FALSE); glEnableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3); bindPN(hullMesh, false);
  std::sort(plumes.begin(), plumes.end(), [](const Plume& a, const Plume& b) { return (a.o - camPos).len2() > (b.o - camPos).len2(); });
  glEnable(GL_CULL_FACE); glCullFace(GL_FRONT);   // one layer per plume: the far side of the hull
  for (const Plume& p : plumes) { if (!clipVisible(p.o, p.len + p.r * 3)) continue; const M4 M = axisM(p.o, p.ax, p.r, p.len); glUniformMatrix4fv(uLoc(progJ, "u_model"), 1, GL_FALSE, M.m);
    const V3 w = camPos - p.o, ax(M.m[0], M.m[1], M.m[2]), bx(M.m[8], M.m[9], M.m[10]); const float rr = p.r; glUniform3f(uLoc(progJ, "u_lc"), w.dot(ax) / (rr * rr), w.dot(p.ax) / p.len, w.dot(bx) / (rr * rr));
    const float dist = w.len(), steps = dist > 90.f ? 5.f : dist > 45.f ? 6.f : 8.f;
    glUniform4f(uLoc(progJ, "u_j"), p.len / rr, p.heat, std::fmod(postT * 2.f, 100.f), steps); glUniform4f(uLoc(progJ, "u_c0"), p.col.x, p.col.y, p.col.z, p.seed); glUniform4f(uLoc(progJ, "u_c1"), p.tail.x, p.tail.y, p.tail.z, FIRE_R); glDrawArrays(GL_TRIANGLES, 0, hullMesh.n); drawCalls++; }
  glCullFace(GL_BACK); glDisable(GL_CULL_FACE); glBlendEquation(GL_FUNC_ADD);
}
static void drawFireGlow() {   // the wide part of the bloom: one soft halo per flame, lying along it, in its own colour. Keeps the glow alive when the flame is only a few pixels wide. Runs inside the particle pass, forgets the plumes.
  static std::vector<PVert> v; static GLuint vb = 0; static int ep = -1; if (ep != glEpoch) { vb = 0; ep = glEpoch; } v.clear();
  const float dark = lerpf(1.f, .42f, tsm(.36f, .58f, linHemi.y));   // daylight swallows most of a glow
  for (const Plume& p : plumes) { const V3 mid = p.o + p.ax * (p.len * .36f), to = camPos - mid; const float d = to.len(); if (d < 2.f || d > 260.f || !clipVisible(mid, p.len + p.r * 6)) continue;
    const V3 n = to * (1.f / d), e0 = p.ax - n * p.ax.dot(n); const float el = e0.len(); const V3 e = el > .05f ? e0 * (1.f / el) : n.cross(V3(.3f, .9f, .2f)).norm(), s = n.cross(e); const float W = p.r * (3.6f + 3.2f * p.heat), H = W + el * p.len * .42f; const V3 c = mid + n * std::min(d * .3f, p.r * 3.f), a = e * H, b = s * W;
    const float w = .08f + .20f * p.heat; const V3 k = p.col * (1.f - w) + p.tail * w; const float mx = std::max(.01f, std::max(k.x, std::max(k.y, k.z))); auto B = [&](float x) { return (uint8_t)(255 * std::sqrt(clampf(x / mx, 0, 1))); }; const uint8_t A = (uint8_t)(255 * clampf((.16f + .17f * p.heat) * dark * (.45f + .55f * tsm(8.f, 26.f, d)), 0, 1));
    auto P = [&](float x, float y) { V3 q = c + a * x + b * y; return PVert{q.x, q.y, q.z, x * .5f + .5f, y * .5f + .5f, B(k.x), B(k.y), B(k.z), A}; }; for (const PVert& q : {P(-1, -1), P(1, -1), P(1, 1), P(-1, -1), P(1, 1), P(-1, 1)}) v.push_back(q); }
  plumes.clear(); if (v.empty()) return; if (!vb) glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(PVert), v.data(), GL_STREAM_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PVert), (void*)20);
  glBindTexture(GL_TEXTURE_2D, tGlow); sceneBlend(true); glUniform1f(uLoc(progP, "u_gain"), 1.f); glDrawArrays(GL_TRIANGLES, 0, (int)v.size()); drawCalls++;
}
// ---------- vapour: the air behind the wingtips condenses in hard turns and at very high speed; the cone appears around the fuselage near the speed of sound
struct TrailPt { V3 p; float a, age; };
static std::vector<TrailPt> tipTrail[2]; static float vaporK = 0, machK = 0; static bool wasSuper = false;
static float machSpeed() { return cur().boost * PL_SPD * upBoostK() * upSpeedK() * 1.16f; }   // "Mach 1": a little above what the plane reaches in level boost, so you break it at full throttle
#include "lowfly.inc"
static void jetFxReset() { tipTrail[0].clear(); tipTrail[1].clear(); vaporK = machK = fovKick = 0; wasSuper = false; pcam.blur = 0; lowFlyReset(); vehFxReset(); }
static void updateJetFx(float dt) {
  if (!S.pause) { updateLowFly(dt); updateVehFx(dt); }
  const float TL = 1.7f; for (auto& T : tipTrail) { size_t w = 0; for (size_t i = 0; i < T.size(); i++) { T[i].age += dt; if (T[i].age < TL) T[w++] = T[i]; } T.resize(w); }
  if (S.state != 1 || S.pause) return;
  const float sp = vel.len(), m1 = machSpeed(), g = gTurnW * sp, q = Q(), m = sp / m1;
  float want = q > 0 && dr.st == DV_PLANE ? std::max(tsm(38.f, 95.f, g), .5f * tsm(.72f, 1.02f, m)) : 0.f; vaporK += (want - vaporK) * std::min(1.f, dt * (want > vaporK ? 7.f : 3.f));
  for (int s = 0; s < 2; s++) { TrailPt t; t.p = shipLocal(shipPos, s ? -shipTip.x : shipTip.x, shipTip.y, shipTip.z); t.a = shipVisible ? vaporK : 0; t.age = 0; if (tipTrail[s].size() < 160) tipTrail[s].push_back(t); }
  if (q > 0 && g > 85.f && frand() < dt * 45.f * q) {   // hard pull: a short-lived sheet of mist over the wings
    PEmit e; e.life = .22f; e.s0 = 2.2f; e.s1 = 5.f; e.c0 = e.c1 = 0xf4f8ff; e.a = .30f * tsm(85.f, 150.f, g); e.drag = 0; V3 p = shipLocal(shipPos, (frand() * 2 - 1) * shipTip.x * .7f, shipTip.y + .8f, .5f); pSmoke.emit(p, vel.x * .82f, vel.y * .82f, vel.z * .82f, e); }
  float k = tsm(.90f, 1.0f, m) * (1.f - .72f * tsm(1.06f, 1.35f, m)); machK += (k - machK) * std::min(1.f, dt * 5.f);
  const bool sup = m > 1.f; if (sup && !wasSuper && S.warpT <= 0) {   // through the sound barrier: a pressure ring and a deep double thump
    sBoom(1.1f); if (SAVE.set.shake) S.shake = std::min(1.8f, S.shake + .35f); if (q > 0) { PEmit e; e.life = .55f; e.s0 = 6.f; e.s1 = 46.f; e.ease = true; e.c0 = 0xffffff; e.c1 = 0xcfe4ff; e.a = .22f; pRing.emit(shipPos, vel.x * .8f, vel.y * .8f, vel.z * .8f, e); addWave(shipPos, 44.f, .5f, .012f); } }
  if (sup || m < .92f) wasSuper = sup;
  const float kick = (S.boostOn ? 7.f : 0.f) + 5.f * tsm(.95f, 1.3f, m); fovKick += (kick - fovKick) * std::min(1.f, dt * (kick > fovKick ? 5.f : 2.2f));   // the lens opens fast when the burner lights and relaxes slowly
}
static void drawTrails() {   // ribbons that face the camera, soft across (the glow sprite's profile), widening and thinning with age. Runs inside the particle pass.
  static std::vector<PVert> v; static GLuint vb = 0; static int ep = -1; if (ep != glEpoch) { vb = 0; ep = glEpoch; } v.clear(); const V3 lit = linSun * .20f + linHemi * .9f; const float mx = std::max(.001f, std::max(lit.x, std::max(lit.y, lit.z))), b = std::min(1.f, std::sqrt(mx)); const V3 c(b * std::sqrt(lit.x / mx), b * std::sqrt(lit.y / mx), b * std::sqrt(lit.z / mx)); const uint8_t R = (uint8_t)(255 * c.x), G = (uint8_t)(255 * c.y), B = (uint8_t)(255 * c.z);
  for (auto& T : tipTrail) for (size_t i = 0; i + 1 < T.size(); i++) { const TrailPt &a = T[i], &d = T[i + 1]; if (a.a < .02f && d.a < .02f) continue; V3 ax = d.p - a.p; if (ax.len2() > 900.f) continue;
    auto side = [&](const TrailPt& t) { V3 s = ax.cross(camPos - t.p); float l = s.len(); return l > 1e-4f ? s * ((.16f + .62f * t.age) / l) : V3(); }; auto al = [&](const TrailPt& t) { float f = 1.f - t.age / 1.7f; return (uint8_t)(255 * clampf(t.a * f * f * .72f * std::min(1.f, .35f + t.age * 8.f), 0, 1)); };
    V3 s0 = side(a), s1 = side(d); uint8_t A0 = al(a), A1 = al(d); PVert p0{a.p.x - s0.x, a.p.y - s0.y, a.p.z - s0.z, 0, .5f, R, G, B, A0}, p1{a.p.x + s0.x, a.p.y + s0.y, a.p.z + s0.z, 1, .5f, R, G, B, A0}, p2{d.p.x + s1.x, d.p.y + s1.y, d.p.z + s1.z, 1, .5f, R, G, B, A1}, p3{d.p.x - s1.x, d.p.y - s1.y, d.p.z - s1.z, 0, .5f, R, G, B, A1};
    for (const PVert& q : {p0, p1, p2, p0, p2, p3}) v.push_back(q); }
  if (v.empty()) return; if (!vb) glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(PVert), v.data(), GL_STREAM_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PVert), (void*)20);
  glBindTexture(GL_TEXTURE_2D, tGlow); sceneBlend(false); glUniform1f(uLoc(progP, "u_gain"), 1.f); glDrawArrays(GL_TRIANGLES, 0, (int)v.size()); drawCalls++;
}
static void drawVaporCone() {
  if (machK < .02f || !shipVisible || S.state != 1 || SAVE.set.cam == 2) return; buildJetMeshes(); const float k = shipScale; const V3 o = shipPos + fwdV * (1.3f * k), back = fwdV * -1.f, c = linSun * .24f + linHemi * .95f;
  glUseProgram(progK); glUniformMatrix4fv(uLoc(progK, "u_vp"), 1, GL_FALSE, gVP.m); glUniformMatrix4fv(uLoc(progK, "u_model"), 1, GL_FALSE, axisM(o, back, 3.5f * k * (.8f + .2f * machK), 3.7f * k).m); glUniform3f(uLoc(progK, "u_cam"), camPos.x, camPos.y, camPos.z); glUniform3f(uLoc(progK, "u_col"), c.x, c.y, c.z); glUniform2f(uLoc(progK, "u_k"), machK, postT); glUniform1i(uLoc(progK, "u_det"), 0);
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tDet); glEnable(GL_BLEND); sceneBlend(false); glDepthMask(GL_FALSE); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3); bindPN(coneMesh, true); glDrawArrays(GL_TRIANGLES, 0, coneMesh.n); drawCalls++;
}
// ---------- camera-dependent post effects: motion blur (previous view), heat haze behind the engines
static M4 prevVP; static bool prevOk = false; static float frameDt = 1 / 60.f;
static void setupPostCam(const M4& vp) {
  const V3 rt = camFwd.cross(camUp).norm(), up = rt.cross(camFwd); const float ty = std::tan(camFov * PI_ / 360.f), tx = ty * SW / SH; const V3 c[4] = {camPos, camFwd, rt * tx, up * ty};
  for (int i = 0; i < 4; i++) for (int r = 0; r < 4; r++) pcam.m[i][r] = prevVP.m[r] * c[i].x + prevVP.m[4 + r] * c[i].y + prevVP.m[8 + r] * c[i].z + (i == 0 ? prevVP.m[12 + r] : 0.f);
  const bool on = prevOk && S.state == 1 && !S.pause && Q() >= 1 && frameDt > .002f; const float shutter = .011f + .010f * clampf(vel.len() / machSpeed(), 0.f, 1.2f);
  pcam.blur = on ? std::min(1.f, shutter / frameDt) : 0.f; pcam.near = (ms.on ? camPos.dist(ms.p) : camPos.dist(shipPos)) + 11.f; pcam.maxLen = .034f; prevVP = vp; prevOk = S.state == 1;
  pcam.sw[3] = 0; if (wave.t < wave.life && S.state == 1 && Q() >= 1) { const float k = wave.t / wave.life, d = wave.p.dist(camPos), r = wave.r * (1.f - (1.f - k) * (1.f - k)); bool hd; const V3 s = projectPt(wave.p, hd); const float z = (wave.p - camPos).dot(camFwd); if (!hd && z > 3.f && d < 420.f) { pcam.sw[0] = s.x * .5f + .5f; pcam.sw[1] = s.y * .5f + .5f; pcam.sw[2] = r / (z * ty * 2.f); pcam.sw[3] = wave.k * std::pow(1.f - k, 1.4f) * clampf(90.f / d, .15f, 1.f); } }
  pcam.hAmp = 0; if (S.state == 1 && shipVisible && Q() >= 1 && !ms.on && dr.st == DV_PLANE && SAVE.set.cam != 2) { const float k = S.boostOn || S.warpT > 0 ? 1.f : .45f * tsm(.35f, 1.f, S.throttle); V3 a = shipLocal(shipPos, 0, -4.9f, 0), b = a - fwdV * (7.f + 7.f * k); bool h0, h1; V3 s0 = projectPt(a, h0), s1 = projectPt(b, h1); const float da = (a - camPos).dot(camFwd), db = (b - camPos).dot(camFwd);
    if (k > .05f && !h0 && !h1 && da > 1.5f && db > 1.5f) { pcam.hz[0] = s0.x * .5f + .5f; pcam.hz[1] = s0.y * .5f + .5f; pcam.hz[2] = s1.x * .5f + .5f; pcam.hz[3] = s1.y * .5f + .5f; pcam.hAmp = .00105f * k; pcam.hw0 = 1.6f * shipScale / (da * ty * 2.f); pcam.hw1 = std::min(.5f, 2.3f * shipScale / (db * ty * 2.f)); } }
}
