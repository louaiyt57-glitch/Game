// ---------- cartoon clouds: fat puffy clusters of spheres scattered over the map at flying height, one mesh, one draw call.
// Toon light + the ink pass outline them like a drawing. Fly through one and the screen goes white and misty for a moment.
struct CloudBlob { V3 c; float r; };
static std::vector<CloudBlob> cloudBlobs; static Mesh cloudMesh; static int cloudMap = -1, cloudEpoch = -1;
static void buildClouds(int mapIdx) {
  cloudBlobs.clear(); cloudMesh = Mesh(); cloudMap = mapIdx; cloudEpoch = glEpoch;
  Rng rnd(4242 + mapIdx * 131); std::vector<Vert> v;
  const int NU = 10, NV = 6; auto P = [](float a, float b) { return V3(std::cos(a) * std::sin(b), std::cos(b), std::sin(a) * std::sin(b)); };
  int nC = 28;
  for (int k = 0; k < nC; k++) {
    float x = (rnd() * 2 - 1) * 620.f, z = (rnd() * 2 - 1) * 680.f, base = std::max(gH(x, z) + 70.f, 150.f) + rnd() * 140.f, size = 22.f + rnd() * 26.f;
    int n = 5 + (int)(rnd() * 5); float ang = rnd() * 6.283f; V3 ax(std::cos(ang), 0, std::sin(ang));
    for (int i = 0; i < n; i++) {
      float t = (i / (float)(n - 1) - .5f) * 2.f, r = size * (.55f + .45f * (1.f - std::fabs(t))) * (.8f + rnd() * .4f);   // fat in the middle, smaller at the ends
      V3 c = V3(x, base, z) + ax * (t * size * 1.6f) + V3((rnd() - .5f) * size * .5f, r * .35f + (rnd() - .2f) * size * .25f, (rnd() - .5f) * size * .5f);
      cloudBlobs.push_back({c, r});
      for (int j = 0; j < NV; j++) for (int q = 0; q < NU; q++) {
        float a0 = q * 6.2831853f / NU, a1 = (q + 1) * 6.2831853f / NU, b0 = j * PI_ / NV, b1 = (j + 1) * PI_ / NV; V3 s4[4] = {P(a0, b0), P(a1, b0), P(a1, b1), P(a0, b1)};
        int ix[6] = {0, 2, 1, 0, 3, 2};
        for (int kk : ix) { V3 n = s4[kk]; V3 p = c + V3(n.x * r, n.y * r * (n.y < 0 ? .55f : 1.f), n.z * r);   // flattened bellies
          float sh = n.y < -.2f ? .78f : 1.f; uint8_t R = (uint8_t)(255 * sh * .93f), G = (uint8_t)(255 * sh * .95f), B = (uint8_t)(255 * std::min(1.f, sh * 1.05f));
          v.push_back({p.x, p.y, p.z, n.x, n.y, n.z, 0, 0, R, G, B, 255}); }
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
  if (cloudMap != SAVE.map || cloudEpoch != glEpoch || !cloudMesh.vbo) buildClouds(SAVE.map);
  Mat m; m.vc = true; m.tint = V3(1, 1, 1); m.emis = env.hemiS * .25f; setMat(m); drawMesh(cloudMesh, M4());
}
