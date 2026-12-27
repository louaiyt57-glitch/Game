// ---- per-map look: sun, colour grade, procedural sky dome (gradient, sun, clouds, stars, far mountains / skyline)
// Included from world.inc after MAPS. One MapFx per map, same order as MAPS.
struct MapFx {
  V3 sun;                                   // direction toward the sun / moon
  uint32_t shT, hiT; float con, vib, bloom, expo, vig;   // grade: shadow tint, highlight tint, contrast, vibrance, bloom, exposure, vignette
  float cloud, cloudH; uint32_t cloudLit, cloudDark; float stars;
  int mount; uint32_t mountC; float mountH;  // horizon silhouette: 0 none, 1 alpine, 2 skyline, 3 dunes, 4 volcano, 5 spires
  uint32_t disc; float discR; float haze; float thr;   // sun disc colour, radius (rad), horizon haze 0..1, bloom threshold
  bool win;                                 // lit windows on the skyline
};
static const MapFx MAPFX[] = {
  /*0 Highlands: soft golden hour  */ {V3(-.6f, .5f, -.62f), 0x3a4a86, 0xffd0a0, .22f, 1.25f, .9f, 1.05f, .36f, .42f, 1.f, 0xfff2e2, 0xa094b8, 0.f, 1, 0x5c6490, .075f, 0xfff0d0, .05f, .75f, 0.78f, false},
  /*1 Sahara: bright noon             */ {V3(-.45f, .78f, .2f), 0x5a4c88, 0xfff0c8, .2f, 1.2f, .7f, 1.05f, .3f, .25f, 1.f, 0xffffff, 0xb8c0d0, 0.f, 3, 0xc9a064, .06f, 0xffffff, .05f, .8f, 0.8f, false},
  /*2 Arctic: low cold sun            */ {V3(.5f, .38f, -.7f), 0x2e4a96, 0xfff4e6, .22f, 1.15f, 1.0f, 1.f, .32f, .5f, 1.f, 0xffeedd, 0x8aa4c8, 0.f, 1, 0xa8c0da, .13f, 0xfffaf0, .05f, .85f, 0.8f, false},
  /*3 Midnight: moonlight */ {V3(-.58f, .35f, -.62f), 0x223240, 0xe4ebf4, .20f, .98f, 1.1f, 1.22f, .42f, .30f, .8f, 0x74828e, 0x141b22, 1.f, 1, 0x1b2831, .085f, 0xeef2fa, .030f, .75f, 0.7f, false},
  /*4 Ember: ash-darkened dusk */ {V3(.35f, .28f, .75f), 0x2a2430, 0xffc498, .26f, 1.15f, 1.0f, 1.04f, .45f, .6f, .85f, 0xb09482, 0x2c2422, 0.f, 4, 0x2a2220, .14f, 0xffc090, .05f, .8f, 0.65f, false},
  /*5 Sunset */ {V3(.55f, .22f, -.8f), 0x2c3c68, 0xffc894, .22f, 1.15f, 1.15f, 1.04f, .34f, .5f, 1.f, 0xffd0a8, 0x6a6276, 0.f, 1, 0x4c4a5a, .10f, 0xffe0b4, .05f, .8f, 0.68f, false},
  /*6 Gauntlet: cold overcast morning */ {V3(-.35f, .7f, .5f), 0x2c4258, 0xf2f2ea, .24f, 1.08f, .8f, 1.03f, .36f, .75f, .95f, 0xdce0e0, 0x66707a, 0.f, 1, 0x566068, .10f, 0xffffff, .045f, .85f, 0.8f, false},
  /*7 Badlands: hot dusty afternoon */ {V3(.55f, .45f, .7f), 0x4a3a5c, 0xfff0d4, .2f, 1.12f, .8f, 1.03f, .3f, .3f, 1.f, 0xfff4e6, 0xb0a09c, 0.f, 1, 0x9a6a54, .07f, 0xffffff, .045f, .75f, 0.8f, false},
  /*8 Sea Island: clear day           */ {V3(-.55f, .62f, .45f), 0x2c52a0, 0xfff2dc, .18f, 1.2f, .8f, 1.03f, .28f, .62f, 1.f, 0xffffff, 0x9db4d0, 0.f, 1, 0x5a7a9c, .06f, 0xfffbe8, .04f, .8f, 0.8f, false}};

