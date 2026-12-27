// ---- vfx.inc: what blasts, hits, trails and weather look like. Included from play.inc in front of everything that explodes. Particles live in the pools of gfx.inc; here are
// smoke ribbons (one unbroken strip per missile, burning wreck or damaged plane instead of a row of puffs), burning fragments thrown out of a blast, splashes, burn marks,
// energy shells, pressure waves, lightning and the weather box.
static uint32_t vfxSeed = 99; static float vr() { return (float)(mulberry(vfxSeed) / 4294967296.0); }   // own dice: the look of things never changes how enemies fly
static V3 vDir(float yLo = -1.f) { for (;;) { V3 d(vr() * 2 - 1, vr() * 2 - 1, vr() * 2 - 1); const float l = d.len2(); if (l > .02f && l < 1.f && d.y >= yLo) return d.norm(); } }

static V3 linSun, linHemi, linHemiG; static float linFogD = 0;   // light and haze of the map in linear units, set every frame by lightSetup (play.inc)
// ---------- fog over far areas (Settings: FAR FOG). Off keeps every map exactly as it is. The fog starts some way out, thickens from there, thins out with height, and takes the
// map's own haze colour, so land, water, clouds and the lower sky all sink into the same tone. Enemies, targets and shots get less of it, so they stay readable.
static float fogS = 0, fogK = 0, fogFar = 1e9f;   // start (m), density per metre, distance beyond which nothing can be seen any more
static float fogEff() { return fogK * std::exp(-std::max(0.f, camPos.y) * .0022f); }   // at the height of the camera
static void fogSetup() {
  static const float ST[3] = {0, 420.f, 230.f}, DN[3] = {0, .0017f, .0062f}; const int f = S.state == 3 ? 0 : std::max(0, std::min(2, SAVE.set.fog)); fogS = ST[f]; fogK = DN[f]; fogFar = 1e9f;
  if (owOn && oe.fog > 1e-5f) { fogS = lerpf(f ? fogS : 420.f, 60.f, std::min(1.f, oe.fog / .0025f)); fogK += oe.fog; }   // fog, rain and blowing sand of the open world come on top of the setting
  if (fogK > 0) fogFar = fogS + 4.6f / (fogK * std::exp(-.0022f * .5f * (std::max(0.f, camPos.y) + 300.f)));   // 99% covered, also for a 300 m peak
}
// ---------- smoke ribbons
struct TrStyle { float life, w0, w1, a; uint32_t col; float heat, cool, rise; };   // w0: width at birth, w1: growth over its life, heat: glowing where it leaves the source, gone after cool seconds
enum { TS_MSL, TS_MYMSL, TS_FRAG, TS_WRECK, TS_BIGWRECK, TS_HURT, TS_BURNING, TS_SHELL, TS_CLONE, TS_N };
static const TrStyle TRS[TS_N] = {
  {2.8f, .95f, 4.2f, .95f, 0xf4f2ee, .95f, .10f, .5f}, {2.2f, .55f, 2.6f, .80f, 0xeeebe6, .9f, .07f, .5f}, {1.9f, .55f, 2.6f, .80f, 0x4a433c, 1.f, .22f, .8f}, {2.4f, .70f, 3.4f, .74f, 0x3a342e, .95f, .16f, 1.2f},
  {3.4f, 1.2f, 5.6f, .86f, 0x2e2924, 1.f, .24f, 1.6f}, {2.2f, .45f, 3.2f, .50f, 0x6a6560, 0.f, 1.f, .8f}, {2.8f, .7f, 4.4f, .80f, 0x35302b, .95f, .16f, 1.2f}, {.8f, .5f, 2.0f, .45f, 0x8a8278, .8f, .08f, .4f}, {.9f, .35f, 1.3f, .55f, 0x9adcb4, .0f, 1.f, 0.f}};
