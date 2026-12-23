// ---- chlook.inc (owner: graphics): the chapters' own look on top of the maps, the painted chapter-card backdrops, the boss portraits.
// Included after ui.inc. Calm on the eyes everywhere: grades lower saturation rather than raise it, nights keep lifted shadows, nothing flickers.

// ---------- chapter look: one light grade per chapter (and per map inside it), applied after applyMap() by the campaign (fx.inc: envFromMap)
//   1 GOLDEN FRONTIER  warm daylight; Sunset Valley stays a (softer, more golden) sunset for the chapter's end
//   2 STORM WASTES     hazy bright desert; crisp cold light on Frostbite (snow no longer blown out)
//   3 FIRE RING        smoky warm dusk: amber-brown haze instead of raw orange and magenta
//   4 NIGHT CITADEL    moonlit night: soft violet-blue moonlight, lifted shadows, no deep black, readable ground and jets
static LookMod chLookFor(int ch, int mi) {
  LookMod L; L.on = true;
  switch (ch) {
    case 0:   // warm day
      L.sat = .94f; L.tint = 0xfff0dc; L.tintK = .08f; L.vib = .96f; L.tSat = .95f; L.hiT = 0xffe8c8; L.hiK = .15f;
      if (mi == 8) { L.sat = .84f; L.tintK = .14f; L.tSat = .8f; L.tTint = 0xfff0d8; L.tTintK = .08f; L.expo = .98f; L.vib = .92f; L.hazeK = 1.1f; }   // Archipelago: less cyan glare, a warmer sea
      if (mi == 5) { L.sat = .8f; L.tint = 0xffc080; L.tintK = .22f; L.tSat = .86f; L.tTint = 0xffd8a8; L.tTintK = .1f; L.vib = .9f; L.hazeK = 1.15f; L.hiT = 0xffc890; L.hiK = .2f; L.sunTo = 0xffb060; L.sunK = .3f; L.bloom = .85f; }   // Sunset Valley: golden sunset, less magenta
      break;
    case 1:   // wind and weather
      if (mi == 2) {   // Frostbite: crisp cold light
        L.sat = .95f; L.tint = 0xdce8ff; L.tintK = .1f; L.con = .04f; L.expo = .92f; L.hazeK = .75f; L.fogDK = .85f; L.bloom = .8f; L.thr = .06f;
        L.shT = 0x3a5ab8; L.shK = .35f; L.hiT = 0xfff8f0; L.hiK = .2f; L.tGain = .88f; L.tTint = 0xd8e6ff; L.tTintK = .14f; L.sunTo = 0xfff4e8; L.sunK = .3f;
      } else {         // Dune Sea (and the rest): hazy bright desert
        L.sat = .88f; L.tint = 0xfff0d8; L.tintK = .12f; L.hazeK = 1.35f; L.fogDK = 1.08f; L.con = -.03f; L.vib = .92f; L.expo = 1.01f; L.bloom = 1.1f;
        L.tSat = .9f; L.tTint = 0xfff0dc; L.tTintK = .06f; L.hiT = 0xfff0d8; L.hiK = .2f; L.shT = 0x6a5c90; L.shK = .2f;
      }
      break;
    case 2:   // smoky warm dusk
      L.sat = .7f; L.tint = 0xd8a070; L.tintK = .25f; L.lift = 0x3a2e32; L.liftK = .26f; L.hazeK = 1.3f; L.fogDK = 1.06f; L.vib = .84f; L.bloom = .8f; L.con = -.02f;
      L.tSat = .78f; L.tTint = 0xe0b088; L.tTintK = .14f; L.tLiftK = .12f; L.shT = 0x4a3048; L.shK = .3f; L.hiT = 0xffc890; L.hiK = .2f; L.sunTo = 0xffb070; L.sunK = .3f; L.cloud = .45f; L.wsat = .88f;
      if (mi == 7) { L.sat = .6f; L.tint = 0xd09068; L.tintK = .38f; L.tSat = .62f; L.tTint = 0xd8a078; L.tTintK = .3f; L.sunTo = 0xffc090; L.sunK = .45f; L.waterTo = 0xc8805c; L.waterK = .65f; L.liftK = .34f; }   // Razor Badlands: crimson and magenta pulled to amber
      break;
    default:  // moonlit night
      L.sat = .5f; L.tint = 0x8a98dc; L.tintK = .52f; L.lift = 0x2c3458; L.liftK = .38f; L.skyGain = 1.1f; L.hemiIK = 1.3f; L.sunIK = 1.15f; L.sunTo = 0xdce4ff; L.sunK = .6f; L.sunUp = .08f;
      L.expo = 1.05f; L.vib = .85f; L.bloom = .7f; L.thr = .05f; L.con = -.04f; L.vig = .8f; L.stars = 1.f; L.wsat = .72f;
      L.tSat = .62f; L.tTint = 0x98a0d8; L.tTintK = .26f; L.tLiftK = .24f; L.tGain = .98f; L.waterTo = 0x5a8ac8; L.waterK = .35f; L.shT = 0x3a3e88; L.shK = .3f; L.hiT = 0xe0e4ff; L.hiK = .3f;
      if (mi == 6) { L.tint = 0x90a8d8; L.tTint = 0x98acd8; L.tTintK = .3f; }   // The Gauntlet: acid teal becomes moonlit blue
      break;
  }
  return L;
}
static void portraitsFree();
static void chapterLook(int ch) {
  portraitsFree();   // a run starts: the menu screens with portraits are closed
  if (curMapIdx < 0) return; ch = std::max(0, std::min((int)CH_N - 1, ch));
  const int key = ch * 16 + curMapIdx; if (gLookKey == key) return;   // already graded (same chapter, same map): nothing to rebuild
  envFromMap(curMapIdx, chLookFor(ch, curMapIdx), key);
}

