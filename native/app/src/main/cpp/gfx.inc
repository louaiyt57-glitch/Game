// ---- rendering engine: shaders, meshes, procedural pixel textures, particles, low-res FBO
struct Vert { float x, y, z, nx, ny, nz, u, v; uint8_t r, g, b, a; };
struct Mesh {
  GLuint vbo = 0, ibo = 0, ibs = 0; int n = 0; V3 c; float r = 0;   // n: vertices to draw (indices when ibo is set)
  void release() { if (vbo) glDeleteBuffers(1, &vbo); if (ibo) glDeleteBuffers(1, &ibo); if (ibs) glDeleteBuffers(1, &ibs); vbo = ibo = ibs = 0; n = 0; }
  void forget() { vbo = ibo = ibs = 0; }   // the GL context is gone
};
static bool glReady = false;
static std::vector<GLuint> deadBufs;

static GLuint compile(GLenum type, const char* src) {
  GLuint s = glCreateShader(type); glShaderSource(s, 1, &src, nullptr); glCompileShader(s);
  GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) { char log[512]; glGetShaderInfoLog(s, 512, nullptr, log); std::fprintf(stderr, "shader error: %s\n", log); }
  return s;
}
// attribs: names bound to locations 0, 1, 2 ... before linking; def: "#define" lines put in front of both sources
static GLuint makeProg(const char* vs, const char* fs, std::initializer_list<const char*> attribs, const char* def = "") {
  GLuint p = glCreateProgram(); const std::string v = std::string(def) + vs, f = std::string(def) + fs;
  glAttachShader(p, compile(GL_VERTEX_SHADER, v.c_str())); glAttachShader(p, compile(GL_FRAGMENT_SHADER, f.c_str()));
  int i = 0; for (const char* a : attribs) glBindAttribLocation(p, i++, a);
  glLinkProgram(p);
#ifdef BR_DBG
  { GLint ok = 0; glGetProgramiv(p, 0x8B82, &ok); if (!ok) { char log[512]; glGetProgramInfoLog(p, 512, nullptr, log); std::fprintf(stderr, "link error: %s %s\n", def, log); } }
#endif
  return p;
}

#include "shaders.inc"
#include "ground.inc"
struct PostFx { V3 shT = V3(.5f, .5f, .5f), hiT = V3(.5f, .5f, .5f); float con = .15f, vib = 1.1f, bloom = .6f, expo = 1.f, vig = .3f, thr = .7f; V3 sunCol = V3(1, .9f, .7f); float sunI = 0, sunX = .5f, sunY = .5f; };
static PostFx post; static bool fbLinear = true;
static V3 sq3(V3 v) { return V3(v.x * v.x, v.y * v.y, v.z * v.z); }   // display colour -> linear light (gamma 2)

static GLuint progP = 0, progS = 0, progU = 0, progF = 0, progF2 = 0, progF3 = 0, progSh = 0, progV = 0, progJ = 0, progK = 0, progC[2] = {0, 0}, progShF = 0, progQ = 0, progB = 0, progWk = 0, progT = 0, progR = 0, progX = 0;
enum { WV_GROUND, WV_WATER, WV_OBJECT, WV_FOLIAGE, WV_G0, WV_G1, WV_G2, WV_G3, WV_G4, WV_METAL, WV_WAT0, WV_WAT1, WV_FOL0, WV_G5, WV_G6, WV_BED, WV_BAKE, WV_N };   // variants of the world shader. Land: WV_GROUND has everything (airbase, roads), G0 far, G1 far + shore, G2 near, G3 near + shore, G4 near + shore + live light and shadows (ground.inc), G5 near + shore + roads, G6 the same + airbase, BED deep under water. METAL: planes and vehicles (OBJECT is everything else). WATER: lava and ice, WAT0 plain water, WAT1 near the engine fire or a blast. FOLIAGE is trees near such light, FOL0 the others
static GLuint progW[WV_N] = {0};
// perf: cached uniform locations. glGetUniformLocation is a string lookup inside the driver, so code that runs every frame asks this table instead.
// Keys are (program, name pointer): pass string literals or other static names only. Cleared in initGfx and gfxLost.
struct ULocE { GLuint p; const char* n; GLint l; };
static ULocE uLocT[512]; static int uLocN = 0;
static GLint uLoc(GLuint p, const char* n) {
  for (int i = 0; i < uLocN; i++) if (uLocT[i].p == p && uLocT[i].n == n) return uLocT[i].l;
  GLint l = glGetUniformLocation(p, n); if (uLocN < 512) uLocT[uLocN++] = {p, n, l}; return l;
}
static GLint wU[48];
enum { U_VP, U_MODEL, U_TEX, U_USETEX, U_USEVC, U_TINT, U_EMIS, U_ALPHA, U_UNLIT, U_HEMIS, U_HEMIG, U_SUNC, U_SUND, U_PL0, U_PLC0, U_PL1, U_PLC1, U_FOGC, U_FOGD, U_CAM, U_CAMF, U_SAT, U_TIME, U_MACRO, U_VX, U_SHVP, U_SH, U_SHI, U_DET, U_BLEND, U_DETN, U_WAV, U_WX, U_WXP, U_ENV, U_SSH, U_SSVP, U_HUL, U_MOR, U_FG, U_LM, U_LMAP, U_DSH, U_DSVP, U_DSN, U_N };
static const char* wNames[U_N] = {"u_vp", "u_model", "u_tex", "u_useTex", "u_useVC", "u_tint", "u_emis", "u_alpha", "u_unlit", "u_hemiS", "u_hemiG", "u_sunC", "u_sunD", "u_pl0", "u_plc0", "u_pl1", "u_plc1", "u_fogC", "u_fogD", "u_cam", "u_camF", "u_sat", "u_time", "u_macro", "u_vx", "u_shVP", "u_sh", "u_shi", "u_det", "u_blend", "u_detN", "u_wav", "u_wx", "u_wxp", "u_env", "u_ssh", "u_ssVP", "u_hul", "u_mor", "u_fg", "u_lm", "u_lmap", "u_dsh", "u_dsVP", "u_dsN"};
static GLint wUV[WV_N][U_N], wUSh[2][U_N];   // wUSh: the shadow programs, solid and foliage
static int curW = -1;   // the variant that is bound, -1: a shadow program
static void useW(int v) { curW = v; glUseProgram(progW[v]); std::memcpy(wU, wUV[v], sizeof(GLint) * U_N); }   // switch variant: wU[] always holds the uniform locations of the bound one

// scene environment (set per map, per frame)
struct Env {
  V3 fogC, hemiS, hemiG, sunC, sunD; float fogD = .004f, sat = 1;
  V3 plc0, plc1; V3 pl0, pl1; float pr0 = 160, pr1 = 34; float pi0 = 0, pi1 = .6f;
};
static Env env;
static M4 gVP; static V3 gCam, gCamF; static float gFov = 62;

// perf: triangles are built as loose corners, three vertices each; identical corners are merged here and drawn through an index buffer, so the GPU transforms
// every vertex once instead of up to six times (planes, trees and boulders shrink to a third or less). Same triangles, same order, same picture.
struct MeshData { std::vector<Vert> v; std::vector<unsigned short> i, s; };   // i empty: draw v as it is. s: the same triangles for the shadow maps, which only care about positions: corners that differ in normal or colour alone are one vertex there
static void weldMesh(const std::vector<Vert>& s, MeshData& o) {
  o.v.clear(); o.i.clear(); o.s.clear(); const size_t n = s.size(); size_t cap = 64; while (cap < n * 2) cap <<= 1; std::vector<int> tab(cap, -1); o.i.reserve(n);
  for (const Vert& q : s) { uint32_t w[9], h = 2166136261u; std::memcpy(w, &q, sizeof w); for (uint32_t k : w) { h = (h ^ k) * 16777619u; h ^= h >> 15; } size_t p = h & (cap - 1);
    while (tab[p] >= 0 && std::memcmp(&o.v[tab[p]], &q, sizeof(Vert))) p = (p + 1) & (cap - 1);
    if (tab[p] < 0) { if (o.v.size() >= 65535) { o.v = s; o.i.clear(); return; } tab[p] = (int)o.v.size(); o.v.push_back(q); } o.i.push_back((unsigned short)tab[p]); }
  std::fill(tab.begin(), tab.end(), -1); static thread_local std::vector<unsigned short> to; to.resize(o.v.size()); size_t uniq = 0;
  for (size_t k = 0; k < o.v.size(); k++) { uint32_t w[3], h = 2166136261u; std::memcpy(w, &o.v[k], sizeof w); for (uint32_t q : w) { h = (h ^ q) * 16777619u; h ^= h >> 15; } size_t p = h & (cap - 1);
    while (tab[p] >= 0 && std::memcmp(&o.v[tab[p]], &o.v[k], 12)) p = (p + 1) & (cap - 1); if (tab[p] < 0) { tab[p] = (int)k; uniq++; } to[k] = (unsigned short)tab[p]; }
  o.s.clear(); if (uniq * 4 < o.v.size() * 3) { o.s.resize(o.i.size()); for (size_t k = 0; k < o.i.size(); k++) o.s[k] = to[o.i[k]]; }
}
static_assert(sizeof(Vert) == 36, "weldMesh compares vertices as nine words");
static Mesh uploadMesh(const std::vector<Vert>& v, const std::vector<unsigned short>& ix, const std::vector<unsigned short>& sx = {}) {
  Mesh m; if (v.empty()) return m;
  glGenBuffers(1, &m.vbo); glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
  glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vert), v.data(), GL_STATIC_DRAW);
  if (!ix.empty()) { glGenBuffers(1, &m.ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * 2, ix.data(), GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); }
  if (!sx.empty()) { glGenBuffers(1, &m.ibs); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ibs); glBufferData(GL_ELEMENT_ARRAY_BUFFER, sx.size() * 2, sx.data(), GL_STATIC_DRAW); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); }
  m.n = (int)(ix.empty() ? v.size() : ix.size());
  V3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
  for (auto& q : v) { lo.x = std::min(lo.x, q.x); lo.y = std::min(lo.y, q.y); lo.z = std::min(lo.z, q.z); hi.x = std::max(hi.x, q.x); hi.y = std::max(hi.y, q.y); hi.z = std::max(hi.z, q.z); }
  m.c = (lo + hi) * .5f; m.r = (hi - lo).len() * .5f;
  return m;
}
static Mesh makeMesh(const std::vector<Vert>& v, bool index = true) {   // index = false: for the few meshes that are drawn by hand with glDrawArrays
  if (!index || v.size() < 36) return uploadMesh(v, {}); MeshData d; weldMesh(v, d); return uploadMesh(d.v, d.i, d.s);
}

// ---------- materials
struct Mat { GLuint tex = 0; V3 tint = {1, 1, 1}; V3 emis = {0, 0, 0}; bool vc = false; float alpha = 1; bool unlit = false; bool blendAdd = false; bool blend = false; bool depthWrite = true; bool cullBack = false; bool metal = false; bool skin = false; };   // skin: painted aircraft metal with panel joints and rivets (texHull)

