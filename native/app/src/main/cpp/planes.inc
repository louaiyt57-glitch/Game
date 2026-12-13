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

static void buildPlaneMesh(int af, const Look& L, std::vector<Vert>& va, std::vector<Vert>& vr) {
  const Rocket& R = L.R; const float g = R.girth; const AfDef& D = AFD[af];
  const uint32_t B = R.body, A = R.acc, DK = 0x1b1f25, MD = 0x39404a, WH = 0xe6eaee, GL = L.glass, GLOW = plShade(L.flame, 1.15f);
  const uint32_t PL = plShade(B, .78f), PD = plShade(B, .5f), LT = plShade(B, 1.2f);
  shipEng.clear();
  const bool own = L.wing == 0; const int wsel = own ? D.wing : L.wing; const float (*Q)[2] = WSH[wsel];
  mntX = D.mx; mntY = D.my; mntZ = D.mz;
  if (!own) { mntX = std::min(D.mx, Q[1][0] - .6f); float t = clampf((mntX - Q[0][0]) / (Q[1][0] - Q[0][0]), 0, 1); mntY = (Q[0][1] + (Q[1][1] - Q[0][1]) * t + Q[3][1] + (Q[2][1] - Q[3][1]) * t) * .5f; mntZ = -.38f; }
  Poly fp; float fex = 1, fez = 1, fzc = 0;
  auto topAt = [&](float y) { return fzc * g + plProfR(fp, y) * fez * g; };
  auto plate = [&](std::vector<Vert>& o, float y0, float y1, float hwid, float h, uint32_t c) { float a = topAt(y0), b = topAt(y1); plBox(o, -hwid, y0, std::min(a, b) - .08f, hwid, y1, std::max(a, b) + h, c); };
  auto fin = [&](const Poly& P, float x, float z, float ang, float th, uint32_t c, std::vector<Vert>& o) {   // a pair of (canted) vertical fins; P is in (y,z)
    for (int sd = -1; sd <= 1; sd += 2) { size_t s0 = o.size(); emitSlab(o, P, -th, th, 1, c, 0); plXform(o, s0, mul(mTrans(x * sd, 0, z), mRotY(ang * sd))); } };
  auto nacelle = [&](float x, float z, float yF, float yB, float r, uint32_t bc, uint32_t ac, int seg) {   // engine pod with intake, bands, nozzle bell and glowing exhaust
    float h = yF - yB, ym = (yF + yB) / 2;
    emitCyl(va, r * .84f, r, h, seg, bc, true, mTrans(x, ym, z));
    emitCyl(va, r * 1.07f, r * 1.07f, .3f, seg, DK, true, mTrans(x, yF - .12f, z));
    emitCyl(vr, r * 1.04f, r * 1.04f, .14f, seg, ac, true, mTrans(x, ym + h * .22f, z)); emitCyl(vr, r * .92f, r * .92f, .1f, seg, ac, true, mTrans(x, yB + .45f, z));
    emitCyl(va, r * 1.02f, r * 1.02f, .05f, seg, DK, true, mTrans(x, ym - h * .12f, z));
    plBox(va, x - r * .95f, yF + .02f, z - .025f, x + r * .95f, yF + .055f, z + .025f, MD); plBox(va, x - .025f, yF + .02f, z - r * .95f, x + .025f, yF + .055f, z + r * .95f, MD); emitCyl(va, r * .22f, r * .22f, .1f, 8, MD, true, mTrans(x, yF + .045f, z));   // turbine fan
    plEll(va, Poly{{r * .7f, 0}, {r * .84f, -.2f}, {r * .95f, -.46f}}, seg, DK, 1, 1, x, yB, z);
    emitCyl(vr, r * .66f, r * .66f, .06f, seg, GLOW, true, mTrans(x, yB - .46f, z));
    shipEng.push_back({x, yB - .48f, z, r});
  };
  auto bell = [&](float x, float z, float yB, float r, int seg) {   // bare nozzle at the end of the fuselage
    plEll(va, Poly{{r * .7f, 0}, {r * .84f, -.2f}, {r * .95f, -.46f}}, seg, DK, 1, 1, x, yB, z);
    emitCyl(vr, r * .66f, r * .66f, .06f, seg, GLOW, true, mTrans(x, yB - .46f, z));
    emitCyl(vr, r * 1.0f, r * 1.0f, .1f, seg, A, true, mTrans(x, yB + .06f, z));
    shipEng.push_back({x, yB - .48f, z, r});
  };
  auto canopy = [&](float y0, float len, float rad, float ex, float ez, float zc, int ribs) {
    Poly cp = {{0, y0}, {rad * .5f, y0 + len * .1f}, {rad * .9f, y0 + len * .32f}, {rad, y0 + len * .55f}, {rad * .8f, y0 + len * .78f}, {rad * .42f, y0 + len * .92f}, {0, y0 + len}};
    plEll(va, cp, 14, GL, ex * g, ez * g, 0, 0, zc * g);
    for (int k = 1; k <= ribs; k++) { float y = y0 + len * (.18f + .66f * k / (ribs + 1)); plBand(va, cp, 14, DK, ex * g, ez * g, zc * g, y - .035f, y + .035f, 1.04f); }
    { float gy = y0 + len * .42f, gz = zc * g + plProfR(cp, gy) * ez * g * .9f; plBox(vr, -rad * ex * g * .5f, gy, gz - .03f, -rad * ex * g * .28f, gy + len * .22f, gz + .03f, 0x9fd0ff); plBox(vr, -rad * ex * g * .56f, gy + len * .27f, gz - .1f, -rad * ex * g * .5f, gy + len * .33f, gz - .05f, 0xcfe6ff); }   // glass glint
    plBand(va, cp, 14, DK, ex * g, ez * g, zc * g, y0 + len * .02f, y0 + len * .1f, 1.04f); plBand(va, cp, 14, DK, ex * g, ez * g, zc * g, y0 + len * .86f, y0 + len * .93f, 1.04f);
    for (int k = 0; k < 7; k++) { float y = y0 + len * (.12f + .1f * k); float zt = zc * g + plProfR(cp, y) * ez * g; plBox(va, -.025f, y - .1f, zt - .02f, .025f, y + .1f, zt + .035f, DK); }   // frame spine
  };
  auto wing = [&](const float (*q)[2], float f, uint32_t mc, uint32_t ac, float orb, float tipAt, int lines, const M4* xf) {
    size_t sa = va.size(), sr = vr.size();
    auto F = [&](float t) { return std::make_pair((q[0][0] + (q[1][0] - q[0][0]) * t) * f, q[0][1] + (q[1][1] - q[0][1]) * t); };   // leading edge
    auto K = [&](float t) { return std::make_pair((q[3][0] + (q[2][0] - q[3][0]) * t) * f, q[3][1] + (q[2][1] - q[3][1]) * t); };   // trailing edge
    auto Lp = [](std::pair<float, float> a, std::pair<float, float> b, float t) { return std::make_pair(a.first + (b.first - a.first) * t, a.second + (b.second - a.second) * t); };
    emitSlab(va, Poly{F(0), F(1), K(1), K(0)}, -.07f, .07f, 0, mc, 0);
    emitSlab(va, Poly{K(0), K(1), Lp(K(1), F(1), .3f), Lp(K(0), F(0), .3f)}, -.08f, .08f, 0, plShade(mc, .55f), 0);            // dark flaps
    emitSlab(va, Poly{F(0), F(1), Lp(F(1), K(1), .12f), Lp(F(0), K(0), .12f)}, -.08f, .08f, 0, plShade(mc, 1.25f), 0);          // light leading edge
    if (tipAt < 1) emitSlab(vr, Poly{F(tipAt), F(1), K(1), K(tipAt)}, -.1f, .1f, 0, ac, 0);                                     // accent tip
    for (int k = 1; k <= lines; k++) {
      float t = .12f + .76f * k / (lines + 1); auto a = F(t), b = K(t);
      emitSlab(va, Poly{a, {a.first + .05f * f, a.second}, {b.first + .05f * f, b.second}, b}, -.078f, .078f, 0, plShade(mc, .45f), 0);   // panel line
      for (int r = 0; r < 4; r++) { auto p = Lp(a, b, .16f + .23f * r); plBox(va, p.first - .035f, p.second - .035f, .07f, p.first + .035f, p.second + .035f, .1f, plShade(mc, .4f)); plBox(va, p.first - .035f, p.second - .035f, -.1f, p.first + .035f, p.second + .035f, -.07f, plShade(mc, .4f)); }
    }
    { auto a = F(.24f), b = K(.24f), c = F(.64f), d = K(.64f); emitSlab(vr, Poly{Lp(a, b, .2f), Lp(c, d, .2f), Lp(d, c, .2f), Lp(b, a, .2f)}, -.082f, .082f, 0, ac, 0); }   // accent inlay
    if (orb > 0) { auto a = F(.5f), b = K(.5f); M4 mo = mul(mTrans(a.first, (a.second + b.second) * .5f, 0), mRotX(PI_ / 2));
      emitCyl(vr, .3f * orb, .3f * orb, .2f, 16, ac, true, mo); emitCyl(va, .2f * orb, .2f * orb, .24f, 16, DK, true, mo); emitCyl(vr, .11f * orb, .11f * orb, .27f, 12, GLOW, true, mo); }
    { auto p = F(1); plBox(vr, p.first - .07f, p.second - .09f, -.1f, p.first + .07f, p.second + .05f, .1f, GLOW); }                // wingtip light
    if (xf) { plXform(va, sa, *xf); plXform(vr, sr, *xf); }
  };

  switch (af) {
  case 0: {   // FALCON: slim needle-nosed delta interceptor. Long pointed nose, big oval canopy, canted tail fins, three engines.
    fp = {{0, -4.1f}, {.3f, -4.1f}, {.5f, -3.4f}, {.64f, -2.2f}, {.72f, -.4f}, {.7f, 1.2f}, {.6f, 2.8f}, {.44f, 4.3f}, {.24f, 5.5f}, {0, 6.3f}}; fex = 1; fez = .84f;
    plEll(va, fp, 16, B, fex * g, fez * g, 0, 0, 0);
    plBand(vr, fp, 16, A, fex * g, fez * g, 0, 4.0f, 6.3f, 1.02f); plBand(vr, fp, 16, A, fex * g, fez * g, 0, 2.9f, 3.2f, 1.025f); plBand(vr, fp, 16, A, fex * g, fez * g, 0, 3.45f, 3.55f, 1.025f);
    plBand(va, fp, 16, DK, fex * g, fez * g, 0, -2.6f, -2.5f, 1.02f); plBand(va, fp, 16, DK, fex * g, fez * g, 0, -1.1f, -1.0f, 1.02f); plBand(va, fp, 16, DK, fex * g, fez * g, 0, .3f, .4f, 1.02f);
    canopy(.9f, 3.1f, .42f, 1.f, .95f, .44f, 3);
    plate(va, -3.3f, -1.2f, .2f, .05f, PL); plate(va, -1.1f, .2f, .3f, .04f, LT);
    for (int k = 0; k < 4; k++) { float y = -.15f - .17f * k; plBox(va, -.25f, y, topAt(y) - .02f, .25f, y + .07f, topAt(y) + .03f, DK); }
    for (int sd = -1; sd <= 1; sd += 2) {
      plBox(va, .6f * sd, .4f, -.22f, .92f * sd, 1.5f, .2f, DK);                                                       // side intakes
      plBox(vr, .58f * sd, .35f, -.24f, .94f * sd, .5f, .22f, A);
      for (int k = 0; k < 3; k++) plBox(va, .66f * sd, -1.9f + k * .3f, .02f, .74f * sd, -1.8f + k * .3f, .16f, DK);   // flank vents
      wing(Q, (float)sd, B, A, own ? 0.f : 0.f, .78f, 3, nullptr);
      if (own) { emitSlab(va, Poly{{.5f * sd, 3.7f}, {1.7f * sd, 2.05f}, {.55f * sd, 2.3f}}, -.05f, .05f, 0, B, 0); emitSlab(vr, Poly{{.5f * sd, 3.7f}, {1.7f * sd, 2.05f}, {1.4f * sd, 2.15f}, {.52f * sd, 3.3f}}, -.055f, .055f, 0, A, 0); }   // leading-edge root extensions
      emitSlab(va, Poly{{.5f * sd, -3.0f}, {2.3f * sd, -3.95f}, {2.3f * sd, -4.45f}, {.5f * sd, -4.1f}}, -.05f, .05f, 0, B, 0);        // tailplanes
      emitSlab(vr, Poly{{1.7f * sd, -3.6f}, {2.3f * sd, -3.95f}, {2.3f * sd, -4.45f}, {1.7f * sd, -4.3f}}, -.06f, .06f, 0, A, 0);
      nacelle(1.0f * sd, -.28f, -.15f, -3.5f, .36f, B, A, 12);
    }
    fin(Poly{{-3.9f, 0}, {-2.0f, 0}, {-2.7f, 1.8f}, {-3.8f, 1.8f}}, .62f, .3f, .36f, .075f, B, va);
    fin(Poly{{-3.83f, 1.15f}, {-2.47f, 1.15f}, {-2.7f, 1.8f}, {-3.8f, 1.8f}}, .62f, .3f, .36f, .09f, A, vr);
    fin(Poly{{-3.5f, .5f}, {-2.9f, .5f}, {-3.0f, .72f}, {-3.5f, .72f}}, .62f, .3f, .36f, .095f, DK, va);
    bell(0, 0, -4.1f, .46f, 14);
    break; }
  case 1: {   // CRIMSON: short armoured gunship. Wide body, two big armoured wing-booms with intakes and guns, tall outer fins.
    fp = {{0, -3.6f}, {.5f, -3.6f}, {.8f, -2.8f}, {.98f, -1.2f}, {1.0f, .6f}, {.9f, 2.2f}, {.62f, 3.6f}, {.3f, 4.4f}, {0, 4.7f}}; fex = 1.12f; fez = .9f;
    plEll(va, fp, 16, B, fex * g, fez * g, 0, 0, 0);
    plBand(vr, fp, 16, A, fex * g, fez * g, 0, 3.4f, 4.7f, 1.02f); plBand(va, fp, 16, WH, fex * g, fez * g, 0, 2.8f, 3.0f, 1.02f); plBand(va, fp, 16, DK, fex * g, fez * g, 0, -2.2f, -2.1f, 1.02f); plBand(va, fp, 16, DK, fex * g, fez * g, 0, -.9f, -.8f, 1.02f);
    canopy(.7f, 2.9f, .52f, 1.1f, .9f, .62f, 4);
    plate(va, -3.0f, .1f, .2f, .09f, WH); plate(va, -3.1f, -1.4f, .5f, .04f, PL);
    for (int k = 0; k < 3; k++) { float y = -.05f - .2f * k; plBox(va, -.45f, y, topAt(y) - .02f, .45f, y + .09f, topAt(y) + .03f, DK); }
    for (int sd = -1; sd <= 1; sd += 2) {
      float x = 2.0f * sd, f = (float)sd;
      plBox(va, x - .55f, -3.3f, -.5f, x + .55f, 2.5f, .5f, B);                                                             // armoured boom
      plBox(va, x - .45f, -3.0f, .5f, x + .45f, 2.2f, .68f, PL); plBox(va, x - .12f, -2.8f, .68f, x + .12f, 2.0f, .72f, WH);
      emitSlab(va, Poly{{x - .55f, 2.5f}, {x + .55f, 2.5f}, {x + .3f, 3.85f}, {x - .3f, 3.85f}}, -.42f, .36f, 0, B, 0);
      plBox(va, x - .3f, 3.7f, -.28f, x + .3f, 3.9f, .22f, DK); plBox(vr, x - .56f, 2.4f, -.52f, x + .56f, 2.55f, .52f, A);
      plBox(va, x + .55f * f, -2.7f, -.12f, x + .58f * f, 1.9f, .28f, WH);
      for (int c = -1; c <= 1; c += 2) { plBox(va, x + c * .42f - .13f, -2.3f, .68f, x + c * .42f + .13f, -.6f, .71f, DK); emitCyl(va, .075f, .075f, 1.7f, 8, DK, true, mTrans(x + c * .24f, 4.55f, -.08f)); emitCyl(va, .11f, .11f, .24f, 8, MD, true, mTrans(x + c * .24f, 5.3f, -.08f)); }
      plBox(vr, x - .56f, -1.0f, -.52f, x + .56f, -.85f, .52f, A); plBox(vr, x - .56f, 1.2f, -.52f, x + .56f, 1.35f, .52f, A);
      for (int r = 0; r < 4; r++) for (int c = 0; c < 2; c++) plBox(va, x - .4f + c * .8f, -2.6f + r * .65f, .68f, x - .34f + c * .8f, -2.54f + r * .65f, .72f, DK);   // rivets
      plBox(va, f * .9f, -2.8f, -.25f, f * 1.5f, .4f, .2f, PL);                                                              // root bridge between hull and boom
      plBox(vr, f * .9f, -1.8f, -.26f, f * 1.5f, -1.65f, .21f, A);
      plEll(va, Poly{{.4f, 0}, {.48f, -.2f}, {.54f, -.5f}}, 12, DK, 1, 1, x, -3.3f, 0);
      emitCyl(vr, .36f, .36f, .06f, 12, GLOW, true, mTrans(x, -3.8f, 0)); emitCyl(vr, .56f, .56f, .1f, 12, A, true, mTrans(x, -3.2f, 0)); shipEng.push_back({x, -3.82f, 0, .54f});
      wing(Q, f, B, A, 0, .6f, 2, nullptr);                                                                                  // short stub wing
      if (own) { emitSlab(va, Poly{{-.3f, .1f}, {-2.5f, .1f}, {-2.85f, 2.7f}, {-1.45f, 2.7f}}, -.09f, .09f, 1, B, 3.62f * f);   // tall outer fin
        emitSlab(va, Poly{{-1.12f, 1.0f}, {-2.62f, 1.0f}, {-2.78f, 1.6f}, {-1.24f, 1.6f}}, -.1f, .1f, 1, WH, 3.62f * f); emitSlab(vr, Poly{{-1.4f, 2.1f}, {-2.8f, 2.1f}, {-2.85f, 2.7f}, {-1.45f, 2.7f}}, -.1f, .1f, 1, A, 3.62f * f); }
    }
    fin(Poly{{-3.4f, .55f}, {-1.4f, .85f}, {-2.0f, 2.1f}, {-3.3f, 2.1f}}, .5f, 0, .12f, .07f, PL, va);
    bell(0, 0, -3.6f, .6f, 16);
    break; }
  case 2: {   // VIPER: needle-thin faceted stealth striker. Forward-raked claw wings, big canards, V-tail, twin engines + centre.
    fp = {{0, -3.8f}, {.28f, -3.8f}, {.42f, -2.8f}, {.55f, -1.2f}, {.58f, .6f}, {.5f, 2.4f}, {.34f, 4.0f}, {.16f, 5.4f}, {0, 6.6f}}; fex = .95f; fez = .66f;
    plEll(va, fp, 6, B, fex * g, fez * g, 0, 0, 0);
    plBand(vr, fp, 6, A, fex * g, fez * g, 0, 4.4f, 6.6f, 1.03f); plBand(vr, fp, 6, A, fex * g, fez * g, 0, 2.7f, 2.9f, 1.03f); plBand(va, fp, 6, DK, fex * g, fez * g, 0, -.4f, -.3f, 1.03f); plBand(va, fp, 6, DK, fex * g, fez * g, 0, -2.2f, -2.1f, 1.03f);
    canopy(1.5f, 2.7f, .27f, 1.f, .9f, .27f, 2);
    plate(vr, -3.0f, .9f, .07f, .06f, A); plate(va, -2.8f, -.6f, .2f, .04f, PL);
    for (int k = 0; k < 3; k++) { float y = .1f + .16f * k; plBox(va, -.2f, y, topAt(y) - .02f, .2f, y + .07f, topAt(y) + .03f, DK); }
    for (int sd = -1; sd <= 1; sd += 2) {
      float f = (float)sd;
      emitSlab(va, Poly{{.5f * f, 1.5f}, {1.15f * f, .45f}, {1.15f * f, -1.0f}, {.5f * f, -.7f}}, -.3f, .12f, 0, DK, 0);       // diamond flank intakes
      emitSlab(vr, Poly{{.5f * f, 1.5f}, {1.15f * f, .45f}, {1.1f * f, .4f}, {.5f * f, 1.35f}}, .1f, .135f, 0, A, 0);
      wing(Q, f, plShade(B, .62f), A, 0, .78f, 2, nullptr);
      if (own) { static const float QB[4][2] = {{2.3f, -.5f}, {4.3f, 1.4f}, {4.45f, .3f}, {2.3f, -2.3f}}; wing(QB, f, plShade(B, .62f), A, 0, .7f, 2, nullptr);   // forward-raked claw
        emitSlab(vr, Poly{{4.25f * f, 1.35f}, {4.46f * f, .4f}, {4.34f * f, 2.35f}}, -.07f, .07f, 0, A, 0); }
      static const float QC[4][2] = {{.45f, 3.1f}, {1.95f, 2.3f}, {1.95f, 1.75f}, {.45f, 1.95f}}; wing(QC, f, plShade(B, .62f), A, 0, .6f, 0, nullptr);   // big canards
      emitCyl(va, .045f, .045f, 1.8f, 6, DK, true, mTrans(.27f * f, 4.3f, -.1f));
      nacelle(.95f * f, -.1f, -.7f, -3.7f, .3f, PL, A, 8);
    }
    fin(Poly{{-3.9f, 0}, {-1.9f, 0}, {-2.5f, 1.9f}, {-3.7f, 2.05f}}, .4f, .14f, .62f, .07f, plShade(B, .75f), va);
    fin(Poly{{-2.2f, .3f}, {-1.95f, .3f}, {-2.5f, 1.9f}, {-2.8f, 1.9f}}, .4f, .14f, .62f, .085f, A, vr);
    bell(0, 0, -3.8f, .3f, 8);
    break; }
  case 3: {   // WRAITH: flat blended flying wing with huge crescent wings that droop at the tips and glowing rings. No tail.
    fp = {{0, -3.0f}, {.45f, -3.0f}, {.8f, -2.2f}, {1.1f, -.6f}, {1.15f, 1.0f}, {.85f, 2.6f}, {.5f, 3.8f}, {.22f, 4.8f}, {0, 5.4f}}; fex = 1.12f; fez = .4f;
    plEll(va, fp, 18, B, fex * g, fez * g, 0, 0, 0);
    plBand(vr, fp, 18, A, fex * g, fez * g, 0, 3.6f, 5.4f, 1.03f); plBand(vr, fp, 18, A, fex * g, fez * g, 0, -.2f, 0.05f, 1.03f);
    canopy(.4f, 3.1f, .36f, 1.f, 1.0f, .2f, 3);
    plate(vr, -2.5f, -.5f, .5f, .04f, A); plate(va, -.3f, .35f, .7f, .03f, PL);
    for (int k = 0; k < 4; k++) { float y = 3.2f + .3f * k; plBox(va, -.12f - (4 - k) * .03f, y, topAt(y) - .02f, .12f + (4 - k) * .03f, y + .1f, topAt(y) + .03f, DK); }
    for (int sd = -1; sd <= 1; sd += 2) {
      float f = (float)sd; const float th1 = .17f, th2 = .2f;
      wing(Q, f, B, A, 0, 1.f, 2, nullptr);                                                                                  // inner crescent
      M4 mB = mul(mTrans(2.5f * f, 0, 0), mRotY(f * th1)), mC = mul(mB, mul(mTrans(1.6f * f, 0, 0), mRotY(f * th2)));
      static const float QB[4][2] = {{0, .9f}, {1.6f, -.9f}, {1.6f, -2.9f}, {0, -1.7f}}, QC[4][2] = {{0, -.9f}, {1.3f, -3.2f}, {1.35f, -4.0f}, {0, -2.9f}};
      if (own) { wing(QB, f, B, A, 2.0f, 1.f, 2, &mB); wing(QC, f, B, A, 0, .45f, 1, &mC);                                     // droop-tipped outer sections
        size_t s0 = vr.size(); emitSlab(vr, Poly{{0, -.9f}, {1.6f * 1.0f, -.9f}, {1.62f, -.74f}, {0, -.74f}}, -.09f, .09f, 0, A, 0); plXform(vr, s0, mB); }
      emitSlab(va, Poly{{.45f * f, -3.0f}, {.6f * f, -3.95f}, {.85f * f, -3.0f}}, -.06f, .06f, 0, DK, 0);                      // fangs between the nozzles
      nacelle(.8f * f, 0, .2f, -3.0f, .34f, B, A, 12);
    }
    fin(Poly{{-2.7f, 0}, {-1.6f, 0}, {-2.1f, 1.3f}, {-2.7f, 1.3f}}, .75f, .12f, .45f, .07f, B, va);
    fin(Poly{{-2.6f, .8f}, {-2.0f, .8f}, {-2.1f, 1.3f}, {-2.7f, 1.3f}}, .75f, .12f, .45f, .085f, A, vr);
    bell(0, 0, -3.0f, .4f, 12);
    break; }
  default: {  // TITAN: twin-boom bomber. Big yellow booms with intakes and white panels, short cockpit pod between them, H-tail, straight outer wings.
    fp = {{0, -1.2f}, {.4f, -1.2f}, {.68f, -.2f}, {.82f, 1.4f}, {.78f, 3.2f}, {.5f, 4.6f}, {.22f, 5.5f}, {0, 5.9f}}; fex = .95f; fez = .9f;
    plEll(va, fp, 16, B, fex * g, fez * g, 0, 0, 0);
    plBand(vr, fp, 16, A, fex * g, fez * g, 0, 4.3f, 5.9f, 1.02f); plBand(va, fp, 16, DK, fex * g, fez * g, 0, -.4f, -.3f, 1.02f); plBand(vr, fp, 16, A, fex * g, fez * g, 0, 1.0f, 1.2f, 1.02f);
    canopy(1.9f, 3.3f, .46f, 1.f, .85f, .5f, 3);
    plate(va, -1.0f, 1.6f, .25f, .04f, WH);
    for (int sd = -1; sd <= 1; sd += 2) {
      float f = (float)sd, x = 1.75f * sd;
      emitCyl(va, .58f, .64f, 7.1f, 16, B, true, mTrans(x, -.55f, 0));                                                          // boom
      plEll(va, Poly{{.64f, 0}, {.55f, .3f}, {.36f, .65f}, {0, .85f}}, 16, B, 1, 1, x, 3.0f, 0);
      emitCyl(va, .68f, .68f, .3f, 16, DK, true, mTrans(x, 2.85f, 0)); emitCyl(vr, .66f, .66f, .12f, 16, A, true, mTrans(x, 2.55f, 0));
      emitCyl(vr, .66f, .66f, .14f, 16, A, true, mTrans(x, 0.7f, 0)); emitCyl(vr, .65f, .65f, .14f, 16, A, true, mTrans(x, -3.2f, 0));
      plBox(va, x - .22f, -2.8f, .56f, x + .22f, -.5f, .7f, WH); plBox(va, x - .22f, .9f, .6f, x + .22f, 2.3f, .72f, WH); plBox(va, x + .6f * f, -2.4f, -.2f, x + .66f * f, -.2f, .22f, WH);
      for (int r = 0; r < 5; r++) { plBox(va, x - .17f, -2.7f + r * .45f, .7f, x - .11f, -2.64f + r * .45f, .74f, DK); plBox(va, x + .11f, -2.7f + r * .45f, .7f, x + .17f, -2.64f + r * .45f, .74f, DK); }
      plBox(va, f * .55f, -2.6f, -.14f, f * 1.2f, .9f, .14f, PL); plBox(vr, f * .55f, -1.0f, -.15f, f * 1.2f, -.85f, .15f, A);      // bridge to the cockpit pod
      plEll(va, Poly{{.42f, 0}, {.52f, -.22f}, {.6f, -.5f}}, 14, DK, 1, 1, x, -4.1f, 0);
      emitCyl(vr, .4f, .4f, .06f, 14, GLOW, true, mTrans(x, -4.6f, 0)); emitCyl(vr, .6f, .6f, .1f, 14, A, true, mTrans(x, -4.05f, 0)); shipEng.push_back({x, -4.62f, 0, .6f});
      wing(Q, f, B, A, 0, .72f, 3, nullptr);                                                                                 // straight outer wing
      if (own) { emitSlab(va, Poly{{2.5f * f, -.6f}, {4.35f * f, -1.0f}, {4.35f * f, -1.2f}, {2.5f * f, -.85f}}, .07f, .1f, 0, WH, 0); emitSlab(va, Poly{{2.55f * f, -1.8f}, {4.2f * f, -1.95f}, {4.2f * f, -2.3f}, {2.55f * f, -2.35f}}, .07f, .1f, 0, WH, 0); }
      emitSlab(va, Poly{{-4.0f, .4f}, {-2.0f, .4f}, {-2.55f, 1.95f}, {-3.9f, 1.95f}}, -.09f, .09f, 1, B, x + .38f * f);
      emitSlab(vr, Poly{{-3.93f, 1.45f}, {-2.37f, 1.45f}, {-2.55f, 1.95f}, {-3.9f, 1.95f}}, -.1f, .1f, 1, A, x + .38f * f);
      emitSlab(va, Poly{{-3.8f, .9f}, {-2.5f, .9f}, {-2.56f, 1.0f}, {-3.79f, 1.0f}}, -.1f, .1f, 1, DK, x + .38f * f);
    }
    emitSlab(va, Poly{{-1.15f, -3.0f}, {1.15f, -3.0f}, {1.15f, -3.9f}, {-1.15f, -3.9f}}, -.08f, .08f, 0, B, 0); plBox(vr, -1.2f, -3.35f, -.11f, 1.2f, -3.25f, .11f, A);   // H-tail stabiliser
    bell(0, 0, -1.2f, .38f, 12);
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
  (void)MD; (void)PD;
}

// ---- little top-view icons for the hangar cards: the real model projected onto a coarse grid (nose up), so they always match the plane
static const int IC_W = 26, IC_H = 28; static uint32_t ICON[5][IC_H][IC_W]; static int ICON_KEY[5] = {-1, -1, -1, -1, -1};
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
