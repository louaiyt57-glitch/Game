// ---------- cartoon reactions
// Enemies have big eyes that follow you, blink, squint when they get hit, and pop right out of their heads when your missile comes for them.
// Comic words ("BOOM!", "POW!", "OUCH!") burst out of hits and explosions; a red edge flashes when you are hurt.
struct Pop { V3 p; char w[12]; float t = 0, dur = 1, sz = 1, rot = 0; uint32_t col = 0xffe040; };
static std::vector<Pop> pops; static float hurtT = 0, hitMarkT = 0, ouchCd = 0; static V3 hitMarkP;
static void popWord(V3 p, const char* w, uint32_t col, float sz, float dur = .95f) {
  if (pops.size() >= 10) pops.erase(pops.begin());
  Pop q; q.p = p; std::snprintf(q.w, sizeof q.w, "%s", w); q.col = col; q.sz = sz; q.dur = dur; q.rot = (frand() - .5f) * .5f; pops.push_back(q);
}
static const char* popBoom() { static const char* W[] = {"BOOM!", "KABOOM!", "POW!", "BLAM!", "WHAM!", "KRAK!"}; return W[(int)(frand() * 6) % 6]; }
static uint32_t popCol() { static const uint32_t C[] = {0xffe040, 0xffa020, 0xff5a8a, 0x5ad8ff, 0x9aff4a}; return C[(int)(frand() * 5) % 5]; }

static Mesh eyeMesh; static bool eyeBuilt = false;
static void buildEyeMesh() {
  if (eyeBuilt) return; eyeBuilt = true; std::vector<Vert> v; const int NU = 14, NV = 9;
  auto P = [](float a, float b) { return V3(std::cos(a) * std::sin(b), std::cos(b), std::sin(a) * std::sin(b)); };
  for (int j = 0; j < NV; j++) for (int i = 0; i < NU; i++) {
    float a0 = i * 6.2831853f / NU, a1 = (i + 1) * 6.2831853f / NU, b0 = j * PI_ / NV, b1 = (j + 1) * PI_ / NV; V3 q[4] = {P(a0, b0), P(a1, b0), P(a1, b1), P(a0, b1)};
    int ix[6] = {0, 2, 1, 0, 3, 2}; for (int k : ix) v.push_back({q[k].x, q[k].y, q[k].z, q[k].x, q[k].y, q[k].z, 0, 0, 255, 255, 255, 255});
  }
  eyeMesh = makeMesh(v);
}
// 0 calm, ~.35 worried (your guns have locked on), 1 terrified (a missile is flying at it)
static void updateEyes(float dt) {
  hurtT = std::max(0.f, hurtT - dt); hitMarkT = std::max(0.f, hitMarkT - dt); ouchCd -= dt;
  for (auto& q : pops) q.t += dt; pops.erase(std::remove_if(pops.begin(), pops.end(), [](const Pop& q) { return q.t >= q.dur; }), pops.end());
  Enemy* scared = nullptr; float best = 1e9f;
  if (ms.on) for (Enemy& e : enemies) { if (!e.alive) continue; V3 d = e.p - ms.p; float dl = d.len(); if (dl < 1e-3f || dl > 340.f) continue; if (ms.d.dot(d * (1.f / dl)) > .8f && dl < best) { best = dl; scared = &e; } }
  for (Enemy& e : enemies) {
    if (!e.alive) continue;
    float tgt = &e == scared ? 1.f : (lockOn && lockPos.dist(e.p) < e.R + 2.f ? .35f : 0.f);
    if (tgt > .9f && !e.shocked) { e.shocked = true; e.eyeV += 16.f; popWord(e.p + e.up * (e.R * 1.2f), "!!", 0xffe040, .8f, .8f); }
    if (tgt < .5f) e.shocked = false;
    e.eyeK += (tgt - e.eyeK) * std::min(1.f, dt * 9.f);
    float want = e.shocked ? 1.f : 0.f; e.eyeV += ((want - e.eyeP) * 190.f - e.eyeV * 6.5f) * dt; e.eyeP += e.eyeV * dt;   // springy: overshoots, wobbles, settles
    e.blink -= dt; if (e.blink < -.12f) e.blink = 1.8f + frand() * 3.f;
  }
}
static void drawEyes(const Enemy& e) {
  buildEyeMesh(); const bool jet = e.type == EN_JET;
  float k = jet ? (e.var == 2 ? 1.25f : 1.f) : .8f, r = 1.05f * k * (1.f + .75f * e.eyeK);   // eye radius grows with fear
  V3 base = jet ? e.p + e.fwd * (2.4f * k) + e.up * (1.7f * k) : e.p + e.fwd * (2.2f * k) + e.up * (.9f * k);
  float pop = std::max(-.3f, e.eyeP) * 2.4f * k, sq = (e.flashT > 0 || e.blink < 0) ? .22f : 1.f;   // pops forward; squeezed shut when hit or blinking
  float angry = .5f * (1.f - e.eyeK) - .45f * e.eyeK;   // brows: angry slant when hunting you, flung up when scared
  for (int s = -1; s <= 1; s += 2) {
    V3 c = base + e.rgt * (s * 1.15f * k * (1.f + .3f * e.eyeK)) + e.fwd * pop + e.up * (pop * .25f);
    Mat w; w.vc = true; w.unlit = true; w.tint = V3(.97f, .96f, .92f); setMat(w); drawMesh(eyeMesh, mul(mTrans(c.x, c.y, c.z), mul(basisM(e.rgt, e.up, e.fwd), mScale(r, r * sq, r))));
    if (sq > .5f) {
      V3 look = (camPos - c).norm(); float jit = e.eyeK > .8f ? .05f * std::sin(S.t * 60.f + s) : 0.f, pr = r * (.46f - .28f * e.eyeK);   // pupils shrink to dots in terror
      V3 pc = c + look * (r * .78f) + e.rgt * (jit * r);
      Mat b; b.vc = true; b.tint = V3(.04f, .03f, .06f); setMat(b); drawMesh(eyeMesh, mul(mTrans(pc.x, pc.y, pc.z), mScale(pr, pr, pr)));
    }
    V3 bc = c + e.up * (r * (1.15f + .5f * e.eyeK)) + e.fwd * (r * .2f);
    Mat br; br.tint = V3(.08f, .06f, .1f); setMat(br);
    drawMesh(cubeMesh, mul(mTrans(bc.x, bc.y, bc.z), mul(basisM(e.rgt, e.up, e.fwd), mul(mRotZ(s * angry), mScale(r * 1.25f, r * .26f, r * .35f)))));
  }
}