// Blending inside the scene buffer never touches its alpha channel: opaque surfaces store their distance there for the ink-outline pass,
// so glass, water, smoke and glows must leave it as they found it.
static inline void sceneBlend(bool add) { glBlendFuncSeparate(GL_SRC_ALPHA, add ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); }
static void setMat(const Mat& m) {
  if (curW == WV_OBJECT || curW == WV_METAL) { const int v = (m.metal || m.skin) && !m.unlit ? WV_METAL : WV_OBJECT; if (v != curW) useW(v); }
  glUniform1f(wU[U_USETEX], m.tex ? 1.f : 0.f);
  if (m.tex) glBindTexture(GL_TEXTURE_2D, m.tex);
  glUniform1f(wU[U_USEVC], m.vc ? 1.f : 0.f);
  glUniform3f(wU[U_TINT], m.tint.x, m.tint.y, m.tint.z);
  glUniform3f(wU[U_EMIS], m.emis.x, m.emis.y, m.emis.z);
  glUniform1f(wU[U_ALPHA], m.alpha); glUniform1f(wU[U_UNLIT], m.unlit ? 1.f : 0.f); glUniform1f(wU[U_MACRO], m.skin ? 4.f : m.metal ? 3.f : 0.f);
  if (m.blendAdd) { glEnable(GL_BLEND); sceneBlend(true); }
  else if (m.blend) { glEnable(GL_BLEND); sceneBlend(false); }
  else glDisable(GL_BLEND);
  glUniform1f(wU[U_BLEND], (m.blend || m.blendAdd) ? 1.f : 0.f);
  glDepthMask(m.depthWrite ? GL_TRUE : GL_FALSE);
}
static float fpsWorst = 0; static int drawCalls = 0; static bool drawSolid = false;   // drawSolid: the solid shadow program is on
static void drawMesh(const Mesh& m, const M4& model) {
  if (!m.vbo || !m.n) return;
  glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)12);
  glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)24);
  glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vert), (void*)32);
  glUniformMatrix4fv(wU[U_MODEL], 1, GL_FALSE, model.m);
  if (m.ibo) { glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, drawSolid && m.ibs ? m.ibs : m.ibo); glDrawElements(GL_TRIANGLES, m.n, GL_UNSIGNED_SHORT, (void*)0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); }
  else glDrawArrays(GL_TRIANGLES, 0, m.n);
  drawCalls++;
}
// frustum test of a bounding sphere (world space)
static bool sphereVisible(V3 c, float r) {
  V3 d = c - gCam; float z = d.dot(gCamF);
  if (z < -r) return false;
  return true;   // plane test refined in drawWorld using clip coordinates
}
// the planes of the bound view, exact (left, right, bottom, top, near). Worked out once per view
static const float (*viewPlanes())[4] {
  static M4 at; static float P[5][4]; static bool have = false; const float* m = gVP.m; if (have && !std::memcmp(at.m, m, sizeof at.m)) return P; have = true; at = gVP;
  for (int k = 0; k < 5; k++) { const int row = k < 4 ? k >> 1 : 2; const float sg = k & 1 ? -1.f : 1.f; float q[4]; for (int c = 0; c < 4; c++) q[c] = m[c * 4 + 3] + sg * m[c * 4 + row];
    const float l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]), il = l > 1e-12f ? 1.f / l : 0.f; for (int c = 0; c < 4; c++) P[k][c] = q[c] * il; if (l <= 1e-12f) P[k][3] = 1e9f; }
  return P;
}
static bool clipVisible(V3 c, float r) { const float (*P)[4] = viewPlanes(); for (int k = 0; k < 5; k++) if (P[k][0] * c.x + P[k][1] * c.y + P[k][2] * c.z + P[k][3] < -r) return false; return true; }
static bool boxVisible(V3 c, V3 h) { const float (*P)[4] = viewPlanes(); for (int k = 0; k < 5; k++) if (P[k][0] * c.x + P[k][1] * c.y + P[k][2] * c.z + P[k][3] < -(std::fabs(P[k][0]) * h.x + std::fabs(P[k][1]) * h.y + std::fabs(P[k][2]) * h.z)) return false; return true; }

// ---------- procedural pixel textures
struct Canvas {
  int S; std::vector<uint8_t> px;
  explicit Canvas(int s) : S(s), px((size_t)s * s * 4, 0) {}
  void rect(int x, int y, int w, int h, uint32_t rgb, float a) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) {
      int xx = ((i % S) + S) % S, yy = ((j % S) + S) % S; uint8_t* p = &px[((size_t)yy * S + xx) * 4];
      float c[3]; unpackRGB(rgb, c);
      for (int k = 0; k < 3; k++) p[k] = (uint8_t)(p[k] * (1 - a) + c[k] * 255 * a + .5f);
      p[3] = 255;
    }
  }
};
static GLuint makeTex(int w, int h, const uint8_t* px, bool repeat, bool mip, bool linear = false) {
  GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
  if (mip) { glGenerateMipmap(GL_TEXTURE_2D); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR); }
  else glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  return t;
}
static void freeTex(GLuint& t) { if (t) glDeleteTextures(1, &t); t = 0; }
static inline uint32_t H(const char* s) { return parseHex(s); }

