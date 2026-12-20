// ---------- cartoon reactions
// Bosses carry a big cartoon eye (boss.inc); enemies still flinch ("!!") when your missile comes for them and see stars when peppered.
// Comic words ("BOOM!", "POW!", "OUCH!") burst out of hits and explosions; a red edge flashes when you are hurt.
struct Pop { V3 p; char w[12]; float t = 0, dur = 1, sz = 1, rot = 0; uint32_t col = 0xffe040; };
static std::vector<Pop> pops; static float hurtT = 0, hitMarkT = 0, ouchCd = 0, hitStop = 0, speedK = 0; static V3 hitMarkP;
static float shieldT = 0, tripleT = 0, doubleT = 0;   // power-up timers (powerup.inc)
static void dropPowerUp(V3 p, float chance); static void clearPowerUps();
static void stopTime(float t) { hitStop = std::max(hitStop, t); }      // a tiny freeze on big hits, like a cartoon impact frame
static void popWord(V3 p, const char* w, uint32_t col, float sz, float dur) {
  if (pops.size() >= 10) pops.erase(pops.begin());
  Pop q; q.p = p; std::snprintf(q.w, sizeof q.w, "%s", w); q.col = col; q.sz = sz; q.dur = dur; q.rot = (frand() - .5f) * .5f; pops.push_back(q);
}
static void popScreen(const char* w, uint32_t col, float sz) { popWord(shipPos + fwdV * 22.f + upV * 7.f, w, col, sz, .9f); }   // a word near your plane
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
    e.dizzy = std::max(0.f, e.dizzy - dt);
  }
  speedK += ((S.boostOn ? 1.f : 0.f) - speedK) * std::min(1.f, dt * 6.f);
}