// ---------- chapter card backdrop: a painted 2D scene (soft gradient sky, the chapter's far ridges, slow drifting clouds). Text is drawn on top by the menus.
struct CardPal { uint32_t top, mid, hor, gnd0, gnd1, far, nearC, ink, sun, cloudL, cloudD; float sunX, sunY, sunR; int farType, nearType; float farH, nearH; bool stars, moon; };
static const CardPal CARDS[CH_N + 1] = {
  {0x3c6aa4, 0x92b6d6, 0xf4d6a8, 0x6a8a54, 0x41603e, 0x8e98bc, 0x5c7c52, 0x262a3a, 0xfff0c8, 0xfff8ee, 0xc4b8cc, .74f, .5f, .05f, 1, 3, .19f, .09f, false, false},   // golden frontier: warm day, green hills
  {0x4a88c2, 0xb2d0e8, 0xf0e2c6, 0xd8b47c, 0xb08a58, 0xb4c6dc, 0xd6ae76, 0x34384a, 0xffffff, 0xffffff, 0xc8d0dc, .3f, .22f, .045f, 1, 3, .22f, .07f, false, false},   // storm wastes: icy peaks over pale dunes
  {0x2e2430, 0x6a4038, 0xe09a64, 0x4a3430, 0x2e2224, 0x564046, 0x3a2c2e, 0x1e1418, 0xffb070, 0x9a7a6e, 0x5e4a4a, .62f, .56f, .055f, 4, 3, .2f, .1f, false, false},   // fire ring: smoky dusk, volcano cones
  {0x161c3e, 0x2e3668, 0x6a5e9c, 0x2c3256, 0x20264a, 0x3c4272, 0x2a3058, 0x10142c, 0xe8ecff, 0x6a7098, 0x3e4470, .72f, .2f, .04f, 5, 1, .18f, .08f, true, true},     // night citadel: moonlit spires, never black
  {0x5a8ac6, 0xb6d0e8, 0xffc896, 0x7a9a5a, 0x50704a, 0x9aa4c8, 0x6a8a58, 0x283044, 0xfff2d0, 0xffffff, 0xd8c8d4, .5f, .55f, .06f, 1, 3, .1f, .07f, false, false}};  // ending: calm sunrise, the sky is open