static GLuint texWall(uint32_t base, uint32_t seed, uint32_t lit, uint32_t dk) {
  Canvas c(32); Rng r(seed);
  c.rect(0, 0, 32, 32, base, 1);
  for (int i = 0; i < 90; i++) { bool a = r() < .5f; int x = (int)(r() * 32), y = (int)(r() * 32); c.rect(x, y, 1, 1, a ? 0 : 0xffffff, a ? .12f : .07f); }
  for (int cy = 0; cy < 4; cy++) for (int cx = 0; cx < 4; cx++) {
    int x = cx * 8, y = cy * 8; float q = r();
    c.rect(x + 1, y + 1, 6, 6, 0, .5f);
    uint32_t pane = q < .1f ? lit : q < .22f ? 0x05070a : dk;
    c.rect(x + 2, y + 2, 4, 4, pane, 1);
    if (q >= .22f && q < .5f) { c.rect(x + 2, y + 2, 1, 1, 0xc8d7e6, .55f); c.rect(x + 3, y + 3, 1, 1, 0xc8d7e6, .55f); }
    if (q >= .5f && q < .62f) c.rect(x + 2, y + 2, 4, 2, 0xd2c8aa, .5f);
    c.rect(x + 4, y + 2, 1, 4, 0, .45f);
    c.rect(x + 1, y + 7, 6, 1, 0xffffff, .18f);
    if (q > .88f) { c.rect(x, y + 5, 8, 1, 0x141416, .8f); c.rect(x, y + 7, 8, 1, 0x141416, .8f); }
  }
  for (int k = 0; k < 4; k++) c.rect(0, k * 8, 32, 1, 0, .3f);
  for (int i = 0; i < 2; i++) c.rect((int)(r() * 32), 0, 1, 32, 0x0a0806, .2f);
  return makeTex(32, 32, c.px.data(), true, true);
}
static GLuint texConc(uint32_t base) {
  Canvas c(32); Rng r(77); c.rect(0, 0, 32, 32, base, 1);
  for (int i = 0; i < 120; i++) { bool a = r() < .5f; int x = (int)(r() * 32), y = (int)(r() * 32); c.rect(x, y, 1, 1, a ? 0 : 0xffffff, a ? .16f : .09f); }
  for (int x = 4; x < 32; x += 16) for (int y = 4; y < 32; y += 16) c.rect(x, y, 2, 2, 0, .5f);
  c.rect(0, 0, 32, 1, 0, .3f); c.rect(0, 16, 32, 1, 0, .3f);
  return makeTex(32, 32, c.px.data(), true, true);
}
static GLuint texHazard() {
  Canvas c(32);
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) c.rect(x, y, 1, 1, ((x + y) >> 2) & 1 ? 0xffb21e : 0x17130c, 1);
  return makeTex(32, 32, c.px.data(), true, true);
}
static GLuint texBlock(int kind) {   // 0 grass 1 dirt 2 stone 3 plank 4 log 5 leaf 6 cobble
  static const uint32_t P[7][4] = {{0x5f9e3b, 0x4f8a2f, 0x70b046, 0x3f7a26}, {0x8a6240, 0x76502f, 0x9b7350, 0x684628}, {0x8c8c8c, 0x797979, 0x9d9d9d, 0x686868},
    {0xb48b52, 0x9e7842, 0xc49c62, 0x8c6a38}, {0x5c4428, 0x4a3520, 0x6c502e, 0x3b2a18}, {0x2f7d2a, 0x3a9333, 0x256b22, 0x46a83c}, {0x7f7f7f, 0x6b6b6b, 0x919191, 0x5a5a5a}};
  static const int klen[7] = {5, 4, 5, 5, 3, 4, 6};
  Canvas c(32); Rng r(klen[kind] * 91 + 7);
  for (int y = 0; y < 32; y += 2) for (int x = 0; x < 32; x += 2) c.rect(x, y, 2, 2, P[kind][(int)(r() * 4)], 1);
  c.rect(0, 0, 32, 1, 0, .28f); c.rect(0, 0, 1, 32, 0, .28f); c.rect(0, 16, 32, 1, 0, .28f); c.rect(16, 0, 1, 32, 0, .28f);
  if (kind == 3) { c.rect(0, 8, 32, 1, 0, .3f); c.rect(0, 24, 32, 1, 0, .3f); }
  return makeTex(32, 32, c.px.data(), true, true);
}
static GLuint texGround(uint32_t base, int gk) {   // gk: 0 plain,1 grass,2 sand,3 snow,4 lava,5 road
  Canvas c(64); Rng r(5);
  if (gk == 6) {   // sea: pixel water with white streaks
    static const uint32_t W[4] = {0x1a5da6, 0x1f68b4, 0x17559a, 0x1c62ad}; for (int y = 0; y < 64; y += 4) for (int x = 0; x < 64; x += 4) c.rect(x, y, 4, 4, W[(int)(r() * 4)], 1);
    for (int i = 0; i < 22; i++) c.rect(((int)(r() * 14)) * 4, ((int)(r() * 16)) * 4, 8 + ((int)(r() * 2)) * 4, 2, 0xcfe8ff, .26f);
  } else if (gk == 1) { static const uint32_t P[4] = {0x5d9c3a, 0x4f8a2f, 0x6fb044, 0x478326}; for (int y = 0; y < 64; y += 4) for (int x = 0; x < 64; x += 4) c.rect(x, y, 4, 4, P[(int)(r() * 4)], 1); }
  else if (gk == 5) {
    c.rect(0, 0, 64, 64, base, 1);
    for (int i = 0; i < 400; i++) { bool a = r() < .5f; int x = (int)(r() * 64), y = (int)(r() * 64); c.rect(x, y, 1, 1, a ? 0 : 0xffffff, a ? .25f : .05f); }
    for (int x = 0; x < 64; x += 16) { c.rect(x, 31, 8, 2, 0xebc850, .75f); c.rect(31, x, 2, 8, 0xebc850, .75f); }
  } else {
    c.rect(0, 0, 64, 64, base, 1);
    for (int i = 0; i < 500; i++) { bool a = r() < .5f; int x = (int)(r() * 64), y = (int)(r() * 64);
      if (gk == 3) c.rect(x, y, 1, 1, a ? 0x3c506e : 0xffffff, a ? .18f : .5f); else c.rect(x, y, 1, 1, a ? 0 : 0xffffff, a ? .2f : .06f); }
    if (gk == 2) for (int y = 6; y < 64; y += 14) for (int x = 0; x < 64; x++) if (((x + y) % 9) < 4) c.rect(x, y + ((x >> 3) & 1), 1, 1, 0x78501e, .25f);
    if (gk == 4) for (int i = 0; i < 4; i++) { int x = (int)(r() * 64), y = (int)(r() * 64); for (int k = 0; k < 12; k++) { c.rect(x & 63, y & 63, 1, 1, 0xff6e14, .9f); x += (int)(r() * 3) - 1; y += (int)(r() * 3) - 1 + (k & 1); } }
    else if (gk != 3) for (int i = 0; i < 4; i++) { int x = (int)(r() * 64), y = (int)(r() * 64); for (int k = 0; k < 14; k++) { c.rect(x & 63, y & 63, 1, 1, 0, .5f); x += (int)(r() * 3) - 1; y += (int)(r() * 3) - 1 + (k & 1); } }
    for (int i = 0; i < 3; i++) { int x = (int)(r() * 64), y = (int)(r() * 64), w = 5 + (int)(r() * 8); c.rect(x, y, w, 4, 0, .18f); }
  }
  return makeTex(64, 64, c.px.data(), true, true);
}
static GLuint texSoft() {
  uint8_t px[8 * 8 * 4]; for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { bool on = std::hypot(x - 3.5f, y - 3.5f) < 3.7f; uint8_t* p = px + (y * 8 + x) * 4; p[0] = p[1] = p[2] = 255; p[3] = on ? 255 : 0; }
  return makeTex(8, 8, px, false, false);
}
// soft turbulent puffs: a 2x2 atlas of 64 px cells (four different clouds). Smoke carries its own shading (dense core darker, thin rim lighter); fire stays white so the particle colour decides.
static float pfHash(int x, int y, int s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffffffu) / 16777216.f; }
static float pfNoise(float x, float y, int s) {
  int xi = (int)std::floor(x), yi = (int)std::floor(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  float a = pfHash(xi, yi, s), b = pfHash(xi + 1, yi, s), c = pfHash(xi, yi + 1, s), d = pfHash(xi + 1, yi + 1, s); return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}
static float pfSmooth(float a, float b, float x) { float t = std::min(1.f, std::max(0.f, (x - a) / (b - a))); return t * t * (3 - 2 * t); }
// one sheet, eight puffs. RG = surface normal, B = how open to the light (0 deep between two billows, 1 on top of one), A = density. Each puff is a heap of round
// billows with smaller ones growing on them, like the head of a real explosion cloud.
static GLuint texPuffs() {
  const int C = 192, OUT = 256, W = OUT * 4, HH = OUT * 2; static std::vector<uint8_t> px;
  if (px.empty()) { px.assign((size_t)W * HH * 4, 0);
    auto cell = [&](int v) { std::vector<float> H(C * C, 0.f), L(C * C), T(C * C); uint32_t sd = 0x51f15e + v * 7919u; auto R = [&] { return (float)(mulberry(sd) / 4294967296.0); };
      auto ball = [&](float x, float y, float z, float r) { const int x0 = std::max(0, (int)((x - r + 1) * .5f * C)), x1 = std::min(C - 1, (int)((x + r + 1) * .5f * C) + 1), y0 = std::max(0, (int)((y - r + 1) * .5f * C)), y1 = std::min(C - 1, (int)((y + r + 1) * .5f * C) + 1);
        for (int j = y0; j <= y1; j++) for (int i = x0; i <= x1; i++) { const float u = (i + .5f) / C * 2 - 1 - x, w = (j + .5f) / C * 2 - 1 - y, q = r * r - u * u - w * w; if (q <= 0) continue; float& h = H[j * C + i]; h = std::max(h, z + std::sqrt(q)); } };
      ball(0, 0, 0, .42f);
      const float el = .75f + .3f * R(), ea = R() * 6.283f, ec = std::cos(ea), es = std::sin(ea);
      for (int k = 0; k < 11; k++) { const float an = k * 2.399f + R() * .9f, d = .14f + .32f * std::sqrt((k + R()) / 11.f); float x = std::cos(an) * d, y = std::sin(an) * d * el; const float X = x * ec - y * es, Y = x * es + y * ec, r = .17f + .15f * R(), z = .30f * (1 - d * 1.5f) * R(); ball(X, Y, z, r);
        for (int m = 0; m < 12; m++) { const float a2 = R() * 6.283f, t = R(), sr = std::sqrt(t), r2 = r * (.24f + .24f * R()); const float bx = X + std::cos(a2) * r * sr * .95f, by = Y + std::sin(a2) * r * sr * .95f, bz = z + r * std::sqrt(1 - t) * .88f; ball(bx, by, bz, r2);
          for (int q = 0; q < 2; q++) { const float a3 = R() * 6.283f, t3 = R(), s3 = std::sqrt(t3); ball(bx + std::cos(a3) * r2 * s3, by + std::sin(a3) * r2 * s3, bz + r2 * std::sqrt(1 - t3) * .85f, r2 * (.30f + .22f * R())); } } }
      auto blur = [&](const std::vector<float>& a, std::vector<float>& o, int r) { for (int j = 0; j < C; j++) { float s = 0; for (int i = -r; i <= r; i++) s += a[j * C + std::max(0, std::min(C - 1, i))]; for (int i = 0; i < C; i++) { T[j * C + i] = s / (2 * r + 1); s += a[j * C + std::min(C - 1, i + r + 1)] - a[j * C + std::max(0, i - r)]; } }
        for (int i = 0; i < C; i++) { float s = 0; for (int j = -r; j <= r; j++) s += T[std::max(0, std::min(C - 1, j)) * C + i]; for (int j = 0; j < C; j++) { o[j * C + i] = s / (2 * r + 1); s += T[std::min(C - 1, j + r + 1) * C + i] - T[std::max(0, j - r) * C + i]; } } };
      std::vector<float> A(C * C), S1(C * C); blur(H, S1, 1); blur(H, L, 7); std::vector<float> L2(C * C); blur(H, L2, 20); blur(H, A, 4);
      std::vector<uint8_t> o(C * C * 4);
      for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) { const int i = y * C + x; const float u = (x + .5f) / C * 2 - 1, w = (y + .5f) / C * 2 - 1, r = std::sqrt(u * u + w * w), nz = pfNoise(u * 9 + 20 + v * 7, w * 9 + 20, v + 40) * .6f + pfNoise(u * 21 + 20, w * 21 + 20 + v * 5, v + 60) * .4f;
        const float gx = S1[y * C + std::min(C - 1, x + 1)] - S1[y * C + std::max(0, x - 1)], gy = S1[std::min(C - 1, y + 1) * C + x] - S1[std::max(0, y - 1) * C + x]; V3 n(-gx * C * .25f, gy * C * .25f, 1.f); n = V3(n.x * .8f + u * .35f, n.y * .8f - w * .35f, n.z).norm();
        o[i * 4] = (uint8_t)(127.5f + 127.f * n.x); o[i * 4 + 1] = (uint8_t)(127.5f + 127.f * n.y); o[i * 4 + 2] = (uint8_t)(255.f * std::min(1.f, std::max(0.f, .52f + (H[i] - L[i]) * 5.2f + (H[i] - L2[i]) * 1.1f)));
        o[i * 4 + 3] = (uint8_t)(255.f * pfSmooth(.02f, .30f, A[i] - .10f * nz) * pfSmooth(1.f, .84f, r)); }
      const int cx = v & 3, cy = v >> 2; for (int y = 0; y < OUT; y++) for (int x = 0; x < OUT; x++) { const float fx = std::max(0.f, std::min(C - 1.001f, (x + .5f) * C / OUT - .5f)), fy = std::max(0.f, std::min(C - 1.001f, (y + .5f) * C / OUT - .5f)); const int i = (int)fx, j = (int)fy; const float a = fx - i, b = fy - j; uint8_t* q = &px[(((size_t)cy * OUT + y) * W + (size_t)cx * OUT + x) * 4];
        for (int k = 0; k < 4; k++) q[k] = (uint8_t)((o[(j * C + i) * 4 + k] * (1 - a) + o[(j * C + i + 1) * 4 + k] * a) * (1 - b) + (o[((j + 1) * C + i) * 4 + k] * (1 - a) + o[((j + 1) * C + i + 1) * 4 + k] * a) * b + .5f); } };
    std::vector<std::thread> th; for (int t = 0; t < 4; t++) th.emplace_back([&cell, t] { cell(t); cell(t + 4); }); for (auto& t : th) t.join(); }
  GLuint t = makeTex(W, HH, px.data(), false, true, true); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST); return t;
}
static GLuint texGlow() {   // radial falloff: sparks, embers, flashes, soft halos
  static uint8_t px[64 * 64 * 4]; for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { float r = std::hypot((x + .5f) / 32.f - 1, (y + .5f) / 32.f - 1), a = std::pow(std::max(0.f, 1 - r), 2.f); uint8_t* o = &px[(y * 64 + x) * 4]; o[0] = o[1] = o[2] = 255; o[3] = (uint8_t)(255.f * a); }
  return makeTex(64, 64, px, false, false, true);
}
static GLuint texRingSoft() {   // shockwave: a bright thin crest with a faint trailing wake
  static uint8_t px[128 * 128 * 4]; for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) { float r = std::hypot((x + .5f) / 64.f - 1, (y + .5f) / 64.f - 1), cr = (r - .8f) / .07f, a = std::exp(-cr * cr) + .22f * pfSmooth(.35f, .8f, r) * (1 - pfSmooth(.8f, .86f, r));
    a *= pfSmooth(1.f, .9f, r); uint8_t* o = &px[(y * 128 + x) * 4]; o[0] = o[1] = o[2] = 255; o[3] = (uint8_t)(255.f * std::min(1.f, a)); }
  return makeTex(128, 128, px, false, false, true);
}
// tileable ground detail (256 px): R grass strokes, G cracked rock, B pebble speckle; grey .5 = no change
static float pnoise(float x, float y, int P, int s) {
  int xi = (int)std::floor(x), yi = (int)std::floor(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  auto h = [&](int a, int b) { return pfHash(((a % P) + P) % P, ((b % P) + P) % P, s); };
  return (h(xi, yi) + (h(xi + 1, yi) - h(xi, yi)) * fx) * (1 - fy) + (h(xi, yi + 1) + (h(xi + 1, yi + 1) - h(xi, yi + 1)) * fx) * fy;
}
// tileable ground detail. Colour sheet: R grass and soil, G rock height (cracks, ledges), B soft fractal noise. Normal sheet: RG grass bumps, BA rock surface.
static GLuint tDetN = 0;
static GLuint texDetail() {
  const int W = 256; static std::vector<uint8_t> px, pn; if (px.empty()) { px.resize(W * W * 4); pn.resize(W * W * 4); std::vector<float> G(W * W), K(W * W);
    for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) { float u = x / (float)W, v = y / (float)W;
      float g = 0, a = .5f; int P = 6; for (int o = 0; o < 6; o++) { g += a * pnoise(u * P * (o < 3 ? 2 : 1), v * P, P * (o < 3 ? 2 : 1), 11 + o); a *= .62f; P *= 2; } g /= 1.24f;
      float tuft = pnoise(u * 48, v * 48, 48, 31) * .5f + pnoise(u * 96, v * 96, 96, 33) * .5f; G[y * W + x] = clampf(.5f + (g - .5f) * 1.7f + (tuft - .5f) * .55f, 0, 1);
      float r = 0; a = .5f; P = 4; for (int o = 0; o < 6; o++) { float n = pnoise(u * P, v * P, P, 51 + o); r += a * (o < 3 ? 1.f - std::fabs(n * 2 - 1) : n); a *= .5f; P *= 2; }
      auto wor = [&](float px_, float py_, int PX, int PY, int sd, float& id) { int xi = (int)std::floor(px_), yi = (int)std::floor(py_); float f1 = 9, f2 = 9; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int cx = ((xi + dx) % PX + PX) % PX, cy = ((yi + dy) % PY + PY) % PY; float ax = xi + dx + .12f + .76f * pfHash(cx, cy, sd) - px_, ay = yi + dy + .12f + .76f * pfHash(cx, cy, sd + 1) - py_, d = std::max(std::fabs(ax) * .9f + std::fabs(ay) * .35f, std::fabs(ay)); if (d < f1) { f2 = f1; f1 = d; id = pfHash(cx, cy, sd + 2); } else f2 = std::min(f2, d); } return f2 - f1; };   // fractured stone: angular blocks, each set a little higher or lower
      const float wx = u + .035f * (pnoise(u * 6, v * 6, 6, 81) - .5f) + .012f * (pnoise(u * 22, v * 22, 22, 82) - .5f), wy = v + .035f * (pnoise(u * 6, v * 6, 6, 83) - .5f) + .012f * (pnoise(u * 22, v * 22, 22, 84) - .5f); float i1 = 0, i2 = 0, e1 = wor(wx * 4, wy * 7, 4, 7, 90, i1), e2 = wor(wx * 11, wy * 17, 11, 17, 95, i2);
      const float brk = pfSmooth(.35f, .65f, pnoise(u * 5, v * 5, 5, 87)), crack = (1.f - pfSmooth(0.f, .08f, e1)) * (.02f + .30f * brk * brk) + (1.f - pfSmooth(0.f, .16f, e2)) * .30f * brk; r = 0; a = .5f; P = 6; for (int o = 0; o < 5; o++) { r += a * pnoise(u * P, v * P, P, 51 + o); a *= .55f; P *= 2; }
      K[y * W + x] = clampf(.10f + r * .52f + i1 * .26f + i2 * .16f * (.4f + .6f * brk) - .24f * crack, 0, 1);
      float f = 0; a = .5f; P = 4; for (int o = 0; o < 5; o++) { f += a * pnoise(u * P, v * P, P, 91 + o); a *= .5f; P *= 2; } uint8_t* o = &px[(y * W + x) * 4]; o[0] = (uint8_t)(255 * G[y * W + x]); o[1] = (uint8_t)(255 * K[y * W + x]); o[2] = (uint8_t)(255 * clampf(.5f + (f / .97f - .5f) * 1.9f, 0, 1)); o[3] = 255; }
    auto nrm = [&](const std::vector<float>& H, int x, int y, float k, uint8_t* o) { auto h = [&](int a, int b) { return H[((b + W) % W) * W + (a + W) % W]; }; V3 n((h(x - 1, y) - h(x + 1, y)) * k, (h(x, y - 1) - h(x, y + 1)) * k, 1.f); n = n.norm(); o[0] = (uint8_t)(127.5f + 127.f * n.x); o[1] = (uint8_t)(127.5f + 127.f * n.y); };
    for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) { nrm(G, x, y, 2.2f, &pn[(y * W + x) * 4]); nrm(K, x, y, 2.6f, &pn[(y * W + x) * 4 + 2]); } }
  tDetN = makeTex(W, W, pn.data(), true, true, true); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  GLuint t = makeTex(W, W, px.data(), true, true, true); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); return t;
}
// tileable sea surface: RG = slope, B = height, A = foam pattern. A sum of 60 directional waves with whole-number periods, crests sharpened.
static GLuint texWaves() {
  const int W = 256; static std::vector<uint8_t> px; if (px.empty()) { px.resize(W * W * 4); std::vector<float> Hh(W * W, 0.f); Rng r(2026); float lo = 1e9f, hi = -1e9f;
    static float sn[W]; for (int i = 0; i < W; i++) sn[i] = std::sin(i * 2 * PI_ / W);
    for (int k = 0; k < 60; k++) { float th = (r() - .5f) * 2.6f, f = 2.f + std::pow(r(), 1.6f) * 26.f; int fx = (int)std::lround(std::cos(th) * f), fy = (int)std::lround(std::sin(th) * f), ph = (int)(r() * W); if (!fx && !fy) fx = 3; float a = 1.f / std::pow(std::hypot((float)fx, (float)fy), 1.15f);
      for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) { float s = sn[(((x * fx + y * fy + ph) % W) + W) % W]; Hh[y * W + x] += a * (1.f - 1.4f * std::fabs(s)); } }
    for (float h : Hh) { lo = std::min(lo, h); hi = std::max(hi, h); } for (float& h : Hh) h = std::pow((h - lo) / (hi - lo), 1.25f);
    for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) { auto h = [&](int a, int b) { return Hh[((b + W) % W) * W + (a + W) % W]; }; float u = x / (float)W, v = y / (float)W;
      float fo = 0, a = .5f; int P = 10; const float wu = u + .035f * std::sin(v * 6.2832f * 3) + .05f * (pnoise(u * 5, v * 5, 5, 231) - .5f), wv = v + .035f * std::sin(u * 6.2832f * 4) + .05f * (pnoise(u * 5, v * 5, 5, 237) - .5f); for (int o = 0; o < 5; o++) { float n = pnoise(wu * P, wv * P, P, 211 + o); fo += a * (1.f - std::fabs(n * 2 - 1)); a *= .62f; P *= 2; } uint8_t* o = &px[(y * W + x) * 4];
      o[0] = (uint8_t)clampf(127.5f + (h(x + 1, y) - h(x - 1, y)) * 640.f, 0, 255); o[1] = (uint8_t)clampf(127.5f + (h(x, y + 1) - h(x, y - 1)) * 640.f, 0, 255); o[2] = (uint8_t)(255 * h(x, y)); o[3] = (uint8_t)(255 * clampf((fo / 1.05f - .3f) * 1.5f, 0, 1)); } }
  GLuint t = makeTex(W, W, px.data(), true, true, true); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); return t;
}
// aircraft skin (tileable, 1 tile = 4 model units, v runs along the airflow): panel joints, rivets, access hatches, stencils, airflow streaks, scratches.
// RG = normal, B = tone (.5 = unchanged paint), A = gloss
static GLuint texHull() {
  const int W = 512; static std::vector<uint8_t> px; if (px.empty()) { px.resize(W * W * 4); std::vector<float> Hh(W * W, 0.f), T(W * W, 0.f), Gl(W * W, 0.f); Rng r(8086);
    auto at = [&](std::vector<float>& a, int x, int y) -> float& { return a[((y % W + W) % W) * W + (x % W + W) % W]; };
    auto hl = [&](int x0, int x1, int y, float d) { for (int x = x0; x <= x1; x++) for (int k = -2; k <= 2; k++) { float w = k == 0 ? 1.f : std::abs(k) == 1 ? .38f : 0.f; at(Hh, x, y + k) = std::min(at(Hh, x, y + k), -d * w); } };
    auto vl = [&](int x, int y0, int y1, float d) { for (int y = y0; y <= y1; y++) for (int k = -2; k <= 2; k++) { float w = k == 0 ? 1.f : std::abs(k) == 1 ? .38f : 0.f; at(Hh, x + k, y) = std::min(at(Hh, x + k, y), -d * w); } };
    auto rivet = [&](int x, int y) { for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { float& h = at(Hh, x + i, y + j); if (h > -.2f) h = std::max(h, (i || j) ? .12f : .3f); at(T, x + i, y + j) -= (i || j) ? .03f : .08f; } };
    static const int RY[7] = {0, 92, 168, 262, 344, 440, 512};
    for (int q = 0; q < 6; q++) { int y0 = RY[q], y1 = RY[q + 1]; hl(0, W - 1, y0, 1.f); for (int x = 5; x < W; x += 11) { rivet(x, y0 + 6); rivet(x, y0 - 6); }
      int off = (int)(r() * 90), x = off; while (x < W + off - 40) { int w = 84 + (int)(r() * 124); if (x + w > W + off - 54) w = W + off - x; vl(x, y0, y1, 1.f); for (int y = y0 + 12; y < y1 - 8; y += 11) { rivet(x + 6, y); rivet(x - 6, y); }
        const float tn = (r() - .5f) * .13f, gl = (r() - .5f) * .26f; for (int j = y0; j < y1; j++) for (int i = x; i < x + w; i++) { at(T, i, j) += tn; at(Gl, i, j) += gl; }
        if (r() < .42f && w > 60 && y1 - y0 > 50) { int hw = 14 + (int)(r() * 12), hh = 12 + (int)(r() * 10), cx = x + 22 + (int)(r() * (w - 44)), cy = (y0 + y1) / 2; const float ht = (r() - .3f) * .14f;   // access hatch: rounded, screwed down
          for (int j = -hh; j <= hh; j++) for (int i = -hw; i <= hw; i++) { float dx = std::max(std::abs(i) - hw + 5.f, 0.f), dy = std::max(std::abs(j) - hh + 5.f, 0.f), d = std::hypot(dx, dy) - 5.f; if (d < 0) at(T, cx + i, cy + j) += ht; if (std::fabs(d + 1.f) < 1.3f) at(Hh, cx + i, cy + j) = -.75f; } for (int k = 0; k < 4; k++) rivet(cx + (k & 1 ? hw - 5 : 5 - hw), cy + (k & 2 ? hh - 5 : 5 - hh)); }
        if (r() < .5f) { int sx = x + 14 + (int)(r() * 20), sy = y0 + 14; for (int ln = 0; ln < 2; ln++) for (int i = 0; i < 26; i++) if (r() < .68f) for (int j = 0; j < 3; j++) at(T, sx + i, sy + ln * 6 + j) += (tn > 0 ? -.34f : .34f); }   // stencil lettering, too small to read
        x += w; } }
    for (int k = 0; k < 130; k++) { int x = (int)(r() * W), y = (int)(r() * W), n = 8 + (int)(r() * 40); float a = r() * .5f - .25f, d = .10f + r() * .16f, fx = (float)x; for (int i = 0; i < n; i++) { fx += a; at(T, (int)fx, y + i) += d; at(Gl, (int)fx, y + i) += .35f; } }   // scratches to bare metal
    for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) { float u = x / (float)W, v = y / (float)W; const float cl = pnoise(u * 5, v * 5, 5, 301) * .6f + pnoise(u * 11, v * 11, 11, 302) * .4f - .5f, st = pnoise(u * 96, v * 4, 96, 303) * .5f + pnoise(u * 40, v * 3, 40, 304) * .5f - .5f;   // patina clouds, streaks along the flow
      float t = .5f + at(T, x, y) * .55f + cl * .20f + st * .13f, crev = std::min(0.f, at(Hh, x, y)); t += crev * .17f; for (int k = 1; k <= 14; k += 3) t += std::min(0.f, at(Hh, x, y + k)) * .012f; uint8_t* o = &px[(y * W + x) * 4];   // dirt collects in the joints and is drawn out behind them
      V3 n((at(Hh, x - 1, y) - at(Hh, x + 1, y)) * .75f, (at(Hh, x, y - 1) - at(Hh, x, y + 1)) * .75f, 1.f); n = n.norm(); o[0] = (uint8_t)(127.5f + 127.f * n.x); o[1] = (uint8_t)(127.5f + 127.f * n.y); o[2] = (uint8_t)(255 * clampf(t, 0, 1)); o[3] = (uint8_t)(255 * clampf(.55f + at(Gl, x, y) * .6f - cl * .5f + crev * .4f, 0, 1)); } }
  GLuint t = makeTex(W, W, px.data(), true, true, true); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); return t;
}
static GLuint texRing() {
  static uint8_t px[32 * 32 * 4]; for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { float d = std::hypot(x - 15.5f, y - 15.5f); uint8_t* p = px + (y * 32 + x) * 4; p[0] = p[1] = p[2] = 255; p[3] = (d > 12.5f && d < 15.5f) ? 255 : 0; }
  return makeTex(32, 32, px, false, false);
}
static GLuint texWhite() { uint8_t px[4] = {255, 255, 255, 255}; return makeTex(1, 1, px, false, false); }
static GLuint texFont() {   // Saira Condensed atlas (font.inc, base64, 4-bit alpha), smooth: linear filtering + mipmaps
  static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; int dv[256]; for (int i = 0; i < 256; i++) dv[i] = -1; for (int i = 0; i < 64; i++) dv[(unsigned char)T[i]] = i;
  const int W = FNT_CW * FNT_COLS, H = FNT_CH * FNT_ROWS * 2; std::vector<uint8_t> a; a.reserve(W * H); int acc = 0, bits = 0;
  for (int k = 0; FNT_B64[k]; k++) for (const char* p = FNT_B64[k]; *p; p++) { int v = dv[(unsigned char)*p]; if (v < 0) continue; acc = ((acc << 6) | v) & 0xffff; bits += 6; if (bits >= 8) { bits -= 8; uint8_t b2 = (uint8_t)((acc >> bits) & 255); a.push_back((b2 >> 4) * 17); a.push_back((b2 & 15) * 17); } }
  a.resize(W * H, 0); std::vector<uint8_t> px((size_t)W * H * 4);
  for (int i = 0; i < W * H; i++) { px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 255; px[i * 4 + 3] = a[i]; }
  GLuint t = makeTex(W, H, px.data(), false, true, true); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); return t;
}
// ---------- shared meshes
static Mesh skyMesh, groundMesh;
static GLuint tSkin = 0, texSkin();   // interface atlas, drawn in code (skin.inc)
static GLuint tSoft, tRing, tWhite, tFont, tPuffs, tGlow, tRingS, tDet, tWav, tHull;
static GLuint tSky = 0, tEnv = 0;   // tEnv: small blurred copy of the sky, for reflections

