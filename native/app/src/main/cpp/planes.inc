// ---- planes.inc: the five airframe models. Local frame: nose +Y, up +Z, right +X (drawn through rotX(-90deg)).
typedef std::vector<std::pair<float, float>> Poly;
struct EngPt { float x, y, z, r; };
static std::vector<EngPt> shipEng;                      // exhaust positions of the built plane, one flame each
static float mntX = 2.05f, mntY = -.3f, mntZ = -.5f;    // where the wing missiles hang on the built plane

static uint32_t plShade(uint32_t c, float k) {
  int r = std::min(255, (int)(((c >> 16) & 255) * k)), g = std::min(255, (int)(((c >> 8) & 255) * k)), b = std::min(255, (int)((c & 255) * k));
  return (uint32_t)(r << 16 | g << 8 | b);
}
static uint32_t plMix(uint32_t a, uint32_t b, float t) {
  auto ch = [&](int sh) { return (uint32_t)(((a >> sh) & 255) * (1 - t) + ((b >> sh) & 255) * t) & 255; };
  return ch(16) << 16 | ch(8) << 8 | ch(0);
}
static void plXform(std::vector<Vert>& o, size_t from, const M4& xf) {   // rigid transform of everything emitted since `from`
  for (size_t i = from; i < o.size(); i++) {
    Vert& v = o[i]; const float* m = xf.m;
    float x = m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12], y = m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13], z = m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14];
    float nx = m[0] * v.nx + m[4] * v.ny + m[8] * v.nz, ny = m[1] * v.nx + m[5] * v.ny + m[9] * v.nz, nz = m[2] * v.nx + m[6] * v.ny + m[10] * v.nz, l = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (l > 1e-6f) { nx /= l; ny /= l; nz /= l; }
    v.x = x; v.y = y; v.z = z; v.nx = nx; v.ny = ny; v.nz = nz;
  }
}
static void plEll(std::vector<Vert>& o, const Poly& prof, int seg, uint32_t col, float ex, float ez, float xc, float yc, float zc) {   // lathe with an elliptical section
  for (size_t i = 0; i + 1 < prof.size(); i++) for (int s = 0; s < seg; s++) {
    float a0 = s * 2 * PI_ / seg, a1 = (s + 1) * 2 * PI_ / seg;
    auto P = [&](size_t k, float a) { return V3(std::sin(a) * prof[k].first * ex + xc, prof[k].second + yc, std::cos(a) * prof[k].first * ez + zc); };
    V3 p00 = P(i, a0), p01 = P(i, a1), p10 = P(i + 1, a0), p11 = P(i + 1, a1);
    pushTri(o, p00, p10, p11, col); pushTri(o, p00, p11, p01, col);
  }
}
static float plProfR(const Poly& p, float y) {
  for (size_t i = 0; i + 1 < p.size(); i++) if (y >= p[i].second && y <= p[i + 1].second) { float d = p[i + 1].second - p[i].second, t = d > 1e-6f ? (y - p[i].second) / d : 0; return p[i].first + (p[i + 1].first - p[i].first) * t; }
  return 0;
}
static void plBand(std::vector<Vert>& o, const Poly& p, int seg, uint32_t col, float ex, float ez, float zc, float y0, float y1, float k) {   // a skin that hugs the profile between y0 and y1
  Poly b; b.push_back({plProfR(p, y0) * k, y0}); for (auto& q : p) if (q.second > y0 && q.second < y1) b.push_back({q.first * k, q.second}); b.push_back({plProfR(p, y1) * k, y1});
  plEll(o, b, seg, col, ex, ez, 0, 0, zc);
}
static void plBox(std::vector<Vert>& o, float x0, float y0, float z0, float x1, float y1, float z1, uint32_t c) {
  emitCol(o, V3(std::min(x0, x1), std::min(y0, y1), std::min(z0, z1)), V3(std::max(x0, x1), std::max(y0, y1), std::max(z0, z1)), c);
}
// wing planforms: front-root, front-tip, back-tip, back-root (x >= 0)
static const float WSH[11][4][2] = {
  {{.6f, 2.4f}, {3.9f, -1.5f}, {3.9f, -3.1f}, {.6f, -3.3f}},       // 0  Falcon delta
  {{.55f, 1.6f}, {3.3f, -1.2f}, {3.3f, -2.2f}, {.55f, -2.5f}},     // 1  Delta (part)
  {{.55f, 1.2f}, {3.0f, -2.0f}, {3.0f, -2.9f}, {.55f, -2.6f}},     // 2  Swept
  {{.55f, .2f}, {3.4f, 0.f}, {3.4f, -1.4f}, {.55f, -2.f}},         // 3  Straight
  {{.55f, -.4f}, {3.2f, .6f}, {3.2f, -.5f}, {.55f, -2.3f}},        // 4  Forward
  {{.55f, 1.f}, {4.2f, -1.6f}, {4.2f, -2.4f}, {.55f, -2.4f}},      // 5  Wide
  {{.55f, 1.8f}, {2.8f, -2.4f}, {2.8f, -2.9f}, {.55f, -2.3f}},     // 6  Razor
  {{.9f, 2.2f}, {2.5f, .9f}, {2.5f, -1.7f}, {.9f, -2.6f}},         // 7  Wraith inner
  {{.45f, 1.5f}, {2.3f, -.5f}, {2.3f, -2.3f}, {.45f, -3.0f}},      // 8  Viper inner
  {{2.55f, .6f}, {3.7f, -.2f}, {3.7f, -2.4f}, {2.55f, -2.8f}},     // 9  Crimson stub
  {{2.3f, -.2f}, {4.4f, -.8f}, {4.4f, -2.4f}, {2.3f, -2.8f}}};     // 10 Titan outer
struct AfDef { int wing; float mx, my, mz, topZ, hw; };
static const AfDef AFD[5] = {{0, 2.45f, -1.5f, -.3f, .62f, .55f}, {9, 3.05f, -1.2f, -.45f, .9f, .85f}, {8, 1.75f, -1.3f, -.28f, .38f, .45f}, {7, 2.65f, -.4f, -.4f, .46f, .9f}, {10, 3.25f, -1.5f, -.3f, .8f, .65f}};