static void cardTri(float x0, float y0, uint32_t c0, float x1, float y1, uint32_t c1, float x2, float y2, uint32_t c2) {
  auto V = [](float x, float y, uint32_t c) { return UVert{x, y, 0, 0, (uint8_t)((c >> 16) & 255), (uint8_t)((c >> 8) & 255), (uint8_t)(c & 255), (uint8_t)((c >> 24) & 255)}; };
  uvRect.push_back(V(x0, y0, c0)); uvRect.push_back(V(x1, y1, c1)); uvRect.push_back(V(x2, y2, c2));
}
static void cardGrad(float x, float y, float w, float h, uint32_t ct, uint32_t cb) {   // vertical gradient band
  cardTri(x, y, ct, x + w, y, ct, x + w, y + h, cb); cardTri(x, y, ct, x + w, y + h, cb, x, y + h, cb);
}
static void cardDisc(float cx, float cy, float r, uint32_t cc, uint32_t ce, int seg = 20) {
  for (int i = 0; i < seg; i++) { float a0 = i * 6.2831853f / seg, a1 = (i + 1) * 6.2831853f / seg;
    cardTri(cx, cy, cc, cx + std::cos(a0) * r, cy + std::sin(a0) * r, ce, cx + std::cos(a1) * r, cy + std::sin(a1) * r, ce); }
}
static void cardCloud(float x, float y, float s, uint32_t lit, uint32_t dark, uint32_t ink, float a, int seed) {   // flat-bottomed cartoon cloud on the line y: ink rim, shaded belly, lit top
  float px[6], py[6], pr[6]; int n = 4 + seed % 3;
  for (int i = 0; i < n; i++) { float t = (i / (float)(n - 1) - .5f) * 2.f; pr[i] = s * (.36f + .3f * (1.f - t * t)) * (.85f + .3f * fxHash(seed, i)); px[i] = x + t * s * 1.05f; py[i] = y - pr[i] * .62f; }
  const float lw = std::max(1.f, s * .05f), bx0 = px[0], bx1 = px[n - 1], bh = s * .22f;
  for (int i = 0; i < n; i++) cardDisc(px[i], py[i], pr[i] + lw, rgba(ink, .3f * a), rgba(ink, .3f * a), 18);
  cardGrad(bx0, y - bh, bx1 - bx0, bh + lw, rgba(ink, .3f * a), rgba(ink, .3f * a));
  for (int i = 0; i < n; i++) cardDisc(px[i], py[i], pr[i], rgba(dark, a), rgba(dark, a), 18);
  cardGrad(bx0, y - bh, bx1 - bx0, bh, rgba(dark, a), rgba(dark, a));   // the flat belly between the puffs
  for (int i = 0; i < n; i++) { float r = pr[i] * .8f; cardDisc(px[i] - pr[i] * .06f, py[i] - pr[i] * .2f, r, rgba(lit, a), rgba(lit, a), 18); }   // lit tops: the shaded belly shows below
}
// a ridge line across the card: type as fx.inc's horizon silhouettes (1 alpine, 3 dunes, 4 volcano, 5 spires); base = y of the horizon line, H = height in pixels
static void cardRidge(int type, float base, float H, float bottom, uint32_t ctop, uint32_t cbot, uint32_t ink, float a, int layer, float phase) {
  const int N = 120; float W = (float)SW, lw = std::max(1.f, U * .22f), py = 0, px = 0;
  for (int i = 0; i <= N; i++) {
    float u = i / (float)N, th = (u * .55f + phase) * 6.2831853f, lit; float h = fxRidge(type, 1.f, th, layer, &lit);
    float x = u * W, y = base - h * H;
    if (i > 0) { cardTri(px, py, rgba(ctop, a), x, y, rgba(ctop, a), x, bottom, rgba(cbot, a)); cardTri(px, py, rgba(ctop, a), x, bottom, rgba(cbot, a), px, bottom, rgba(cbot, a));
      cardTri(px, py - lw * .5f, rgba(ink, .42f * a), x, y - lw * .5f, rgba(ink, .42f * a), x, y + lw * .5f, rgba(ink, .42f * a));   // soft pen line along the ridge
      cardTri(px, py - lw * .5f, rgba(ink, .42f * a), x, y + lw * .5f, rgba(ink, .42f * a), px, py + lw * .5f, rgba(ink, .42f * a)); }
    px = x; py = y;
  }
}
static void drawChapterCard(int ch, float t, float a) {
  ch = std::max(0, std::min((int)CH_N, ch)); const CardPal& P = CARDS[ch]; const float W = (float)SW, Hh = (float)SH, hz = Hh * .64f;
  a = clampf(a, 0, 1);
  // sky: top -> middle -> horizon glow, then the ground under the ridges
  cardGrad(0, 0, W, hz * .55f, rgba(P.top, a), rgba(P.mid, a)); cardGrad(0, hz * .55f, W, hz * .45f, rgba(P.mid, a), rgba(P.hor, a));
  cardGrad(0, hz, W, Hh - hz, rgba(P.gnd0, a), rgba(P.gnd1, a));
  if (P.stars) for (int i = 0; i < 70; i++) { float sx = fxHash(i, 3) * W, sy = fxHash(i, 7) * hz * .7f, sr = std::max(1.f, U * (.12f + .16f * fxHash(i, 11))); cardDisc(sx, sy, sr, rgba(0xf0f2ff, (.35f + .4f * fxHash(i, 13)) * a), rgba(0xf0f2ff, 0), 6); }
  // sun / moon: soft halo, then the disc (the moon gets a quiet crescent shade)
  { float sx = P.sunX * W, sy = P.sunY * Hh, r = P.sunR * Hh;
    cardDisc(sx, sy, r * 7.f, rgba(P.sun, .16f * a), rgba(P.sun, 0), 28); cardDisc(sx, sy, r * 3.f, rgba(P.sun, .22f * a), rgba(P.sun, 0), 24);
    cardDisc(sx, sy, r, rgba(P.sun, .95f * a), rgba(P.sun, .95f * a), 28);
    if (P.moon) cardDisc(sx + r * .38f, sy - r * .2f, r * .82f, rgba(P.mid, .55f * a), rgba(P.mid, .55f * a), 24); }
  // far ridges, slow clouds between the layers, near ridges
  const float drift = t * .006f;   // the ridges hardly move; clouds drift a little faster
  cardRidge(P.farType, hz, Hh * P.farH, hz + Hh * .06f, mixC(P.far, P.hor, .25f), mixC(P.far, P.hor, .55f), P.ink, a, 0, .13f + drift * .2f);
  for (int i = 0; i < 4; i++) {
    float s = Hh * (.05f + .03f * fxHash(i + ch * 7, 1)), sp = W * (.008f + .006f * fxHash(i, 5)), span = W + s * 4.f;
    float x = std::fmod(fxHash(i + ch * 3, 2) * span + t * sp, span) - s * 2.f, y = Hh * (.14f + .26f * fxHash(i + ch, 9));
    cardCloud(x, y, s, P.cloudL, P.cloudD, P.ink, a * (ch == 3 ? .7f : .92f), i + ch * 5);
  }
  cardRidge(P.nearType, hz + Hh * .05f, Hh * P.nearH, Hh, P.nearC, P.gnd1, P.ink, a, 1, .41f + drift * .5f);
  // a soft shade at the top keeps the title readable; a light vignette frames the card
  cardGrad(0, 0, W, Hh * .45f, rgba(0x0a0e1c, .22f * a), rgba(0x0a0e1c, 0)); cardGrad(0, Hh * .8f, W, Hh * .2f, rgba(0x0a0e1c, 0), rgba(0x0a0e1c, .28f * a));
}