static uint8_t gVertA = 255;   // alpha given to the vertices pushTri writes: surface finish of painted metal (planes.inc)
static void pushTri(std::vector<Vert>& o, V3 a, V3 b, V3 c, uint32_t col, float u0 = 0, float v0 = 0, float u1 = 0, float v1 = 0, float u2 = 0, float v2 = 0) {
  V3 n = (b - a).cross(c - a).norm();
  uint8_t r = (col >> 16) & 255, g = (col >> 8) & 255, bb = col & 255;
  o.push_back({a.x, a.y, a.z, n.x, n.y, n.z, u0, v0, r, g, bb, gVertA});
  o.push_back({b.x, b.y, b.z, n.x, n.y, n.z, u1, v1, r, g, bb, gVertA});
  o.push_back({c.x, c.y, c.z, n.x, n.y, n.z, u2, v2, r, g, bb, gVertA});
}
static const float TILE = 16;
// textured box (faces tiled every TILE units like the web version)
static void emitBox(std::vector<Vert>& o, float w, float h, float d, float x, float y, float z) {
  float x0 = x - w / 2, x1 = x + w / 2, y0 = y - h / 2, y1 = y + h / 2, z0 = z - d / 2, z1 = z + d / 2;
  auto quad = [&](V3 a, V3 b, V3 c, V3 e, float su, float sv) {   // a-b horizontal edge, a-e vertical edge
    pushTri(o, a, b, c, 0xffffff, 0, 0, su, 0, su, sv); pushTri(o, a, c, e, 0xffffff, 0, 0, su, sv, 0, sv);
  };
  // v runs downward so the texture's top row sits at the top of the wall
  quad({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, w / TILE, -h / TILE);
  quad({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, w / TILE, -h / TILE);
  quad({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, d / TILE, -h / TILE);
  quad({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, d / TILE, -h / TILE);
  quad({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, w / TILE, d / TILE);
  quad({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, w / TILE, d / TILE);
}
// gable / hip roof used by towns (matches roofGeo of the web version)
static void emitRoof(std::vector<Vert>& o, float w, float h, float d, float x, float y, float z) {
  V3 A(-w / 2, 0, d / 2), B(w / 2, 0, d / 2), C(w / 2, h, 0), D(-w / 2, h, 0), E(w / 2, 0, -d / 2), F(-w / 2, 0, -d / 2), G(-w / 2, h, 0), Hh(w / 2, h, 0);
  V3 tr[6][3] = {{A, B, C}, {A, C, D}, {E, F, G}, {E, G, Hh}, {B, E, Hh}, {F, A, D}};
  for (auto& t : tr) {
    V3 p[3]; float uv[3][2];
    for (int k = 0; k < 3; k++) { p[k] = t[k] + V3(x, y, z); uv[k][0] = (t[k].x + t[k].z) / 8; uv[k][1] = t[k].y / 6; }
    pushTri(o, p[0], p[1], p[2], 0xffffff, uv[0][0], uv[0][1], uv[1][0], uv[1][1], uv[2][0], uv[2][1]);
  }
}
static void emitCol(std::vector<Vert>& o, V3 lo, V3 hi, uint32_t col) {   // untextured coloured box from min/max
  V3 a(lo.x, lo.y, lo.z), b(hi.x, lo.y, lo.z), c(hi.x, hi.y, lo.z), d(lo.x, hi.y, lo.z), e(lo.x, lo.y, hi.z), f(hi.x, lo.y, hi.z), g(hi.x, hi.y, hi.z), hh(lo.x, hi.y, hi.z);
  auto q = [&](V3 p0, V3 p1, V3 p2, V3 p3) { pushTri(o, p0, p1, p2, col); pushTri(o, p0, p2, p3, col); };
  q(e, f, g, hh); q(b, a, d, c); q(f, b, c, g); q(a, e, hh, d); q(hh, g, c, d); q(a, b, f, e);
}
// lathe (surface of revolution about +Y) with flat shading, optional vertex colour
static void emitLathe(std::vector<Vert>& o, const std::vector<std::pair<float, float>>& prof, int seg, uint32_t col, float yoff = 0, float sx = 1, float sy = 1) {
  for (size_t i = 0; i + 1 < prof.size(); i++) for (int s = 0; s < seg; s++) {
    float a0 = s * 2 * PI_ / seg, a1 = (s + 1) * 2 * PI_ / seg;
    auto P = [&](size_t k, float a) { return V3(std::sin(a) * prof[k].first * sx, prof[k].second * sy + yoff, std::cos(a) * prof[k].first * sx); };
    V3 p00 = P(i, a0), p01 = P(i, a1), p10 = P(i + 1, a0), p11 = P(i + 1, a1);
    pushTri(o, p00, p10, p11, col); pushTri(o, p00, p11, p01, col);
  }
}
static void emitCyl(std::vector<Vert>& o, float r0, float r1, float h, int seg, uint32_t col, bool caps, const M4& xf, bool open = false) {
  auto T = [&](V3 p) { return V3(xf.m[0] * p.x + xf.m[4] * p.y + xf.m[8] * p.z + xf.m[12], xf.m[1] * p.x + xf.m[5] * p.y + xf.m[9] * p.z + xf.m[13], xf.m[2] * p.x + xf.m[6] * p.y + xf.m[10] * p.z + xf.m[14]); };
  for (int s = 0; s < seg; s++) {
    float a0 = s * 2 * PI_ / seg, a1 = (s + 1) * 2 * PI_ / seg;
    V3 t0(std::sin(a0) * r1, h / 2, std::cos(a0) * r1), t1(std::sin(a1) * r1, h / 2, std::cos(a1) * r1), b0(std::sin(a0) * r0, -h / 2, std::cos(a0) * r0), b1(std::sin(a1) * r0, -h / 2, std::cos(a1) * r0);
    pushTri(o, T(b0), T(t0), T(t1), col); pushTri(o, T(b0), T(t1), T(b1), col);
    if (caps && !open) { pushTri(o, T(V3(0, h / 2, 0)), T(t1), T(t0), col); pushTri(o, T(V3(0, -h / 2, 0)), T(b0), T(b1), col); }
  }
}
static void emitTorus(std::vector<Vert>& o, float R, float r, int rs, int ts) {
  for (int i = 0; i < ts; i++) for (int j = 0; j < rs; j++) {
    auto P = [&](int a, int b) { float u = a * 2 * PI_ / ts, v = b * 2 * PI_ / rs; return V3((R + r * std::cos(v)) * std::cos(u), (R + r * std::cos(v)) * std::sin(u), r * std::sin(v)); };
    V3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), d = P(i, j + 1); pushTri(o, a, b, c, 0xffffff); pushTri(o, a, c, d, 0xffffff);
  }
}

// ---------- particles (CPU billboards in a dynamic VBO)
struct PVert { float x, y, z, u, v; uint8_t r, g, b, a; };
struct VVert { float x, y, z, u, v; uint8_t r, g, b, a, lx, ly, lz, heat; };   // volumetric puff or ribbon: l = direction to the sun in the axes of the sprite, heat = 0 smoke .. 255 burning
struct Particle { V3 pos, vel; float life = 0, max = 1, s0 = 1, s1 = 1, g = 0, drag = 0, a = 1, rot = 0, spin = 0, stretch = 0, pw = 1, heat = 0, cool = 1; int var = 0; bool ease = false, flat = false; V3 c0, c1; };
struct PEmit { float life = 1, s0 = 1, s1 = 1, g = 0, drag = 0, a = 1, spin = 0, stretch = 0, pw = 1, heat = 0, cool = 1; bool ease = false, flat = false; uint32_t c0 = 0xffffff, c1 = 0xffffff; };
// spin: max rotation speed (rad/s, random sign); stretch: seconds of motion the quad is stretched along its velocity (sparks); ease: grows fast first, then settles (blasts);
// heat, cool: a puff that starts burning and has gone out after cool seconds (puffs only); pw: alpha fade exponent (>1 holds bright, then drops); flat: lies on the ground (dust rings)
static V3 pCam;   // camera position for the stretched quads, set before the particle pass
struct Pool {
  std::vector<Particle> p; int cap = 0; bool add = true, atlas = false; GLuint tex = 0; GLuint vbo = 0; std::vector<PVert> buf;
  void init(int n, bool additive, bool atl = false) { cap = n; add = additive; atlas = atl; p.clear(); p.reserve(n); }
  void emit(V3 pos, float vx, float vy, float vz, const PEmit& o) {
    if ((int)p.size() >= cap) return;
    Particle q; q.pos = pos; q.vel = {vx, vy, vz}; q.life = q.max = o.life; q.s0 = o.s0; q.s1 = o.s1; q.g = o.g; q.drag = o.drag; q.a = o.a; q.c0 = rgbV(o.c0); q.c1 = rgbV(o.c1);
    q.rot = frand() * 6.2831853f; q.spin = (frand() - .5f) * 2.f * o.spin; q.stretch = o.stretch; q.pw = o.pw; q.ease = o.ease; q.flat = o.flat; q.heat = o.heat; q.cool = o.cool; q.var = (int)(frand() * 8.f) & 7; p.push_back(q);
  }
  void update(float dt) {
    size_t w = 0;
    for (size_t i = 0; i < p.size(); i++) {
      Particle& q = p[i]; q.life -= dt; if (q.life <= 0) continue;
      q.vel.y += q.g * dt; q.vel = q.vel * std::max(0.f, 1 - q.drag * dt); q.pos += q.vel * dt; q.rot += q.spin * dt;
      p[w++] = q;
    }
    p.resize(w);
  }
  void draw(V3 right, V3 up) {
    if (p.empty()) return;
    buf.clear();
    for (auto& q : p) {
      float t = 1 - q.life / q.max, te = q.ease ? 1 - (1 - t) * (1 - t) : t, s = lerpf(q.s0, q.s1, te) * .5f, a = q.a * (t < .08f ? t / .08f : 1) * (q.pw == 1.f ? 1 - t : std::pow(1 - t, q.pw));
      a *= clampf((q.pos.dist(pCam) - s) / (s * 2.5f), 0.f, 1.f);   // big puffs melt away near the camera instead of blocking the view
      V3 c = q.c0 * (1 - t) + q.c1 * t;
      uint8_t R = (uint8_t)(clampf(c.x, 0, 1) * 255), G = (uint8_t)(clampf(c.y, 0, 1) * 255), B = (uint8_t)(clampf(c.z, 0, 1) * 255), A = (uint8_t)(clampf(a, 0, 1) * 255);
      V3 ax, ay;
      if (q.stretch > 0) { float sp = q.vel.len(); V3 dn = sp > .01f ? q.vel * (1.f / sp) : up, sd = dn.cross(pCam - q.pos); float sl = sd.len(); if (sl < 1e-4f) continue; ax = sd * (s / sl); ay = dn * (s + sp * q.stretch * .5f); }
      else if (q.flat) { float cs = std::cos(q.rot), sn = std::sin(q.rot); ax = V3(cs, 0, sn) * s; ay = V3(-sn, 0, cs) * s; }
      else { float cs = std::cos(q.rot), sn = std::sin(q.rot); ax = (right * cs + up * sn) * s; ay = (up * cs - right * sn) * s; }
      const float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
      V3 a0 = q.pos - ax - ay, a1 = q.pos + ax - ay, a2 = q.pos + ax + ay, a3 = q.pos - ax + ay;
      buf.push_back({a0.x, a0.y, a0.z, u0, v1, R, G, B, A}); buf.push_back({a1.x, a1.y, a1.z, u1, v1, R, G, B, A}); buf.push_back({a2.x, a2.y, a2.z, u1, v0, R, G, B, A});
      buf.push_back({a0.x, a0.y, a0.z, u0, v1, R, G, B, A}); buf.push_back({a2.x, a2.y, a2.z, u1, v0, R, G, B, A}); buf.push_back({a3.x, a3.y, a3.z, u0, v0, R, G, B, A});
    }
    if (buf.empty()) return;
    if (!vbo) glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, buf.size() * sizeof(PVert), buf.data(), GL_STREAM_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)12);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PVert), (void*)20);
    glBindTexture(GL_TEXTURE_2D, tex);
    sceneBlend(add); glUniform1f(uLoc(progP, "u_gain"), add ? 1.5f : 1.f);
    glDrawArrays(GL_TRIANGLES, 0, (int)buf.size()); drawCalls++;
  }
  void lost() { vbo = 0; tex = 0; }
};
static Pool pFire, pSmoke, pRing, pGlow, pDust;   // pDust: soft haze behind the wheels
// smoke and fire together, sorted far to near, one premultiplied draw call. L: direction to the sun.
static GLuint vVbo = 0;
static void drawVolumePuffs(V3 right, V3 up, V3 L) {
  struct Ref { float d; const Particle* q; }; static std::vector<Ref> ord; static std::vector<VVert> buf; ord.clear(); buf.clear();
  for (const Particle& q : pSmoke.p) ord.push_back({(q.pos - pCam).len2(), &q}); for (const Particle& q : pFire.p) ord.push_back({(q.pos - pCam).len2() * .97f, &q});
  if (ord.empty()) return; std::sort(ord.begin(), ord.end(), [](const Ref& a, const Ref& b) { return a.d > b.d; });
  const V3 fw = right.cross(up);   // toward the camera
  auto sb = [](float v) { return (uint8_t)(127.5f + 127.f * clampf(v, -1.f, 1.f)); };
  for (const Ref& o : ord) { const Particle& q = *o.q; const float age = q.max - q.life, t = age / q.max, te = q.ease ? 1 - (1 - t) * (1 - t) : t, s = lerpf(q.s0, q.s1, te) * .5f; float a = q.a * std::min(1.f, age / std::min(.05f, .08f * q.max) + .25f) * (q.pw == 1.f ? 1 - t : std::pow(1 - t, q.pw));
    const float dist = std::sqrt(o.d); a *= clampf((dist - s) / (s * 2.5f), 0.f, 1.f); if (a < .004f || !clipVisible(q.pos, s * 1.5f * (1.f + q.stretch))) continue;   // big puffs melt away near the camera instead of blocking the view
    const float hk = q.heat > 0 ? q.heat * std::pow(std::max(0.f, 1.f - age / q.cool), 1.15f) : 0.f;
    V3 c = q.c0 * (1 - t) + q.c1 * t, xd, yd; float len = s; if (q.stretch > 0) { const float sp = q.vel.len(); V3 dn = sp > .5f ? q.vel * (1.f / sp) : up; xd = dn.cross(pCam - q.pos).norm(); yd = dn; if (xd.len2() < .5f) xd = right; len = s * (1.f + std::min(q.stretch, sp * .17f)); } else { float cs = std::cos(q.rot), sn = std::sin(q.rot); xd = right * cs + up * sn; yd = up * cs - right * sn; } const V3 ax = xd * s, ay = yd * len;
    const float ins = 1.f / 1024.f, u0 = (q.var & 3) * .25f + ins, v0 = (q.var >> 2) * .5f + ins, u1 = u0 + .25f - 2 * ins, v1 = v0 + .5f - 2 * ins, pull = 1.f - std::min(.45f, s * .6f / std::max(dist, 1.f));   // pull: every corner slides toward the camera along its own line of sight. Same place on screen, but the puff stands in front of the ground it touches instead of being cut by it
    uint8_t C[4] = {(uint8_t)(clampf(c.x, 0, 1) * 255), (uint8_t)(clampf(c.y, 0, 1) * 255), (uint8_t)(clampf(c.z, 0, 1) * 255), (uint8_t)(clampf(a, 0, 1) * 255)}, l[4] = {sb(L.dot(xd)), sb(L.dot(yd)), sb(L.dot(fw)), (uint8_t)(255 * clampf(hk, 0, 1))};
    V3 p[4] = {q.pos - ax - ay, q.pos + ax - ay, q.pos + ax + ay, q.pos - ax + ay}; for (V3& k : p) k = pCam + (k - pCam) * pull; const float uv[4][2] = {{u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}};
    for (int k : {0, 1, 2, 0, 2, 3}) buf.push_back({p[k].x, p[k].y, p[k].z, uv[k][0], uv[k][1], C[0], C[1], C[2], C[3], l[0], l[1], l[2], l[3]}); }
  if (buf.empty()) return; if (!vVbo) glGenBuffers(1, &vVbo);
  glBindBuffer(GL_ARRAY_BUFFER, vVbo); glBufferData(GL_ARRAY_BUFFER, buf.size() * sizeof(VVert), buf.data(), GL_STREAM_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(VVert), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(VVert), (void*)12); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(VVert), (void*)20); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(VVert), (void*)24);
  glBindTexture(GL_TEXTURE_2D, tPuffs); glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); glDrawArrays(GL_TRIANGLES, 0, (int)buf.size()); drawCalls++;
}