struct TrPt { V3 p, v; float age, u; bool gap; };
struct Trail { std::vector<TrPt> t; int st = 0; uint32_t id = 0; float seed = 0, sz = 1, idle = 0; };
static Trail trails[26]; static uint32_t trailId = 1;
static void trailFeed(uint32_t& h, int st, V3 p, V3 drift, float sz = 1.f) {   // h: handle kept by whatever leaves the trail (0 = none yet)
  if (Q() <= 0) return; Trail* T = nullptr; if (h) for (Trail& q : trails) if (q.id == h) { T = &q; break; }
  if (!T) { float old = -1; for (Trail& q : trails) { if (!q.id) { T = &q; break; } if (q.idle > old) { old = q.idle; T = &q; } } if (T->id && old < .3f) return; T->t.clear(); T->st = st; T->id = h = trailId++; T->seed = vr() * 400.f; T->sz = sz; }
  T->idle = 0; T->st = st; const float gapM = TRS[st].w0 * sz * 1.6f + .4f; if (!T->t.empty()) { const float d = T->t.back().p.dist(p); if (d < gapM) return; T->t.push_back({p, drift, 0, T->t.back().u + d, d > 45.f}); } else T->t.push_back({p, drift, 0, T->seed, true});
  if (T->t.size() > 72) T->t.erase(T->t.begin());
}
static void trailsReset() { for (Trail& t : trails) { t.id = 0; t.t.clear(); } }
static void updateTrails(float dt) {
  for (Trail& T : trails) { if (!T.id) continue; const TrStyle& s = TRS[T.st]; T.idle += dt; size_t w = 0; for (size_t i = 0; i < T.t.size(); i++) { TrPt& q = T.t[i]; q.age += dt; if (q.age >= s.life) continue; q.v = q.v * std::max(0.f, 1.f - 2.2f * dt); q.v.y += s.rise * dt; q.p += q.v * dt; T.t[w++] = q; } T.t.resize(w); if (T.t.empty() && T.idle > .2f) T.id = 0; }
}
static void drawTrailRibbons(V3 L, V3 fogc) {
  static std::vector<VVert> v; static GLuint vb = 0; static int ep = -1; if (ep != glEpoch) { vb = 0; ep = glEpoch; } v.clear(); auto sb = [](float x) { return (uint8_t)(127.5f + 127.f * clampf(x, -1.f, 1.f)); };
  for (const Trail& T : trails) { if (!T.id || T.t.size() < 2) continue; const TrStyle& s = TRS[T.st]; const uint8_t R = s.col >> 16, G = (s.col >> 8) & 255, B = s.col & 255; VVert pa, pb; bool have = false; const size_t n = T.t.size();
    for (size_t i = 0; i < n; i++) { const TrPt& q = T.t[i]; const V3 ax = (i + 1 < n ? T.t[i + 1].p : q.p) - (i ? T.t[i - 1].p : q.p), to = camPos - q.p; const float al = ax.len(), dist = to.len(); if (al < 1e-3f || dist < .5f) { have = false; continue; }
      const V3 tn = ax * (1.f / al), vw = to * (1.f / dist); V3 sd = tn.cross(vw); const float sl = sd.len(); if (sl < 1e-3f) { have = false; continue; } sd = sd * (1.f / sl);
      const float k = q.age / s.life, hw = (s.w0 + s.w1 * std::pow(k, .62f)) * T.sz * .5f + dist * .0011f, a = s.a * std::pow(1.f - k, 1.2f) * tsm(.05f, .30f, sl) * clampf((dist - hw * 2.f) / (hw * 5.f + 2.f), 0.f, 1.f) * std::min(1.f, i * .6f + .2f), h = s.heat * std::max(0.f, 1.f - q.age / s.cool);   // seen from straight behind a strip has no width: it thins out there instead of flickering
      const V3 up = sd.cross(tn); const V3 x = sd * hw; const uint8_t A = (uint8_t)(255 * clampf(a, 0, 1)), lx = sb(L.dot(sd)), lz = sb(std::fabs(up.dot(vw)) > .1f ? L.dot(vw) : 0.f), H = (uint8_t)(255 * clampf(h, 0, 1)), ag = (uint8_t)(255 * k);
      const V3 l = q.p - x, r = q.p + x; VVert na{l.x, l.y, l.z, q.u, -1.f, R, G, B, A, (uint8_t)(255 - lx), lz, H, ag}, nb{r.x, r.y, r.z, q.u, 1.f, R, G, B, A, (uint8_t)(255 - lx), lz, H, ag}; na.lx = nb.lx = lx;
      if (have && !q.gap) for (const VVert& z : {pa, pb, nb, pa, nb, na}) v.push_back(z); pa = na; pb = nb; have = true; } }
  if (v.empty()) return; if (!vb) glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(VVert), v.data(), GL_STREAM_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(VVert), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(VVert), (void*)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(VVert), (void*)20); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(VVert), (void*)24);
  (void)fogc; glBindTexture(GL_TEXTURE_2D, tDet); glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); glDrawArrays(GL_TRIANGLES, 0, (int)v.size()); drawCalls++;
}