// ---------- boss portraits: bossDrawPreview rendered once into a small RGBA texture with ink outlines, built lazily (one per frame), at most PORTRAIT_MAX alive.
static const int PORTRAIT_MAX = 5, PORT_PX = 128, PORT_SS = 2;   // 128 x 128 texture, drawn at 2x and filtered down
struct Portrait { int id = -1; GLuint tex = 0; float used = -1e9f; };
static Portrait gPort[PORTRAIT_MAX]; static GLuint gPortProg = 0; static float gPortFrameT = -1e9f; static bool gPortBuilt = false;
static const char* PORT_FS =   // 2x2 down-filter of the render, pen line where the stored distance jumps (inside and on the silhouette), straight alpha
  "precision mediump float;uniform sampler2D u_tex;uniform vec2 u_scr;varying vec2 v_uv;varying vec4 v_col;\n"
  "float zz(vec2 p){float a=texture2D(u_tex,p).a;return a>.003?a:1.0;}\n"
  "void main(){vec2 t=vec2(1.0/256.0);vec4 c0=texture2D(u_tex,v_uv+t*vec2(-.5,-.5)),c1=texture2D(u_tex,v_uv+t*vec2(.5,-.5)),c2=texture2D(u_tex,v_uv+t*vec2(-.5,.5)),c3=texture2D(u_tex,v_uv+t*vec2(.5,.5));\n"
  " float k0=step(.003,c0.a),k1=step(.003,c1.a),k2=step(.003,c2.a),k3=step(.003,c3.a);float n=k0+k1+k2+k3;vec3 col=(c0.rgb*k0+c1.rgb*k1+c2.rgb*k2+c3.rgb*k3)/max(n,.001);\n"
  " float zc=zz(v_uv),zl=zz(v_uv-vec2(t.x*1.5,0.0)),zr=zz(v_uv+vec2(t.x*1.5,0.0)),zu=zz(v_uv-vec2(0.0,t.y*1.5)),zd=zz(v_uv+vec2(0.0,t.y*1.5));\n"
  " float e=max(abs(zl+zr-2.0*zc),abs(zu+zd-2.0*zc));float ink=smoothstep(.01,.03,e);vec3 ic=vec3(.11,.1,.16);\n"
  " gl_FragColor=vec4(mix(n>.0?col:ic,ic,ink*.85),max(n*.25,ink*.9));}\n";