// ---------- low-res framebuffer
// 4x multisampling where the GPU can do it inside its tile memory (GL_EXT_multisampled_render_to_texture, every Mali and Adreno of the last years): smooth
// edges at almost no cost, resolved straight into fbTex. Without the extension, or if the driver refuses, fbSamples is 0 and the post pass smooths edges alone.
extern "C" { typedef void (*BrGlProc)(void); BrGlProc eglGetProcAddress(const char*); }
typedef void (*BrRbMs)(GLenum, GLsizei, GLenum, GLsizei, GLsizei); typedef void (*BrFbMs)(GLenum, GLenum, GLenum, GLuint, GLint, GLsizei);
static GLenum depthFmt = GL_DEPTH_COMPONENT16;   // 24-bit depth where available: no flicker between panels and the skin under them
static BrRbMs pRbMs = nullptr; static BrFbMs pFbMs = nullptr; static int fbSamples = 0, fbWant = -1;
static void initMsaa() { const char* e = (const char*)glGetString(GL_EXTENSIONS); const bool ok = e && std::strstr(e, "GL_EXT_multisampled_render_to_texture");
  depthFmt = e && std::strstr(e, "GL_OES_depth24") ? 0x81A6 : GL_DEPTH_COMPONENT16;
  pRbMs = ok ? (BrRbMs)eglGetProcAddress("glRenderbufferStorageMultisampleEXT") : nullptr; pFbMs = ok ? (BrFbMs)eglGetProcAddress("glFramebufferTexture2DMultisampleEXT") : nullptr; if (!pRbMs || !pFbMs) { pRbMs = nullptr; pFbMs = nullptr; } }
