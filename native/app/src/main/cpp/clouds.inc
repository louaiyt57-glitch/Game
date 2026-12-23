// ---------- cartoon clouds: fat puffy clusters of spheres scattered over the map at flying height, one mesh, one draw call.
// Toon light + the ink pass outline them like a drawing. Fly through one and the screen goes white and misty for a moment.
struct CloudBlob { V3 c; float r; };
static std::vector<CloudBlob> cloudBlobs; static Mesh cloudMesh; static int cloudMap = -1, cloudEpoch = -1;
static void buildClouds(int mapIdx) {
  cloudBlobs.clear(); cloudMesh = Mesh(); cloudMap = mapIdx; cloudEpoch = glEpoch;
  Rng rnd(4242 + mapIdx * 131); std::vector<Vert> v;
  const int NU = 12, NV = 7; auto P = [](float a, float b) { return V3(std::cos(a) * std::sin(b), std::cos(b), std::sin(a) * std::sin(b)); };
  // cumulus shapes: a flat-bottomed row of puffs with a taller dome on top, floating well above normal flying height so they frame the sky
  // instead of lying on the hills (climb up to them and you can still fly through)
  int nC = 20;
  for (int k = 0; k < nC; k++) {
    float x = (rnd() * 2 - 1) * 900.f, z = (rnd() * 2 - 1) * 950.f, size = 20.f + rnd() * 22.f;
    float base = std::max(gH(x, z) + 110.f, 290.f) + rnd() * 110.f;
    float ang = rnd() * 6.283f; V3 ax(std::cos(ang), 0, std::sin(ang)), az(-ax.z, 0, ax.x);
    int n = 3 + (int)(rnd() * 3); std::vector<CloudBlob> cb;
    for (int i = 0; i < n; i++) {   // bottom row: wide, fat in the middle
      float t = (i / (float)(n - 1) - .5f) * 2.f, r = size * (.5f + .3f * (1.f - t * t)) * (.85f + rnd() * .3f);
      cb.push_back({V3(x, base, z) + ax * (t * size * (.55f + .35f * n)) + az * ((rnd() - .5f) * size * .6f) + V3(0, r * .45f, 0), r});
    }
    int m = 2 + (int)(rnd() * 2);
    for (int i = 0; i < m; i++) {   // the dome: one to three bigger puffs sitting on top
      float t = (i / (float)(m - 1) - .5f) * 1.3f, r = size * (.62f + rnd() * .26f) * (i == m / 2 ? 1.15f : 1.f);
      cb.push_back({V3(x, base, z) + ax * (t * size * 1.1f + (rnd() - .5f) * size * .3f) + az * ((rnd() - .5f) * size * .4f) + V3(0, size * .45f + r * .5f, 0), r});
    }
    for (const CloudBlob& b : cb) {
      V3 c = b.c; float r = b.r; cloudBlobs.push_back(b);
      for (int j = 0; j < NV; j++) for (int q = 0; q < NU; q++) {
        float a0 = q * 6.2831853f / NU, a1 = (q + 1) * 6.2831853f / NU, b0 = j * PI_ / NV, b1 = (j + 1) * PI_ / NV; V3 s4[4] = {P(a0, b0), P(a1, b0), P(a1, b1), P(a0, b1)};
        int ix[6] = {0, 2, 1, 0, 3, 2};
        for (int kk : ix) { V3 nn = s4[kk]; float py = c.y + nn.y * r * (nn.y < 0 ? .4f : 1.f); py = std::max(py, base + r * .08f);   // flat bellies: every puff of a cloud shares one floor
          V3 p(c.x + nn.x * r, py, c.z + nn.z * r);
          float sh = .8f + .2f * clampf((py - base) / (size * 1.5f), 0.f, 1.f); if (nn.y < -.2f) sh *= .93f;   // soft blue-grey underside, white tops
          uint8_t R = (uint8_t)(255 * sh * .95f), G = (uint8_t)(255 * sh * .97f), B = (uint8_t)(255 * std::min(1.f, sh * 1.03f));
          v.push_back({p.x, p.y, p.z, nn.x, nn.y, nn.z, 0, 0, R, G, B, 255}); }
      }
    }
  }
  cloudMesh = makeMesh(v);
}
static void updateClouds(float dt) {
  float in = 0;
  for (const CloudBlob& b : cloudBlobs) { float d = camPos.dist(b.c); if (d < b.r * 1.05f) in = std::max(in, std::min(1.f, (b.r * 1.05f - d) / (b.r * .35f))); }
  if (in > .3f && cloudIn <= .3f && S.state == 1) sWhoosh();
  cloudIn += (in - cloudIn) * std::min(1.f, dt * 8.f);
}
static void drawClouds() {
  if (curMapIdx >= 0 && (cloudMap != curMapIdx || cloudEpoch != glEpoch || !cloudMesh.vbo)) buildClouds(curMapIdx);   // the map really flown (campaign stages pick theirs)
  Mat m; m.vc = true; m.tint = V3(1, 1, 1); m.emis = env.hemiS * .3f + env.fogC * .1f; setMat(m); drawMesh(cloudMesh, M4());
}