// Surface finish, carried in the vertex alpha (all above .75, which marks foliage): paint, canopy glass, bare metal, matt black (intakes, rubber, sealant).
enum { PF_PAINT = 255, PF_GLASS = 240, PF_BARE = 225, PF_MATT = 209 };
struct Finish { uint8_t keep; explicit Finish(int f) : keep(gVertA) { gVertA = (uint8_t)f; } ~Finish() { gVertA = keep; } };
// moving parts: the player's plane draws each one with its own hinge angle, everybody else gets them built in at rest
enum { SF_WING, SF_TAIL, SF_RUDDER, SF_CANARD, SF_GEAR, SF_GLASS };
struct PSurf { int type; float side; V3 o, ax; std::vector<Vert> v; };
static M4 plHinge(V3 ax, float a, V3 p) {   // rotation by a about the unit axis ax through p
  float c = std::cos(a), s = std::sin(a), t = 1.f - c, x = ax.x, y = ax.y, z = ax.z; M4 r;
  r.m[0] = t * x * x + c; r.m[1] = t * x * y + s * z; r.m[2] = t * x * z - s * y; r.m[4] = t * x * y - s * z; r.m[5] = t * y * y + c; r.m[6] = t * y * z + s * x; r.m[8] = t * x * z + s * y; r.m[9] = t * y * z - s * x; r.m[10] = t * z * z + c;
  r.m[12] = p.x - (r.m[0] * p.x + r.m[4] * p.y + r.m[8] * p.z); r.m[13] = p.y - (r.m[1] * p.x + r.m[5] * p.y + r.m[9] * p.z); r.m[14] = p.z - (r.m[2] * p.x + r.m[6] * p.y + r.m[10] * p.z); return r;
}
static V3 plPt(const M4& m, V3 q) { return V3(m.m[0] * q.x + m.m[4] * q.y + m.m[8] * q.z + m.m[12], m.m[1] * q.x + m.m[5] * q.y + m.m[9] * q.z + m.m[13], m.m[2] * q.x + m.m[6] * q.y + m.m[10] * q.z + m.m[14]); }
static Poly plSmooth(const Poly& p, int sub) {   // a flowing curve through the profile points (Catmull-Rom, radius never negative)
  Poly o; int n = (int)p.size(); for (int i = 0; i + 1 < n; i++) { auto a = p[std::max(0, i - 1)], b = p[i], c = p[i + 1], d = p[std::min(n - 1, i + 2)]; const bool flat = c.second - b.second < 1e-3f;   // a step in the profile (flat end cap) stays a step
    for (int k = 0; k < (flat ? 1 : sub); k++) { float t = k / (float)sub, t2 = t * t, t3 = t2 * t, y = b.second + (c.second - b.second) * t; float m0 = a.second < b.second - 1e-3f ? (c.first - a.first) / (c.second - a.second) : (c.first - b.first) / std::max(1e-3f, c.second - b.second), m1 = d.second > c.second + 1e-3f ? (d.first - b.first) / (d.second - b.second) : (c.first - b.first) / std::max(1e-3f, c.second - b.second), h = c.second - b.second;
      o.push_back({std::max(0.f, flat ? b.first : (2 * t3 - 3 * t2 + 1) * b.first + (t3 - 2 * t2 + t) * h * m0 + (3 * t2 - 2 * t3) * c.first + (t3 - t2) * h * m1), y}); } }
  o.push_back(p.back()); return o;
}
// lofted body along y: superellipse sections (power 2 = ellipse, 4+ = box with rounded edges)
struct Sect { float y, hw, hh, xc, zc; };
static void plLoft(std::vector<Vert>& o, const std::vector<Sect>& S, int seg, float pw, uint32_t col, bool cap = true) {
  auto P = [&](const Sect& q, int s) { float a = (s + .5f) * 2 * PI_ / seg, c = std::cos(a), n = std::sin(a); auto f = [&](float v) { return (v < 0 ? -1.f : 1.f) * std::pow(std::fabs(v), 2.f / pw); }; return V3(q.xc + f(n) * q.hw, q.y, q.zc + f(c) * q.hh); };
  for (size_t i = 0; i + 1 < S.size(); i++) for (int s = 0; s < seg; s++) { V3 a = P(S[i], s), b = P(S[i], s + 1), c = P(S[i + 1], s + 1), d = P(S[i + 1], s); pushTri(o, a, d, c, col); pushTri(o, a, c, b, col); }
  if (cap) for (int e = 0; e < 2; e++) { const Sect& q = e ? S.back() : S.front(); V3 m(q.xc, q.y, q.zc); for (int s = 0; s < seg; s++) { V3 a = P(q, s), b = P(q, s + 1); if (e) pushTri(o, m, b, a, col); else pushTri(o, m, a, b, col); } }
}
// after a mesh is assembled: smooth the normals across soft edges (creases above ~38 degrees stay sharp) and lay the skin texture over it, projected from above or from the side
static void plFinish(std::vector<Vert>& v) {
  const size_t n = v.size(); if (n < 3) return; struct K { uint64_t k; uint32_t i; }; std::vector<K> ks(n); std::vector<V3> fn(n), out(n);
  for (size_t i = 0; i + 2 < n; i += 3) { V3 a(v[i].x, v[i].y, v[i].z), b(v[i + 1].x, v[i + 1].y, v[i + 1].z), c(v[i + 2].x, v[i + 2].y, v[i + 2].z); V3 f = (b - a).cross(c - a); float ar = std::max(f.len(), 1e-9f); V3 nn(v[i].nx, v[i].ny, v[i].nz); fn[i] = fn[i + 1] = fn[i + 2] = nn * std::min(ar, .25f); }
  for (size_t i = 0; i < n; i++) { auto q = [](float x) { return (uint64_t)((int64_t)std::lround((x + 40.f) * 256.f) & 0x1fffff); }; ks[i] = {q(v[i].x) << 42 | q(v[i].y) << 21 | q(v[i].z), (uint32_t)i}; }
  std::sort(ks.begin(), ks.end(), [](const K& a, const K& b) { return a.k != b.k ? a.k < b.k : a.i < b.i; });
  for (size_t s = 0; s < n;) { size_t e = s; while (e < n && ks[e].k == ks[s].k) e++;
    for (size_t i = s; i < e; i++) { const Vert& a = v[ks[i].i]; V3 na(a.nx, a.ny, a.nz), m; for (size_t j = s; j < e; j++) { const V3& f = fn[ks[j].i]; float l = f.len(); if (l > 1e-10f && f.dot(na) > .785f * l) m += f; } out[ks[i].i] = m.len2() > 1e-16f ? m.norm() : na; } s = e; }
  for (size_t i = 0; i + 2 < n; i += 3) { V3 g(v[i].nx, v[i].ny, v[i].nz); const bool side = std::fabs(g.x) > std::fabs(g.z) * 1.02f; for (int k = 0; k < 3; k++) { Vert& q = v[i + k]; q.nx = out[i + k].x; q.ny = out[i + k].y; q.nz = out[i + k].z; q.u = (side ? q.z + 3.3f : q.x) * .25f + .013f; q.v = q.y * .25f + .5f; } }
}