static GLuint fbo = 0, fbTex = 0, fbDepth = 0; static int fbW = 0, fbH = 0;
static int SW = 800, SH = 400;
static void setupFbo(int w, int h, int samples = 0) {
  if (!pRbMs) samples = 0;
  if (fbo && w == fbW && h == fbH && samples == fbWant) return;
  fbWant = fbSamples = samples;
  if (fbo) { glDeleteFramebuffers(1, &fbo); glDeleteTextures(1, &fbTex); glDeleteRenderbuffers(1, &fbDepth); }
  fbW = w; fbH = h;
  glGenTextures(1, &fbTex); glBindTexture(GL_TEXTURE_2D, fbTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenRenderbuffers(1, &fbDepth); glBindRenderbuffer(GL_RENDERBUFFER, fbDepth);
  glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  if (samples > 0) {
    pRbMs(GL_RENDERBUFFER, samples, depthFmt, w, h); pFbMs(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fbTex, 0, samples);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, fbDepth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { fbSamples = 0; while (glGetError()) {} }
  }
  if (!fbSamples) {
    glRenderbufferStorage(GL_RENDERBUFFER, depthFmt, w, h); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fbTex, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, fbDepth);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
// small colour-only targets for the bloom chain and the cloud pass
struct Rt { GLuint f = 0, t = 0; int w = 0, h = 0;
  void setup(int W, int H) { W = std::max(4, W); H = std::max(4, H); if (f && W == w && H == h) return; if (f) { glDeleteFramebuffers(1, &f); glDeleteTextures(1, &t); } w = W; h = H;
    t = makeTex(w, h, nullptr, false, false, true); glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0); }
  void bind() { glBindFramebuffer(GL_FRAMEBUFFER, f); glViewport(0, 0, w, h); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT); } };
static const int BLOOM_N = 4; static Rt rtB[BLOOM_N], rtU[BLOOM_N - 1], rtCloud, rtCloudN; static GLuint triVbo = 0;
static void fullTri() {   // one triangle that covers the target
  static const float v[6] = {-1, -1, 3, -1, -1, 3}; if (!triVbo) { glGenBuffers(1, &triVbo); glBindBuffer(GL_ARRAY_BUFFER, triVbo); glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW); }
  glBindBuffer(GL_ARRAY_BUFFER, triVbo); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0); glEnableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3); glDrawArrays(GL_TRIANGLES, 0, 3);
}