// ---------- burning fragments: thrown out of a blast in arcs, each with its own smoke ribbon
struct Frag { V3 p, v; float life = 0, sz = 1; uint32_t tr = 0; };
static Frag frags[18];
static void throwFrags(V3 p, int n, float sp, float sz, V3 push) {
  for (int i = 0; i < n; i++) { Frag* f = nullptr; for (Frag& q : frags) if (q.life <= 0) { f = &q; break; } if (!f) return; V3 d = vDir(-.25f); d.y = d.y * .8f + .22f; *f = Frag(); f->p = p + d * sz; f->v = d.norm() * (sp * (.55f + .75f * vr())) + push; f->life = .7f + .9f * vr(); f->sz = sz * (.32f + .30f * vr()); }
}
// ---------- burn marks: a dark, ragged stain that hugs the ground
struct Scorch { PVert v[96]; int n = 0; float t = 0; V3 c; float r = 0; }; static Scorch scorch[10];
static void addScorch(V3 p, float r) {
  if (Q() <= 0 || terrainH(p.x, p.z) < gTP.wl + .2f || gTPal.lava) return; Scorch* s = &scorch[0]; for (Scorch& q : scorch) if (q.t < s->t) s = &q; s->n = 0; s->t = 16.f; s->c = p; s->r = r; const uint8_t cr = landId() == 2 ? 46 : 15, cg = landId() == 2 ? 44 : 12, cb = landId() == 2 ? 46 : 10; const int N = 4; PVert g[5][5];
  for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) { const float u = i / (float)N, w = j / (float)N, x = p.x + (u * 2 - 1) * r, z = p.z + (w * 2 - 1) * r; const bool in = i > 0 && j > 0 && i < N && j < N; g[j][i] = {x, terrainH(x, z) + .22f, z, u, w, cr, cg, cb, (uint8_t)(in ? 150 + 90 * vr() : 200)}; }
  for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) for (const PVert& q : {g[j][i], g[j][i + 1], g[j + 1][i + 1], g[j][i], g[j + 1][i + 1], g[j + 1][i]}) s->v[s->n++] = q;
}
static void drawScorch() {   // inside the billboard pass
  static std::vector<PVert> v; static GLuint vb = 0; static int ep = -1; if (ep != glEpoch) { vb = 0; ep = glEpoch; } v.clear();
  for (const Scorch& s : scorch) { if (s.t <= 0 || !clipVisible(s.c, s.r * 1.5f) || s.c.dist(camPos) > 700.f) continue; const float k = std::min(1.f, s.t / 4.f) * .92f; for (int i = 0; i < s.n; i++) { PVert q = s.v[i]; q.a = (uint8_t)(q.a * k); v.push_back(q); } }
  if (v.empty()) return; if (!vb) glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(PVert), v.data(), GL_STREAM_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PVert), (void*)20);
  glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-3.f, -14.f); glBindTexture(GL_TEXTURE_2D, tGlow); sceneBlend(false); glUniform1f(uLoc(progP, "u_gain"), 1.f); glDrawArrays(GL_TRIANGLES, 0, (int)v.size()); drawCalls++; glDisable(GL_POLYGON_OFFSET_FILL);
}
static void drawScorchPass() { bool any = false; for (const Scorch& s : scorch) any = any || s.t > 0; if (!any) return; glUseProgram(progP); glUniformMatrix4fv(uLoc(progP, "u_vp"), 1, GL_FALSE, gVP.m); glUniform1i(uLoc(progP, "u_tex"), 0); glUniform3f(uLoc(progP, "u_cam"), camPos.x, camPos.y, camPos.z); glUniform1f(uLoc(progP, "u_fogD"), linFogD); glUniform2f(uLoc(progP, "u_fg"), fogS, fogEff());
  glEnable(GL_BLEND); glDepthMask(GL_FALSE); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3); drawScorch(); }   // before the smoke that hangs over them
