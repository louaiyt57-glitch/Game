// ---- flora.inc: trees, bushes and boulders as small prototype meshes that get stamped into the chunk meshes.
// Prototypes are built once at unit size (tree height 1, base on y = 0) with soft normals, baked shading (shade) and a material id, then
// coloured per map when stamped. Vertex alpha 128 marks foliage for the shader (wind sway weighted by uv.x, translucent backlit leaves).
struct PV { V3 p, n; float shade = 1, mat = 1, var = 0, snow = 0, sway = 0; };   // mat: 0 trunk, 1 leaf. var: leaf colour A..B. snow: how much snow settles here
typedef std::vector<PV> Proto;
struct Flora { Proto pine[4], broad[4], bush[2], rock[5]; bool built = false; };
static Flora gFlora;

static void ptri(Proto& o, PV a, PV b, PV c) {   // winding follows the normals so the shader's front/back test lights the right side
  V3 fn = (b.p - a.p).cross(c.p - a.p);
  if (fn.dot(a.n + b.n + c.n) < 0) std::swap(b, c);
  o.push_back(a); o.push_back(b); o.push_back(c);
}
static PV pv(V3 p, V3 n, float shade, float mat, float var, float snow, float sway) { PV q; q.p = p; q.n = n.norm(); q.shade = shade; q.mat = mat; q.var = var; q.snow = snow; q.sway = sway; return q; }
// tapered limb from A to B (trunks and branches)
static void plimb(Proto& o, Rng& R, V3 A, V3 B, float rA, float rB, int seg, float shA, float shB, float swA, float swB) {
  V3 ax = (B - A).norm(); V3 t = std::fabs(ax.y) < .9f ? V3(0, 1, 0) : V3(1, 0, 0); V3 u = ax.cross(t).norm(), w = ax.cross(u).norm();
  for (int s = 0; s < seg; s++) {
    float a0 = s * 6.2832f / seg, a1 = (s + 1) * 6.2832f / seg; V3 d0 = u * std::cos(a0) + w * std::sin(a0), d1 = u * std::cos(a1) + w * std::sin(a1);
    float k = .9f + (R() - .5f) * .22f;   // bark: alternate strips are a little darker
    PV p00 = pv(A + d0 * rA, d0, shA * k, 0, 0, 0, swA), p01 = pv(A + d1 * rA, d1, shA * k, 0, 0, 0, swA), p10 = pv(B + d0 * rB, d0, shB * k, 0, 0, 0, swB), p11 = pv(B + d1 * rB, d1, shB * k, 0, 0, 0, swB);
    ptri(o, p00, p10, p11); ptri(o, p00, p11, p01);
  }
}
// rounded leaf clump: 4 rings (pole, two bands, pole), soft normals pulled toward the canopy centre
static void plump(Proto& o, Rng& R, V3 c, float rx, float ry, float rz, int seg, V3 canopyC, float var, float jit, float shLo, float shHi, float yLo, float yHi, float sw0, float sw1) {
  static const float lat[4] = {-90.f, -30.f, 32.f, 90.f};
  std::vector<PV> P[4];
  for (int r = 0; r < 4; r++) {
    float la = lat[r] * 3.14159265f / 180.f, cl = std::cos(la), sl = std::sin(la);
    int n = (r == 0 || r == 3) ? 1 : seg;
    for (int s = 0; s < n; s++) {
      float a = s * 6.2832f / seg + (r == 2 ? .4f : 0.f), j = (r == 0 || r == 3) ? 1.f : 1.f + (R() - .5f) * 2.f * jit;
      V3 q = c + V3(cl * std::sin(a) * rx * j, sl * ry * (r == 0 || r == 3 ? 1.f : j), cl * std::cos(a) * rz * j);
      V3 nn = ((q - c).norm() * .55f + (q - canopyC).norm() * .45f).norm();
      float t = clampf((q.y - yLo) / (yHi - yLo), 0.f, 1.f), sh = shLo + (shHi - shLo) * std::pow(t, .8f) + (R() - .5f) * .08f;
      P[r].push_back(pv(q, nn, sh, 1, clampf(var + (R() - .5f) * .25f, 0.f, 1.f), std::max(nn.y, 0.f) * std::max(nn.y, 0.f), lerpf(sw0, sw1, t)));
    }
  }
  for (int s = 0; s < seg; s++) {
    int s1 = (s + 1) % seg;
    ptri(o, P[0][0], P[1][s1], P[1][s]);
    ptri(o, P[1][s], P[1][s1], P[2][s1]); ptri(o, P[1][s], P[2][s1], P[2][s]);
    ptri(o, P[2][s], P[2][s1], P[3][0]);
  }
}
static void buildPine(Proto& o, uint32_t seed) {
  Rng R(seed); float lean = (R() - .5f) * .03f;
  plimb(o, R, V3(0, -.01f, 0), V3(lean, .16f, 0), .06f, .042f, 6, .5f, .62f, 0, .02f);   // flared root, then the trunk
  plimb(o, R, V3(lean, .16f, 0), V3(lean * 2, .86f, 0), .042f, .012f, 6, .62f, .9f, .02f, .7f);
  int N = 7 + (int)(R() * 3);
  for (int i = 0; i < N; i++) {
    float t = (float)i / (N - 1), base = .14f + .70f * t, R0 = (.31f * (1.f - t * .86f) + .035f) * (.92f + R() * .16f), top = base + .22f + .07f * (1.f - t);
    int pts = 10; float depth = .72f + .28f * t, sway = .15f + .85f * t, var = clampf(.15f + .6f * (1.f - t) + (R() - .5f) * .4f, 0.f, 1.f);
    float cx = lean * 2 * t, rot = R() * 6.28f; V3 apex(cx, top, 0), ctr(cx, base + .035f, 0);
    for (int k = 0; k < pts; k++) {
      float a0 = rot + k * 6.2832f / pts, a1 = rot + (k + 1) * 6.2832f / pts;
      float r0 = R0 * ((k & 1) ? .62f : 1.1f) * (.9f + R() * .2f), r1 = R0 * (((k + 1) & 1) ? .62f : 1.1f) * (.9f + R() * .2f);
      float y0 = base - ((k & 1) ? 0.f : .03f) , y1 = base - (((k + 1) & 1) ? 0.f : .03f);
      V3 p0(cx + std::sin(a0) * r0, y0, std::cos(a0) * r0), p1(cx + std::sin(a1) * r1, y1, std::cos(a1) * r1);
      V3 n0 = V3(std::sin(a0) * .85f, .55f, std::cos(a0) * .85f), n1 = V3(std::sin(a1) * .85f, .55f, std::cos(a1) * .85f);
      float s0 = ((k & 1) ? .6f : .82f) * depth, s1 = (((k + 1) & 1) ? .6f : .82f) * depth;
      ptri(o, pv(apex, V3(0, 1, 0), 1.05f * depth, 1, var, 1.f, sway), pv(p0, n0, s0, 1, var, .35f, sway), pv(p1, n1, s1, 1, var, .35f, sway));
      ptri(o, pv(ctr, V3(0, -1, 0), .3f * depth, 1, var, 0, sway), pv(p0, V3(0, -1, 0), .3f * depth, 1, var, 0, sway), pv(p1, V3(0, -1, 0), .3f * depth, 1, var, 0, sway));   // underside, dark
    }
  }
}
static void buildBroad(Proto& o, uint32_t seed) {
  Rng R(seed); float lean = (R() - .5f) * .05f;
  plimb(o, R, V3(0, -.01f, 0), V3(0, .12f, 0), .075f, .05f, 6, .5f, .6f, 0, .01f);
  plimb(o, R, V3(0, .12f, 0), V3(lean, .44f, 0), .05f, .034f, 6, .6f, .8f, .01f, .12f);
  V3 canopy(lean, .66f, 0); int n = 5 + (int)(R() * 2); float var0 = R();
  for (int i = 0; i < n; i++) {
    float a = i * 6.2832f / (n - 1) + R() * .8f; V3 c = i == 0 ? V3(lean, .68f, 0) : i == n - 1 ? V3(lean + (R() - .5f) * .08f, .90f, (R() - .5f) * .08f) : V3(lean + std::sin(a) * .17f, .56f + R() * .2f, std::cos(a) * .17f);
    float rr = i == 0 ? .27f : i == n - 1 ? .17f : .15f + R() * .06f;
    if (i > 0 && i < n - 1) plimb(o, R, V3(lean, .38f, 0), c * .8f + V3(lean, .38f, 0) * .2f, .02f, .011f, 4, .65f, .8f, .05f, .3f);   // branch into each clump
    plump(o, R, c, rr * 1.12f, rr * .88f, rr * 1.12f, 7, canopy, clampf(var0 + (R() - .5f) * .5f, 0.f, 1.f), .14f, .52f, 1.08f, .32f, 1.08f, .3f, 1.f);
  }
}
static void buildBush(Proto& o, uint32_t seed) {
  Rng R(seed); V3 cc(0, .35f, 0); float var0 = R();
  for (int i = 0; i < 3; i++) { float a = i * 2.1f + R(); V3 c(std::sin(a) * .28f * (i ? 1.f : 0.f), .3f + R() * .08f, std::cos(a) * .28f * (i ? 1.f : 0.f)); float rr = i ? .3f : .4f;
    plump(o, R, c, rr * 1.15f, rr * .8f, rr * 1.15f, 7, cc, clampf(var0 + (R() - .5f) * .4f, 0.f, 1.f), .12f, .42f, 1.f, 0.f, .75f, 0.f, .6f); }
}
// boulder: angular, flat-shaded, darker toward the ground, lighter on top faces
static void buildRock(Proto& o, uint32_t seed) {
  Rng R(seed); static const float lat[4] = {-90.f, -22.f, 34.f, 90.f}; const int seg = 6 + (int)(R() * 2); float sq = .62f + R() * .3f, sk = (R() - .5f) * .3f;
  std::vector<V3> P[4];
  for (int r = 0; r < 4; r++) { float la = lat[r] * 3.14159265f / 180.f; int n = (r == 0 || r == 3) ? 1 : seg;
    for (int s = 0; s < n; s++) { float a = s * 6.2832f / seg + R() * .3f, j = 1.f + (R() - .5f) * .55f; float cl = std::cos(la);
      P[r].push_back(V3(cl * std::sin(a) * .5f * j + sk * std::sin(la) * .5f, std::sin(la) * .5f * sq * (r == 0 || r == 3 ? 1.f : j) + .5f * sq * .62f, cl * std::cos(a) * .5f * j)); } }
  auto face = [&](V3 a, V3 b, V3 c) {
    V3 n = (b - a).cross(c - a).norm(); if (n.dot((a + b + c) * (1.f / 3.f) - V3(0, .3f * sq, 0)) < 0) n = n * -1.f;
    float var = R(); auto sh = [&](V3 q) { return clampf(.42f + .75f * q.y / (.62f * sq) * .6f + std::max(n.y, 0.f) * .22f, .3f, 1.15f); };
    ptri(o, pv(a, n, sh(a), 0, var, std::max(n.y, 0.f), 0), pv(b, n, sh(b), 0, var, std::max(n.y, 0.f), 0), pv(c, n, sh(c), 0, var, std::max(n.y, 0.f), 0)); };
  for (int s = 0; s < seg; s++) { int s1 = (s + 1) % seg;
    face(P[0][0], P[1][s1], P[1][s]);
    face(P[1][s], P[1][s1], P[2][s1]); face(P[1][s], P[2][s1], P[2][s]);
    face(P[2][s], P[2][s1], P[3][0]); }
}
static void floraBuild() {
  if (gFlora.built) return; gFlora.built = true;
  for (int i = 0; i < 4; i++) { buildPine(gFlora.pine[i], 101 + i * 37); buildBroad(gFlora.broad[i], 211 + i * 53); }
  for (int i = 0; i < 2; i++) buildBush(gFlora.bush[i], 307 + i * 19);
  for (int i = 0; i < 5; i++) buildRock(gFlora.rock[i], 401 + i * 29);
}
struct FloraCol { V3 trunk, leafA, leafB, rock; float snow; };
// stamp a prototype into the vertex-coloured batch. pos/scale are final world units (VC divides by WK when it flushes).
static void stampFlora(VC& b, const Proto& pr, V3 pos, float yaw, V3 scl, const FloraCol& C, bool rockKind, float phase, float tint) {
  std::vector<Vert>& o = b.dst(); const float cs = std::cos(yaw), sn = std::sin(yaw), k = 1.f / WK;
  for (const PV& q : pr) {
    float lx = q.p.x * scl.x, ly = q.p.y * scl.y, lz = q.p.z * scl.z;
    V3 n(q.n.x * cs + q.n.z * sn, q.n.y, -q.n.x * sn + q.n.z * cs); n = n.norm();
    V3 col = rockKind ? tmixv(C.rock * .8f, C.rock * 1.15f, q.var) : tmixv(C.trunk, tmixv(C.leafA, C.leafB, q.var), q.mat);
    col = col * (q.shade * tint);
    if (C.snow > 0 && q.snow > 0) col = tmixv(col, V3(.93f, .96f, 1.f) * (.8f + .2f * q.shade), clampf(q.snow * C.snow, 0.f, 1.f));
    uint8_t r = (uint8_t)(clampf(col.x, 0.f, 1.f) * 255.f), g = (uint8_t)(clampf(col.y, 0.f, 1.f) * 255.f), bl = (uint8_t)(clampf(col.z, 0.f, 1.f) * 255.f);
    o.push_back({(pos.x + lx * cs + lz * sn) * k, (pos.y + ly) * k, (pos.z - lx * sn + lz * cs) * k, n.x, n.y, n.z, rockKind ? 0.f : q.sway, phase, r, g, bl, (uint8_t)(rockKind ? 255 : 128)});
  }
}