// ---------- sun shadow map: RGBA8 colour target holding packed depth (works on every GLES2 device, no depth-texture extension needed)
struct ShRt { GLuint f = 0, t = 0, d = 0; int n = 0;
  void setup(int N) { if (f && n == N) return; if (f) { glDeleteFramebuffers(1, &f); glDeleteTextures(1, &t); glDeleteRenderbuffers(1, &d); } n = N;
    t = makeTex(n, n, nullptr, false, false, false); glGenRenderbuffers(1, &d); glBindRenderbuffer(GL_RENDERBUFFER, d); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, n, n);
    glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, d);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); } };
static ShRt shMap, shShip, shDyn;   // what stands still around you, a small sharp one that holds only your plane, and one for everything else that moves
struct LmRt { GLuint f = 0, t = 0; int n = 0; float x = 0, z = 0, k = 1e-4f;   // baked ground shadow seen from above: centre, 1 / width
  void setup(int N) { if (f && n == N) return; if (f) { glDeleteFramebuffers(1, &f); glDeleteTextures(1, &t); } n = N; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, 0x1907, N, N, 0, 0x1907, 0x8363, nullptr);   // 565: 6 bits of light are plenty after filtering, half the memory
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0); glBindFramebuffer(GL_FRAMEBUFFER, 0); } };
static LmRt lmap[2]; static int lmCur = -1;   // the one in use (-1: none), the other is being painted

// ---------- perf: post target. The post pass (ink lines, bloom, FXAA, grade) runs at the scene buffer's own resolution and a plain blit scales the result
// to the screen. All post sampling is in scene-texel units, so the picture is the same; on a phone the screen has ~4x the pixels of the scene buffer,
// which makes the most expensive pass (about 20 texture reads per pixel) about four times cheaper.
static GLuint pfbo = 0, pfTex = 0; static int pfW = 0, pfH = 0; static bool postFullRes = false;   // true: old path, post straight at screen resolution (desktop comparisons)
static void setupPostFbo(int w, int h) {
  if (pfbo && w == pfW && h == pfH) return;
  if (pfbo) { glDeleteFramebuffers(1, &pfbo); glDeleteTextures(1, &pfTex); }
  pfW = w; pfH = h;
  glGenTextures(1, &pfTex); glBindTexture(GL_TEXTURE_2D, pfTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1, &pfbo); glBindFramebuffer(GL_FRAMEBUFFER, pfbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pfTex, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ---------- perf: tile GPUs (Mali) write every attachment of a pass back to memory unless told it is not needed. The depth buffers of the scene and
// shadow passes are never read again, so they are discarded at the end of each pass (GL_EXT_discard_framebuffer; a no-op where the driver lacks it).
typedef void (*BrDiscardFn)(GLenum, GLsizei, const GLenum*);
static BrDiscardFn pDiscardFb = nullptr;
static void initDiscard() { const char* e = (const char*)glGetString(GL_EXTENSIONS); pDiscardFb = (e && std::strstr(e, "GL_EXT_discard_framebuffer")) ? (BrDiscardFn)eglGetProcAddress("glDiscardFramebufferEXT") : nullptr; }
static void discardDepth() { if (pDiscardFb) { const GLenum a = GL_DEPTH_ATTACHMENT; pDiscardFb(GL_FRAMEBUFFER, 1, &a); } }

// ---------- 2D drawing (pixel coordinates, origin top-left)
struct UVert { float x, y, u, v; uint8_t r, g, b, a; };
static std::vector<UVert> uvRect, uvText;
static inline uint32_t rgba(uint32_t rgb, float a) { return (rgb & 0xffffff) | ((uint32_t)(clampf(a, 0, 1) * 255) << 24); }
static void pushQ(std::vector<UVert>& o, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, uint32_t c) {
  uint8_t r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255, a = (c >> 24) & 255;
  o.push_back({x0, y0, u0, v0, r, g, b, a}); o.push_back({x1, y0, u1, v0, r, g, b, a}); o.push_back({x1, y1, u1, v1, r, g, b, a});
  o.push_back({x0, y0, u0, v0, r, g, b, a}); o.push_back({x1, y1, u1, v1, r, g, b, a}); o.push_back({x0, y1, u0, v1, r, g, b, a});
}
static void fillRect(float x, float y, float w, float h, uint32_t c) { pushQ(uvRect, x, y, x + w, y + h, 0, 0, 0, 0, c); }
static void fillQuad(V3 a, V3 b, V3 c, V3 d, uint32_t col) {
  uint8_t r = (col >> 16) & 255, g = (col >> 8) & 255, bb = col & 255, al = (col >> 24) & 255;
  uvRect.push_back({a.x, a.y, 0, 0, r, g, bb, al}); uvRect.push_back({b.x, b.y, 0, 0, r, g, bb, al}); uvRect.push_back({c.x, c.y, 0, 0, r, g, bb, al});
  uvRect.push_back({a.x, a.y, 0, 0, r, g, bb, al}); uvRect.push_back({c.x, c.y, 0, 0, r, g, bb, al}); uvRect.push_back({d.x, d.y, 0, 0, r, g, bb, al});
}
static const float FNT_SCALE = 1.50f; enum { F_TEXT, F_HEAVY };   // two faces: running text, and the heavy one for numbers, titles and buttons. Capitals fill ~55% of a cell: scale so caps are about as tall as px suggests
static float textW(const char* s, float px, int face = F_TEXT) {   // px = text size in screen pixels (about the capital height + a little)
  float k = px * FNT_SCALE / FNT_CH, w = 0; for (; *s; s++) { int c = (unsigned char)*s; if (c < 32 || c > 126) c = 63; w += FNT_ADV[face][c - 32] * k; } return w;
}
// align: 0 left, 1 centre, 2 right
static void drawText(const char* s, float x, float y, float px, uint32_t col, int align = 0, bool shadow = true, int face = F_TEXT) {
  float w = textW(s, px, face); if (align == 1) x -= w / 2; else if (align == 2) x -= w;
  const float k = px * FNT_SCALE / FNT_CH, tw = (float)(FNT_CW * FNT_COLS), th = (float)(FNT_CH * FNT_ROWS * 2), y0 = y - px * .213f;
  for (int pass = shadow ? 0 : 1; pass < 2; pass++) {
    float off = pass == 0 ? std::max(1.f, px * .07f) : 0.f, cx = x + off, cy = y0 + off; uint32_t c = pass == 0 ? (((uint32_t)(((col >> 24) & 255) * .55f)) << 24) : col;   // soft drop shadow
    for (const char* p = s; *p; p++) {
      int ch = (unsigned char)*p; if (ch < 32 || ch > 126) ch = 63; int i = ch - 32;
      float tx = (i % FNT_COLS) * (float)FNT_CW, ty = (i / FNT_COLS + face * FNT_ROWS) * (float)FNT_CH;
      pushQ(uvText, cx, cy, cx + FNT_CW * k, cy + FNT_CH * k, tx / tw, ty / th, (tx + FNT_CW) / tw, (ty + FNT_CH) / th, c);
      cx += FNT_ADV[face][i] * k;
    }
  }
}
static GLuint uvbo = 0;
static void flushBatch(std::vector<UVert>& b, GLuint tex) {
  if (b.empty()) return;
  if (!uvbo) glGenBuffers(1, &uvbo);
  glBindBuffer(GL_ARRAY_BUFFER, uvbo); glBufferData(GL_ARRAY_BUFFER, b.size() * sizeof(UVert), b.data(), GL_STREAM_DRAW);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UVert), (void*)0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UVert), (void*)8);
  glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UVert), (void*)16);
  glBindTexture(GL_TEXTURE_2D, tex); glDrawArrays(GL_TRIANGLES, 0, (int)b.size()); b.clear();
}
// UI layers: rects and text are drawn in separate passes; ui code calls uiLayer() to push the current rects+text.
static void uiLayer() {
  glUseProgram(progU);
  GLint su = uLoc(progU, "u_scr"), sm = uLoc(progU, "u_mode"), st = uLoc(progU, "u_tex");
  glUniform2f(su, (float)SW, (float)SH); glUniform1i(st, 0); glActiveTexture(GL_TEXTURE0);
  glDisable(GL_DEPTH_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glUniform1f(sm, 0);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3);
  flushBatch(uvRect, tSkin); flushBatch(uvText, tFont);
}
// post effects that depend on the camera, filled in by renderScene
struct PostCam { float m[4][4]; float blur = 0, near = 30, maxLen = .03f; float hz[4] = {0, 0, 0, 0}, hAmp = 0, hw0 = .05f, hw1 = .1f; float sw[4] = {0, 0, 0, 0}; };   // sw: pressure wave of a blast (centre, radius, strength)
static PostCam pcam; static float postT = 0; static bool postHangar = false, postLite = false;   // the hangar looks into bright haze: expose a little darker
   // postT: game clock, wrapped
