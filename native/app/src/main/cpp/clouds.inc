// ---------- volumetric clouds. The shape of the sky is a 4 km tile: 256x256 cells that say how high the cumulus heap stands there (R) and how much sun it takes
// from the ground (G). The cloud shader (shaders.inc) turns that into real volume with a 3D noise and marches light through it. You can fly under, through and over them.
static const float CL_TILE = 4096.f; static const int CL_N = 256;
static std::vector<uint8_t> clMap; static GLuint tCloudMap = 0, tNoise3 = 0; static int cloudMap = -1, cloudEpoch = -1;
static V3 cloudWind() { if (owOn) return V3((float)std::fmod(gOX + S.t * 5.0, 4096.0), 0, (float)std::fmod(gOZ + S.t * 2.2, 4096.0)); return V3(S.t * 5.f, 0, S.t * 2.2f); }   // the whole layer drifts, and its shadows with it
static float cloudHeap(float x, float z) {   // height of the heap at a world point, 0..1 (same lookup as the shader)
  if (clMap.empty()) return 0; const V3 w = cloudWind(); float fx = (x + w.x) / CL_TILE * CL_N - .5f, fz = (z + w.z) / CL_TILE * CL_N - .5f; int i = (int)std::floor(fx), j = (int)std::floor(fz); fx -= i; fz -= j;
  auto at = [&](int a, int b) { return clMap[((((b % CL_N) + CL_N) % CL_N) * CL_N + (((a % CL_N) + CL_N) % CL_N)) * 4] / 255.f; };
  const float h = (at(i, j) * (1 - fx) + at(i + 1, j) * fx) * (1 - fz) + (at(i, j + 1) * (1 - fx) + at(i + 1, j + 1) * fx) * fz; return owOn ? clampf(h * oe.cvA + oe.cvB, 0.f, 1.f) : h;
}
static GLuint texNoise3() {   // 62^2 x 32 tileable billow noise as a sheet of 32 slices; R / G = this slice / the next, B / A = the same for a finer noise, so one read gives both
  static std::vector<uint8_t> px; const int T = 64, I = 62, D = 32;
  if (px.empty()) { px.assign((size_t)T * 8 * T * 4 * 4, 0); std::vector<uint8_t> a(I * I * D), b(I * I * D);
    struct Oct { int P; std::vector<V3> f; }; Oct oc[4]; const int PS[4] = {4, 8, 11, 20};
    for (int o = 0; o < 4; o++) { oc[o].P = PS[o]; Rng r(900 + o * 31); oc[o].f.resize(PS[o] * PS[o] * PS[o]); for (V3& v : oc[o].f) v = V3(r(), r(), r()); }
    auto worley = [&](const Oct& O, float x, float y, float z) { const int P = O.P; x *= P; y *= P; z *= P; int xi = (int)x, yi = (int)y, zi = (int)z; float m = 9;
      for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { const V3& f = O.f[((zi + dz + P) % P * P + (yi + dy + P) % P) * P + (xi + dx + P) % P]; float ex = xi + dx + f.x - x, ey = yi + dy + f.y - y, ez = zi + dz + f.z - z; m = std::min(m, ex * ex + ey * ey + ez * ez); }
      return 1.f - std::min(1.f, std::sqrt(m)); };
    for (int z = 0; z < D; z++) for (int y = 0; y < I; y++) for (int x = 0; x < I; x++) { float u = x / (float)I, v = y / (float)I, w = z / (float)D;
      float s = worley(oc[0], u, v, w) * .64f + worley(oc[1], u, v, w) * .36f, d = worley(oc[2], u, v, w) * .6f + worley(oc[3], u, v, w) * .4f;
      a[(z * I + y) * I + x] = (uint8_t)(255 * clampf((s - .18f) / .62f, 0, 1)); b[(z * I + y) * I + x] = (uint8_t)(255 * clampf((d - .18f) / .62f, 0, 1)); }
    for (int z = 0; z < D; z++) for (int y = 0; y < T; y++) for (int x = 0; x < T; x++) { int sx = (x - 1 + I) % I, sy = (y - 1 + I) % I, z1 = (z + 1) % D; uint8_t* o = &px[(((size_t)(z / 8) * T + y) * T * 8 + (size_t)(z % 8) * T + x) * 4];
      o[0] = a[(z * I + sy) * I + sx]; o[1] = a[(z1 * I + sy) * I + sx]; o[2] = b[(z * I + sy) * I + sx]; o[3] = b[(z1 * I + sy) * I + sx]; } }
  return makeTex(T * 8, T * 4, px.data(), false, false, true);
}
static int cloudKey() { return owOn ? 100 + (int)(ow.gen & 0xffff) : SAVE.map; }
static void buildClouds(int mapIdx) {
  if (cloudEpoch != glEpoch) { tNoise3 = texNoise3(); tCloudMap = 0; } freeTex(tCloudMap); cloudMap = mapIdx; cloudEpoch = glEpoch;
  Rng rnd(owOn ? owS(70) : 4242 + mapIdx * 131); const int N = CL_N; const float cell = CL_TILE / N; std::vector<float> H(N * N, 0.f);
  auto dome = [&](float cx, float cz, float r, float h) { int R = (int)std::ceil(r / cell) + 1, ci = (int)(cx / cell), cj = (int)(cz / cell);
    for (int j = -R; j <= R; j++) for (int i = -R; i <= R; i++) { float dx = (ci + i + .5f) * cell - cx, dz = (cj + j + .5f) * cell - cz, d2 = (dx * dx + dz * dz) / (r * r); if (d2 >= 1) continue; float& q = H[(((cj + j) % N + N) % N) * N + (((ci + i) % N + N) % N)]; float v = h * std::pow(1.f - d2, .62f); q = std::max(q, v) + std::min(q, v) * .12f; } };
  const int nC = 20 + (int)((owOn ? .5f : MAPFX[mapIdx].cloud) * 52.f);
  for (int k = 0; k < nC; k++) { float x = rnd() * CL_TILE, z = rnd() * CL_TILE, size = 85.f + std::pow(rnd(), 1.7f) * 190.f, ang = rnd() * 6.283f, big = clampf(size / 230.f, .35f, 1.f); float ax = std::cos(ang), az = std::sin(ang); int n = 5 + (int)(rnd() * 5);
    for (int i = 0; i < n; i++) { float t = rnd() * 2 - 1, s = (rnd() - .5f) * .9f; dome(x + (ax * t - az * s) * size, z + (az * t + ax * s) * size, size * (.42f + rnd() * .36f) * (1.1f - .45f * std::fabs(t)), big * (.55f + rnd() * .5f) * (1.f - .4f * std::fabs(t))); } }
  std::vector<float> G(N * N), G2(N * N); for (int i = 0; i < N * N; i++) G[i] = std::min(1.f, H[i] * 2.6f);
  for (int it = 0; it < 2; it++) { for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { float s = 0; for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) s += G[((j + b + N) % N) * N + (i + a + N) % N]; G2[j * N + i] = s / 9.f; } G.swap(G2); }
  clMap.assign(N * N * 4, 255); for (int i = 0; i < N * N; i++) { clMap[i * 4] = (uint8_t)(255 * clampf(H[i], 0, 1)); clMap[i * 4 + 1] = (uint8_t)(255 * clampf(G[i], 0, 1)); clMap[i * 4 + 2] = 0; }
  tCloudMap = makeTex(N, N, clMap.data(), true, false, true);
}
static void updateClouds(float dt) {   // flying through one: a soft white-out and a whoosh
  float in = 0; { float h = (camPos.y - CL_BASE) / (CL_TOP - CL_BASE); if (h > 0 && h < 1) in = clampf((cloudHeap(camPos.x, camPos.z) * 1.12f - h * .86f - .24f) * 5.f, 0.f, 1.f) * tsm(0.f, .1f, h); }
  if (in > .3f && cloudIn <= .3f && S.state == 1) sWhoosh();
  cloudIn += (in - cloudIn) * std::min(1.f, dt * 5.f);
}
static int cloudQuality() { return Q() <= 0 ? 0 : Q() < 1 || SAVE.set.lite ? 1 : 2; }   // 0 short march, 1 short march in a smaller buffer step, 2 full
// perf: the clouds are marched every second frame (the wide shadow map takes the other one). In between the last picture is turned to the new view (clH: from a point on
// the screen to one in that picture); it was marched CL_PAD wider than the screen, and a turn that would look past its edge, or flying among the clouds, marches a new one at once.
static const float CL_PAD = 1.08f; static V3 clF, clR, clU, clAt; static float clH[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; static int clLast = -1; static float clT = -1;
static void cloudMatrix(V3 f, V3 r, V3 u) {   // rows: x and y in the marched picture (times w), w
  const V3 c[3] = {r, u, f}; const float ir = 1.f / clR.len2(), iu = 1.f / clU.len2(); for (int k = 0; k < 3; k++) { clH[k * 3] = c[k].dot(clR) * ir; clH[k * 3 + 1] = c[k].dot(clU) * iu; clH[k * 3 + 2] = c[k].dot(clF); }
}
static GLuint owCloudProg(int q);   // openenv.inc
static void cloudPass() {   // before the scene: march the layer into a small buffer (a third of the scene resolution at most)
  if (cloudMap != cloudKey() || cloudEpoch != glEpoch) buildClouds(cloudKey());
  const int q = cloudQuality(), dv = q == 2 ? (perf.lvl ? 4 : 3) : 5; const int cw = (int)(fbW * CL_PAD + dv - 1) / dv, ch = (int)(fbH * CL_PAD + dv - 1) / dv;
  const V3 rt = camFwd.cross(camUp).norm(), up = rt.cross(camFwd); const float ty = std::tan(camFov * PI_ / 360.f), tx = ty * SW / SH;
  { const int key = cloudKey() * 64 + cloudEpoch * 8 + q; const V3 r1 = rt * tx, u1 = up * ty;
    if (clLast == key && rtCloud.f && rtCloud.w == std::max(4, cw) && rtCloud.h == std::max(4, ch) && !(frameNo & 1) && S.t - clT < .12f && clAt.dist(camPos) < 12.f && (camPos.y < CL_BASE - 30.f || camPos.y > CL_TOP + 30.f)) {
      cloudMatrix(camFwd, r1, u1); bool in = true; for (int k = 0; k < 4; k++) { const float x = k & 1 ? 1.f : -1.f, y = k & 2 ? 1.f : -1.f, w = clH[2] * x + clH[5] * y + clH[8]; in = in && w > .1f && std::fabs(clH[0] * x + clH[3] * y + clH[6]) < w && std::fabs(clH[1] * x + clH[4] * y + clH[7]) < w; }
      if (in) return; }
    clLast = key; clT = S.t; clAt = camPos; clF = camFwd; clR = r1 * CL_PAD; clU = u1 * CL_PAD; cloudMatrix(camFwd, r1, u1); }
  rtCloud.setup(cw, ch); rtCloud.bind(); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); const GLuint p = owOn ? owCloudProg(q == 2 ? 0 : 1) : progC[q == 2 ? 0 : 1]; glUseProgram(p); if (owOn) glUniform2f(uLoc(p, "u_cv"), oe.cvA, oe.cvB);
  const V3 r = clR, u = clU, w = cloudWind(), sc = linSun * (1.f - .34f * nightK), ha = linHemi, fc = sq3(env.fogC);
  glUniform1i(uLoc(p, "u_n"), 0); glUniform1i(uLoc(p, "u_w"), 1); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, tCloudMap); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tNoise3);
  glUniform3f(uLoc(p, "u_cam"), camPos.x, camPos.y, camPos.z); glUniform3f(uLoc(p, "u_f"), camFwd.x, camFwd.y, camFwd.z); glUniform3f(uLoc(p, "u_r"), r.x, r.y, r.z); glUniform3f(uLoc(p, "u_u"), u.x, u.y, u.z);
  glUniform3f(uLoc(p, "u_sunD"), env.sunD.x, env.sunD.y, env.sunD.z); glUniform3f(uLoc(p, "u_sunC"), sc.x, sc.y, sc.z);
  const V3 am = ha * 1.0f + fc * .35f, ag = ha * .30f + fc * .42f; glUniform3f(uLoc(p, "u_amb"), am.x, am.y, am.z); glUniform3f(uLoc(p, "u_ambG"), ag.x, ag.y, ag.z); { const float k = 1.f + 1.7f * nightK; glUniform3f(uLoc(p, "u_fogC"), fc.x * k, fc.y * k, fc.z * k); }   // night: far clouds take the glow of the horizon, not the darker haze over the land
  glUniform4f(uLoc(p, "u_p"), CL_BASE, CL_TOP, std::fmod(w.x, CL_TILE), std::fmod(w.z, CL_TILE)); glUniform4f(uLoc(p, "u_q"), linFogD, std::fmod(S.t, 160.f), lerpf(5200.f, 3400.f, nightK), lerpf(2600.f, 1100.f, nightK));   // night: the far, flat-seen part of the layer melts into the dark instead of lying as a band on the horizon
  glUniform3f(uLoc(p, "u_fg"), fogS, fogEff(), std::min(5200.f, fogFar * 1.3f)); fullTri();
  if (nightK > .5f) {   // against a dark sky every step of the small buffer shows: soften it once more, two cheap passes at its own size
    static Rt tmp; static int ep = -1; if (ep != glEpoch) { tmp = Rt(); ep = glEpoch; } tmp.setup(rtCloud.w, rtCloud.h); rtCloudN.setup(rtCloud.w, rtCloud.h); glUseProgram(progQ); glUniformMatrix4fv(uLoc(progQ, "u_vp"), 1, GL_FALSE, M4().m); glUniform1i(uLoc(progQ, "u_tex"), 0); { static const float I[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; glUniformMatrix3fv(uLoc(progQ, "u_h"), 1, GL_FALSE, I); }
    for (int i = 0; i < 2; i++) { (i ? rtCloudN : tmp).bind(); glBindTexture(GL_TEXTURE_2D, i ? tmp.t : rtCloud.t); const float o = i ? 1.f : .5f; glUniform4f(uLoc(progQ, "u_t"), 1.f / rtCloud.w, 1.f / rtCloud.h, o / rtCloud.w, o / rtCloud.h); glBindBuffer(GL_ARRAY_BUFFER, triVbo); fullTri(); } }
}
static void drawClouds(const M4& proj) {   // inside the scene: the buffer goes on the plane where the view enters the layer, so the depth test sorts it against hills and planes without a depth texture
  static GLuint vb = 0; static int ep = -1; if (ep != glEpoch) { vb = 0; ep = glEpoch; } if (!vb) glGenBuffers(1, &vb);
  V3 v[6]; M4 vp = gVP; const bool below = camPos.y < CL_BASE - 25.f, above = camPos.y > CL_TOP + 25.f;
  if (below || above) { const float R = 6400.f, y = below ? CL_BASE : CL_TOP, x0 = camPos.x - R, x1 = camPos.x + R, z0 = camPos.z - R, z1 = camPos.z + R; const V3 q[4] = {V3(x0, y, z0), V3(x1, y, z0), V3(x1, y, z1), V3(x0, y, z1)}; int k = 0; for (int i : {0, 1, 2, 0, 2, 3}) v[k++] = q[i]; }
  else { const float d = 95.f, z = (proj.m[10] * -d + proj.m[14]) / d; const V3 q[4] = {V3(-1, -1, z), V3(1, -1, z), V3(1, 1, z), V3(-1, 1, z)}; int k = 0; for (int i : {0, 1, 2, 0, 2, 3}) v[k++] = q[i]; vp = M4(); }
  glUseProgram(progQ); glUniformMatrix4fv(uLoc(progQ, "u_vp"), 1, GL_FALSE, vp.m); glUniform1i(uLoc(progQ, "u_tex"), 0); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, nightK > .5f ? rtCloudN.t : rtCloud.t);
  glUniformMatrix3fv(uLoc(progQ, "u_h"), 1, GL_FALSE, clH); glUniform4f(uLoc(progQ, "u_t"), 1.f / fbW, 1.f / fbH, .9f / rtCloud.w, .9f / rtCloud.h);
  glEnable(GL_BLEND); glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); glDepthMask(GL_FALSE);
  glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STREAM_DRAW); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(V3), (void*)0); glEnableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3);
  glDrawArrays(GL_TRIANGLES, 0, 6); drawCalls++; glDepthMask(GL_TRUE); glDisable(GL_BLEND);
}