// ---------- pressure wave (bends the picture, see the post pass) and energy shells
struct Wave { V3 p; float t = 9, life = .5f, r = 30, k = 0; }; static Wave wave;
static void addWave(V3 p, float r, float life, float k) { if (Q() < 1 || (wave.t < wave.life && wave.k * (1 - wave.t / wave.life) > k)) return; wave.p = p; wave.r = r; wave.life = life; wave.k = k; wave.t = 0; }
struct Shell { V3 p; uint32_t col = 0; float t = 9, life = 1, r0 = 1, r1 = 10, a = 1; }; static Shell shells[4];
static void addShell(V3 p, float r0, float r1, float life, uint32_t col, float a) { Shell* s = &shells[0]; for (Shell& q : shells) if (q.t - q.life > s->t - s->life) s = &q; s->p = p; s->r0 = r0; s->r1 = r1; s->life = life; s->col = col; s->a = a; s->t = 0; }
static Mesh ballMesh; static int ballEpoch = -1; static float shieldHit = 0;
static void drawShellAt(V3 p, V3 r, V3 col, float a, float rim, float hit) {
  if (!clipVisible(p, std::max(r.x, std::max(r.y, r.z)))) return;
  if (ballEpoch != glEpoch || !ballMesh.vbo) { ballEpoch = glEpoch; std::vector<Vert> o; const int SG = 28, SR = 16; auto V = [&](int a_, int b_) { const float th = a_ * 2 * PI_ / SG, ph = b_ * PI_ / SR; Vert q; q.nx = q.x = std::sin(ph) * std::cos(th); q.ny = q.y = std::cos(ph); q.nz = q.z = std::sin(ph) * std::sin(th); q.u = a_ / (float)SG; q.v = b_ / (float)SR; q.r = q.g = q.b = q.a = 255; return q; };
    for (int j = 0; j < SR; j++) for (int i = 0; i < SG; i++) for (const Vert& q : {V(i, j), V(i + 1, j), V(i + 1, j + 1), V(i, j), V(i + 1, j + 1), V(i, j + 1)}) o.push_back(q); ballMesh = makeMesh(o, false); }
  glUseProgram(progR); glUniformMatrix4fv(uLoc(progR, "u_vp"), 1, GL_FALSE, gVP.m); glUniformMatrix4fv(uLoc(progR, "u_model"), 1, GL_FALSE, mul(mTrans(p.x, p.y, p.z), mScale(r.x, r.y, r.z)).m); glUniform3f(uLoc(progR, "u_cam"), camPos.x, camPos.y, camPos.z); glUniform4f(uLoc(progR, "u_c"), col.x, col.y, col.z, a); glUniform3f(uLoc(progR, "u_k"), camPos.dist(p) < r.x ? -rim : rim, std::fmod(S.t, 60.f), hit); glUniform1i(uLoc(progR, "u_det"), 0);
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tDet); glEnable(GL_BLEND); sceneBlend(false); glDepthMask(GL_FALSE); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3);
  glBindBuffer(GL_ARRAY_BUFFER, ballMesh.vbo); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)0); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)12); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)24);
  glEnable(GL_CULL_FACE); glCullFace(GL_FRONT);   // only the far half: it never covers what is inside the bubble, and from within the wave you see its inner face
  glDrawArrays(GL_TRIANGLES, 0, ballMesh.n); glCullFace(GL_BACK); glDisable(GL_CULL_FACE); drawCalls++;
}
static void drawShells() { for (const Shell& s : shells) { if (s.t >= s.life) continue; const float k = s.t / s.life, e = 1.f - (1.f - k) * (1.f - k), r = lerpf(s.r0, s.r1, e); drawShellAt(s.p, V3(r, r, r), sq3(rgbV(s.col)) * 1.8f, s.a * std::pow(1.f - k, 1.3f), 2.6f, .25f); } }