static const float FIRE_BLOOM = 7.f;   // extra glow of the engine flames
static void bloomPass() {   // scene -> 1/4 (bright parts) -> 1/8 -> 1/16 -> 1/32, then back up; each target is small, the whole chain costs less than one full-size pass
  glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glUseProgram(progB); glUniform1i(uLoc(progB, "u_tex"), 0); glUniform1i(uLoc(progB, "u_t2"), 1); GLint ut = uLoc(progB, "u_t"), um = uLoc(progB, "u_mode");
  int w = fbW / 4, h = fbH / 4; for (int i = 0; i < BLOOM_N; i++) { rtB[i].setup(std::max(1, w >> i), std::max(1, h >> i)); if (i < BLOOM_N - 1) rtU[i].setup(std::max(1, w >> i), std::max(1, h >> i)); }
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fbTex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  rtB[0].bind(); glUniform1f(um, 0.f); glUniform4f(ut, 1.f / fbW, 1.f / fbH, post.thr, FIRE_BLOOM); fullTri();
  for (int i = 1; i < BLOOM_N; i++) { rtB[i].bind(); glBindTexture(GL_TEXTURE_2D, rtB[i - 1].t); glUniform1f(um, 1.f); glUniform4f(ut, 1.f / rtB[i - 1].w, 1.f / rtB[i - 1].h, 0, 0); fullTri(); }
  for (int i = BLOOM_N - 2; i >= 0; i--) { rtU[i].bind(); const Rt& lo = i == BLOOM_N - 2 ? rtB[BLOOM_N - 1] : rtU[i + 1]; glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, rtB[i].t); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, lo.t);
    glUniform1f(um, 2.f); glUniform4f(ut, .75f / lo.w, .75f / lo.h, 0, i ? .45f : .4f); fullTri(); }
}
static void blitFbo() {
  bloomPass();
  const bool lowPost = !postFullRes && (long)fbW * fbH * 3 < (long)SW * SH * 2;   // perf: scene buffer clearly smaller than the screen -> post at its resolution, then upscale
  const int PW = lowPost ? fbW : SW, PH = lowPost ? fbH : SH;
  if (lowPost) setupPostFbo(fbW, fbH);
  glBindFramebuffer(GL_FRAMEBUFFER, lowPost ? pfbo : 0); glViewport(0, 0, PW, PH); if (lowPost) glClear(GL_COLOR_BUFFER_BIT);
  glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, rtU[0].t); glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, fbTex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, fbLinear ? GL_LINEAR : GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, fbLinear ? GL_LINEAR : GL_NEAREST);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3);
  auto run = [&](GLuint p, std::vector<UVert>& q) {
    if (q.empty()) return; glUseProgram(p); glUniform2f(uLoc(p, "u_scr"), (float)PW, (float)PH); glUniform1i(uLoc(p, "u_tex"), 0); glUniform1i(uLoc(p, "u_bl"), 1);
    glUniform4f(uLoc(p, "u_texel"), 1.f / std::max(1, fbW), 1.f / std::max(1, fbH), (float)fbW, (float)fbH);
    glUniform3f(uLoc(p, "u_shT"), post.shT.x, post.shT.y, post.shT.z); glUniform3f(uLoc(p, "u_hiT"), post.hiT.x, post.hiT.y, post.hiT.z);
    glUniform4f(uLoc(p, "u_g"), post.con, post.vib, post.bloom, post.expo * (postHangar ? .95f : 1.36f)); glUniform3f(uLoc(p, "u_vg"), post.vig, (float)SW / std::max(1, SH), 0.f);
    { static const char* const nm[4] = {"u_m0", "u_m1", "u_m2", "u_m3"}; for (int i = 0; i < 4; i++) glUniform4f(uLoc(p, nm[i]), pcam.m[i][0], pcam.m[i][1], pcam.m[i][2], pcam.m[i][3]); }
    glUniform4f(uLoc(p, "u_mb"), pcam.blur, pcam.near, pcam.maxLen, std::log2(1.f + pcam.near * .125f) * .1205f); glUniform4f(uLoc(p, "u_hz"), pcam.hz[0], pcam.hz[1], pcam.hz[2], pcam.hz[3]); glUniform4f(uLoc(p, "u_hp"), pcam.hAmp, pcam.hw0, pcam.hw1, postT); glUniform4f(uLoc(p, "u_sw"), pcam.sw[0], pcam.sw[1], pcam.sw[2], pcam.sw[3]); flushBatch(q, fbTex); };
  float bx0 = 1, by0 = 1, bx1 = 0, by1 = 0; const float asp = (float)SW / std::max(1, SH); auto grow = [&](float x, float y, float r) { bx0 = std::min(bx0, x - r / asp); bx1 = std::max(bx1, x + r / asp); by0 = std::min(by0, y - r); by1 = std::max(by1, y + r); };   // the piece of the screen that hot air or a pressure wave bends
  if (pcam.hAmp > .001f) { grow(pcam.hz[0], pcam.hz[1], pcam.hw0); grow(pcam.hz[2], pcam.hz[3], pcam.hw1); } if (pcam.sw[3] > .0001f) grow(pcam.sw[0], pcam.sw[1], pcam.sw[2] * 1.5f + .03f);
  const float X0 = std::floor(clampf(bx0, 0, 1) * PW), X1 = std::ceil(clampf(bx1, 0, 1) * PW), Y0 = std::floor(clampf(1 - by1, 0, 1) * PH), Y1 = std::ceil(clampf(1 - by0, 0, 1) * PH); const bool bend = X1 > X0 && Y1 > Y0;
  static std::vector<UVert> q; q.clear(); auto rect = [&](float x0, float y0, float x1, float y1) { if (x1 > x0 && y1 > y0) pushQ(q, x0, y0, x1, y1, x0 / PW, 1 - y0 / PH, x1 / PW, 1 - y1 / PH, 0xffffffff); };
  if (bend) { rect(X0, Y0, X1, Y1); run(progF2, q); rect(0, 0, (float)PW, Y0); rect(0, Y1, (float)PW, (float)PH); rect(0, Y0, X0, Y1); rect(X1, Y0, (float)PW, Y1); } else rect(0, 0, (float)PW, (float)PH);
  run(postLite ? progF3 : progF, q);
  if (lowPost) {   // plain upscale to the screen (same filter the scene buffer used to be stretched with)
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, SW, SH);
    glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);   // a cleared target never has to be loaded back into tile memory (Mali)
    glUseProgram(progU); glUniform2f(uLoc(progU, "u_scr"), (float)SW, (float)SH); glUniform1f(uLoc(progU, "u_mode"), 1.f); glUniform1i(uLoc(progU, "u_tex"), 0);
    glBindTexture(GL_TEXTURE_2D, pfTex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, fbLinear ? GL_LINEAR : GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, fbLinear ? GL_LINEAR : GL_NEAREST);
    q.clear(); pushQ(q, 0, 0, (float)SW, (float)SH, 0, 1, 1, 0, 0xffffffff); flushBatch(q, pfTex);
  }
}

static void initGfx() {
  for (int v = 0; v < WV_N; v++) { static const char* const D[WV_N] = {"#define NEAR\n#define WET\n#define LIT\n#define ROAD\n#define BASE\n", "#define WATER\n#define RINGS\n#define LIT\n#define ODD\n", "#define OBJECT\n#define LIT\n", "#define FOLIAGE\n#define LIT\n", "", "#define WET\n", "#define NEAR\n", "#define NEAR\n#define WET\n", "#define NEAR\n#define WET\n#define LIT\n", "#define OBJECT\n#define METAL\n#define LIT\n", "#define WATER\n#define RINGS\n", "#define WATER\n#define RINGS\n#define LIT\n", "#define FOLIAGE\n", "#define NEAR\n#define WET\n#define ROAD\n", "#define NEAR\n#define WET\n#define ROAD\n#define BASE\n", "#define BED\n", "#define BAKE\n"}; const bool gr = v == WV_GROUND || (v >= WV_G0 && v <= WV_G4) || v == WV_G5 || v == WV_G6 || v == WV_BED || v == WV_BAKE; progW[v] = makeProg(gr ? GVS : WVS, gr ? GFS : WFS, {"a_pos", "a_nrm", "a_uv", "a_col"}, D[v]); for (int i = 0; i < U_N; i++) wUV[v][i] = glGetUniformLocation(progW[v], wNames[i]); }
  progSh = makeProg(SHVS, SHFS, {"a_pos", "a_nrm", "a_uv", "a_col"}); progShF = makeProg(SHVS, SHFS, {"a_pos", "a_nrm", "a_uv", "a_col"}, "#define FOLIAGE\n"); progP = makeProg(PVS, PFS, {"a_pos", "a_uv", "a_col"}); progV = makeProg(VVS, VFS, {"a_pos", "a_uv", "a_col", "a_l"}); progS = makeProg(SVS, SFS, {"a_pos", "a_uv"});
  progJ = makeProg(JVS, JFS, {"a_pos"}); progK = makeProg(KVS, KFS, {"a_pos", "a_nrm", "a_uv"}); progU = makeProg(UVS, UFS, {"a_pos", "a_uv", "a_col"}); progF = makeProg(FVS, FFS, {"a_pos", "a_uv", "a_col"}); progF2 = makeProg(FVS, FFS, {"a_pos", "a_uv", "a_col"}, "#define BEND\n"); progF3 = makeProg(FVS, FFS, {"a_pos", "a_uv", "a_col"}, "#define LITE\n"); progB = makeProg(BVS, BFS, {"a_pos"}); progQ = makeProg(QVS, QFS, {"a_pos"}); progWk = makeProg(WKVS, WKFS, {"a_pos", "a_w"}); progT = makeProg(VVS, TFS, {"a_pos", "a_uv", "a_col", "a_l"}); progR = makeProg(KVS, RFS, {"a_pos", "a_nrm", "a_uv"}); progX = makeProg(XVS, XFS, {"a_pos", "a_uv"});
  progC[0] = makeProg(CVS, CFS, {"a_pos"}, "#define STEPS 40\n#define FINE .017\n"); progC[1] = makeProg(CVS, CFS, {"a_pos"}, "#define STEPS 24\n#define FINE .028\n#define LOWQ\n");
  for (int i = 0; i < U_N; i++) { wUSh[0][i] = glGetUniformLocation(progSh, wNames[i]); wUSh[1][i] = glGetUniformLocation(progShF, wNames[i]); }
  uLocN = 0; useW(WV_OBJECT); initDiscard(); initMsaa();
  tSoft = texSoft(); tRing = texRing(); tWhite = texWhite(); tSkin = texSkin(); tFont = texFont(); tPuffs = texPuffs(); tGlow = texGlow(); tRingS = texRingSoft(); tDet = texDetail(); tWav = texWaves(); tHull = texHull();
  pRing.tex = tRingS; pGlow.tex = tGlow; pDust.tex = tGlow;
  // sky dome (UV: v by elevation, 1x18 texture)
  std::vector<Vert> sv; const int SG = 64, SR = 32; const float R = 1800;
  for (int j = 0; j < SR; j++) for (int i = 0; i < SG; i++) {
    auto P = [&](int a, int b, float& v) { float th = a * 2 * PI_ / SG, ph = b * PI_ / SR; v = (float)b / SR; return V3(R * std::sin(ph) * std::cos(th), R * std::cos(ph), R * std::sin(ph) * std::sin(th)); };
    float v0, v1; V3 a = P(i, j, v0), b = P(i + 1, j, v0), c = P(i + 1, j + 1, v1), d = P(i, j + 1, v1); float u0 = (float)i / SG, u1 = (float)(i + 1) / SG;   // u = azimuth, v = polar angle
    sv.push_back({a.x, a.y, a.z, 0, 0, 0, u0, v0, 255, 255, 255, 255}); sv.push_back({c.x, c.y, c.z, 0, 0, 0, u1, v1, 255, 255, 255, 255}); sv.push_back({b.x, b.y, b.z, 0, 0, 0, u1, v0, 255, 255, 255, 255});
    sv.push_back({a.x, a.y, a.z, 0, 0, 0, u0, v0, 255, 255, 255, 255}); sv.push_back({d.x, d.y, d.z, 0, 0, 0, u0, v1, 255, 255, 255, 255}); sv.push_back({c.x, c.y, c.z, 0, 0, 0, u1, v1, 255, 255, 255, 255});
  }
  skyMesh = makeMesh(sv);
  std::vector<Vert> gv; { float G = 3200; V3 a(-G / 2, 0, G / 2), b(G / 2, 0, G / 2), c(G / 2, 0, -G / 2), d(-G / 2, 0, -G / 2); float t = 64;
    pushTri(gv, a, b, c, 0xffffff, 0, 0, t, 0, t, t); pushTri(gv, a, c, d, 0xffffff, 0, 0, t, t, 0, t); }
  groundMesh = makeMesh(gv);
  pFire.init(320, true, true); pSmoke.init(380, false, true); pRing.init(24, true); pGlow.init(520, true); pDust.init(96, false);
}
static int glEpoch = 0;
static void gfxLost() {
  glEpoch++;
  tSoft = tRing = tWhite = tSkin = tFont = tPuffs = tGlow = tRingS = tDet = tDetN = tWav = tHull = 0; tSky = tEnv = 0; skyMesh = Mesh(); groundMesh = Mesh(); fbo = fbTex = fbDepth = 0; fbW = fbH = 0; fbWant = -1; uvbo = 0; vVbo = triVbo = 0; pfbo = pfTex = 0; pfW = pfH = 0; uLocN = 0;
  shMap = shShip = shDyn = ShRt(); lmap[0] = lmap[1] = LmRt(); lmCur = -1; rtCloud = rtCloudN = Rt(); for (Rt& r : rtB) r = Rt(); for (Rt& r : rtU) r = Rt();
  pFire.lost(); pSmoke.lost(); pRing.lost(); pGlow.lost(); pDust.lost(); progP = progS = progU = progF = progF2 = progF3 = progShF = progSh = progV = progJ = progK = progQ = progB = progWk = progT = progR = progX = 0; progC[0] = progC[1] = 0; for (GLuint& p : progW) p = 0;
}