static float fxHash(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffffffu) / 16777216.f; }
static float fxNoise(float x, float y) {
  int xi = (int)std::floor(x), yi = (int)std::floor(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  return lerpf(lerpf(fxHash(xi, yi), fxHash(xi + 1, yi), fx), lerpf(fxHash(xi, yi + 1), fxHash(xi + 1, yi + 1), fx), fy);
}
static float fxFbm(float x, float y, int oct) { float a = .5f, s = 0, n = 0; for (int i = 0; i < oct; i++) { s += a * fxNoise(x, y); n += a; x = x * 2.03f + 17.1f; y = y * 2.03f + 9.7f; a *= .5f; } return s / n; }
static float fxSmooth(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }

// horizon silhouette: returns the ridge height (as sine of elevation) at azimuth th for the given layer (0 = far, 1 = near); *lit = 0..1 window glow
static float fxRidge(int type, float H, float th, int layer, float* lit) {
  *lit = 0; const float T = 6.2831853f; float u = th / T; float lay = layer ? 1.f : .62f;
  switch (type) {
    case 1: { float a = 0, am = .5f, fr = 5; for (int o = 0; o < 6; o++) { int P = (int)fr; float x = u * P, n = 0; { int xi = (int)std::floor(x); float t = x - xi; t = t * t * (3 - 2 * t); n = lerpf(fxHash(((xi % P) + P) % P, 40 + o * 7 + layer * 91), fxHash((((xi + 1) % P) + P) % P, 40 + o * 7 + layer * 91), t); } n = o < 4 ? 1.f - std::fabs(n * 2 - 1) : n; a += am * n; am *= .52f; fr *= 2.17f; } return H * lay * (.18f + 1.05f * std::pow(a, 1.5f)); }   // real ranges: ridged noise, sharp summits and broken shoulders
    case 9: { float s = .5f * std::sin(th * 3 + 1.3f + layer * 2.1f) + .3f * std::sin(th * 7 + .4f + layer) + .16f * std::sin(th * 13 + 2.2f - layer) + .05f * std::sin(th * 29 + .7f) + .012f * std::sin(th * 61 + layer);   // calm painted ranges: big shapes, little jitter
      return H * lay * (1.15f - std::fabs(s) * 1.2f + .05f); }
    case 2: { int N = layer ? 150 : 96; float f = u * N; int c = (int)std::floor(f); float fr = f - c, r = fxHash(c, 7 + layer * 31), r2 = fxHash(c, 91 + layer);
      float h = H * lay * (.22f + .78f * r * r); if (r2 > .93f) h *= 1.5f;   // a few towers
      if (fr < .06f || fr > .94f) return 0;   // streets between blocks
      return h; }
    case 3: { float s = .5f + .3f * std::sin(th * 2 + .3f + layer) + .2f * std::sin(th * 5 + 1.7f) + .1f * std::sin(th * 11 + layer * 3); return H * lay * s * .9f; }
    case 4: { float h = 0; for (int k = 0; k < 3; k++) { float c0 = (k * 2.1f + .7f + layer * 1.3f), d = std::fabs(std::remainder(th - c0, T)), w = .42f - k * .06f; float cone = 1.f - d / w; if (cone > 0) { cone = std::min(cone * 1.1f, .93f); if (k == 0) cone = std::min(cone, .86f); h = std::max(h, cone * H * (k == 0 ? 1.f : .62f) * lay); } }
      float hills = .3f + .12f * std::sin(th * 9 + 1.f) + .06f * std::sin(th * 21); return std::max(h, H * lay * hills * .45f); }
    case 5: { int N = layer ? 46 : 30; float f = u * N; int c = (int)std::floor(f); float fr = f - c, r = fxHash(c, 13 + layer * 7);
      float tri = 1.f - std::fabs(fr - .5f) * 2.f; return H * lay * (.18f + .82f * r) * std::pow(std::max(tri, 0.f), .75f); }
  }
  return 0;
}

// a 64x32 blurred copy of the sky with the ground colour below the horizon: what metal and water reflect
static void envFromSky(const std::vector<uint8_t>& px, int W, int Hh, const MapDef& M) {
  const int w = 64, h = 32, bx = W / w, by = Hh / h; std::vector<float> a(w * h * 3), b; V3 g = rgbV(M.hemiG) * .55f + rgbV(M.fog) * .2f;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int q = 0; q < 3; q++) { float s = 0; for (int j = 0; j < by; j++) for (int i = 0; i < bx; i++) s += px[(((size_t)(y * by + j)) * W + x * bx + i) * 4 + q]; float v = s / (bx * by * 255.f), gc = q == 0 ? g.x : q == 1 ? g.y : g.z; a[(y * w + x) * 3 + q] = lerpf(v, gc, fxSmooth(.5f, .56f, (y + .5f) / h)); }
  for (int it = 0; it < 2; it++) { b = a; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int q = 0; q < 3; q++) { float s = 0; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) s += b[(std::max(0, std::min(h - 1, y + j)) * w + (x + i + w) % w) * 3 + q]; a[(y * w + x) * 3 + q] = s / 9.f; } }
  const int N = 64; std::vector<uint8_t> o(N * N * 4, 255);   // folded onto a square the way envc() in shaders.inc looks it up
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { float u = (x + .5f) / N * 2 - 1, v = (y + .5f) / N * 2 - 1, ry = 1 - std::fabs(u) - std::fabs(v); if (ry < 0) { const float a = u, b = v; u = (1 - std::fabs(b)) * (a < 0 ? -1.f : 1.f); v = (1 - std::fabs(a)) * (b < 0 ? -1.f : 1.f); }
    const V3 r = V3(u, ry, v).norm(); float fx = std::atan2(r.z, r.x) * .1591549f; fx = (fx - std::floor(fx)) * w - .5f; const float fy = clampf(std::acos(clampf(r.y, -1.f, 1.f)) * .3183099f * h - .5f, 0.f, h - 1.001f); const int x0 = (int)std::floor(fx), y0 = (int)fy; const float tx = fx - x0, ty = fy - y0;
    for (int q = 0; q < 3; q++) { auto A = [&](int i, int j) { return a[(std::min(h - 1, j) * w + ((i % w) + w) % w) * 3 + q]; }; const float c = lerpf(lerpf(A(x0, y0), A(x0 + 1, y0), tx), lerpf(A(x0, y0 + 1), A(x0 + 1, y0 + 1), tx), ty); o[(y * N + x) * 4 + q] = (uint8_t)(255 * clampf(c * .632f * 1.05f, 0, 1)); } }
  freeTex(tEnv); tEnv = makeTex(N, N, o.data(), false, false, true);
}
static GLuint texSkyDome(const MapDef& M, const MapFx& F, float satK) {
  const int W = 1024, Hh = 512; std::vector<uint8_t> px((size_t)W * Hh * 4);
  float stc[5][3]; for (int i = 0; i < 5; i++) unpackRGB(satColor(M.sky[i], satK), stc[i]);
  static const float pos[5] = {0, .42f, .5f, .54f, 1};
  float fogc[3], disc[3], cl[3], cd[3], mc[3], sunc[3]; unpackRGB(satColor(M.fog, satK), fogc); unpackRGB(F.disc, disc); unpackRGB(F.cloudLit, cl); unpackRGB(F.cloudDark, cd); unpackRGB(F.mountC, mc); unpackRGB(M.sunC, sunc);
  const V3 sd = F.sun.norm(); const float T = 6.2831853f;
  for (int y = 0; y < Hh; y++) {
    float v = (y + .5f) / Hh, phi = v * PI_, ey = std::cos(phi), sp = std::sin(phi);
    int k = 0; while (k < 3 && v > pos[k + 1]) k++; float kf = clampf((v - pos[k]) / (pos[k + 1] - pos[k]), 0, 1);
    for (int x = 0; x < W; x++) {
      float u = (x + .5f) / W, th = u * T; V3 dir(sp * std::cos(th), ey, sp * std::sin(th));
      float c[3]; for (int q = 0; q < 3; q++) c[q] = lerpf(stc[k][q], stc[k + 1][q], kf);
      float hz = std::exp(-std::fabs(ey) * 6.5f) * F.haze; for (int q = 0; q < 3; q++) c[q] = lerpf(c[q], fogc[q], clampf(hz, 0, 1));
      if (ey < 0) { float b = clampf(.6f - ey * 5.f, 0, 1); for (int q = 0; q < 3; q++) c[q] = lerpf(c[q], fogc[q], b); }
      float sdot = clampf(dir.dot(sd), -1, 1);
      // stars
      float cov = 0;
      if (ey > .015f && F.cloud > .01f) {   // thin high clouds, combed out by the wind (the big cumulus heaps are real volume, see clouds.inc)
        float px_ = dir.x / (ey + .16f), pz = dir.z / (ey + .16f), wa = fxFbm(px_ * .55f + 3.f, pz * .55f + 9.f, 3) - .5f;
        float d = fxFbm(px_ * .55f + pz * .35f + wa * 1.6f + 11.7f, pz * 2.1f - px_ * .8f + wa * 2.4f + 3.1f, 5) * .6f + fxFbm(px_ * .8f + 31.f, pz * .8f + 7.f, 4) * .4f, t0 = .66f - F.cloud * .30f;
        cov = std::pow(fxSmooth(t0, t0 + .34f, d), 1.3f) * fxSmooth(.03f, .30f, ey) * .62f;
        if (cov > .002f) { float lit = .62f + .38f * fxSmooth(t0 + .3f, t0, d), rim = std::pow(std::max(sdot, 0.f), 5.f) * .45f; for (int q = 0; q < 3; q++) c[q] = lerpf(c[q], std::min(1.2f, lerpf(cd[q], cl[q], lit) * F.cloudH + disc[q] * rim), cov); }
      }
      if (false && F.stars > 0 && ey > .02f) { float r = fxHash(x, y), th_ = 1.f - .0040f * F.stars; if (r > th_) { float b = (r - th_) / (.0040f * F.stars); b = (.12f + .75f * b * b * b) * fxSmooth(.02f, .3f, ey) * (1 - cov); for (int q = 0; q < 3; q++) c[q] = std::min(1.f, c[q] + b); } }
      if (F.stars > 0 && ey > 0) {   // the Milky Way: a faint, broken band of light across the sky (single stars are drawn sharp by the sky shader)
        const V3 ax = V3(.55f, .45f, .70f).norm(); const float b = dir.dot(ax), al = std::atan2(dir.x * ax.z - dir.z * ax.x, dir.y), n1 = fxFbm(al * 3.f + 5.f, b * 9.f + 3.f, 5), n2 = fxFbm(al * 7.f + 31.f, b * 26.f + 11.f, 4), k = std::exp(-b * b * 26.f) * fxSmooth(.30f, .72f, n1) * (1.f - .75f * std::exp(-b * b * 420.f) * fxSmooth(.40f, .62f, n2)) * fxSmooth(.02f, .35f, ey) * (1 - cov);
        c[0] += .115f * k; c[1] += .125f * k; c[2] += .145f * k; }
      // (the sun disc and its glow are added by the sky shader, in HDR)
      float land = 0;
      // far + near silhouette layers
      if (F.mount) for (int layer = 0; layer < 2; layer++) {
        float lit; float h = fxRidge(F.mount, F.mountH, th, layer, &lit);
        float cov = fxSmooth(-.0035f, .0035f, h - ey); land = std::max(land, cov);   // anti-aliased silhouette (a texel row is ~.006 rad)
        if (cov > 0) {
          float base = layer ? .0f : .5f; float m[3]; for (int q = 0; q < 3; q++) m[q] = lerpf(mc[q], fogc[q], layer ? .42f : .68f);
          float edge = fxSmooth(0, h * .9f, ey);   // fades into the haze at the horizon
          float c0[3] = {c[0], c[1], c[2]};
          { // light and shade on gullies and faces, snow high up, everything sinking into haze toward its foot
            const float nx = u * 30.f, ny = (h - ey) * 60.f;   // broad folds only: the band is a few texels high, finer gullies turned into grey streaks along the horizon
            auto gul = [&](float a) { return std::fabs(fxFbm(a + ny * .35f, ny * .55f + layer * 9.f, 4) - .5f) * 2.f; }; const float g0 = gul(nx - .35f), g1 = gul(nx + .35f), sunSide = std::sin(th) * sd.x - std::cos(th) * sd.z, sh = clampf(.62f + (g1 - g0) * 1.2f * (sunSide > 0 ? 1.f : -1.f) + .18f * clampf(-dir.x * sd.x - dir.z * sd.z, -1.f, 1.f), .28f, 1.15f);
            const float snow = F.mount == 1 ? fxSmooth(.42f, .75f, ey / F.mountH + (g0 - .3f) * .5f) * .8f : 0.f; for (int q = 0; q < 3; q++) { float col = m[q] * (.60f + .55f * sh); col = lerpf(col, std::min(1.f, (.62f + .38f * sh) * lerpf(sunc[q], 1.f, .5f) * (.35f + .65f * fogc[q] / std::max(.2f, std::max(fogc[0], std::max(fogc[1], fogc[2]))) )) * (F.stars > .5f ? .4f : 1.f), snow * (layer ? .75f : .5f)); c[q] = lerpf(lerpf(c0[q], fogc[q], .5f), col, edge * (layer ? .50f : .32f)); } }
          (void)edge;
          if (F.mount == 2 && F.win && layer && ey > .004f) { int N = 150; float f = u * N; int cc2 = (int)std::floor(f); float fr = f - cc2; float cx = std::floor(fr * 6.f), cy = std::floor(ey * 2400.f);
            if (fxHash((int)cx + cc2 * 13, (int)cy) > .62f && fr > .12f && fr < .88f && std::fmod(fr * 6.f, 1.f) > .25f && std::fmod(ey * 2400.f, 1.f) > .3f) { float wb = .55f + .45f * fxHash((int)cx + cc2, (int)cy + 5); c[0] = lerpf(c[0], 1.f, wb * .8f); c[1] = lerpf(c[1], .86f, wb * .7f); c[2] = lerpf(c[2], .55f, wb * .5f); } }
          if (F.mount == 4 && ey > h * .86f && h > F.mountH * .5f) { float g = fxSmooth(.86f, 1.f, ey / h); c[0] = lerpf(c[0], 1.f, g * .9f); c[1] = lerpf(c[1], .45f, g * .8f); c[2] = lerpf(c[2], .1f, g * .5f); }
          (void)base; for (int q = 0; q < 3; q++) c[q] = lerpf(c0[q], c[q], cov);
        }
      }
      uint8_t* o = &px[((size_t)y * W + x) * 4]; for (int q = 0; q < 3; q++) o[q] = (uint8_t)(clampf(c[q], 0, 1) * 255 + .5f); o[3] = (uint8_t)(255 * clampf((1.f - land) * (1.f - cov * .8f), 0, 1));
    }
  }
  envFromSky(px, W, Hh, M);
  GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, Hh, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return t;
}