// the same plane with a fraction of the triangles, for the distance and for shadows: points that share a small cell (and face the same way) become one
static std::vector<Vert> plLod(const std::vector<Vert>& v, float g) {
  auto key = [&](const Vert& q) { const float ax = std::fabs(q.nx), ay = std::fabs(q.ny), az = std::fabs(q.nz); const int s = az >= ax && az >= ay ? (q.nz > 0 ? 1 : 2) : ax > ay ? (q.nx > 0 ? 3 : 4) : 0; auto k = [&](float x) { return (uint64_t)((int64_t)std::floor(x / g) + 2048) & 0xfffff; }; return k(q.x) << 43 | k(q.y) << 23 | k(q.z) << 3 | (uint64_t)s; };
  const size_t n = v.size() / 3 * 3; std::vector<std::pair<uint64_t, uint32_t>> ks(n); for (size_t i = 0; i < n; i++) ks[i] = {key(v[i]) & ~(uint64_t)7, (uint32_t)i}; std::vector<uint64_t> cell(n); for (size_t i = 0; i < n; i++) { cell[i] = ks[i].first; ks[i].first = key(v[i]); } std::sort(ks.begin(), ks.end());
  std::vector<V3> p(n); for (size_t s = 0; s < n;) { size_t e = s; V3 c; while (e < n && ks[e].first == ks[s].first) { const Vert& q = v[ks[e].second]; c += V3(q.x, q.y, q.z); e++; } c = c * (1.f / (e - s)); for (; s < e; s++) p[ks[s].second] = c; }
  std::vector<Vert> o; for (size_t i = 0; i < n; i += 3) { if (cell[i] == cell[i + 1] || cell[i + 1] == cell[i + 2] || cell[i] == cell[i + 2]) continue; for (int k = 0; k < 3; k++) { Vert q = v[i + k]; q.x = p[i + k].x; q.y = p[i + k].y; q.z = p[i + k].z; o.push_back(q); } } return o;
}
static void buildPlaneMesh(int af, const Look& L, std::vector<Vert>& va, std::vector<Vert>& vr, std::vector<PSurf>* moving = nullptr) {
  const Rocket& R = L.R; const float g = R.girth; const AfDef& D = AFD[af];
  const uint32_t B = R.body, A = R.acc, DK = 0x1b1f25, MD = 0x4a525c, WH = plMix(R.body, 0xe6eaee, .55f), GL = plMix(L.glass, 0x0a1016, .35f), GLOW = plShade(L.flame, 1.15f), ST = 0x8a8f96;
  const uint32_t PL = plShade(B, .84f), PD = plShade(B, .5f), LT = plShade(B, 1.1f);
  shipEng.clear(); std::vector<PSurf> surfs;
  const bool own = L.wing == 0; const int wsel = own ? D.wing : L.wing; const float (*Q)[2] = WSH[wsel];
  mntX = D.mx; mntY = D.my; mntZ = D.mz;
  if (!own) { mntX = std::min(D.mx, Q[1][0] - .6f); float t = clampf((mntX - Q[0][0]) / (Q[1][0] - Q[0][0]), 0, 1); mntY = (Q[0][1] + (Q[1][1] - Q[0][1]) * t + Q[3][1] + (Q[2][1] - Q[3][1]) * t) * .5f; mntZ = -.38f; }
  mntZ -= .14f;   // the missiles hang on pylons, clear of the wing
  Poly fp; float fex = 1, fez = 1, fzc = 0;
  auto topAt = [&](float y) { return fzc * g + plProfR(fp, y) * fez * g; };
  // ---- building blocks
  auto spine = [&](std::vector<Vert>& o, float y0, float y1, float hwid, float h, uint32_t c) {   // a low fairing that grows out of the fuselage top and sinks back into it
    std::vector<Sect> S; for (int k = 0; k <= 10; k++) { float t = k / 10.f, y = y0 + (y1 - y0) * t, e = std::pow(std::sin(PI_ * clampf(t * .94f + .03f, 0, 1)), .45f); S.push_back({y, hwid * (.35f + .65f * e), (h + .10f) * e + .01f, 0, topAt(y) - .10f}); } plLoft(o, S, 14, 2.6f, c); };
  auto vent = [&](float x0, float x1, float y, float w) { Finish f(PF_MATT); float z = std::min(topAt(y), topAt(y + w)); plBox(va, x0, y, z - .12f, x1, y + w, z + .012f, DK); };
  // an aerofoil between a root and a tip chord, with a leading-edge strip, a coloured tip and an optional hinged trailing edge. q: LE root, LE tip, TE tip, TE root; xf: where it goes
  auto foil = [&](const float (*q)[2], float f, float thR, float thT, uint32_t mc, uint32_t ac, float tipAt, float inlay, int sfType, const M4* xf) {
    size_t sa = va.size(), sr = vr.size(); const float hinge = .72f;
    std::vector<float> C = {0, .012f, .04f, .09f, .16f, .28f, .42f, .56f, hinge, hinge + .009f, .84f, 1}, Sp = {0, .1f, .5f, .9f, .975f, 1}; if (tipAt < .97f) Sp.push_back(tipAt); if (inlay > 0) { Sp.push_back(.26f); Sp.push_back(.62f); } std::sort(Sp.begin(), Sp.end());
    for (size_t i = 1; i < Sp.size();) if (Sp[i] - Sp[i - 1] < .012f) Sp.erase(Sp.begin() + i); else i++; Sp.back() = 1;
    auto half = [&](float s, float c) { float t = 5.f * (.2969f * std::sqrt(c) - .1260f * c - .3516f * c * c + .2843f * c * c * c - .1015f * c * c * c * c) * 2.f; float th = thR + (thT - thR) * s; if (s > .98f) th *= .55f; return th * t + .006f; };
    auto P = [&](float s, float c, float up) { float lx = q[0][0] + (q[1][0] - q[0][0]) * s, ly = q[0][1] + (q[1][1] - q[0][1]) * s, tx = q[3][0] + (q[2][0] - q[3][0]) * s, ty = q[3][1] + (q[2][1] - q[3][1]) * s; return V3((lx + (tx - lx) * c) * f, ly + (ty - ly) * c, up); };
    PSurf ps; ps.type = sfType; ps.side = f; { V3 h0 = P(.1f, hinge + .009f, 0), h1 = P(.9f, hinge + .009f, 0); if (xf) { h0 = plPt(*xf, h0); h1 = plPt(*xf, h1); } ps.o = h0; ps.ax = (h1 - h0).norm() * f; }
    for (size_t i = 0; i + 1 < Sp.size(); i++) for (size_t j = 0; j + 1 < C.size(); j++) {
      const float s0 = Sp[i], s1 = Sp[i + 1], c0 = C[j], c1 = C[j + 1], sm = (s0 + s1) * .5f, cm = (c0 + c1) * .5f; const bool mov = sfType >= 0 && sm > .1f && sm < .9f && cm > hinge, gap = mov && cm < hinge + .009f;
      uint32_t col = mc; std::vector<Vert>* o = &va; int fin = PF_PAINT;
      if (gap) { col = DK; fin = PF_MATT; } else if (cm < .04f) { col = plMix(mc, ST, .6f); fin = PF_BARE; }
      else if (sm > tipAt) { col = ac; if (!mov) o = &vr; }
      else if (inlay > 0 && sm > .26f && sm < .62f && cm > .16f && cm < .56f) col = plMix(mc, ac, inlay);
      else if (mov) col = plShade(mc, .93f);
      if (mov && !gap) o = &ps.v; Finish ff(fin);
      for (int u = 0; u < 2; u++) { float k = u ? 1.f : -1.f, sink = 1.f; V3 a = P(s0, c0, half(s0, c0) * k * sink), b = P(s1, c0, half(s1, c0) * k * sink), c = P(s1, c1, half(s1, c1) * k * sink), d = P(s0, c1, half(s0, c1) * k * sink); if ((u ? 1.f : -1.f) * f > 0) { pushTri(*o, a, d, c, col); pushTri(*o, a, c, b, col); } else { pushTri(*o, a, c, d, col); pushTri(*o, a, b, c, col); } }
      if (mov && !gap && (i == 0 || Sp[i] < .11f || Sp[i + 1] > .89f)) for (int e = 0; e < 2; e++) { float s = e ? s1 : s0; if (e ? (s < .89f) : (s > .11f)) continue; pushTri(ps.v, P(s, c0, half(s, c0)), P(s, c1, half(s, c1)), P(s, c1, -half(s, c1)), col); pushTri(ps.v, P(s, c0, half(s, c0)), P(s, c1, -half(s, c1)), P(s, c0, -half(s, c0)), col); }
    }
    if (sfType >= 0) { Finish m(PF_MATT); V3 a = P(.1f, hinge + .02f, 0), b = P(.9f, hinge + .02f, 0); float ha = half(.1f, hinge + .02f), hb = half(.9f, hinge + .02f); V3 z(0, 0, 1); pushTri(ps.v, a + z * ha, b + z * hb, b - z * hb, DK); pushTri(ps.v, a + z * ha, b - z * hb, a - z * ha, DK); }
    for (size_t j = 0; j + 1 < C.size(); j++) { V3 a = P(1, C[j], half(1, C[j])), b = P(1, C[j + 1], half(1, C[j + 1])), c = P(1, C[j + 1], -half(1, C[j + 1])), d = P(1, C[j], -half(1, C[j])); pushTri(va, a, b, c, ac); pushTri(va, a, c, d, ac); }
    if (xf) { plXform(va, sa, *xf); plXform(vr, sr, *xf); if (!ps.v.empty()) plXform(ps.v, 0, *xf); }
    if (sfType >= 0) surfs.push_back(ps);
  };
  // a pair of (canted) vertical fins with rudders. P in (y, z): back root, front root, front tip, back tip
  auto fin = [&](const Poly& P, float x, float z, float ang, float th, uint32_t c, uint32_t ac, float tipAt) {
    const float q[4][2] = {{P[1].second, P[1].first}, {P[2].second, P[2].first}, {P[3].second, P[3].first}, {P[0].second, P[0].first}};
    for (int sd = -1; sd <= 1; sd += 2) { M4 up; up.m[0] = 0; up.m[2] = 1; up.m[8] = 1; up.m[10] = 0; up.m[5] = 1; M4 m = mul(mul(mTrans(x * sd, 0, z), mRotY(ang * sd)), up); foil(q, 1.f, th, th * .5f, c, ac, tipAt, 0, SF_RUDDER, &m); } };
  auto nozzle = [&](float x, float z, float yB, float r) {   // variable nozzle: overlapping heat-stained petals round a glowing throat
    { Finish m(PF_BARE); const int N = 18; for (int s = 0; s < N; s++) { float a0 = s * 2 * PI_ / N, a1 = (s + 1) * 2 * PI_ / N; const uint32_t c = (s & 1) ? 0x5a5550 : 0x46443f; const float k = (s & 1) ? 1.f : .965f;
        static const float Y[4] = {.12f, -.12f, -.36f, -.60f}, W[4] = {1.04f, 1.02f, .95f, .84f}; for (int i = 0; i < 3; i++) { auto P = [&](int j, float a) { return V3(x + std::sin(a) * r * W[j] * k, yB + Y[j], z + std::cos(a) * r * W[j] * k); }; uint32_t cc = i == 2 ? plMix(c, 0x7a5a48, .35f) : c; pushTri(va, P(i, a0), P(i, a1), P(i + 1, a1), cc); pushTri(va, P(i, a0), P(i + 1, a1), P(i + 1, a0), cc); } } }
    { Finish m(PF_MATT); plEll(va, Poly{{r * .62f, -.14f}, {r * .76f, -.4f}, {r * .81f, -.60f}}, 18, 0x15130f, 1, 1, x, yB, z); }
    emitCyl(vr, r * .60f, r * .60f, .05f, 18, GLOW, true, mTrans(x, yB - .2f, z)); { Finish m(PF_MATT); emitCyl(va, r * .16f, r * .3f, .2f, 10, DK, true, mTrans(x, yB - .22f, z)); for (int k = 0; k < 4; k++) { size_t s0 = va.size(); plBox(va, -r * .6f, -.02f, -r * .03f, r * .6f, .02f, r * .03f, DK); plXform(va, s0, mul(mTrans(x, yB - .24f, z), mRotY(k * PI_ / 4))); } }   // flame holder
    shipEng.push_back({x, yB - .48f, z, r});
  };
  auto intake = [&](float x, float z, float yF, float r) {   // round intake: polished lip, dark throat, spinner and fan blades
    { Finish m(PF_BARE); plEll(va, Poly{{r * .80f, -.16f}, {r * .85f, .01f}, {r * .89f, .06f}, {r * .94f, .08f}, {r * .99f, .06f}, {r * 1.025f, .01f}, {r * 1.06f, -.10f}}, 26, 0x74797f, 1, 1, x, yF, z); }
    { Finish m(PF_MATT); emitCyl(va, r * .79f, r * .79f, .05f, 26, 0x0c0e11, true, mTrans(x, yF - .16f, z)); for (int k = 0; k < 7; k++) { size_t s0 = va.size(); plBox(va, -r * .77f, -.02f, -r * .035f, r * .77f, .02f, r * .035f, MD); plXform(va, s0, mul(mTrans(x, yF - .11f, z), mRotY(k * PI_ / 7))); } }
    plEll(va, Poly{{r * .26f, -.16f}, {r * .22f, 0}, {r * .12f, .1f}, {0, .14f}}, 12, ST, 1, 1, x, yF, z);
  };
  auto nacelle = [&](float x, float z, float yF, float yB, float r, uint32_t bc, uint32_t ac, int seg) {   // engine pod; seg 0: its front is buried in the hull
    const float h = yF - yB; Poly p = plSmooth(Poly{{r * .98f, 0}, {r * 1.06f, h * .3f}, {r * 1.08f, h * .62f}, {r * 1.03f, h}}, 3); plEll(va, p, 22, bc, 1, 1, x, yB, z);
    if (seg) emitCyl(vr, r * 1.09f, r * 1.09f, .1f, 22, ac, true, mTrans(x, yB + h * .72f, z)); { Finish m(PF_BARE); emitCyl(va, r * 1.03f, r * 1.0f, .3f, 22, 0x6a665f, true, mTrans(x, yB + .12f, z)); }
    if (seg) intake(x, z, yF, r); nozzle(x, z, yB, r);
  };
  auto bell = [&](float x, float z, float yB, float r, int) { { Finish m(PF_BARE); emitCyl(va, r * 1.02f, r * 1.1f, .24f, 20, 0x6a665f, true, mTrans(x, yB + .1f, z)); } nozzle(x, z, yB, r); };
  auto canopy = [&](float y0, float len, float rad, float ex, float ez, float zc, int ribs) {   // tinted one-piece glass in a thin sealed frame
    Poly cp = plSmooth(Poly{{0, y0}, {rad * .5f, y0 + len * .1f}, {rad * .9f, y0 + len * .32f}, {rad, y0 + len * .55f}, {rad * .8f, y0 + len * .78f}, {rad * .42f, y0 + len * .92f}, {0, y0 + len}}, 3);
    { PSurf p; p.type = SF_GLASS; p.side = 0; Finish m(PF_GLASS); plEll(p.v, cp, 24, GL, ex * g, ez * g, 0, 0, zc * g); surfs.push_back(p); }
    { Finish m(PF_MATT); std::vector<Sect> S; for (int k = 0; k <= 10; k++) { float y = y0 + len * (.06f + .86f * k / 10.f), r1 = plProfR(cp, y) * g; S.push_back({y, ex * r1 * .86f, .05f, 0, std::min(topAt(y), zc * g + ez * r1 * .5f) + .01f}); } plLoft(va, S, 14, 3.f, 0x4a5058);   // the cockpit: tub, ejection seat, pilot, instrument hood
      const float ys = y0 + len * .46f, z1 = zc * g + ez * g * rad * .98f, z0 = topAt(ys), hz = z1 - z0, u = std::min(hz, .5f * rad * ex * g * 2.f); plLoft(va, {{ys - u * .40f, u * .24f, hz * .40f, 0, z0 + hz * .42f}, {ys - u * .22f, u * .26f, hz * .42f, 0, z0 + hz * .44f}}, 12, 4.f, 0x5a5c50);
      plLoft(va, {{ys - u * .2f, u * .20f, u * .16f, 0, z0 + hz * .24f}, {ys + u * .06f, u * .34f, u * .20f, 0, z0 + hz * .26f}, {ys + u * .3f, u * .2f, u * .12f, 0, z0 + hz * .16f}}, 12, 2.4f, 0x7a8458); plLoft(va, {{ys + len * .20f, ex * g * rad * .5f, hz * .10f, 0, z0 + hz * .16f}, {ys + len * .27f, ex * g * rad * .3f, hz * .22f, 0, z0 + hz * .12f}}, 12, 3.f, 0x2c3034); }
    { const float ys = y0 + len * .46f, z1 = zc * g + ez * g * rad * .98f, z0 = topAt(ys), hz = z1 - z0, u = std::min(hz, rad * ex * g), r = u * .235f, cz = z0 + hz * .62f; Poly hp; for (int k = 0; k <= 8; k++) { float a = PI_ * k / 8.f; hp.push_back({r * std::sin(a), -r * 1.12f * std::cos(a)}); } plEll(va, hp, 14, 0xd4d6d2, 1, 1, 0, ys, cz); Finish m(PF_GLASS); Poly vp; for (int k = 0; k <= 3; k++) { float a = PI_ * (.52f + .11f * k); vp.push_back({r * 1.04f * std::sin(a), -r * 1.17f * std::cos(a)}); } plEll(va, vp, 14, 0x15181c, 1, 1, 0, ys, cz); }   // helmet and visor
    Finish m(PF_MATT); const int nr = std::min(2, ribs - 1); for (int k = 0; k < nr; k++) { float y = y0 + len * (nr == 1 ? .74f : .36f + .38f * k); plBand(va, cp, 24, 0x23272c, ex * g, ez * g, zc * g, y - .022f, y + .022f, 1.018f); }
    plBand(va, cp, 24, PD, ex * g, ez * g, zc * g, y0 + len * .02f, y0 + len * .07f, 1.03f);
    for (int sd = -1; sd <= 1; sd += 2) {   // sill: where the glass meets the hull
      std::vector<Sect> S; for (int k = 0; k <= 12; k++) { float y = y0 + len * (.03f + .94f * k / 12.f), zf = topAt(y), rr = plProfR(cp, y), dz = clampf((zf - .03f - zc * g) / std::max(.01f, ez * g * rr), -.98f, .98f), hx = ex * g * rr * std::sqrt(std::max(0.f, 1 - dz * dz)); float r1 = plProfR(fp, y) * g, zz = r1 > hx ? fzc * g + fez * std::sqrt(std::max(0.f, r1 * r1 - hx * hx / (fex * fex))) : zc * g; S.push_back({y, .035f, .03f, sd * hx, zz}); } plLoft(va, S, 6, 2.f, PD); }
  };
  auto wing = [&](const float (*q)[2], float f, uint32_t mc, uint32_t ac, float orb, float tipAt, int lines, const M4* xf, int sfType = SF_WING, float th = .105f) {
    size_t sa = va.size(), sr = vr.size(); foil(q, f, th, th * .45f, mc, ac, tipAt, lines > 0 ? .45f : 0.f, sfType, xf);
    size_t ea = va.size(), er = vr.size(); (void)sa; (void)sr;
    auto F = [&](float t) { return std::make_pair((q[0][0] + (q[1][0] - q[0][0]) * t) * f, q[0][1] + (q[1][1] - q[0][1]) * t); }; auto K = [&](float t) { return std::make_pair((q[3][0] + (q[2][0] - q[3][0]) * t) * f, q[3][1] + (q[2][1] - q[3][1]) * t); };
    if (orb > 0) { auto a = F(.5f), b = K(.5f); M4 mo = mul(mTrans(a.first, (a.second + b.second) * .5f, 0), mRotX(PI_ / 2));   // lift fan let into the wing
      auto at = [&](std::vector<Vert>& o, size_t s0, const M4& m) { plXform(o, s0, m); }; { Finish m(PF_BARE); size_t s0 = va.size(); plEll(va, Poly{{.27f * orb, -.10f}, {.30f * orb, -.112f}, {.335f * orb, -.09f}, {.335f * orb, .09f}, {.30f * orb, .112f}, {.27f * orb, .10f}}, 26, plMix(ST, ac, .4f), 1, 1, 0, 0, 0); at(va, s0, mo); }
      { Finish m(PF_MATT); emitCyl(va, .275f * orb, .275f * orb, .17f, 26, 0x0e1013, true, mo); for (int k = 0; k < 9; k++) { size_t s0 = va.size(); plBox(va, -.27f * orb, -.098f, -.016f * orb, .27f * orb, .098f, .016f * orb, MD); plXform(va, s0, mul(mo, mRotY(k * PI_ / 9))); } } emitCyl(vr, .07f * orb, .07f * orb, .21f, 14, GLOW, true, mo); }
    if (sfType == SF_WING) for (int k = 0; k < 2; k++) { auto p = K(.38f + .34f * k); std::vector<Sect> S; for (int i = 0; i <= 6; i++) { float t = i / 6.f; S.push_back({p.second - .10f + t * .75f, .045f * std::sin(PI_ * (t * .9f + .05f)), .085f * std::sin(PI_ * (t * .9f + .05f)), p.first, -.05f}); } plLoft(va, S, 10, 2.f, PL); }   // flap track fairings
    { auto p = F(1), q2 = K(1); size_t s0 = vr.size(); plEll(vr, Poly{{0, -.12f}, {.04f, -.06f}, {.045f, .05f}, {0, .13f}}, 8, f > 0 ? 0x30ff70 : 0xff3028, 1, 1, p.first, p.second * .8f + q2.second * .2f, 0); (void)s0;   // navigation light: green right, red left
      Finish m(PF_MATT); for (int k = 0; k < 3; k++) { auto t = K(.70f + .11f * k); emitCyl(va, .005f, .004f, .13f, 4, DK, true, mTrans(t.first, t.second - .065f, 0)); } }   // static wicks
    if (xf) { plXform(va, ea, *xf); plXform(vr, er, *xf); }
  };
  auto pylon = [&](float x) { std::vector<Sect> S; for (int k = 0; k <= 8; k++) { float t = k / 8.f; S.push_back({mntY - .75f + 1.5f * t, .055f * std::pow(std::sin(PI_ * (t * .92f + .04f)), .6f) + .004f, std::fabs(mntZ) * .42f, x, mntZ * .5f}); } plLoft(va, S, 10, 3.f, PL); };
  auto blade = [&](float y, float h, float z0, float sgn) { size_t s0 = va.size(); static const float q[4][2] = {{0, .16f}, {1, -.06f}, {1, -.16f}, {0, -.16f}}; M4 up; up.m[0] = 0; up.m[2] = sgn * h; up.m[8] = 1; up.m[10] = 0; up.m[13] = y; up.m[14] = z0; (void)s0; foil(q, 1.f, .022f, .012f, PD, PD, 1.f, 0, -1, &up); };   // aerial
  auto pitot = [&](float y) { Finish m(PF_BARE); emitCyl(va, .035f * g, .016f, .5f, 8, 0x9aa0a6, true, mTrans(0, y + .2f, fzc)); emitCyl(va, .012f, .012f, .35f, 6, 0xc0c4c8, true, mTrans(0, y + .6f, fzc)); };
  auto gear = [&](float x, float y, float z, float wr, int nw) {   // one landing-gear leg, folded back into the belly in flight
    PSurf p; p.type = SF_GEAR; p.side = x; p.o = V3(x, y, z); p.ax = V3(1, 0, 0); const float zb = -1.62f; { Finish m(PF_BARE); emitCyl(p.v, .05f, .05f, z - zb - wr, 10, 0xc8ccd0, true, mul(mTrans(x, y, (z + zb + wr) * .5f), mRotX(PI_ / 2))); emitCyl(p.v, .075f, .075f, (z - zb) * .45f, 10, 0xd8dadc, true, mul(mTrans(x, y, z - (z - zb) * .2f), mRotX(PI_ / 2))); emitCyl(p.v, .028f, .028f, .55f, 6, 0xa8acb0, true, mul(mTrans(x, y + .18f, z - .22f), mRotX(PI_ / 2 - .7f))); }
    for (int k = 0; k < nw; k++) { float wx = x + (nw == 1 ? 0.f : (k ? .13f : -.13f)); M4 m = mul(mTrans(wx, y, zb + wr), mRotZ(PI_ / 2)); { Finish f(PF_MATT); emitCyl(p.v, wr * .9f, wr * .9f, .15f, 18, 0x17181a, true, m); emitCyl(p.v, wr, wr, .09f, 18, 0x1c1d1f, true, m); } Finish f(PF_BARE); emitCyl(p.v, wr * .5f, wr * .5f, .165f, 12, 0xb0b4b8, true, m); }
    plBox(p.v, x - .16f, y + .10f, z - .55f, x + .16f, y + .13f, z - .02f, PL); surfs.push_back(p);
  };
  auto exh = [&](float x, float z, float y0, float r) { Finish m(PF_MATT); emitCyl(va, r, r, .02f, 12, DK, true, mul(mTrans(x, y0, z), mRotX(PI_ / 2))); }; (void)exh;

  switch (af) {
  case 0: {   // FALCON: slim needle-nosed delta interceptor. Long pointed nose, big oval canopy, canted tail fins, three engines.
    fp = plSmooth(Poly{{0, -4.1f}, {.44f, -4.1f}, {.54f, -3.4f}, {.64f, -2.2f}, {.72f, -.4f}, {.7f, 1.2f}, {.6f, 2.8f}, {.44f, 4.3f}, {.24f, 5.5f}, {0, 6.3f}}, 3); fex = 1; fez = .84f;
    plEll(va, fp, 28, B, fex * g, fez * g, 0, 0, 0);
    plBand(vr, fp, 28, A, fex * g, fez * g, 0, 5.1f, 6.28f, 1.006f); plBand(vr, fp, 28, A, fex * g, fez * g, 0, 3.02f, 3.14f, 1.006f); pitot(6.2f);
    canopy(.9f, 3.1f, .42f, 1.f, .95f, .44f, 3); blade(-.9f, .34f, topAt(-.9f) - .04f, 1); blade(1.6f, .24f, -topAt(1.6f) + .04f, -1);
    spine(va, -3.6f, 1.15f, .24f, .10f, PL);
    for (int k = 0; k < 4; k++) for (int sd = -1; sd <= 1; sd += 2) { float y = -.15f - .15f * k; Finish m(PF_MATT); plBox(va, sd * .30f, y, topAt(y) - .16f, sd * .46f, y + .06f, topAt(y) - .05f, DK); }
    for (int sd = -1; sd <= 1; sd += 2) { const float f = (float)sd;
      { std::vector<Sect> S = {{-2.6f, .12f, .16f, .62f * f, -.02f}, {-1.4f, .24f, .27f, .66f * f, -.02f}, {.2f, .29f, .30f, .70f * f, -.02f}, {1.55f, .27f, .29f, .74f * f, -.02f}}; plLoft(va, S, 20, 3.4f, B, false); Finish m(PF_MATT); std::vector<Sect> I = {{.9f, .22f, .24f, .74f * f, -.02f}, {1.53f, .245f, .265f, .74f * f, -.02f}}; plLoft(va, I, 20, 3.4f, 0x0c0e11); }   // side intakes with a real opening
      { Finish m(PF_BARE); std::vector<Sect> S = {{1.5f, .285f, .305f, .74f * f, -.02f}, {1.6f, .262f, .282f, .74f * f, -.02f}}; plLoft(va, S, 20, 3.4f, ST, false); }
      wing(Q, f, B, A, 0.f, .86f, 3, nullptr); pylon(mntX * f);
      if (own) { static const float X[4][2] = {{.42f, 3.9f}, {1.62f, 1.55f}, {1.62f, 1.2f}, {.42f, 1.2f}}; foil(X, f, .05f, .03f, B, B, 1.f, 0, -1, nullptr); }   // leading-edge root extensions
      static const float T[4][2] = {{.45f, -2.9f}, {2.3f, -3.95f}, {2.3f, -4.5f}, {.45f, -4.15f}}; wing(T, f, B, A, 0, .8f, 0, nullptr, SF_TAIL, .06f);
      nacelle(1.0f * f, -.28f, -.15f, -3.5f, .36f, B, A, 12); gear(1.05f * f, -1.35f, -.35f, .26f, 1);
    }
    gear(0, 2.7f, -.42f, .19f, 2);
    fin(Poly{{-3.95f, 0}, {-1.75f, 0}, {-3.0f, 1.9f}, {-3.95f, 1.9f}}, .62f, .3f, .36f, .075f, B, A, .78f);
    bell(0, 0, -4.05f, .46f, 14);
    break; }
  case 1: {   // CRIMSON: short armoured gunship. Wide body, two big armoured wing-booms with intakes and guns, tall outer fins.
    fp = plSmooth(Poly{{0, -3.6f}, {.62f, -3.6f}, {.82f, -2.8f}, {.98f, -1.2f}, {1.0f, .6f}, {.9f, 2.2f}, {.62f, 3.6f}, {.3f, 4.4f}, {0, 4.7f}}, 3); fex = 1.12f; fez = .9f;
    plEll(va, fp, 28, B, fex * g, fez * g, 0, 0, 0); pitot(4.6f);
    plBand(vr, fp, 28, A, fex * g, fez * g, 0, 3.7f, 4.68f, 1.006f); plBand(va, fp, 28, WH, fex * g, fez * g, 0, 2.9f, 3.0f, 1.006f);
    canopy(.7f, 2.9f, .52f, 1.1f, .9f, .62f, 4); spine(va, -3.2f, .95f, .38f, .16f, PL); blade(-1.6f, .42f, topAt(-1.6f) + .1f, 1); blade(.4f, .3f, -topAt(.4f) + .04f, -1);
    for (int k = 0; k < 4; k++) for (int sd = -1; sd <= 1; sd += 2) { float y = -.05f - .18f * k; Finish m(PF_MATT); plBox(va, sd * .46f, y, topAt(y) - .16f, sd * .68f, y + .08f, topAt(y) - .06f, DK); }
    for (int sd = -1; sd <= 1; sd += 2) {
      float x = 2.0f * sd, f = (float)sd;
      { std::vector<Sect> S = {{-3.45f, .46f, .42f, x, 0}, {-3.0f, .54f, .5f, x, 0}, {-1.f, .56f, .56f, x, .02f}, {1.4f, .56f, .54f, x, .02f}, {2.5f, .54f, .48f, x, 0}, {3.1f, .44f, .38f, x, -.02f}, {3.75f, .3f, .24f, x, -.05f}, {3.95f, .2f, .16f, x, -.06f}}; plLoft(va, S, 28, 4.2f, B); }   // armoured boom
      { std::vector<Sect> S = {{-2.9f, .2f, .06f, x, .54f}, {-2.6f, .36f, .10f, x, .55f}, {.4f, .38f, .10f, x, .56f}, {1.9f, .3f, .08f, x, .54f}, {2.2f, .16f, .04f, x, .5f}}; plLoft(va, S, 20, 4.f, PL); }   // bolted armour on top
      { std::vector<Sect> S = {{2.36f, .565f, .51f, x, 0}, {2.48f, .56f, .5f, x, 0}}; plLoft(vr, S, 28, 4.2f, A); std::vector<Sect> S2 = {{-1.02f, .575f, .575f, x, .02f}, {-.90f, .575f, .575f, x, .02f}}; plLoft(vr, S2, 28, 4.2f, A); }
      for (int c = -1; c <= 1; c += 2) { Finish m(PF_BARE); emitCyl(va, .06f, .06f, 1.5f, 12, 0x3a3d42, true, mTrans(x + c * .13f, 4.5f, -.06f)); emitCyl(va, .085f, .085f, .22f, 12, 0x2c2f33, true, mTrans(x + c * .13f, 5.2f, -.06f)); emitCyl(va, .1f, .1f, .5f, 12, 0x50545a, true, mTrans(x + c * .13f, 3.95f, -.06f)); }
      { Finish m(PF_MATT); for (int k = 0; k < 5; k++) plBox(va, x - .26f, -2.2f + k * .26f, .5f, x + .26f, -2.1f + k * .26f, .665f, DK); }   // cooling grille
      { std::vector<Sect> S = {{-2.9f, .5f, .14f, f * 1.2f, 0}, {-1.f, .5f, .24f, f * 1.2f, 0}, {.4f, .5f, .23f, f * 1.2f, 0}, {.95f, .44f, .20f, f * 1.24f, 0}}; plLoft(va, S, 20, 4.f, PL); Finish m(PF_MATT); plLoft(va, {{.90f, .36f, .15f, f * 1.24f, 0}, {.965f, .36f, .15f, f * 1.24f, 0}}, 20, 4.f, 0x0c0e11); }   // root bridge between hull and boom
      bell(x, 0, -3.35f, .52f, 12);
      wing(Q, f, B, A, 0, .74f, 2, nullptr); pylon(mntX * f); gear(2.0f * f, -.9f, -.45f, .28f, 2);
      if (own) { static const float T[4][2] = {{0, .15f}, {2.6f, -1.45f}, {2.6f, -2.85f}, {0, -2.55f}}; M4 up; up.m[0] = 0; up.m[2] = 1; up.m[8] = 1; up.m[10] = 0; M4 m = mul(mTrans(3.62f * f, 0, .1f), up); foil(T, 1.f, .10f, .05f, B, A, .8f, 0, SF_RUDDER, &m); }   // tall outer fin
    }
    gear(0, 2.4f, -.7f, .2f, 2);
    fin(Poly{{-3.45f, .55f}, {-1.2f, .75f}, {-2.2f, 2.1f}, {-3.4f, 2.1f}}, .5f, 0, .12f, .07f, PL, plMix(PL, A, .5f), .86f);
    bell(0, 0, -3.55f, .6f, 16);
    break; }
  case 2: {   // VIPER: needle-thin faceted stealth striker. Forward-raked claw wings, big canards, V-tail, twin engines + centre.
    fp = plSmooth(Poly{{0, -3.8f}, {.32f, -3.8f}, {.42f, -2.8f}, {.55f, -1.2f}, {.58f, .6f}, {.5f, 2.4f}, {.34f, 4.0f}, {.16f, 5.4f}, {0, 6.6f}}, 2); fex = .98f; fez = .66f; const uint32_t W = plShade(B, .74f);
    plEll(va, fp, 6, B, fex * g, fez * g, 0, 0, 0); pitot(6.5f);
    plBand(vr, fp, 6, A, fex * g, fez * g, 0, 5.3f, 6.58f, 1.01f); plBand(vr, fp, 6, A, fex * g, fez * g, 0, 2.72f, 2.82f, 1.01f);
    canopy(1.5f, 2.7f, .27f, 1.f, 1.f, .25f, 2); spine(va, -3.2f, 1.65f, .16f, .07f, PL); blade(-.4f, .26f, topAt(-.4f), 1);
    for (int k = 0; k < 3; k++) for (int sd = -1; sd <= 1; sd += 2) { float y = -.9f + .14f * k; Finish m(PF_MATT); plBox(va, sd * .2f, y, topAt(y) - .12f, sd * .34f, y + .06f, topAt(y) - .015f, DK); }
    for (int sd = -1; sd <= 1; sd += 2) {
      float f = (float)sd;
      { std::vector<Sect> S = {{-2.4f, .3f, .17f, .78f * f, -.08f}, {-1.f, .36f, .22f, .80f * f, -.08f}, {.6f, .34f, .23f, .80f * f, -.08f}, {1.3f, .28f, .2f, .74f * f, -.08f}}; plLoft(va, S, 8, 2.2f, B, false); Finish m(PF_MATT); std::vector<Sect> I = {{.8f, .24f, .16f, .75f * f, -.08f}, {1.28f, .255f, .175f, .74f * f, -.08f}}; plLoft(va, I, 8, 2.2f, 0x0c0e11); }   // diamond flank intakes
      wing(Q, f, W, A, 0, .97f, 2, nullptr); pylon(mntX * f);
      if (own) { static const float QB[4][2] = {{2.25f, -.45f}, {4.35f, 1.7f}, {4.5f, .45f}, {2.25f, -2.3f}}; wing(QB, f, W, A, 0, .8f, 2, nullptr, SF_WING, .055f); }   // forward-raked claw
      static const float QC[4][2] = {{.4f, 3.1f}, {1.95f, 2.2f}, {1.95f, 1.75f}, {.4f, 1.85f}}; wing(QC, f, W, A, 0, .78f, 0, nullptr, SF_CANARD, .045f);   // big canards
      { Finish m(PF_BARE); emitCyl(va, .035f, .035f, .9f, 8, 0x3a3d42, true, mTrans(.27f * f, 4.0f, -.1f)); }
      nacelle(.95f * f, -.1f, -.7f, -3.7f, .3f, PL, A, 8); gear(.95f * f, -1.2f, -.2f, .24f, 1);
    }
    gear(0, 2.9f, -.22f, .18f, 2);
    fin(Poly{{-3.95f, 0}, {-1.7f, 0}, {-3.05f, 2.0f}, {-3.9f, 2.0f}}, .4f, .14f, .62f, .065f, plShade(B, .85f), A, .84f);
    bell(0, 0, -3.75f, .3f, 8);
    break; }
  case 3: {   // WRAITH: flat blended flying wing with huge crescent wings that droop at the tips and glowing rings. No tail.
    fp = plSmooth(Poly{{0, -3.0f}, {.55f, -3.0f}, {.82f, -2.2f}, {1.1f, -.6f}, {1.15f, 1.0f}, {.85f, 2.6f}, {.5f, 3.8f}, {.22f, 4.8f}, {0, 5.4f}}, 3); fex = 1.12f; fez = .4f;
    plEll(va, fp, 30, B, fex * g, fez * g, 0, 0, 0); pitot(5.3f);
    plBand(vr, fp, 30, A, fex * g, fez * g, 0, 4.5f, 5.38f, 1.008f); plBand(vr, fp, 30, A, fex * g, fez * g, 0, -.1f, 0.0f, 1.008f);
    canopy(.4f, 3.1f, .36f, 1.f, 1.0f, .2f, 3); spine(va, -2.7f, .6f, .5f, .10f, PL); spine(vr, -2.4f, -.7f, .16f, .14f, A);
    for (int k = 0; k < 4; k++) for (int sd = -1; sd <= 1; sd += 2) { float y = -1.4f + .16f * k; Finish m(PF_MATT); plBox(va, sd * .56f, y, topAt(y) - .14f, sd * .8f, y + .07f, topAt(y) - .035f, DK); }
    for (int sd = -1; sd <= 1; sd += 2) {
      float f = (float)sd; const float th1 = .17f, th2 = .2f;
      wing(Q, f, B, A, 0, 1.f, 2, nullptr, SF_WING, .14f); pylon(mntX * f);                                                    // inner crescent
      M4 mB = mul(mTrans(2.5f * f, 0, 0), mRotY(f * th1)), mC = mul(mB, mul(mTrans(1.6f * f, 0, 0), mRotY(f * th2)));
      static const float QB[4][2] = {{-.02f, .9f}, {1.62f, -.9f}, {1.62f, -2.9f}, {-.02f, -1.7f}}, QC[4][2] = {{-.02f, -.9f}, {1.3f, -3.2f}, {1.35f, -4.0f}, {-.02f, -2.9f}};
      if (own) { wing(QB, f, B, A, 2.0f, 1.f, 2, &mB, SF_WING, .085f); wing(QC, f, B, A, 0, .55f, 1, &mC, SF_WING, .05f); }        // droop-tipped outer sections
      { std::vector<Sect> S = {{-3.7f, .03f, .03f, .62f * f, 0}, {-3.2f, .12f, .07f, .62f * f, 0}, {-2.6f, .16f, .12f, .62f * f, 0}}; plLoft(va, S, 12, 2.f, PL); }   // tail fairings between the nozzles
      nacelle(.8f * f, 0, -.6f, -2.95f, .34f, B, A, 0); gear(1.3f * f, -1.0f, -.12f, .26f, 2);
    }
    gear(0, 2.5f, -.2f, .19f, 2);
    fin(Poly{{-2.75f, 0}, {-1.3f, 0}, {-2.25f, 1.35f}, {-2.8f, 1.35f}}, .75f, .12f, .45f, .06f, B, A, .8f);
    bell(0, 0, -2.95f, .4f, 12);
    break; }
  default: {  // TITAN: twin-boom bomber. Big booms with intakes, short cockpit pod between them, H-tail, straight outer wings.
    fp = plSmooth(Poly{{0, -1.2f}, {.42f, -1.2f}, {.68f, -.2f}, {.82f, 1.4f}, {.78f, 3.2f}, {.5f, 4.6f}, {.22f, 5.5f}, {0, 5.9f}}, 3); fex = .95f; fez = .9f;
    plEll(va, fp, 28, B, fex * g, fez * g, 0, 0, 0); pitot(5.8f);
    plBand(vr, fp, 28, A, fex * g, fez * g, 0, 4.9f, 5.88f, 1.006f); plBand(vr, fp, 28, A, fex * g, fez * g, 0, 1.05f, 1.15f, 1.006f);
    canopy(1.9f, 3.3f, .46f, 1.f, .85f, .5f, 3); spine(va, -1.0f, 2.1f, .3f, .1f, PL); blade(.6f, .34f, topAt(.6f) + .06f, 1); blade(2.6f, .3f, -topAt(2.6f) + .04f, -1);
    for (int sd = -1; sd <= 1; sd += 2) {
      float f = (float)sd, x = 1.75f * sd;
      { Poly bp = plSmooth(Poly{{.55f, -4.0f}, {.62f, -3.0f}, {.66f, -.8f}, {.66f, 1.4f}, {.6f, 2.75f}}, 3); plEll(va, bp, 26, B, 1, 1, x, 0, 0); }   // boom
      intake(x, 0, 2.95f, .58f); plEll(va, Poly{{.6f, 2.7f}, {.6f, 2.84f}}, 26, PL, 1, 1, x, 0, 0);
      emitCyl(vr, .675f, .675f, .12f, 26, A, true, mTrans(x, 0.9f, 0)); emitCyl(vr, .64f, .64f, .12f, 26, A, true, mTrans(x, -3.1f, 0));
      { std::vector<Sect> S = {{-2.9f, .1f, .05f, x, .58f}, {-2.4f, .2f, .09f, x, .62f}, {-.8f, .22f, .10f, x, .64f}, {.4f, .1f, .05f, x, .62f}}; plLoft(va, S, 16, 3.f, WH); }
      { Finish m(PF_MATT); for (int k = 0; k < 5; k++) plBox(va, x - .16f, -2.2f + k * .24f, .6f, x + .16f, -2.12f + k * .24f, .735f, DK); }
      { std::vector<Sect> S = {{-2.6f, .45f, .05f, f * .8f, 0}, {-1.8f, .5f, .13f, f * .8f, 0}, {.2f, .5f, .17f, f * .8f, 0}, {.95f, .45f, .05f, f * .8f, 0}}; plLoft(va, S, 20, 3.4f, PL); }      // bridge to the cockpit pod
      bell(x, 0, -4.05f, .56f, 14);
      wing(Q, f, B, A, 0, .84f, 3, nullptr); pylon(mntX * f); gear(1.75f * f, -.7f, -.55f, .3f, 2);                                 // straight outer wing
      { static const float T[4][2] = {{.35f, -1.75f}, {2.0f, -3.0f}, {2.0f, -4.05f}, {.35f, -4.0f}}; M4 up; up.m[0] = 0; up.m[2] = 1; up.m[8] = 1; up.m[10] = 0; M4 m = mul(mTrans(x + .38f * f, 0, 0), up); foil(T, 1.f, .085f, .045f, B, A, .8f, 0, SF_RUDDER, &m); }
    }
    gear(0, 3.2f, -.62f, .22f, 2);
    { static const float T[4][2] = {{0, -2.9f}, {1.25f, -2.9f}, {1.25f, -3.9f}, {0, -3.9f}}; for (int sd = -1; sd <= 1; sd += 2) foil(T, (float)sd, .07f, .07f, B, A, 1.f, 0, SF_TAIL, nullptr); }   // H-tail stabiliser
    bell(0, 0, -1.15f, .38f, 12);
    break; }
  }
  // ---- decals (accent colour, camo uses a darker body shade): wing patterns use the main planform, body patterns sit on the fuselage top
  if (L.decal) {
    const int dc = L.decal; const uint32_t dcol = dc == 7 ? plShade(B, .5f) : A; std::vector<Vert>& tv = dc == 7 ? va : vr; const float tz = D.topZ, s = D.hw / .7f;
    for (int sd = -1; sd <= 1; sd += 2) { float f = (float)sd;
      for (int k = 0; k < 4; k++) {
        float t = .25f + k * .2f, x = (Q[0][0] + (Q[1][0] - Q[0][0]) * t) * f, yc = (Q[0][1] + (Q[1][1] - Q[0][1]) * t + Q[3][1] + (Q[2][1] - Q[3][1]) * t) * .5f;
        if (dc == 4) { float o = (k & 1) ? .45f : 0; plBox(tv, x - .22f, yc - .22f - o, .07f, x + .22f, yc + .22f - o, .12f, dcol); }
        else if (dc == 9) { plBox(tv, x - .26f, yc - .06f, .07f, x + .26f, yc + .06f, .12f, dcol); plBox(tv, x - .06f, yc - .26f, .07f, x + .06f, yc + .26f, .12f, dcol); }
        else if (dc == 10) emitSlab(tv, Poly{{x - .1f, yc + .5f}, {x + .1f, yc + .5f}, {x + .1f, yc - .5f}, {x - .1f, yc - .5f}}, .07f, .12f, 0, dcol, 0);
        else if (dc == 11) emitCyl(tv, .22f, .22f, .06f, 10, dcol, true, mul(mTrans(x, yc, .1f), mRotX(PI_ / 2)));
        else if (dc == 12) emitCyl(tv, .3f, .3f, .06f, 6, dcol, true, mul(mTrans(x, yc, .1f), mRotX(PI_ / 2)));
        else if (dc == 7 && k < 3) emitCyl(tv, .45f - k * .08f, .45f - k * .08f, .06f, 9, dcol, true, mul(mTrans(x + .1f * f, yc + .15f * k, .09f), mRotX(PI_ / 2)));
      } }
    if (dc == 1) plBox(tv, -.1f * s, -3.0f, tz - .08f, .1f * s, 1.6f, tz + .04f, dcol);
    else if (dc == 2) { plBox(tv, -.3f * s, -3.0f, tz - .1f, -.16f * s, 1.6f, tz + .03f, dcol); plBox(tv, .16f * s, -3.0f, tz - .1f, .3f * s, 1.6f, tz + .03f, dcol); }
    else if (dc == 3) for (int k = 0; k < 3; k++) for (int sd = -1; sd <= 1; sd += 2) { float f = (float)sd; emitSlab(tv, Poly{{0, -1.2f + k * .9f}, {.5f * s * f, -1.9f + k * .9f}, {.5f * s * f, -2.15f + k * .9f}, {0, -1.45f + k * .9f}}, tz - .1f, tz + .03f, 0, dcol, 0); }
    else if (dc == 5) for (int sd = -1; sd <= 1; sd += 2) for (int k = 0; k < 5; k++) { float f = (float)sd, y0 = .3f + k * .3f; emitSlab(tv, Poly{{.74f * s * f, y0}, {.74f * s * f, y0 + .28f}, {.4f * s * f, y0 + .14f}}, tz - .3f, tz - .1f, 0, dcol, 0); }
    else if (dc == 6) for (int sd = -1; sd <= 1; sd += 2) { float f = (float)sd; for (int k = 0; k < 3; k++) emitSlab(tv, Poly{{.3f * s * f, -1.2f + k * 1.1f}, {.55f * s * f, -.4f + k * 1.1f}, {.2f * s * f, -.2f + k * 1.1f}, {.2f * s * f, -1.1f + k * 1.1f}}, tz - .1f, tz + .03f, 0, dcol, 0); }
    else if (dc == 7) { plBox(tv, -.3f * s, -.8f, tz - .1f, .2f * s, .3f, tz + .03f, dcol); plBox(tv, -.1f * s, 1.0f, tz - .1f, .35f * s, 1.8f, tz + .02f, dcol); }
    else if (dc == 8) for (int k = 0; k < 3; k++) plBox(tv, -.5f * s, -2.6f + k * .75f, tz - .06f, .5f * s, -2.5f + k * .75f, tz + .035f, dcol);
    else if (dc == 12) for (int k = 0; k < 4; k++) emitCyl(tv, .28f * s, .28f * s, .06f, 6, dcol, true, mul(mTrans(0, -2.2f + k * .85f, tz + .02f), mRotX(PI_ / 2)));
    else if (dc == 11) for (int k = 0; k < 4; k++) emitCyl(tv, .16f * s, .16f * s, .06f, 8, dcol, true, mul(mTrans(0, -2.2f + k * .85f, tz + .02f), mRotX(PI_ / 2)));
    else if (dc == 10) for (int k = 0; k < 3; k++) plBox(tv, -.32f * s, -2.0f + k * .8f, tz - .1f, .32f * s, -1.85f + k * .8f, tz + .03f, dcol);
    else if (dc == 9) plBox(tv, -.2f * s, 2.2f, tz - .2f, .2f * s, 2.5f, tz + .02f, dcol);
    else if (dc == 4) for (int k = 0; k < 4; k++) plBox(tv, (-.3f + k * .16f) * s, 1.9f, tz - .3f, (-.2f + k * .16f) * s, 2.4f, tz + .02f, dcol);
  }
  (void)LT; (void)PD; plFinish(va); plFinish(vr);
  for (PSurf& p : surfs) plFinish(p.v);
  if (moving) *moving = std::move(surfs); else for (PSurf& p : surfs) if (p.type != SF_GEAR) va.insert(va.end(), p.v.begin(), p.v.end());
}

