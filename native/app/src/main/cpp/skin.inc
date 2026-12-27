// ---- skin.inc: the look of the interface. One 1024 x 1024 atlas painted in code when the GL context starts (weapon drawings, the stick, the
// radar bezel, white icons, brushed-metal grain) and the shapes built from it: angled metal panels with feathered edges, thin arcs, black tags.
// Texel (0,0) of the atlas is white, so plain coloured shapes and pictures share one draw call.
static const int SK_N = 1024;
struct SkR { int x, y, w, h; };
static const SkR SK_STICK = {16, 0, 320, 320}, SK_KNOB = {344, 0, 144, 144}, SK_RIM = {344, 152, 272, 272}, SK_SHELL = {632, 0, 264, 160}, SK_MSL = {632, 168, 264, 150}, SK_ZAP = {632, 326, 264, 150}, SK_GRAIN = {632, 484, 128, 100};
enum { IC_CAM, IC_LOCK, IC_ROLL, IC_BOOST, IC_GEAR, IC_JET, IC_UP, IC_CLONE, IC_WARP, IC_NOVA, IC_COIN, IC_PLAY, IC_HOME, IC_RETRY, IC_CHECK, IC_CART, IC_CAR, IC_BIKE, IC_RAMP, IC_HIDE, IC_ICONS };
static const SkR SK_GAS = {714, 824, 140, 192}, SK_BRK = {868, 850, 148, 140};   // the pedals of the ground vehicle
static SkR skIcon(int i) { if (i >= 18) return {916, 4 + (i - 18) * 104, 96, 96}; return {8 + (i % 9) * 104, 600 + (i / 9) * 104, 96, 96}; }
typedef std::vector<uint8_t> SkPx;
static void skOver(SkPx& P, int x, int y, V3 c, float a) {   // straight-alpha "over"; colours 0..1
  if (x < 0 || y < 0 || x >= SK_N || y >= SK_N || a <= 0) return; uint8_t* p = &P[((size_t)y * SK_N + x) * 4]; a = std::min(a, 1.f); float b = p[3] / 255.f, o = a + b * (1 - a); if (o <= 0) return;
  const float s[3] = {c.x, c.y, c.z}; for (int k = 0; k < 3; k++) p[k] = (uint8_t)(clampf((s[k] * a + p[k] / 255.f * b * (1 - a)) / o, 0, 1) * 255 + .5f); p[3] = (uint8_t)(o * 255 + .5f);
}
static float skRnd(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f; }
static V3 skMix(V3 a, V3 b, float t) { t = clampf(t, 0, 1); return a * (1 - t) + b * t; }
static float skBand(float v, float c, float w) { float d = (v - c) / w; return std::exp(-d * d); }
// a turned metal body lying along x: half-height rad(t) and paint col(t) for t = 0..1 from left to right, lit like polished metal
template <class FR, class FC> static void skLathe(SkPx& P, SkR R, float x0, float len, float ax, float slope, FR rad, FC col, float gloss) {
  for (int pass = 0; pass < 2; pass++) for (int y = 0; y < R.h; y++) for (int i = 0; i < (int)len; i++) {
    float t = (i + .5f) / len, r = rad(t); if (r <= .1f) continue; float cy = ax + slope * (t - .5f) * len, d = y + .5f - cy; int px = R.x + (int)(x0 + i), py = R.y + y;
    if (pass == 0) { float o = std::fabs(d) - r; if (o > 0 && o < 7.f) skOver(P, px, py, V3(.01f, .02f, .03f), .55f * (1 - o / 7.f) * (1 - o / 7.f)); continue; }   // a soft dark edge lifts the drawing off the panel
    float cov = clampf(r - std::fabs(d) + .5f, 0, 1); if (cov <= 0) continue; float ny = clampf(d / r, -1, 1), nz = std::sqrt(std::max(0.f, 1 - ny * ny)), dr = (rad(std::min(1.f, t + 2.f / len)) - rad(std::max(0.f, t - 2.f / len))) / 4.f, nx = clampf(-dr, -.8f, .8f);
    float dif = clampf(-ny * .62f + nz * .62f + nx * -.25f, 0, 1), sp = skBand(ny, -.46f, .15f), low = skBand(ny, .82f, .13f), dk = skBand(ny, .34f, .26f); V3 c = col(t);
    V3 o = c * (.24f + .92f * dif) * (1 - .34f * dk * gloss) + (V3(1, .98f, .92f) * .55f + c * .45f) * (sp * .82f * gloss) + (c * .6f + V3(.12f, .18f, .22f)) * (low * .42f * gloss);
    skOver(P, px, py, o * (.97f + .06f * skRnd(px, py)), cov); }
}
template <class F> static void skShape(SkPx& P, int X, int Y, int W, int H, F f) {   // f(x, y, colour) returns signed distance in pixels (negative inside)
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { V3 c(1, 1, 1); float a = 1; float d = f(x + .5f, y + .5f, c, a); skOver(P, X + x, Y + y, c, clampf(.5f - d, 0, 1) * a); }
}
static float sdBx(float x, float y, float cx, float cy, float hx, float hy, float r = 0) { float dx = std::fabs(x - cx) - hx + r, dy = std::fabs(y - cy) - hy + r; return std::hypot(std::max(dx, 0.f), std::max(dy, 0.f)) + std::min(std::max(dx, dy), 0.f) - r; }
static float sdSg(float x, float y, float ax, float ay, float bx, float by, float r) { float vx = bx - ax, vy = by - ay, t = clampf(((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy), 0, 1); return std::hypot(x - ax - vx * t, y - ay - vy * t) - r; }
static float sdPoly(float x, float y, std::initializer_list<std::pair<float, float>> L) {   // any simple polygon
  const std::pair<float, float>* p = L.begin(); int n = (int)L.size(); float d = 1e9f; bool in = false;
  for (int i = 0, j = n - 1; i < n; j = i++) { d = std::min(d, sdSg(x, y, p[i].first, p[i].second, p[j].first, p[j].second, 0)); if ((p[i].second > y) != (p[j].second > y) && x < (p[j].first - p[i].first) * (y - p[i].second) / (p[j].second - p[i].second) + p[i].first) in = !in; }
  return in ? -d : d;
}
static void skFin(SkPx& P, SkR R, std::initializer_list<std::pair<float, float>> L, V3 c0, V3 c1) {   // a flat fin with a lit top edge
  float y0 = 1e9f, y1 = -1e9f; for (auto& q : L) { y0 = std::min(y0, q.second); y1 = std::max(y1, q.second); }
  skShape(P, R.x, R.y, R.w, R.h, [&](float x, float y, V3& c, float& a) { float d = sdPoly(x, y, L); if (d > 0 && d < 6) { c = V3(.01f, .02f, .03f); a = .5f * (1 - d / 6); return -1.f; } c = skMix(c0, c1, (y - y0) / (y1 - y0)); if (d > -2.f) c = c + V3(.16f, .18f, .2f); a = 1; return d; });
}
static float skIconD(int i, float x, float y) {   // icons as distance fields, x,y in -48..48
  auto ring = [&](float cx, float cy, float r, float w) { return std::fabs(std::hypot(x - cx, y - cy) - r) - w; }; auto mn = [](float a, float b) { return std::min(a, b); };
  switch (i) {
    case IC_CAM: return mn(mn(sdBx(x, y, -8, 12, 27, 18, 4), sdPoly(x, y, {{22, 8}, {40, -4}, {40, 28}, {22, 16}})), mn(std::hypot(x + 22, y + 18) - 11, std::hypot(x - 5, y + 18) - 11));
    case IC_LOCK: return mn(sdBx(x, y, 0, 14, 26, 20, 5), y < 0 ? mn(ring(0, -10, 15, 4.5f), 99.f) : 99.f);
    case IC_ROLL: { float a = std::atan2(y, x), g = ring(0, 0, 36, 4.f); bool in = (a > -2.5f && a < -.35f) || (a > .64f && a < 2.79f); float d = in ? g : 99.f;   // a banked jet seen from behind between two turning arrows
      d = mn(d, mn(sdPoly(x, y, {{44, -2}, {21, -14}, {42, -22}}), sdPoly(x, y, {{-44, 2}, {-21, 14}, {-42, 22}}))); float c = .866f, s = -.5f, u = x * c - y * s, v = x * s + y * c;
      return mn(d, mn(mn(sdPoly(u, v, {{-28, 3}, {-5, -4}, {5, -4}, {28, 3}, {28, 5}, {5, 5}, {-5, 5}, {-28, 5}}), std::hypot(u, v) - 7.5f), sdPoly(u, v, {{-2.2f, -5}, {-1.5f, -19}, {1.5f, -19}, {2.2f, -5}}))); }
    case IC_BOOST: { auto drop = [&](float cx, float cy, float r, float tx, float ty) { float d = 99; for (int k = 0; k <= 10; k++) { float t = k / 10.f, q = t * t * (3 - 2 * t); d = std::min(d, std::hypot(x - (cx + (tx - cx) * q), y - (cy + (ty - cy) * t)) - r * std::pow(1 - t, .8f)); } return d; };   // a flame
      return std::max(mn(drop(0, 16, 27, 7, -44), drop(-15, 14, 14, -20, -20)), -drop(1, 26, 11.5f, 3, -4)); }
    case IC_GEAR: { float a = std::atan2(y, x), r = std::hypot(x, y), tt = std::cos(a * 8); float R = 30 + 8 * clampf(tt * 2.2f, -1, 1) * .5f + 2; return std::max((r - R) * .9f, 12.f - r); }
    case IC_JET: { float u = std::fabs(x); return sdPoly(u, y, {{0, -44}, {5, -28}, {7, -10}, {40, 14}, {40, 21}, {9, 16}, {8, 28}, {19, 37}, {19, 42}, {0, 38}, {-9, 38}, {-9, -44}}); }
    case IC_UP: return mn(sdPoly(x, y, {{0, -38}, {32, -4}, {13, -4}, {13, 16}, {-13, 16}, {-13, -4}, {-32, -4}}), sdBx(x, y, 0, 30, 28, 5.5f, 1));
    case IC_CLONE: { float o = 99; for (int k = -1; k <= 1; k++) { float cx = k * 26.f, oy = k ? 9.f : -5.f, u = std::fabs(x - cx), v = y - oy; o = mn(o, sdPoly(u, v, {{0, -34}, {6, -21}, {6, 12}, {12, 24}, {5, 22}, {0, 22}, {-6, 22}, {-6, -34}})); } return o; }
    case IC_WARP: return mn(mn(sdPoly(x, y, {{-6, -34}, {38, 0}, {-6, 34}, {8, 0}}), sdPoly(x, y, {{-36, -24}, {-8, 0}, {-36, 24}, {-26, 0}})), 99.f);
    case IC_NOVA: { float a = std::atan2(y, x), r = std::hypot(x, y), k = std::cos(a * 8); float o = mn(r - 13, ring(0, 0, 23, 2.6f)); return mn(o, r > 28 && r < 44 ? (.80f - k) * 22.f * (r / 44.f) : 99.f); }
    case IC_COIN: { float o = mn(ring(0, 0, 36, 4.5f), std::hypot(x, y) < 27 ? 99.f : 99.f); float a = std::atan2(y, x); return mn(o, std::fabs(a) > .75f ? ring(0, 0, 17, 5.5f) : 99.f); }
    case IC_PLAY: return sdPoly(x, y, {{-24, -36}, {38, 0}, {-24, 36}});
    case IC_HOME: return mn(sdPoly(x, y, {{0, -38}, {42, 0}, {32, 8}, {0, -20}, {-32, 8}, {-42, 0}}), std::max(sdPoly(x, y, {{0, -13}, {27, 12}, {27, 36}, {-27, 36}, {-27, 12}}), -sdBx(x, y, 0, 30, 8, 14)));
    case IC_RETRY: { float a = std::atan2(y, x); return mn(a < -1.05f || a > -.25f ? ring(0, 2, 27, 5.5f) : 99.f, sdPoly(x, y, {{8, -40}, {38, -24}, {10, -8}})); }
    case IC_CHECK: return mn(sdSg(x, y, -30, 4, -9, 26, 7), sdSg(x, y, -9, 26, 32, -22, 7));
    case IC_CART: return mn(mn(sdPoly(x, y, {{-24, -20}, {38, -20}, {28, 12}, {-16, 12}}), sdSg(x, y, -40, -32, -28, -32, 4)), mn(sdSg(x, y, -28, -32, -14, 18, 4), mn(sdSg(x, y, -14, 18, 28, 18, 3), mn(std::hypot(x + 8, y - 31) - 7, std::hypot(x - 22, y - 31) - 7))));
    case IC_CAR: return mn(std::max(std::max(sdPoly(x, y, {{-44, 4}, {-40, -4}, {-22, -8}, {-10, -25}, {17, -25}, {30, -8}, {43, -3}, {44, 14}, {-44, 14}}), -sdPoly(x, y, {{-13, -8}, {-5, -19}, {2, -19}, {2, -8}})), std::max(-sdPoly(x, y, {{7, -8}, {7, -19}, {15, -19}, {22, -8}}), -mn(std::hypot(x + 25, y - 16) - 15, std::hypot(x - 26, y - 16) - 15))), mn(std::max(std::hypot(x + 25, y - 16) - 12, 4.5f - std::hypot(x + 25, y - 16)), std::max(std::hypot(x - 26, y - 16) - 12, 4.5f - std::hypot(x - 26, y - 16))));
    case IC_BIKE: { float o = mn(ring(-27, 14, 14.5f, 3.6f), ring(27, 14, 14.5f, 3.6f)); o = mn(o, mn(sdSg(x, y, 27, 14, 15, -24, 3.f), sdSg(x, y, 15, -24, 5, -29, 2.6f))); o = mn(o, sdPoly(x, y, {{-38, -16}, {-10, -11}, {4, -16}, {17, -15}, {12, 2}, {6, 14}, {-10, 14}, {-14, -3}, {-36, -9}})); return mn(o, sdSg(x, y, -27, 14, -4, 10, 3.f)); }
    case IC_RAMP: return mn(sdPoly(x, y, {{-42, 30}, {-14, 24}, {8, 10}, {24, -10}, {31, -6}, {31, 30}}), sdPoly(x, y, {{-28, 4}, {-6, -18}, {-14, -26}, {14, -34}, {8, -6}, {0, -12}, {-22, 10}}));
    case IC_HIDE: { float e = std::max(std::hypot(x, y - 26) - 46, std::hypot(x, y + 26) - 46); float o = mn(std::fabs(e) - 3.4f, std::hypot(x, y) - 10); o = std::max(o, -sdSg(x, y, -30, -32, 32, 30, 8)); return mn(o, sdSg(x, y, -32, -32, 32, 32, 3.8f)); }
  } return 99;
}
static GLuint texSkin() {
  SkPx P((size_t)SK_N * SK_N * 4, 0); for (int y = 0; y < 10; y++) for (int x = 0; x < 10; x++) { uint8_t* p = &P[((size_t)y * SK_N + x) * 4]; p[0] = p[1] = p[2] = p[3] = 255; }
  { // the stick: smoked glass dish, a light metal ring and four cyan arrow heads on it
    const SkR& R = SK_STICK; const float c = R.w * .5f, Ro = 156.f; skShape(P, R.x, R.y, R.w, R.h, [&](float x, float y, V3& col, float& a) { float dx = x - c, dy = y - c, r = std::hypot(dx, dy), k = r / Ro, ny = dy / Ro;
      if (r > Ro) { a = .30f * clampf(1 - (r - Ro) / 4.f, 0, 1); col = V3(0, 0, 0); return -1.f; }
      if (r > Ro - 17) { float u = (Ro - r) / 17.f, e = skBand(u, .28f, .2f); col = V3(.60f, .66f, .69f) * (.62f - .30f * ny + .30f * e); a = clampf(Ro - r + .5f, 0, 1) * (.80f); if (u > .86f) { col = col * .4f; } }
      else { col = skMix(V3(.07f, .12f, .15f), V3(.02f, .05f, .07f), k) + V3(.05f, .08f, .09f) * (skBand(ny, -.75f, .3f)); a = .56f + .16f * k * k; }
      for (int q = 0; q < 4; q++) { float A = q * PI_ * .5f, ux = std::cos(A), uy = std::sin(A), f = dx * ux + dy * uy, s = -dx * uy + dy * ux; float d = sdPoly(f, s, {{Ro - 2, 0}, {Ro - 27, -17}, {Ro - 27, 17}}); if (d < 2) { float m = clampf(.5f - d, 0, 1); V3 cy(.20f, .80f, .93f); if (d > -1.5f) m *= .9f; col = skMix(d > 0 ? V3(.02f, .06f, .08f) : col, cy, m); a = std::max(a, d < 0 ? .95f : .7f); } }
      return -1.f; }); }
  { const SkR& R = SK_KNOB; const float c = R.w * .5f, Ro = 68.f; skShape(P, R.x, R.y, R.w, R.h, [&](float x, float y, V3& col, float& a) { float dx = x - c, dy = y - c, r = std::hypot(dx, dy), ny = dy / Ro; if (r > Ro) { a = .45f * clampf(1 - (r - Ro) / 4.f, 0, 1); col = V3(0, 0, 0); return -1.f; }
      if (r > Ro - 14) { float u = (Ro - r) / 14.f; col = V3(.66f, .71f, .73f) * (.66f - .30f * ny + .28f * skBand(u, .3f, .2f)); if (u > .88f) col = col * .45f; a = 1; }
      else { float k = r / (Ro - 14); col = skMix(V3(.30f, .32f, .33f), V3(.07f, .08f, .09f), k * .9f + .18f * ny) + V3(.12f, .13f, .14f) * skBand(std::hypot(dx + 12, dy + 18), 0, 26); float gr = std::fabs(std::fmod(r + 100, 9.f) - 4.5f); if (r > 14 && r < 46 && gr < 1.f) col = col * .72f; a = 1; }
      a *= clampf(Ro - r + .5f, 0, 1); return -1.f; }); }
  { // radar bezel: a turned dark steel ring with bolts and a lit upper lip
    const SkR& R = SK_RIM; const float c = R.w * .5f, Ro = 133.f, Ri = 111.f; skShape(P, R.x, R.y, R.w, R.h, [&](float x, float y, V3& col, float& a) { float dx = x - c, dy = y - c, r = std::hypot(dx, dy); if (r < Ri - 9) return 9.f; float ny = dy / r, nx = dx / r, an = std::atan2(dy, dx);
      if (r > Ro) { a = .4f * clampf(1 - (r - Ro) / 3.f, 0, 1); col = V3(0, 0, 0); return -1.f; } if (r < Ri) { float k = (Ri - r) / 9.f; a = .75f * (1 - k) * (1 - k); col = V3(0, 0, 0); return -1.f; }   // the dial sits below the rim: inner shadow
      float u = (r - Ri) / (Ro - Ri), up = -(ny * .8f + nx * .45f), b = .34f + .12f * up + .10f * std::cos(an * 3.f - .8f); V3 m(.62f, .68f, .71f); col = m * b; col = col + m * (skBand(u, .86f, .1f) * (.34f + .5f * std::max(0.f, up))) + m * (skBand(u, .12f, .09f) * (.2f + .4f * std::max(0.f, -up)));
      if (u > .38f && u < .62f) col = col * .55f; col = col * (.94f + .12f * skRnd((int)(r * 2), 7));
      for (int q = 0; q < 4; q++) { float A = q * PI_ * .5f + PI_ * .25f, bx = c + std::cos(A) * 122, by = c + std::sin(A) * 122, d = std::hypot(x - bx, y - by); if (d < 7.5f) { col = V3(.86f, .9f, .92f) * (.55f - .45f * (y - by) / 7.f); if (std::fabs((x - bx) - (y - by)) < 1.6f) col = col * .35f; if (d > 6.2f) col = V3(.03f, .04f, .05f); } }
      a = clampf(Ro - r + .5f, 0, 1); return -1.f; }); }
  { // three brass rounds with copper tips
    const SkR& R = SK_SHELL; for (int k = 0; k < 3; k++) { float ax = 28 + k * 52.f, x0 = 34 - k * 13.f, L = 212;
      skLathe(P, R, x0, L, ax, 0, [](float t) { return t < .24f ? 11.5f * std::pow(t / .24f, .55f) : t < .33f ? 12.2f : t < .41f ? 12.2f + (t - .33f) / .08f * 7.8f : t < .935f ? 20.f + (t - .41f) * 1.4f : t < .955f ? 16.f : 21.f; },
        [](float t) { return t < .25f ? skMix(V3(.93f, .52f, .24f), V3(.76f, .38f, .17f), t * 4) : t < .262f ? V3(.3f, .2f, .08f) : t < .935f ? skMix(V3(.92f, .70f, .27f), V3(.84f, .60f, .20f), t) : t < .955f ? V3(.34f, .24f, .08f) : V3(.90f, .67f, .26f); }, 1.f); } }
  { // a pair of air-to-ground missiles: dark olive bodies, bronze bands, glass seeker, cross fins
    const SkR& R = SK_MSL; for (int k = 0; k < 2; k++) { float ay = 40 + k * 70.f, x0 = 16 - k * 7.f; const float L = 236; V3 f0(.33f, .36f, .26f), f1(.13f, .15f, .10f);
      auto F = [&](float a, float b, float s, float w) { skFin(P, R, {{x0 + a, ay - s * 11}, {x0 + a + w * .62f, ay - s * b}, {x0 + a + w, ay - s * b}, {x0 + a + w, ay - s * 11}}, s > 0 ? f0 : f1, s > 0 ? f1 * 1.4f : f1); };
      F(72, 25, 1, 30); F(72, 25, -1, 30); F(184, 31, 1, 42); F(184, 31, -1, 42);
      skLathe(P, R, x0, L, ay, 0, [](float t) { return t < .13f ? 15.f * std::sqrt(clampf(1 - (1 - t / .13f) * (1 - t / .13f), 0, 1)) : t < .30f ? 15.f : t < .33f ? 13.4f : t < .955f ? 16.f : 12.f; },
        [](float t) { auto b = [&](float a, float c) { return t > a && t < c; }; return t < .10f ? V3(.12f, .22f, .30f) : b(.10f, .13f) ? V3(.78f, .56f, .28f) : b(.30f, .33f) ? V3(.10f, .10f, .09f) : b(.40f, .425f) || b(.70f, .725f) ? V3(.76f, .50f, .22f) : b(.55f, .56f) ? V3(.12f, .13f, .09f) : t > .955f ? V3(.12f, .11f, .10f) : V3(.40f, .44f, .30f); }, .8f);
      skShape(P, R.x, R.y, R.w, R.h, [&](float x, float y, V3& c, float& a) { c = skMix(V3(.50f, .54f, .40f), V3(.20f, .22f, .15f), (y - ay + 4) / 8); return sdPoly(x, y, {{x0 + 186, ay - 3}, {x0 + 200, ay - 4}, {x0 + 226, ay - 4}, {x0 + 226, ay + 4}, {x0 + 200, ay + 4}, {x0 + 186, ay + 3}}); }); } }
  { // the electric cannon: two silver-blue coil barrels and a live arc between them
    const SkR& R = SK_ZAP; for (int k = 0; k < 2; k++) { float ay = 40 + k * 70.f; const float L = 236, x0 = 14; V3 f0(.42f, .66f, .92f), f1(.14f, .26f, .48f);
      for (int s = -1; s <= 1; s += 2) skFin(P, R, {{x0 + 180, ay - s * 10.f}, {x0 + 196, ay - s * 29.f}, {x0 + 234, ay - s * 29.f}, {x0 + 234, ay - s * 10.f}}, s > 0 ? f0 : f1, s > 0 ? f1 * 1.5f : f1);
      skLathe(P, R, x0, L, ay, 0, [](float t) { if (t < .05f) return 7.f + 60.f * t; if (t < .20f) return 11.f; if (t > .28f && t < .74f) return 9.f + (std::fmod(t * 25.f, 1.f) < .55f ? 5.f : 0.f); if (t > .74f) return 16.f; return 13.5f; },
        [](float t) { return t < .05f ? V3(.62f, .93f, 1.f) : t < .20f ? V3(.24f, .38f, .74f) : t < .28f ? V3(.78f, .84f, .92f) : t < .74f ? (std::fmod(t * 25.f, 1.f) < .55f ? V3(.80f, .86f, .95f) : V3(.10f, .30f, .52f)) : t < .77f ? V3(.12f, .2f, .34f) : V3(.70f, .78f, .90f); }, 1.f); }
    skShape(P, R.x, R.y, R.w, R.h, [&](float x, float y, V3& c, float& a) { const float zx[7] = {20, 32, 23, 38, 24, 35, 20}; float d = 99; for (int i = 0; i < 6; i++) d = std::min(d, sdSg(x, y, zx[i], 46 + i * 9.8f, zx[i + 1], 46 + (i + 1) * 9.8f, 1.4f)); if (d < 0) { c = V3(.93f, 1, 1); return d; } c = V3(.25f, .82f, 1.f); a = .75f * std::exp(-d / 5.f); return d < 22 ? -1.f : 9.f; }); }
  { const SkR& R = SK_GRAIN; for (int y = -2; y < R.h + 2; y++) for (int x = -2; x < R.w + 2; x++) { float v = 0; for (int k = 0; k < 14; k++) v += skRnd(((x + k) & 127) / 2, y); v /= 14; skOver(P, R.x + x, R.y + y, V3(1, 1, 1), clampf((v - .30f) * 2.f, 0, 1)); } }   // brushed streaks
  for (int k = 0; k < 2; k++) {   // the pedals: a tall drilled alloy plate for gas, a wide one with rubber bars for brake
    const SkR& R = k ? SK_BRK : SK_GAS; const float W = R.w, H = R.h; skShape(P, R.x, R.y, R.w, R.h, [&](float x, float y, V3& c, float& a) {
      const float t = y / H, hw = k ? .44f * W - 10.f * t : (.27f + .10f * t) * W, cx = W * .5f; const float d = std::max(std::fabs(x - cx) - hw, std::fabs(y - H * .5f) - H * .46f), rd = sdBx(x, y, cx, H * .5f, hw, H * .46f, 15); (void)d;
      if (rd > 0) { c = V3(.01f, .02f, .03f); a = rd < 6 ? .5f * (1 - rd / 6) * (1 - rd / 6) : 0; return rd < 6 ? -1.f : 9.f; } a = clampf(-rd + .5f, 0, 1);
      V3 m = V3(.72f, .77f, .80f) * (.96f - .52f * t) + V3(.18f, .2f, .22f) * skBand(t, .16f, .10f); m = m * (.95f + .1f * skRnd((int)x, 3)); if (rd > -4.5f) m = m * (1.f + .45f * (.5f - t)) + V3(.12f, .13f, .14f) * (1 - t); if (rd < -5.f && rd > -7.f) m = m * .55f; c = m;
      const int n = k ? 3 : 6; const float gy = (t - .10f) / .80f * n, fy = gy - std::floor(gy); if (gy > 0 && gy < n && rd < -10.f) {
        if (k || ((int)gy & 1)) { const float b = std::fabs(fy - .5f) * (H * .8f / n), hb = k ? 11.f : 8.f; if (b < hb) { const float u = (fy - .5f) * (H * .8f / n) / hb; c = V3(.085f, .095f, .105f) * (1.5f - .9f * u) + V3(.16f, .17f, .18f) * skBand(u, -.7f, .22f); if (std::fabs(std::fmod(x + 200, 12.f) - 6) < 1.2f) c = c * .5f; } }
        else { const float sx = std::fabs(std::fmod(x - cx + 220, 22.f) - 11), sy = (fy - .5f) * (H * .8f / n), r = std::hypot(sx, sy); if (r < 7.5f) c = r > 5.6f ? m * (sy > 0 ? 1.35f : .45f) : V3(.03f, .05f, .06f); } }
      return -1.f; }); }
  for (int i = 0; i < IC_ICONS; i++) { SkR R = skIcon(i); skShape(P, R.x, R.y, R.w, R.h, [&](float x, float y, V3&, float&) { return skIconD(i, x - 48, y - 48); }); }
  // see-through texels take the colour of a painted neighbour, so scaling never drags in black fringes: icons are pure white, the rest already carries a dark rim
  for (int y = 596; y < 812; y++) for (int x = 0; x < SK_N; x++) { uint8_t* p = &P[((size_t)y * SK_N + x) * 4]; p[0] = p[1] = p[2] = 255; }
  for (int y = 0; y < 212; y++) for (int x = 910; x < SK_N; x++) { uint8_t* p = &P[((size_t)y * SK_N + x) * 4]; p[0] = p[1] = p[2] = 255; }
  GLuint t = makeTex(SK_N, SK_N, P.data(), false, true, true); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); return t;
}
// ---------- drawing with the atlas
static void skImg(const SkR& R, float x, float y, float w, float h, uint32_t c = 0xffffffffu) { const float k = 1.f / SK_N; pushQ(uvRect, x, y, x + w, y + h, R.x * k, R.y * k, (R.x + R.w) * k, (R.y + R.h) * k, c); }
static void icon(int i, float cx, float cy, float size, uint32_t c) { skImg(skIcon(i), cx - size * .5f, cy - size * .5f, size, size, c); }
struct UiTilt {   // everything drawn while this lives is turned by ang around (cx,cy)
  size_t r0, t0; float cx, cy, c, s; UiTilt(float x, float y, float ang) : r0(uvRect.size()), t0(uvText.size()), cx(x), cy(y), c(std::cos(ang)), s(std::sin(ang)) {}
  ~UiTilt() { auto T = [&](std::vector<UVert>& v, size_t i0) { for (size_t i = i0; i < v.size(); i++) { float dx = v[i].x - cx, dy = v[i].y - cy; v[i].x = cx + dx * c - dy * s; v[i].y = cy + dx * s + dy * c; } }; T(uvRect, r0); T(uvText, t0); }
};
static void uiTri(float ax, float ay, uint32_t ca, float bx, float by, uint32_t cb, float qx, float qy, uint32_t cq) {   // smooth-shaded triangle
  auto P = [&](float x, float y, uint32_t c) { uvRect.push_back({x, y, 0, 0, (uint8_t)((c >> 16) & 255), (uint8_t)((c >> 8) & 255), (uint8_t)(c & 255), (uint8_t)(c >> 24)}); }; P(ax, ay, ca); P(bx, by, cb); P(qx, qy, cq);
}
struct Pt { float x, y; };
static uint32_t mixA(uint32_t a, uint32_t b, float t) { uint32_t o = 0; for (int s = 0; s < 32; s += 8) o |= (uint32_t)(((a >> s) & 255) * (1 - t) + ((b >> s) & 255) * t) << s; return o; }
static const int PMAX = 12;
static void polyOff(const Pt* p, int n, float d, Pt* o) {   // convex, clockwise on screen: every edge moved outwards by d
  for (int i = 0; i < n; i++) { const Pt &a = p[(i + n - 1) % n], &b = p[i], &c = p[(i + 1) % n]; float ux = b.x - a.x, uy = b.y - a.y, vx = c.x - b.x, vy = c.y - b.y, lu = std::max(1e-4f, std::hypot(ux, uy)), lv = std::max(1e-4f, std::hypot(vx, vy)); ux /= lu; uy /= lu; vx /= lv; vy /= lv;
    float nx = uy + vy, ny = -ux - vx, k = d / std::max(.25f, 1 + ux * vx + uy * vy); o[i] = {b.x + nx * k, b.y + ny * k}; }
}
static void polyBand(const Pt* p, int n, float d0, float d1, uint32_t c0, uint32_t c1) {   // strip between two offsets of the outline
  Pt a[PMAX], b[PMAX]; polyOff(p, n, d0, a); polyOff(p, n, d1, b); for (int i = 0; i < n; i++) { int j = (i + 1) % n; uiTri(a[i].x, a[i].y, c0, b[i].x, b[i].y, c1, b[j].x, b[j].y, c1); uiTri(a[i].x, a[i].y, c0, b[j].x, b[j].y, c1, a[j].x, a[j].y, c0); }
}
static void polyFill(const Pt* p, int n, uint32_t top, uint32_t bot, bool soft = true) {   // vertical gradient, one pixel of feather so slanted edges stay smooth
  float y0 = 1e9f, y1 = -1e9f; for (int i = 0; i < n; i++) { y0 = std::min(y0, p[i].y); y1 = std::max(y1, p[i].y); } uint32_t c[PMAX]; for (int i = 0; i < n; i++) c[i] = mixA(top, bot, (p[i].y - y0) / std::max(1e-3f, y1 - y0));
  for (int i = 1; i + 1 < n; i++) uiTri(p[0].x, p[0].y, c[0], p[i].x, p[i].y, c[i], p[i + 1].x, p[i + 1].y, c[i + 1]);
  if (soft) { Pt o[PMAX]; polyOff(p, n, 1.2f, o); for (int i = 0; i < n; i++) { int j = (i + 1) % n; uint32_t zi = c[i] & 0xffffff, zj = c[j] & 0xffffff; uiTri(p[i].x, p[i].y, c[i], o[i].x, o[i].y, zi, o[j].x, o[j].y, zj); uiTri(p[i].x, p[i].y, c[i], o[j].x, o[j].y, zj, p[j].x, p[j].y, c[j]); } }
}
static void polyLine(const Pt* p, int n, float w, uint32_t c) { const float f = 1.f; polyBand(p, n, -w, 0, c, c); polyBand(p, n, 0, f, c, c & 0xffffff); polyBand(p, n, -w - f, -w, c & 0xffffff, c); }
static void softArc(float cx, float cy, float r, float w, float a0, float a1, uint32_t col, float fadeEnds = 0, float f = 1.2f) {   // smooth thin arc, optionally fading out at both ends
  int n = std::max(4, (int)(std::fabs(a1 - a0) * std::sqrt(r) * .9f)); const float R[4] = {r - w * .5f - f, r - w * .5f, r + w * .5f, r + w * .5f + f}; const float A[4] = {0, 1, 1, 0};
  auto cc = [&](float t, int k) { float e = fadeEnds > 0 ? clampf(std::min(t, 1 - t) / fadeEnds, 0, 1) : 1.f; return (col & 0xffffff) | ((uint32_t)((col >> 24) * A[k] * e) << 24); };
  for (int i = 0; i < n; i++) { float t0 = (float)i / n, t1 = (float)(i + 1) / n, u0 = a0 + (a1 - a0) * t0, u1 = a0 + (a1 - a0) * t1, c0 = std::cos(u0), s0 = std::sin(u0), c1 = std::cos(u1), s1 = std::sin(u1);
    for (int k = 0; k < 3; k++) { uiTri(cx + c0 * R[k], cy + s0 * R[k], cc(t0, k), cx + c0 * R[k + 1], cy + s0 * R[k + 1], cc(t0, k + 1), cx + c1 * R[k + 1], cy + s1 * R[k + 1], cc(t1, k + 1)); uiTri(cx + c0 * R[k], cy + s0 * R[k], cc(t0, k), cx + c1 * R[k + 1], cy + s1 * R[k + 1], cc(t1, k + 1), cx + c1 * R[k], cy + s1 * R[k], cc(t1, k)); } }
}
static const uint32_t C_CYAN = 0x35d6ee, C_CYDIM = 0x5fa9b8, C_LABEL = 0xa9bcc4, C_STEEL0 = 0x2c363d, C_STEEL1 = 0x12181d;
static int cutRect(float x, float y, float w, float h, float c, Pt* p) {   // rectangle with its top-left and bottom-right corners cut off
  p[0] = {x + c, y}; p[1] = {x + w, y}; p[2] = {x + w, y + h - c}; p[3] = {x + w - c, y + h}; p[4] = {x, y + h}; p[5] = {x, y + c}; return 6;
}
enum { PN_DARK, PN_SEL, PN_MAIN, PN_WARN, PN_OFF, PN_SLAB };
// the metal panel every menu piece is made of
static void metal(float x, float y, float w, float h, int kind = PN_DARK, float a = 1.f) {
  Pt p[PMAX]; float U1 = SH / 100.f, c = std::min(h * .26f, 2.6f * U1); int n = cutRect(x, y, w, h, c, p); const float ln = std::max(1.f, .16f * U1);
  uint32_t t = 0x33404a, b = 0x141b21, e = C_CYAN; float ea = .42f, fa = .90f; if (kind == PN_SEL) { t = 0x1f5563; b = 0x0e2a33; ea = 1.f; } else if (kind == PN_MAIN) { t = 0x2cc4de; b = 0x0c7088; e = 0xb8f6ff; ea = .85f; fa = .97f; } else if (kind == PN_WARN) { t = 0x8a3a30; b = 0x3f1714; e = 0xff8a70; ea = .7f; } else if (kind == PN_OFF) { t = 0x242c32; b = 0x161c21; e = 0x7c8b94; ea = .22f; fa = .8f; } else if (kind == PN_SLAB) { t = 0x222c33; b = 0x0e1418; ea = .5f; fa = .93f; }
  polyBand(p, n, 0, 1.0f * U1, rgba(0, .30f * a), rgba(0, 0));                     // soft shadow
  polyFill(p, n, rgba(t, fa * a), rgba(b, fa * a));
  { const float T = 24.f * U1, ga = (kind == PN_MAIN ? .07f : .032f) * a, K = 1.f / SK_N; const float sy[4] = {y, y + c, y + h - c, y + h}, sx0[3] = {x + c, x, x}, sx1[3] = {x + w, x + w, x + w - c};   // brushed grain, in three strips so it stays inside the cut corners
    for (int b = 0; b < 3; b++) for (float q = sx0[b]; q < sx1[b] - .5f;) { float u0 = std::fmod(q - x, T) / T, e1 = std::min(sx1[b], q + (1 - u0) * T), u1 = u0 + (e1 - q) / T; pushQ(uvRect, q, sy[b], e1, sy[b + 1], (SK_GRAIN.x + u0 * SK_GRAIN.w) * K, (SK_GRAIN.y + (sy[b] - y) / h * SK_GRAIN.h) * K, (SK_GRAIN.x + u1 * SK_GRAIN.w) * K, (SK_GRAIN.y + (sy[b + 1] - y) / h * SK_GRAIN.h) * K, rgba(0xffffff, ga)); q = e1 + .01f; } }
  uiTri(x + c, y + ln, rgba(0xffffff, .16f * a), x + w - ln, y + ln, rgba(0xffffff, .16f * a), x + w - ln, y + ln + h * .16f, rgba(0xffffff, 0)); uiTri(x + c, y + ln, rgba(0xffffff, .16f * a), x + w - ln, y + ln + h * .16f, rgba(0xffffff, 0), x + c, y + ln + h * .16f, rgba(0xffffff, 0));   // light on the upper bevel
  polyLine(p, n, ln, rgba(e, ea * a));
  if (kind != PN_OFF) { float k = c * .62f, s = std::max(1.5f, .34f * U1); uint32_t cc = rgba(kind == PN_MAIN ? 0xffffff : e, std::min(1.f, ea + .35f) * a); Pt q[4] = {{x, y + c + k}, {x, y + c}, {x + s, y + c + s * .42f}, {x + s, y + c + k}}; polyFill(q, 4, cc, cc); Pt q2[4] = {{x, y + c}, {x + c, y}, {x + c + s * .42f, y + s}, {x + s, y + c + s * .42f}}; polyFill(q2, 4, cc, cc); Pt q3[4] = {{x + c, y}, {x + c + k, y}, {x + c + k, y + s}, {x + c + s * .42f, y + s}}; polyFill(q3, 4, cc, cc); }   // bright bracket on the cut corner
}
static void smoked(const Pt* p, int n, float a, uint32_t edge, float ea) {   // see-through dark plate of the play screen, thin cyan line round it
  const float U1 = SH / 100.f; polyFill(p, n, rgba(0x16262d, a), rgba(0x0a1519, a)); polyLine(p, n, std::max(1.f, .16f * U1), rgba(edge, ea));
}
static void smokedBar(float x, float y, float w, float h, float a = .72f) {   // black HUD tag with slanted ends
  const float s = std::min(h * .34f, 2.f * SH / 100.f); Pt p[4] = {{x + s, y}, {x + w, y}, {x + w - s, y + h}, {x, y + h}}; polyFill(p, 4, rgba(0x0c1317, a), rgba(0x05090b, a)); polyLine(p, 4, std::max(1.f, .16f * SH / 100.f), rgba(C_CYAN, .55f * std::min(1.f, a * 1.4f)));
}
static void chevrons(float cx, float cy, float s, int dir, uint32_t c, int count = 2) {   // dir 0 up, 1 down, 2 left, 3 right; s = half width
  const float ang[4] = {0, PI_, -PI_ * .5f, PI_ * .5f}; UiTilt T(cx, cy, ang[dir]); const float t = s * .36f, h = s * .62f, gap = s * .72f, y0 = cy - (count - 1) * gap * .5f - h * .28f;
  for (int k = 0; k < count; k++) { float y = y0 + k * gap; Pt a[4] = {{cx, y - h * .5f}, {cx, y - h * .5f + t}, {cx - s, y + h * .5f + t}, {cx - s, y + h * .5f}}, b[4] = {{cx, y - h * .5f}, {cx + s, y + h * .5f}, {cx + s, y + h * .5f + t}, {cx, y - h * .5f + t}}; 
    Pt ar[4] = {a[0], a[1], a[2], a[3]}; polyFill(ar, 4, c, c); polyFill(b, 4, c, c); }
}
