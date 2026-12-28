// ---- flora.inc: trees, bushes and boulders. Trees are built like real game trees: a trunk with branches, and boughs cut out of a leaf texture (made in code, below).
// Close cells draw every bough; farther away each tree is a pair of crossed pictures baked from the very same model, so a dense forest costs a few triangles per tree.
// Rocks are weathered boulders drawn with the ground shader, so they are made of the same stone as the cliffs.
struct PV { V3 p, n; float u = 0, v = 0, shade = 1, var = 0, snow = 0, sway = 0; };   // var: leaf colour A..B. snow: how much snow settles here
typedef std::vector<PV> Proto;
enum { TR_PINE, TR_BROAD, TR_BUSH, TR_N }; static const int TR_VAR = 2;   // two shapes of each kind; turning, stretching and tinting make them all look different
struct Flora { Proto tree[TR_N][TR_VAR]; std::vector<uint8_t> tex; std::vector<V3> rockP[4]; std::vector<int> rockI[2]; bool built = false; };
static Flora gFlora; static GLuint tFlora = 0; static int floraEpoch = -1;
static const int FA = 512;   // atlas: (0,0) leaf cluster, (1,0) pine bough, both 256 px. (0,1) bark 128 px wide. (1,1) six baked trees, 128 px cells: pine, pine / broad, broad; bushes in the bark column's right half
static PV pv(V3 p, V3 n, float u, float v, float shade, float var, float snow, float sway) { PV q; q.p = p; q.n = n.norm(); q.u = u; q.v = v; q.shade = shade; q.var = var; q.snow = snow; q.sway = sway; return q; }
// ---------- texture. R brightness, G bark (1) or leaf (0), B how thin (light shines through), A cut-out
static void leafAtlas(std::vector<uint8_t>& px) {
  px.assign((size_t)FA * FA * 4, 0); Rng R(5150);
  auto put = [&](int ox, int oy, int W, int H, float x, float y, float br, float bark, float thin) { int i = (int)std::floor(x), j = (int)std::floor(y); if (i < 2 || j < 2 || i >= W - 2 || j >= H - 2) return; uint8_t* o = &px[((size_t)(oy + j) * FA + ox + i) * 4]; o[0] = (uint8_t)(255 * clampf(br, 0, 1)); o[1] = (uint8_t)(255 * bark); o[2] = (uint8_t)(255 * thin); o[3] = 255; };
  auto line = [&](int ox, int oy, int S, float x0, float y0, float x1, float y1, float w0, float w1, float br, float bark) { float L = std::hypot(x1 - x0, y1 - y0); int n = (int)(L * 1.6f) + 2; for (int k = 0; k <= n; k++) { float t = k / (float)n, x = x0 + (x1 - x0) * t, y = y0 + (y1 - y0) * t, w = w0 + (w1 - w0) * t; for (float a = -w; a <= w; a += .5f) for (float b = -w; b <= w; b += .5f) if (a * a + b * b <= w * w + .1f) put(ox, oy, S, S, x + a, y + b, br * (1.f - .25f * (a + w) / (2 * w + .01f)), bark, bark > .5f ? 0.f : .7f); } };
  auto leaf = [&](int ox, int oy, float x, float y, float a, float len, float wid, float br) { const float c = std::cos(a), s = std::sin(a); for (float t = 0; t <= 1; t += .5f / len) { float hw = wid * std::sin(PI_ * std::pow(t, .8f)) + .3f; for (float q = -hw; q <= hw; q += .5f) { float fold = q < 0 ? .84f : 1.f, rib = std::fabs(q) < .6f ? 1.18f : 1.f; put(ox, oy, 256, 256, x + c * t * len - s * q, y + s * t * len + c * q, br * fold * rib * (.86f + .2f * t), 0, .9f); } } };
  // leaf cluster: small leaves in loose tufts round a few twigs, painted from the shaded inside outward
  { std::vector<V3> tuft; for (int k = 0; k < 17; k++) { float a = k * 2.39996f, r = 88 * std::sqrt((k + .3f) / 17.f) * (.85f + .3f * R()); tuft.push_back(V3(128 + std::cos(a) * r, 128 + std::sin(a) * r, 22 + R() * 15)); }
    for (int k = 0; k < 17; k += 2) line(0, 0, 256, 128, 128, tuft[k].x, tuft[k].y, 1.3f, .6f, .35f, 1);
    for (int layer = 0; layer < 4; layer++) for (size_t k = 0; k < tuft.size(); k++) { const V3& t = tuft[k]; const float tb = .82f + .36f * pfHash((int)k, 3, 9); int n = layer < 2 ? 26 : 19; for (int q = 0; q < n; q++) { float a = R() * 6.2832f, r = t.z * std::sqrt(R()) * (1.08f - .13f * layer), x = t.x + std::cos(a) * r - layer * 1.2f, y = t.y + std::sin(a) * r - layer * 1.6f; leaf(0, 0, x, y, a + (R() - .5f) * 2.2f, 6.5f + R() * 5.f, 2.0f + R() * 1.1f, (.34f + .19f * layer) * tb * (.72f + .56f * R())); } } }
  // pine bough: a stem (bottom to top of the picture) with separate side twigs covered in short needles
  auto twig = [&](float x0, float y0, float x1, float y1, float nl, float br) { line(256, 0, 256, x0, y0, x1, y1, 1.5f, .6f, .36f, 1); float L = std::hypot(x1 - x0, y1 - y0), a = std::atan2(y1 - y0, x1 - x0); int n = (int)(L * .62f); for (int k = 0; k < n; k++) for (int s = -1; s <= 1; s += 2) { float t = k / (float)n, nn = nl * (1.f - .35f * t) * (.65f + .6f * R()), aa = a + s * (.75f + R() * .45f), x = x0 + (x1 - x0) * t, y = y0 + (y1 - y0) * t; line(256, 0, 256, x, y, x + std::cos(aa) * nn, y + std::sin(aa) * nn, .5f, .2f, br * (.55f + .75f * R()), 0); } };
  for (int layer = 0; layer < 2; layer++) for (int k = 0; k < 11; k++) for (int s = -1; s <= 1; s += 2) { float t = (k + .5f * layer + R() * .5f) / 11.8f, y0 = 250 - 236 * t, L = (104 * std::pow(1.f - t, .62f) * std::min(1.f, .55f + 3.f * t) + 9) * (.62f + .52f * R()); float x1 = 128 + s * L, y1 = y0 - L * (.38f + .30f * R()); twig(128, y0, x1, y1, 8.5f, layer ? .95f : .52f); if (L > 40) { float q = .45f + .2f * R(); twig(128 + s * L * q, y0 + (y1 - y0) * q, 128 + s * L * (q + .34f), y0 + (y1 - y0) * q + 9 + 8 * R(), 7.f, layer ? .85f : .5f); } }
  twig(128, 252, 128, 6, 9, .95f);
  // bark: long plates split by dark furrows
  for (int y = 0; y < 256; y++) for (int x = 0; x < 128; x++) { float u = x / 128.f, v = y / 256.f, w = u + .05f * (pnoise(u * 4, v * 6, 4, 611) - .5f), f = pnoise(w * 14, v * 5, 14, 612), g = pnoise(w * 30, v * 12, 30, 613), fur = pfSmooth(.0f, .16f, std::fabs(f - .5f)); uint8_t* o = &px[((size_t)(256 + y) * FA + x) * 4]; o[0] = (uint8_t)(255 * clampf(.30f + .45f * fur * (.6f + .6f * g) + .1f * f, 0, 1)); o[1] = 255; o[2] = 0; o[3] = 255; }
}
static void ptri(Proto& o, const PV& a, const PV& b, const PV& c) { o.push_back(a); o.push_back(b); o.push_back(c); }
static void plimb(Proto& o, V3 A, V3 B, float rA, float rB, int seg, float shA, float shB, float swA, float swB) {   // tapered trunk or branch with bark
  V3 ax = (B - A).norm(), t = std::fabs(ax.y) < .9f ? V3(0, 1, 0) : V3(1, 0, 0), u = ax.cross(t).norm(), w = ax.cross(u).norm(); const float vl = std::min(.48f, (B - A).len() * 1.2f);
  auto P = [&](int s, int e) { float a = s * 6.2832f / seg; V3 d = u * std::cos(a) + w * std::sin(a); return pv(e ? B + d * rB : A + d * rA, d, .005f + .24f * s / seg, e ? .505f : .505f + vl, e ? shB : shA, 0, 0, e ? swB : swA); };
  for (int s = 0; s < seg; s++) { PV a = P(s, 0), b = P(s + 1, 0), c = P(s + 1, 1), d = P(s, 1); ptri(o, a, d, c); ptri(o, a, c, b); }
}
static void leafCard(Proto& o, V3 c, V3 nrm, float roll, float hs, V3 ctr, float yLo, float yHi, float var, float clumpY) {   // clumpY: height of the middle of its clump (each clump is dark underneath)
    // one quad of the leaf cluster; its shading normals follow the round crown, not the flat card
  V3 t = std::fabs(nrm.y) < .95f ? V3(0, 1, 0) : V3(1, 0, 0), u = nrm.cross(t).norm(), w = nrm.cross(u); V3 a = u * std::cos(roll) + w * std::sin(roll), b = w * std::cos(roll) - u * std::sin(roll);
  auto P = [&](float x, float y) { V3 p = c + (a * x + b * y) * hs, d = p - ctr; float h = clampf((p.y - yLo) / (yHi - yLo), 0, 1), out = clampf(d.len() / (.62f * (yHi - yLo)), 0, 1); V3 n = (d.norm() + V3(0, .28f, 0)).norm(); return pv(p, n, .25f + x * .246f, .25f + y * .246f, clampf((.40f + .42f * out * out + .34f * h) * clampf(.80f + (p.y - clumpY) / hs * .34f, .42f, 1.16f), .2f, 1.15f), var, clampf(n.y, 0, 1), .25f + .75f * h); };
  PV p0 = P(-1, -1), p1 = P(1, -1), p2 = P(1, 1), p3 = P(-1, 1); ptri(o, p0, p1, p2); ptri(o, p0, p2, p3);
}
static void buildBroad(Proto& o, uint32_t seed) {
  Rng R(seed); float lean = (R() - .5f) * .08f; V3 fork(lean, .36f + R() * .05f, 0), ctr(lean, .62f, 0);
  plimb(o, V3(0, -.05f, 0), V3(lean * .3f, .10f, 0), .046f, .031f, 7, .5f, .7f, 0, 0); plimb(o, V3(lean * .3f, .10f, 0), fork, .031f, .022f, 7, .7f, .6f, 0, .08f);
  const int n = 12; for (int i = 0; i < n; i++) {   // crown: clumps of boughs at the ends of the branches, with sky showing between them
    float a = i * 2.39996f + R() * .6f, h = i / (n - 1.f), rr = .30f * std::sqrt(std::max(.05f, 1.f - std::pow(std::fabs(h - .36f) / .68f, 2.f))) * (.72f + .45f * R()); V3 c(lean + std::cos(a) * rr, .40f + .47f * h, std::sin(a) * rr); if (i >= n - 1) c = V3(lean, .86f, 0); if (i == 5) c = V3(lean, .60f, 0);
    if (i < n - 1) plimb(o, fork + V3(0, .012f * i, 0), c, .011f, .003f, 3, .55f, .5f, .1f, .4f); const float cr = .125f + .05f * R(), var = R();
    for (int k = 0; k < 6; k++) { float y = 1.f - 2.f * (k + .5f) / 6, q = std::sqrt(1 - y * y), b = k * 2.39996f + R() * 2; V3 d(q * std::cos(b), y, q * std::sin(b)); leafCard(o, c + d * (cr * .5f), (d + V3(R() - .5f, R() - .5f, R() - .5f) * 1.1f).norm(), R() * 6.28f, cr * (.95f + .35f * R()), ctr, .28f, 1.f, clampf(var + (R() - .5f) * .5f, 0, 1), c.y); } }
}
static void buildBush(Proto& o, uint32_t seed) { Rng R(seed); V3 ctr(0, .15f, 0); for (int k = 0; k < 11; k++) { float a = k * 2.39996f, r = .36f * std::sqrt(k / 11.f); V3 c(std::cos(a) * r, .30f + .26f * R() * (1 - r), std::sin(a) * r); leafCard(o, c, V3(std::cos(a) * .7f, .4f + R(), std::sin(a) * .7f).norm(), R() * 6.28f, .30f + .1f * R(), ctr, 0.f, .8f, R(), .3f); } }
static void buildPine(Proto& o, uint32_t seed) {   // spruce: skirts of drooping boughs, wide and dark below, short and light toward the tip
  Rng R(seed); plimb(o, V3(0, -.04f, 0), V3(0, .30f, 0), .019f, .015f, 6, .5f, .5f, 0, .02f); plimb(o, V3(0, .30f, 0), V3(0, .97f, 0), .015f, .002f, 5, .45f, .8f, .02f, .8f);
  const int N = 15; for (int i = 0; i < N; i++) { float t = i / (N - 1.f), y = .15f + .82f * std::pow(t, .95f), L = (.225f * std::pow(1.f - t, .85f) + .030f) * (.86f + .28f * R()); int nb = t > .75f ? 4 : 6; float r0 = i * 1.13f + R();
    for (int k = 0; k < nb; k++) { float a = r0 + k * 6.2832f / nb + (R() - .5f) * .5f, l = L * (.72f + .5f * R()), dr = .74f - .30f * t + .2f * (R() - .5f); V3 out(std::cos(a), 0, std::sin(a)), side(-out.z, 0, out.x), A(0, y + .012f, 0), M = A + out * (l * .55f) + V3(0, -dr * l * .42f, 0), E = A + out * l + V3(0, -dr * l * .92f, 0); const float w = l * (.52f + .1f * R()), var = R(), dep = .46f + .46f * t, rl = (R() - .5f) * .5f;
      auto P = [&](V3 c, float s, float v) { V3 p = c + side * (s * w) + V3(0, (s * rl - .22f * std::fabs(s)) * w, 0); float ex = clampf(std::hypot(p.x, p.z) / (L + .02f), 0, 1); return pv(p, V3(p.x, .10f + .05f * t, p.z).norm() + V3(0, .25f, 0), .75f + s * .245f, .005f + .49f * v, dep * (.42f + .66f * ex), var, .30f + .70f * ex, .1f + .9f * t); };
      PV a0 = P(A, -1, 1), a1 = P(A, 1, 1), m0 = P(M, -1, .45f), m1 = P(M, 1, .45f), e0 = P(E, -1, 0), e1 = P(E, 1, 0); ptri(o, a0, a1, m1); ptri(o, a0, m1, m0); ptri(o, m0, m1, e1); ptri(o, m0, e1, e0); } }
}
// ---------- far trees: the model drawn from the side into the atlas (a tiny software rasteriser, 2x2 samples)
static const float IMP_W[TR_N] = {.31f, .56f, .72f}, IMP_H[TR_N] = {1.02f, 1.12f, .95f};   // half width, height covered by the picture
static void impCell(int kind, int var, int& cx, int& cy) { if (kind == TR_BUSH) { cx = 128; cy = 256 + var * 128; } else { cx = 256 + var * 128; cy = 256 + kind * 128; } }
static void bakeImp(std::vector<uint8_t>& px, const Proto& pr, int kind, int var) {
  const int C = 128, S = C * 2; std::vector<float> zb(S * S, -1e9f), out(S * S * 4, 0.f); int cx, cy; impCell(kind, var, cx, cy);
  for (size_t i = 0; i + 2 < pr.size(); i += 3) { const PV *q = &pr[i]; float X[3], Y[3]; for (int k = 0; k < 3; k++) { X[k] = (q[k].p.x / IMP_W[kind] * .5f + .5f) * S; Y[k] = (1.f - (q[k].p.y + .03f) / IMP_H[kind]) * S; }
    float den = (Y[1] - Y[2]) * (X[0] - X[2]) + (X[2] - X[1]) * (Y[0] - Y[2]); if (std::fabs(den) < 1e-5f) continue; int x0 = std::max(2, (int)std::min(X[0], std::min(X[1], X[2]))), x1 = std::min(S - 3, (int)std::max(X[0], std::max(X[1], X[2])) + 1), y0 = std::max(2, (int)std::min(Y[0], std::min(Y[1], Y[2]))), y1 = std::min(S - 3, (int)std::max(Y[0], std::max(Y[1], Y[2])) + 1);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { float fx = x + .5f, fy = y + .5f, a = ((Y[1] - Y[2]) * (fx - X[2]) + (X[2] - X[1]) * (fy - Y[2])) / den, b = ((Y[2] - Y[0]) * (fx - X[2]) + (X[0] - X[2]) * (fy - Y[2])) / den, c = 1 - a - b; if (a < 0 || b < 0 || c < 0) continue;
      float z = a * q[0].p.z + b * q[1].p.z + c * q[2].p.z; if (z <= zb[y * S + x]) continue; int u = std::min(FA - 1, (int)((a * q[0].u + b * q[1].u + c * q[2].u) * FA)), v = std::min(FA - 1, (int)((a * q[0].v + b * q[1].v + c * q[2].v) * FA)); const uint8_t* t = &px[((size_t)v * FA + u) * 4]; if (t[3] < 128) continue;
      zb[y * S + x] = z; float* o = &out[(y * S + x) * 4]; o[0] = t[0] * (a * q[0].shade + b * q[1].shade + c * q[2].shade); o[1] = t[1]; o[2] = t[2]; o[3] = 1; } }
  for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) { float s[4] = {0, 0, 0, 0}; for (int k = 0; k < 4; k++) { const float* o = &out[((y * 2 + (k >> 1)) * S + x * 2 + (k & 1)) * 4]; if (o[3] > 0) { s[0] += o[0]; s[1] += o[1]; s[2] += o[2]; s[3] += 1; } } uint8_t* o = &px[((size_t)(cy + y) * FA + cx + x) * 4]; for (int k = 0; k < 3; k++) o[k] = s[3] > 0 ? (uint8_t)std::min(255.f, s[k] / s[3]) : 0; o[3] = (uint8_t)(255 * s[3] / 4); }
}
// ---------- boulders: a sphere cut by random flat planes (split faces), roughened, then weathered round at the edges
static void buildRocks() {
  for (int lod = 0; lod < 2; lod++) { const float g = 1.618034f; std::vector<V3> P = {V3(-1, g, 0), V3(1, g, 0), V3(-1, -g, 0), V3(1, -g, 0), V3(0, -1, g), V3(0, 1, g), V3(0, -1, -g), V3(0, 1, -g), V3(g, 0, -1), V3(g, 0, 1), V3(-g, 0, -1), V3(-g, 0, 1)}; for (V3& p : P) p = p.norm();
    std::vector<int> I = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (int s = 0; s < (lod ? 2 : 1); s++) { std::vector<int> J; std::vector<std::pair<uint32_t, int>> mid; auto M = [&](int a, int b) { uint32_t k = (uint32_t)std::min(a, b) << 16 | (uint32_t)std::max(a, b); for (auto& m : mid) if (m.first == k) return m.second; P.push_back((P[a] + P[b]).norm()); mid.push_back({k, (int)P.size() - 1}); return (int)P.size() - 1; };
      for (size_t t = 0; t < I.size(); t += 3) { int a = I[t], b = I[t + 1], c = I[t + 2], ab = M(a, b), bc = M(b, c), ca = M(c, a); for (int q : {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca}) J.push_back(q); } I = J; }
    gFlora.rockI[lod] = I; for (int v = 0; v < 2; v++) { Rng R(700 + v * 31); std::vector<V3> pl; std::vector<float> pd; for (int k = 0; k < 9; k++) { pl.push_back(V3(R() * 2 - 1, (R() * 2 - 1) * .8f, R() * 2 - 1).norm()); pd.push_back(.58f + R() * .3f); }
      std::vector<V3>& O = gFlora.rockP[lod * 2 + v]; for (V3 d : P) { float r = 1; for (size_t k = 0; k < pl.size(); k++) { float c = d.dot(pl[k]); if (c > .05f) r = std::min(r, pd[k] / c); } r = r * .9f + .1f; r *= 1 + .16f * (tfbm(d.x * 2.6f + 9 + v * 7, d.y * 2.6f + d.z * 1.7f + 4, 3, 77) - .5f) + .10f * (tfbm(d.x * 7 + d.y * 3 + 2, d.z * 7 - d.y * 4 + v, 2, 78) - .5f); O.push_back(V3(d.x * r * .5f, d.y * r * .40f + .24f, d.z * r * .5f)); } } }
}
static void floraBuild() {
  if (!gFlora.built) { gFlora.built = true; leafAtlas(gFlora.tex); for (int v = 0; v < TR_VAR; v++) { buildPine(gFlora.tree[TR_PINE][v], 101 + v * 37); buildBroad(gFlora.tree[TR_BROAD][v], 211 + v * 53); buildBush(gFlora.tree[TR_BUSH][v], 307 + v * 19); } for (int k = 0; k < TR_N; k++) for (int v = 0; v < TR_VAR; v++) bakeImp(gFlora.tex, gFlora.tree[k][v], k, v); buildRocks(); }
  if (tFlora && floraEpoch == glEpoch) return; floraEpoch = glEpoch;
  // mip chain by hand: each level keeps the same share of leaf pixels above the cut-out threshold, so forests do not thin out in the distance; colour is spread under the transparent parts
  glGenTextures(1, &tFlora); glBindTexture(GL_TEXTURE_2D, tFlora); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); std::vector<float> cur(gFlora.tex.begin(), gFlora.tex.end()); int S = FA; float cov0 = 0;
  for (int lv = 0;; lv++) { std::vector<uint8_t> o((size_t)S * S * 4); const int Tn = std::max(1, S / 4); (void)Tn; float want = 0, k = 1; { int n = 0; for (int i = 0; i < S * S; i++) n += cur[i * 4 + 3] >= 128; want = n / (float)(S * S); if (!lv) cov0 = want; else { float lo = .5f, hi = 6; for (int it = 0; it < 12; it++) { k = (lo + hi) * .5f; n = 0; for (int i = 0; i < S * S; i++) n += cur[i * 4 + 3] * k >= 128; (n / (float)(S * S) < cov0 ? lo : hi) = k; } } }
    for (int i = 0; i < S * S; i++) { for (int q = 0; q < 3; q++) o[i * 4 + q] = (uint8_t)cur[i * 4 + q]; o[i * 4 + 3] = (uint8_t)std::min(255.f, cur[i * 4 + 3] * k); }
    glTexImage2D(GL_TEXTURE_2D, lv, GL_RGBA, S, S, 0, GL_RGBA, GL_UNSIGNED_BYTE, o.data()); if (S == 1) break; const int H = S / 2; std::vector<float> nx((size_t)H * H * 4);
    for (int y = 0; y < H; y++) for (int x = 0; x < H; x++) { float a = 0, c[3] = {0, 0, 0}, c2[3] = {0, 0, 0}; for (int q = 0; q < 4; q++) { const float* p = &cur[((size_t)(y * 2 + (q >> 1)) * S + x * 2 + (q & 1)) * 4]; a += p[3]; for (int e = 0; e < 3; e++) { c[e] += p[e] * p[3]; c2[e] += p[e]; } } float* d = &nx[((size_t)y * H + x) * 4]; for (int e = 0; e < 3; e++) d[e] = a > 1 ? c[e] / a : c2[e] * .25f; d[3] = a * .25f; }
    cur.swap(nx); S = H; }
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
// ---------- forests: trees are kept as a list per 110 m cell. The far mesh always exists; the detailed one is made when you come near and dropped when you leave.
struct TInst { V3 pos; float yaw, w, h, tint; uint8_t kind, var; V3 leafA, leafB; float snow; };
struct TreeCell { V3 c; float r = 0; std::vector<TInst> t; Mesh far, near; bool vis = true; float fx = 0, fz = 0, nx = 0, nz = 0, born = -1e9f, snow = 0; V3 trunk; };   // open world: how far the origin moved since the far / near mesh was made; when it appeared; its own snow and bark
static const float TCELL = 110.f; static bool treesFresh = true;   // treesFresh: a new world was just built, make all the detailed trees around you at once
static void treeVert(std::vector<Vert>& o, const TInst& T, V3 lp, V3 n, float u, float v, V3 col, float sway, float cs, float sn) {
  V3 N(n.x * cs + n.z * sn, n.y, -n.x * sn + n.z * cs); auto b = [](float f) { return (uint8_t)(clampf(f, 0.f, 1.f) * 255.f); }; const float x = lp.x * T.w, z = lp.z * T.w; o.push_back({T.pos.x + x * cs + z * sn, T.pos.y + lp.y * T.h, T.pos.z - x * sn + z * cs, N.x, N.y, N.z, u, v, b(col.x), b(col.y), b(col.z), b(sway * .6f)});
}
static void stampTree(std::vector<Vert>& o, const TInst& T) {
  const float cs = std::cos(T.yaw), sn = std::sin(T.yaw); for (const PV& q : gFlora.tree[T.kind][T.var]) { V3 c = tmixv(T.leafA, T.leafB, q.var) * (q.shade * T.tint); treeVert(o, T, q.p, q.n, q.u, q.v, c, q.sway, cs, sn); }
}
static void stampFar(std::vector<Vert>& o, const TInst& T) {
  int cx, cy; impCell(T.kind, T.var, cx, cy); const float W = IMP_W[T.kind], H = IMP_H[T.kind], e = 1.5f / FA, u0 = cx / (float)FA + e, u1 = (cx + 128) / (float)FA - e, v0 = cy / (float)FA + e, v1 = (cy + 128) / (float)FA - e; V3 c = tmixv(T.leafA, T.leafB, .5f) * T.tint, top = c * 1.12f;
  // one picture that the vertex shader turns toward the viewer: normal = (signed half width, -2 as the marker, height)
  auto V = [&](float x, float y) { treeVert(o, T, V3(0, 0, 0), V3(0, 1, 0), x < 0 ? u0 : u1, y > 0 ? v0 : v1, y > 0 ? top : c * .74f, y * .5f, 1, 0); Vert& q = o.back(); q.y -= .03f * T.h; q.nx = x * W * T.w; q.ny = -2.f; q.nz = y * H * T.h; }; V(-1, 0); V(1, 0); V(1, 1); V(-1, 0); V(1, 1); V(-1, 1);
}
static void treesToCells(const std::vector<TInst>& all, std::vector<TreeCell>& out) {
  floraBuild(); std::vector<std::pair<int64_t, int>> key; for (size_t i = 0; i < all.size(); i++) { int64_t a = (int64_t)std::floor(all[i].pos.x / TCELL) + 4096, b = (int64_t)std::floor(all[i].pos.z / TCELL) + 4096; key.push_back({a << 20 | b, (int)i}); } std::sort(key.begin(), key.end());
  for (size_t s = 0; s < key.size();) { size_t e = s; TreeCell C; V3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f); std::vector<Vert> v; while (e < key.size() && key[e].first == key[s].first) { const TInst& T = all[key[e].second]; C.t.push_back(T); stampFar(v, T); float w = T.w * .5f; lo = V3(std::min(lo.x, T.pos.x - w), std::min(lo.y, T.pos.y), std::min(lo.z, T.pos.z - w)); hi = V3(std::max(hi.x, T.pos.x + w), std::max(hi.y, T.pos.y + T.h), std::max(hi.z, T.pos.z + w)); e++; }
    C.c = (lo + hi) * .5f; C.r = (hi - lo).len() * .5f; C.far = makeMesh(v); out.push_back(std::move(C)); s = e; }
}
// ---------- boulder into the rock batch: colour = what grows or lies on it, alpha = how bare the stone is there (the ground shader paints the rest)
struct Stone : V3 { float ex = 1, ez = 1, top = 1, cs = 1, sn = 0; };   // a boulder on the ground: x, z where, y its size; ex, ez: its real half widths, turned by cs, sn; top: height of its highest point
static thread_local Stone rockLast;   // the one stampRock made last
static void stampRock(std::vector<Vert>& o, int var, int lod, V3 pos, float yaw, V3 scl, V3 cover, float coverK) {
  const std::vector<V3>& P = gFlora.rockP[lod * 2 + var]; const std::vector<int>& I = gFlora.rockI[lod]; const float cs = std::cos(yaw), sn = std::sin(yaw), k = 1.f / WK; std::vector<V3> W(P.size()), N(P.size());
  { Stone& L = rockLast; L.x = pos.x; L.z = pos.z; L.cs = cs; L.sn = sn; L.ex = L.ez = 0; L.top = -1e9f; for (const V3& q : P) { L.ex = std::max(L.ex, std::fabs(q.x) * scl.x); L.ez = std::max(L.ez, std::fabs(q.z) * scl.z); L.top = std::max(L.top, pos.y + q.y * scl.y); } L.ex *= .94f; L.ez *= .94f; }
  for (size_t i = 0; i < P.size(); i++) { float x = P[i].x * scl.x, z = P[i].z * scl.z; W[i] = V3(pos.x + x * cs + z * sn, pos.y + P[i].y * scl.y, pos.z - x * sn + z * cs); }
  for (size_t t = 0; t < I.size(); t += 3) { V3 f = (W[I[t + 1]] - W[I[t]]).cross(W[I[t + 2]] - W[I[t]]); for (int q = 0; q < 3; q++) N[I[t + q]] += f; } auto b = [](float f) { return (uint8_t)(clampf(f, 0.f, 1.f) * 255.f); };
  for (size_t t = 0; t < I.size(); t += 3) { V3 f = (W[I[t + 1]] - W[I[t]]).cross(W[I[t + 2]] - W[I[t]]).norm(); for (int q = 0; q < 3; q++) { int i = I[t + q]; V3 n = (N[i].norm() * .7f + f * .3f).norm(); float cv = coverK * tsm(.55f, .92f, n.y); o.push_back({W[i].x * k, W[i].y * k, W[i].z * k, n.x, n.y, n.z, 0, 0, b(cover.x), b(cover.y), b(cover.z), b(1.f - cv)}); } }
}