// ---------- hits and blasts
static float expLightI = 0; static V3 expLightPos;
static void addFlare(V3 p, float size, uint32_t col, float life = .07f, V3 v = V3());   // (defined with the enemies)
static bool overWater(V3 p) { return !terrIce && !gTPal.lava && terrainH(p.x, p.z) < gTP.wl - .3f; }
static uint32_t groundTint(V3 p, float k) { uint8_t c[4]; const float g = gH(p.x, p.z); terrainColor(g + 1, 1.f, 0, p.x, p.z, c); return plMix((uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2], landId() == 2 ? 0xeef4ff : landId() == 4 ? 0x5a524c : 0xd2bc96, k); }
static void splash(V3 p, float k) {   // k: 1 = a cannon shell. A column of water, a collar round its foot, drops, and foam that spreads
  const float q = Q(); if (q <= 0) return; p.y = gTP.wl + .1f; const float s = std::sqrt(k); const int nj = std::max(2, (int)std::lround((2.f + 2.6f * s) * q));
  for (int i = 0; i < nj; i++) { const float an = vr() * 6.283f, o = i ? (1.f + 3.2f * vr()) * s : 0.f; PEmit e; e.life = (.75f + .45f * vr()) * (.75f + .3f * s); e.s0 = (.9f + .5f * vr()) * s; e.s1 = (3.4f + 1.8f * vr()) * s * (k < .5f ? .50f : 1.f); e.ease = true; e.stretch = (i ? 1.3f : 2.2f) + (k < .5f ? 1.6f : 0.f); e.c0 = 0xf2f8fc; e.c1 = 0xd4e4ee; e.a = k < .5f ? .42f : .85f; e.g = -21.f; e.drag = .35f; pSmoke.emit(p + V3(std::cos(an) * o * .25f, 0, std::sin(an) * o * .25f), std::cos(an) * o, (i ? 9.f + 7.f * vr() : 17.f) * s, std::sin(an) * o, e); }
  const int nc = (int)std::lround((k > .8f ? 5.f : 2.f) * q); for (int i = 0; i < nc; i++) { const float an = i * 6.283f / nc + vr(); PEmit e; e.life = .7f + .4f * vr(); e.s0 = 1.2f * s; e.s1 = 4.6f * s; e.ease = true; e.c0 = 0xeaf4fa; e.c1 = 0xcfe0ea; e.a = .5f; e.g = -7.f; e.drag = 1.6f; pSmoke.emit(p, std::cos(an) * 8.f * s, 3.f * s, std::sin(an) * 8.f * s, e); }
  const int nd = (int)std::lround((4.f + 5.f * s) * q); for (int i = 0; i < nd; i++) { const float an = vr() * 6.283f, o = (3.f + 9.f * vr()) * s; PEmit e; e.life = .5f + .5f * vr(); e.s0 = .26f * (.7f + .4f * s); e.s1 = .10f; e.stretch = .03f; e.c0 = 0xffffff; e.c1 = 0xbcd8ea; e.a = .6f; e.g = -24.f; e.drag = .3f; pGlow.emit(p, std::cos(an) * o, (9.f + 12.f * vr()) * s, std::sin(an) * o, e); }
  { PEmit e; e.flat = true; e.life = 1.5f; e.s0 = 2.f * s; e.s1 = 17.f * s; e.ease = true; e.c0 = 0xf0f8ff; e.c1 = 0xb8d4e4; e.a = .30f; pRing.emit(p + V3(0, .25f, 0), 0, 0, 0, e); }
}
static void dirtKick(V3 p, float k) {   // earth thrown up in narrow fountains, clods, and a low skirt of dust; in the colour of the ground there
  const float q = Q(), s = std::sqrt(k); if (q <= 0) return; const uint32_t c = groundTint(p, .72f), dk = plMix(c, 0x1c1610, .72f); const int nj = std::max(1, (int)std::lround(2.4f * s * q));
  for (int i = 0; i < nj; i++) { const float an = vr() * 6.283f, o = (1.5f + 4.5f * vr()) * s; PEmit e; e.life = (.7f + .5f * vr()) * (.7f + .35f * s); e.s0 = .9f * s; e.s1 = (3.6f + 2.f * vr()) * s; e.ease = true; e.stretch = 1.5f; e.c0 = dk; e.c1 = c; e.a = .85f; e.g = -17.f; e.drag = .7f; pSmoke.emit(p, std::cos(an) * o, (9.f + 8.f * vr()) * s, std::sin(an) * o, e); }
  const int nd = (int)std::lround((k > .8f ? 7.f : 1.4f) * s * q); for (int i = 0; i < nd; i++) { const float an = vr() * 6.283f, sp = (7.f + 9.f * vr()) * s; V3 d(std::cos(an), 0, std::sin(an)); PEmit e; e.life = 1.3f + 1.5f * vr(); e.s0 = 1.6f * s; e.s1 = (5.5f + 3.f * vr()) * s; e.ease = true; e.spin = .7f; e.c0 = c; e.c1 = plMix(c, 0xc8c0b4, .35f); e.a = .55f; e.drag = 1.9f; e.g = .5f; pSmoke.emit(p + d * s, d.x * sp, 1.f + 2.f * vr(), d.z * sp, e); }
  const int nk = (int)std::lround(3.f * s * q); for (int i = 0; i < nk; i++) { const V3 d = vDir(.35f); PEmit e; e.life = .8f + .5f * vr(); e.s0 = e.s1 = (.24f + .3f * vr()) * (.7f + .3f * s); e.c0 = e.c1 = dk; e.a = 1; e.pw = .4f; e.g = -26; const float sp = (11.f + 12.f * vr()) * s; pSmoke.emit(p, d.x * sp, d.y * sp, d.z * sp, e); }
}
static void explode(V3 pos, float size) {
  const float q = Q(), sz = size, sq = std::sqrt(sz), gy = gH(pos.x, pos.z), h = pos.y - gy, reach = 3.f + 3.2f * sz; const bool wet = overWater(pos), low = h < reach; const float near = low ? 1.f - clampf(h / reach, 0.f, 1.f) : 0.f;
  addFlare(pos, 7.5f * sz, 0xffd9a0, .13f);
  { PEmit g; g.life = .42f; g.s0 = 6.f * sz; g.s1 = 15.f * sz; g.ease = true; g.c0 = 0xffc878; g.c1 = 0xff5a18; g.a = .55f; g.pw = 1.8f; pGlow.emit(pos, 0, 0, 0, g); }   // the light it throws into the air around it
  if (q > 0) {
    const V3 bias = vDir(-.2f) * .55f, skew = vDir(); const float gone = wet ? .6f : 1.f;   // no two blasts are round: each leans to one side
    const int nc = std::min(7, 2 + (int)std::lround(1.1f * sz * q)), no = std::min(17, (int)std::lround((4.f + 3.2f * sz) * q)); const float up0 = low ? 5.f * near : 0.f;
    for (int i = 0; i < nc + no; i++) { const bool core = i < nc; V3 d = vDir(low ? -.1f : -.8f); if (!core) { d = d + bias; d += skew * (d.dot(skew) * .5f); }
      const float sp = core ? (2.f + 4.f * vr()) * sq : (5.f + 8.f * vr()) * sq; PEmit e; e.heat = 1.f; e.cool = (core ? .80f + .45f * vr() : .36f + .50f * vr()) * (.75f + .14f * sz) * gone; e.life = (core ? 2.9f : 2.0f) + 1.5f * vr() + .16f * sz; e.s0 = (core ? 4.0f : 2.7f) * sz * (.8f + .4f * vr()); e.s1 = (core ? 10.0f : 7.6f) * sz * (.7f + .6f * vr()); e.ease = true; e.spin = .8f; e.a = .97f; e.pw = 1.05f; e.drag = core ? 1.4f : 3.0f; e.g = 2.2f + 1.4f * vr();
      e.c0 = 0x352e29; e.c1 = vr() < .5f ? 0x8a827a : 0x6c655e; pFire.emit(pos + d * (sz * (core ? .5f : 1.0f) * vr()), d.x * sp, d.y * sp + 2.f + up0, d.z * sp, e); }
    const int ns = std::min(9, (int)std::lround((1.f + 1.4f * sz) * q)); for (int i = 0; i < ns; i++) { const V3 d = vDir(-.1f); PEmit e; e.life = 3.2f + 2.4f * vr(); e.s0 = 2.4f * sz; e.s1 = (7.f + 3.f * vr()) * sz; e.ease = true; e.spin = .5f; e.c0 = 0x4c4640; e.c1 = 0x9a948e; e.a = .55f; e.g = 2.0f; e.drag = 1.1f; e.pw = 1.3f; pSmoke.emit(pos + d * sz, d.x * 6 * sq, d.y * 5 * sq + 3.f, d.z * 6 * sq, e); }   // what hangs in the air long after
    if (sz > 1.2f) throwFrags(pos, std::min(8, (int)std::lround((1.2f + 1.5f * sz) * q)), 24.f * sq, std::min(3.2f, sz), V3(0, low ? 6.f : 0.f, 0));
    const int nsp = std::min(46, (int)std::lround(12 * sz * q)); for (int i = 0; i < nsp; i++) { const V3 d = vDir(low ? 0.f : -.7f); const float sp = (20.f + 46.f * vr() * vr()) * sq; PEmit e; e.life = .35f + .75f * vr(); e.s0 = .34f; e.s1 = .10f; e.stretch = .042f; e.c0 = 0xffe2a0; e.c1 = 0xff4a10; e.a = 1; e.g = -26; e.drag = 1.1f; e.pw = 1.3f; pGlow.emit(pos + d * (sz * .5f), d.x * sp, d.y * sp, d.z * sp, e); }
    const int ne = std::min(14, (int)std::lround(3 * sz * q)); for (int i = 0; i < ne; i++) { const V3 d = vDir(-.2f); const float sp = (4.f + 9.f * vr()) * sq; PEmit e; e.life = 1.2f + 1.8f * vr(); e.s0 = .42f; e.s1 = .16f; e.c0 = 0xffa040; e.c1 = 0x901c08; e.a = .9f; e.g = 1.0f; e.drag = 1.3f; pGlow.emit(pos, d.x * sp, d.y * sp, d.z * sp, e); }
    if (low) { const V3 gp(pos.x, gy + .3f, pos.z); const float k = sz * (.35f + .65f * near); if (wet) splash(gp, k * 2.2f); else { dirtKick(gp, k * 1.5f); if (h < 4.f + sz) addScorch(gp, 2.6f * sz + 1.f); } }
    if (sz > 1.4f) addWave(pos, 13.f * sz + 8.f, .34f + .05f * sz, std::min(.020f, .0052f * sz));
  }
  expLightPos = pos; expLightI = std::max(expLightI, 5 * size);
  spawnDebris(pos, (int)std::lround(4.5f * size * std::max(.3f, q)), 26);
  if (SAVE.set.shake) { float d = pos.dist(camPos); S.shake = std::min(1.8f, S.shake + .32f * size * clampf(1 - d / 220, .15f, 1)); }
  sBoom(size);
}
static void sparkBurst(V3 pos, float nx, float ny, float nz, int n) {   // metal on metal: a few long, fast, cooling streaks and many short ones
  n = (int)std::lround(n * Q());
  for (int i = 0; i < n; i++) { V3 d = V3(nx + frand() - .5f, ny + frand() - .5f, nz + frand() - .5f).norm(); const float k = vr(), sp = 9 + 44 * k * k;
    PEmit e; e.life = .16f + .40f * vr(); e.s0 = .26f + .12f * k; e.s1 = .06f; e.stretch = .034f; e.c0 = 0xffe6b0; e.c1 = 0xff5214; e.a = 1; e.g = -20; e.drag = 1.4f; e.pw = 1.2f; pGlow.emit(pos, d.x * sp, d.y * sp, d.z * sp, e); }
}
static void impactFx(V3 p, int kind) {   // a round hits the ground: a spurt of earth and sparks, or a thin column of water. kind 0: cannon round, others: shell, falling wreckage
  const float q = Q(); if (q <= 0) return; const bool wet = overWater(p);
  if (wet) { splash(p, kind == 0 ? .30f : 1.f); return; }
  sparkBurst(p, 0, 1, 0, kind == 0 ? 3 : 7); addFlare(p + V3(0, .5f, 0), kind == 0 ? 1.5f : 3.4f, 0xffc888, .05f); if (kind == 0 ? vr() < .75f * q : true) dirtKick(p, kind == 0 ? .22f : 1.f);
}
static void updateVfx(float dt) {
  wave.t += dt; for (Shell& s : shells) s.t += dt; shieldHit = std::max(0.f, shieldHit - dt * 3.f); for (Scorch& s : scorch) s.t = std::max(0.f, s.t - dt);
  for (Frag& f : frags) { if (f.life <= 0) continue; f.life -= dt; f.v.y -= 21.f * dt; f.v = f.v * (1.f - std::min(.5f, .55f * dt)); f.p += f.v * dt; const float g = gH(f.p.x, f.p.z); if (f.p.y < g) { if (overWater(f.p)) splash(f.p, .25f); f.life = 0; continue; }
    trailFeed(f.tr, TS_FRAG, f.p, f.v * .10f, f.sz); PEmit e; e.life = .05f; e.s0 = 1.6f * f.sz + .5f; e.s1 = 1.2f * f.sz + .3f; e.c0 = 0xffc060; e.c1 = 0xff6a20; e.a = std::min(1.f, f.life * 2.5f); e.pw = .3f; pGlow.emit(f.p, f.v.x, f.v.y, f.v.z, e); }
  updateTrails(dt);
}
static void vfxReset() { trailsReset(); for (Frag& f : frags) f.life = 0; for (Scorch& s : scorch) s.t = 0; wave.t = 9; for (Shell& s : shells) s.t = 9 + s.life; shieldHit = 0; }