static int chlookAlive() { int n = 0; for (const Portrait& p : gPort) if (p.tex) n++; return n; }
static void portraitsFree() { for (Portrait& p : gPort) { if (p.tex) glDeleteTextures(1, &p.tex); p = Portrait(); } }
static void chlookForgetGl() { for (Portrait& p : gPort) p = Portrait(); gPortProg = 0; }
static GLuint portraitBuild(int id) {
  const int N = PORT_PX * PORT_SS;
  if (!gPortProg) { gPortProg = makeProg(UVS, PORT_FS); glBindAttribLocation(gPortProg, 0, "a_pos"); glBindAttribLocation(gPortProg, 1, "a_uv"); glBindAttribLocation(gPortProg, 2, "a_col"); glLinkProgram(gPortProg); }
  // 1) the model into a temporary 256 x 256 target: colour + distance in alpha (as the world pass), cleared to alpha 0
  GLuint rt, rd, rf; glGenTextures(1, &rt); glBindTexture(GL_TEXTURE_2D, rt); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, N, N, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenRenderbuffers(1, &rd); glBindRenderbuffer(GL_RENDERBUFFER, rd); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, N, N);
  glGenFramebuffers(1, &rf); glBindFramebuffer(GL_FRAMEBUFFER, rf); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt, 0); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rd);
  glViewport(0, 0, N, N); glClearColor(0, 0, 0, 0); glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
  // the model is about 1 unit across: draw it 100 units wide 230 units away, so its depth steps are large enough for the ink pass, from the front, a little left and above
  const float K = 114.f; V3 eye = V3(-.42f, .3f, -1.f).norm() * 230.f, at(0, 0, 0); M4 vp = mul(mPersp(28.f, 1.f, 60.f, 420.f), mLookAt(eye, at, V3(0, 1, 0))); V3 cf = (at - eye).norm();
  glUseProgram(progW); glUniformMatrix4fv(wU[U_VP], 1, GL_FALSE, vp.m); glUniform1i(wU[U_TEX], 0); glActiveTexture(GL_TEXTURE0);
  V3 hs = V3(.8f, .86f, 1.f) * 1.1f, hg = V3(.52f, .46f, .48f) * 1.05f, sc = V3(1.08f, 1.f, .9f) * 1.15f, sd = V3(-.55f, .72f, -.45f).norm(), fc = V3(.6f, .68f, .82f);
  glUniform3f(wU[U_HEMIS], hs.x, hs.y, hs.z); glUniform3f(wU[U_HEMIG], hg.x, hg.y, hg.z); glUniform3f(wU[U_SUNC], sc.x, sc.y, sc.z); glUniform3f(wU[U_SUND], sd.x, sd.y, sd.z);
  glUniform4f(wU[U_PL0], 0, 0, 0, 1); glUniform3f(wU[U_PLC0], 0, 0, 0); glUniform4f(wU[U_PL1], 0, 0, 0, 1); glUniform3f(wU[U_PLC1], 0, 0, 0);
  glUniform3f(wU[U_FOGC], fc.x, fc.y, fc.z); glUniform1f(wU[U_FOGD], 0.f); glUniform1f(wU[U_SAT], 1.08f); glUniform3f(wU[U_CAM], eye.x, eye.y, eye.z); glUniform3f(wU[U_CAMF], cf.x, cf.y, cf.z);
  glUniform1f(wU[U_TIME], 0.f); glUniform1f(wU[U_MACRO], 0.f); glUniform3f(wU[U_VX], 0.f, -1e5f, 0.f); glUniform4f(wU[U_SHI], 1.f, 0.f, 0.f, 0.f);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glEnableVertexAttribArray(3);
  bossDrawPreview(id, mScale(K, K, K), 0.f);
  // 2) down-filter + ink into the portrait texture
  GLuint pt; glGenTextures(1, &pt); glBindTexture(GL_TEXTURE_2D, pt); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, PORT_PX, PORT_PX, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pt, 0); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, 0);
  glViewport(0, 0, PORT_PX, PORT_PX); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
  glUseProgram(gPortProg); glUniform2f(uLoc(gPortProg, "u_scr"), (float)PORT_PX, (float)PORT_PX); glUniform1i(uLoc(gPortProg, "u_tex"), 0);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3);
  static std::vector<UVert> q; q.clear(); pushQ(q, 0, 0, (float)PORT_PX, (float)PORT_PX, 0, 0, 1, 1, 0xffffffff); flushBatch(q, rt);   // texture row 0 = top of the picture (as the UI draws it)
  // back to the screen as the UI expects it; the temporary target goes away at once
  glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &rf); glDeleteRenderbuffers(1, &rd); glDeleteTextures(1, &rt);
  glViewport(0, 0, SW, SH); glDepthMask(GL_TRUE); glEnable(GL_BLEND); glUseProgram(progU);
  return pt;
}
static unsigned bossPortrait(int id) {
  if (!glReady || id < 0 || id >= BOSS_N) return 0;
  if (S.t != gPortFrameT) { gPortFrameT = S.t; gPortBuilt = false; }   // a new frame: one build allowed again
  for (Portrait& p : gPort) if (p.tex && p.id == id) { p.used = S.t; return p.tex; }
  if (gPortBuilt) return 0;   // spread the cost: one new portrait per frame (the menu shows a disc meanwhile)
  Portrait* slot = nullptr;
  for (Portrait& p : gPort) if (!p.tex) { slot = &p; break; }
  if (!slot) for (Portrait& p : gPort) if (p.used < S.t && (!slot || p.used < slot->used)) slot = &p;   // least recently used, never one already drawn this frame
  if (!slot) return 0;   // more than PORTRAIT_MAX on screen at once: the rest keep their disc
  if (slot->tex) glDeleteTextures(1, &slot->tex);
  slot->tex = portraitBuild(id); slot->id = id; slot->used = S.t; gPortBuilt = true;
  return slot->tex;
}