// ---- little top-view icons for the hangar cards: the real model projected onto a coarse grid (nose up), so they always match the plane
static const int IC_W = 132, IC_H = 142; static uint32_t ICON[5][IC_H][IC_W]; static int ICON_KEY[5] = {-1, -1, -1, -1, -1};
static void rasterIcon(int af) {
  std::vector<EngPt> se = shipEng; float a0 = mntX, b0 = mntY, c0 = mntZ;
  std::vector<Vert> va, vr; buildPlaneMesh(af, composeLook(af), va, vr);
  shipEng = se; mntX = a0; mntY = b0; mntZ = c0;                                   // the icon build must not disturb the plane that is really loaded
  static float zb[IC_H][IC_W]; for (int r = 0; r < IC_H; r++) for (int c = 0; c < IC_W; c++) { ICON[af][r][c] = 0; zb[r][c] = -1e9f; }
  const float X0 = -5.6f, X1 = 5.6f, Y0 = -5.0f, Y1 = 6.8f;
  auto proj = [&](const Vert& v, float& px, float& py) { px = (v.x - X0) / (X1 - X0) * IC_W; py = (Y1 - v.y) / (Y1 - Y0) * IC_H; };
  for (int pass = 0; pass < 2; pass++) { const std::vector<Vert>& m = pass ? vr : va;
    for (size_t i = 0; i + 2 < m.size(); i += 3) {
      const Vert &p = m[i], &q = m[i + 1], &r = m[i + 2]; float ax, ay, bx, by, cx, cy; proj(p, ax, ay); proj(q, bx, by); proj(r, cx, cy);
      float den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy); if (std::fabs(den) < 1e-6f) continue;
      int x0 = std::max(0, (int)std::floor(std::min(ax, std::min(bx, cx)))), x1 = std::min(IC_W - 1, (int)std::floor(std::max(ax, std::max(bx, cx))));
      int y0 = std::max(0, (int)std::floor(std::min(ay, std::min(by, cy)))), y1 = std::min(IC_H - 1, (int)std::floor(std::max(ay, std::max(by, cy))));
      float sh = .55f + .45f * std::fabs(p.nz);
      for (int yy = y0; yy <= y1; yy++) for (int xx = x0; xx <= x1; xx++) {
        float px = xx + .5f, py = yy + .5f, l1 = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / den, l2 = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / den, l3 = 1 - l1 - l2;
        if (l1 < -.03f || l2 < -.03f || l3 < -.03f) continue;
        float z = l1 * p.z + l2 * q.z + l3 * r.z; if (z <= zb[yy][xx]) continue; zb[yy][xx] = z;
        ICON[af][yy][xx] = 0xff000000u | (uint32_t)(p.r * sh) << 16 | (uint32_t)(p.g * sh) << 8 | (uint32_t)(p.b * sh);
      } } }
  ICON_KEY[af] = lookKeyX(af, -1, -1);
}
