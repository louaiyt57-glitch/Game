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
  /*3 Neon: synth night               */ {V3(-.25f, .62f, .55f), 0x1a1070, 0xff70d0, .3f, 1.35f, 1.35f, 1.f, .45f, .35f, .8f, 0x8a4aa0, 0x1a0a30, 1.f, 1, 0x0c0620, .11f, 0xcfd8ff, .05f, .75f, 0.6f, false},
  /*4 Ember: furnace dusk             */ {V3(.35f, .28f, .75f), 0x20082a, 0xffa060, .3f, 1.3f, 1.05f, 1.f, .5f, .7f, .8f, 0x8a4a30, 0x1a0e0c, .3f, 4, 0x120808, .14f, 0xffa060, .06f, .8f, 0.6f, false},
  /*5 Metropolis: sunset              */ {V3(.55f, .22f, -.8f), 0x2a2488, 0xffa870, .26f, 1.3f, 1.3f, 1.05f, .4f, .55f, 1.f, 0xff9a70, 0x4a3068, .25f, 1, 0x120c26, .17f, 0xffd8a0, .06f, .85f, 0.62f, false},
  /*6 Gauntlet: cold steel night      */ {V3(-.35f, .7f, .5f), 0x0a2a44, 0xa0fff0, .28f, 1.25f, .95f, 1.f, .45f, .3f, .7f, 0x4a9a98, 0x082024, .6f, 5, 0x06161a, .13f, 0xe0fff8, .04f, .75f, 0.62f, false},
  /*7 Razor Maze: blood storm         */ {V3(.55f, .45f, .7f), 0x280a30, 0xff9a8a, .3f, 1.25f, 1.0f, 1.f, .5f, .6f, .8f, 0xa83048, 0x1a0610, .2f, 5, 0x14040a, .15f, 0xff6070, .05f, .75f, 0.6f, false},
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
    case 1: { float s = .5f * std::sin(th * 3 + 1.3f + layer * 2.1f) + .3f * std::sin(th * 7 + .4f + layer) + .16f * std::sin(th * 13 + 2.2f - layer) + .05f * std::sin(th * 29 + .7f) + .012f * std::sin(th * 61 + layer);   // calm painted ranges: big shapes, little jitter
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
      float sdot = clampf(dir.dot(sd), -1, 1), ang = std::acos(sdot);
      // stars
      float cov = 0;
      if (ey > .015f && F.cloud > .01f) {
        float px_ = dir.x / (ey + .2f) * 1.5f, pz = dir.z / (ey + .2f) * 1.5f; float d = fxFbm(px_ * 1.25f + 11.7f, pz * 1.25f + 3.1f, 5);
        float t0 = .74f - F.cloud * .42f; cov = fxSmooth(t0, t0 + .035f, d) * fxSmooth(.012f, .16f, ey);   // cartoon clouds: crisp, cut-paper edges
        if (cov > .002f) {
          float d2 = fxFbm((px_ + sd.x * .22f) * 1.25f + 11.7f, (pz + sd.z * .22f) * 1.25f + 3.1f, 4);
          float shade = clampf(1.f - (d2 - d) * 5.f, .2f, 1.2f); shade = .38f + .62f * fxSmooth(.5f, .62f, shade);  /* two flat tones: lit top, shaded belly */ float rim = std::pow(std::max(sdot, 0.f), 7.f) * .5f * (1 - fxSmooth(t0 + .05f, t0 + .3f, d));
          float cc[3]; for (int q = 0; q < 3; q++) cc[q] = (lerpf(cd[q], cl[q], clampf(shade, 0, 1)) * F.cloudH + disc[q] * rim * .6f);
          float fade = 1.f - fxSmooth(0.f, .22f, ey) * 0; float ah = fxSmooth(.0f, .3f, ey); float a = cov * (.7f + .3f * ah) * fade;
          float ink = fxSmooth(t0 - .004f, t0 + .012f, d) * (1.f - fxSmooth(t0 + .02f, t0 + .045f, d)) * fxSmooth(.03f, .2f, ey) * .55f;   // pen outline around each cloud
          for (int q = 0; q < 3; q++) { cc[q] = lerpf(fogc[q], cc[q], .45f + .55f * ah); c[q] = lerpf(c[q], cc[q], clampf(a, 0, 1)); c[q] = lerpf(c[q], cd[q] * .45f, ink); }
        }
      }
      if (F.stars > 0 && ey > .02f) { float r = fxHash(x >> 1, y >> 1), th_ = 1.f - .0045f * F.stars; if (r > th_) { float b = (r - th_) / (.0045f * F.stars); b = (.3f + .7f * b) * fxSmooth(.02f, .3f, ey) * (1 - cov) * (.6f + .4f * fxHash(x >> 1, (y >> 1) + 999)); for (int q = 0; q < 3; q++) c[q] = std::min(1.f, c[q] + b); } }
      // sun / moon glow and disc
      { float g = std::pow(std::max(sdot, 0.f), 7.f) * .2f + std::pow(std::max(sdot, 0.f), 60.f) * .55f; g *= (1.f - cov * .75f);
        for (int q = 0; q < 3; q++) c[q] = std::min(1.5f, c[q] + sunc[q] * g * (M.sunI > 0 ? 1.f : 0.f));
        float dsc = 1.f - fxSmooth(F.discR * .8f, F.discR, ang); dsc *= (1.f - cov * .9f);
        for (int q = 0; q < 3; q++) c[q] = lerpf(c[q], disc[q] * 1.25f, dsc); }
      // far + near silhouette layers
      if (F.mount) for (int layer = 0; layer < 2; layer++) {
        float lit; float h = fxRidge(F.mount, F.mountH, th, layer, &lit);
        float cov = fxSmooth(-.0035f, .0035f, h - ey);   // anti-aliased silhouette (a texel row is ~.006 rad)
        if (cov > 0) {
          float base = layer ? .0f : .5f; float m[3]; for (int q = 0; q < 3; q++) m[q] = lerpf(mc[q], fogc[q], layer ? .12f : .5f);
          float edge = fxSmooth(0, h * .9f, ey);   // fades into the haze at the horizon
          float c0[3] = {c[0], c[1], c[2]};
          for (int q = 0; q < 3; q++) { float col = lerpf(fogc[q] * .92f, m[q], edge * (layer ? 1.f : .85f)); c[q] = col; }
          { float ri = fxSmooth(h - .011f, h - .0035f, ey) * (layer ? .34f : .16f) * fxSmooth(.0f, .02f, h); for (int q = 0; q < 3; q++) c[q] = lerpf(c[q], m[q] * .5f, ri); }   // soft pen line along the painted ridge
          if (F.mount == 2 && F.win && layer && ey > .004f) { int N = 150; float f = u * N; int cc2 = (int)std::floor(f); float fr = f - cc2; float cx = std::floor(fr * 6.f), cy = std::floor(ey * 2400.f);
            if (fxHash((int)cx + cc2 * 13, (int)cy) > .62f && fr > .12f && fr < .88f && std::fmod(fr * 6.f, 1.f) > .25f && std::fmod(ey * 2400.f, 1.f) > .3f) { float wb = .55f + .45f * fxHash((int)cx + cc2, (int)cy + 5); c[0] = lerpf(c[0], 1.f, wb * .8f); c[1] = lerpf(c[1], .86f, wb * .7f); c[2] = lerpf(c[2], .55f, wb * .5f); } }
          if (F.mount == 4 && ey > h * .86f && h > F.mountH * .5f) { float g = fxSmooth(.86f, 1.f, ey / h); c[0] = lerpf(c[0], 1.f, g * .9f); c[1] = lerpf(c[1], .45f, g * .8f); c[2] = lerpf(c[2], .1f, g * .5f); }
          (void)base; for (int q = 0; q < 3; q++) c[q] = lerpf(c0[q], c[q], cov);
        }
      }
      uint8_t* o = &px[((size_t)y * W + x) * 4]; for (int q = 0; q < 3; q++) o[q] = (uint8_t)(clampf(c[q], 0, 1) * 255 + .5f); o[3] = 255;
    }
  }
  GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, Hh, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return t;
}