// ---------- weather
static V3 wxDrift, wxCam;
static void drawWeather(const M4& vp) {
  if (!SAVE.set.weather || Q() <= 0 || (S.state != 1 && S.state != 0 && S.state != 2)) return; static GLuint vb = 0; static int ep = -1; static const int NX = 1000; static V3 cv; V3 &drift = wxDrift, &lastCam = wxCam; static float lastT = 0;
  if (ep != glEpoch || !vb) { ep = glEpoch; std::vector<float> v; Rng r(77); for (int i = 0; i < NX; i++) { const float x = r(), y = r(), z = r(), s = r(); for (const auto& c : {std::pair<float, float>{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}}) for (float f : {x, y, z, c.first, c.second, s}) v.push_back(f); } glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, v.size() * 4, v.data(), GL_STATIC_DRAW); }
  struct Wx { V3 wind; float box, w, len, sway; uint32_t col; float a, glow, per; };
  static const Wx K[10] = {{V3(3, .2f, 1.6f), 44, .040f, 1.f, 1.2f, 0xf6ecd8, .55f, 0, 30}, {V3(27, .3f, 7), 46, .045f, 1.f, .8f, 0xf6d8a8, .65f, 0, 26}, {V3(3.5f, -5.2f, 1.8f), 46, .085f, 1.f, 1.6f, 0xffffff, 1.f, 0, 27.3f}, {V3(0, 2, 0), 60, .05f, 1.f, 1.f, 0x60d0ff, .7f, .8f, 12}, {V3(4, -2.2f, 2), 46, .13f, 1.5f, 2.4f, 0xc88030, .95f, 0, 20}, {V3(2.2f, 4.2f, 1), 44, .060f, 1.f, 2.2f, 0xff8a30, 1.f, .85f, 30}, {V3(9, .4f, 4), 44, .040f, 1.f, 1.2f, 0xf6fcff, .5f, 0, 28},
    /* open world: rain, blowing sand, thick snow */ {V3(5, -36, 3), 34, .013f, 16.f, 0.f, 0xc4d4e2, .42f, 0, 25}, {V3(38, -.4f, 10), 46, .055f, 1.6f, .8f, 0xe8c48c, .80f, 0, 25}, {V3(6.5f, -5.6f, 3.2f), 40, .085f, 1.f, 1.6f, 0xffffff, 1.f, 0, 25}};
  const Wx& w = K[owOn ? oe.wx : MAPS[SAVE.map].wx]; const float dt = clampf(S.t - lastT, 0.f, .1f); lastT = S.t; drift += w.wind * dt; { const V3 d = camPos - lastCam; lastCam = camPos; const V3 v = d.len() > 25.f || dt <= 0 ? V3() : d * (1.f / dt); cv += (v - cv) * .35f; }
  for (float* q : {&drift.x, &drift.y, &drift.z}) *q = std::fmod(*q, w.box); const int n = std::min(NX, (int)((owOn ? oe.wxN : MAPS[SAVE.map].wr) * w.per * (Q() < 1 ? .5f : 1.f))); if (n <= 0) return;
  auto fr = [&](float a, float b) { const float x = (a - b) / w.box; return x - std::floor(x); }; const V3 st = (w.wind - cv) * .011f, lit = w.glow > 0 ? sq3(rgbV(w.col)) * 2.2f : V3(sq3(rgbV(w.col)).x * (linSun.x * .42f + linHemi.x), sq3(rgbV(w.col)).y * (linSun.y * .42f + linHemi.y), sq3(rgbV(w.col)).z * (linSun.z * .42f + linHemi.z));
  const float a = w.a / (1.f + st.len() * .30f);   // a streak spreads the same light over a longer line
  glUseProgram(progX); glUniformMatrix4fv(uLoc(progX, "u_vp"), 1, GL_FALSE, vp.m); glUniform3f(uLoc(progX, "u_cam"), camPos.x, camPos.y, camPos.z); glUniform3f(uLoc(progX, "u_o"), fr(drift.x, camPos.x), fr(drift.y, camPos.y), fr(drift.z, camPos.z)); glUniform3f(uLoc(progX, "u_v"), st.x, st.y, st.z);
  glUniform4f(uLoc(progX, "u_b"), w.box, w.box, w.box, w.w); glUniform4f(uLoc(progX, "u_s"), w.sway, std::fmod(S.t * 1.3f, 62.8318f), w.len, 0); glUniform4f(uLoc(progX, "u_c"), lit.x, lit.y, lit.z, a); glUniform1f(uLoc(progX, "u_glow"), w.glow);
  glEnable(GL_BLEND); glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); glDepthMask(GL_FALSE); glBindBuffer(GL_ARRAY_BUFFER, vb); glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, (void*)0); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (void*)12);
  glDrawArrays(GL_TRIANGLES, 0, n * 6); drawCalls++;
}
