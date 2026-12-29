// ---------- hit feel: a white hit marker, a red edge when you are hurt, a tiny impact freeze on kills; the eye mesh used by the bosses (boss.inc)
static float hurtT = 0, hitMarkT = 0, ouchCd = 0, hitStop = 0; static V3 hitMarkP;
struct Bolt { V3 a, b; float t = 0; uint32_t seed = 0; };   // electric cannon (zap.inc)
static const float BOLT_T = .26f;
static std::vector<Bolt> bolts; static float zapCharge = 0, zapCd = 0; static int zapId = -1;
static float shieldT = 0, tripleT = 0, doubleT = 0;
static int stShots = 0, stHits = 0, stHull0 = 0, stCoins0 = 0, stStars = 0, stBonus = 0; static float stTime = 0; static bool resultsOpen = false;   // per-stage results (play.inc / ui.inc)   // power-up timers (powerup.inc)
static void dropPowerUp(V3 p, float chance); static void clearPowerUps();
static float cloudIn = 0; static void updateClouds(float dt);   // clouds.inc
static void stopTime(float t) { if (!pvOn) hitStop = std::max(hitStop, t); }      // a tiny freeze on big hits, like a cartoon impact frame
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
  Enemy* scared = nullptr; float best = 1e9f;
  if (ms.on) for (Enemy& e : enemies) { if (!e.alive) continue; V3 d = e.p - ms.p; float dl = d.len(); if (dl < 1e-3f || dl > 340.f) continue; if (ms.d.dot(d * (1.f / dl)) > .8f && dl < best) { best = dl; scared = &e; } }
  for (Enemy& e : enemies) {
    if (!e.alive) continue;
    float tgt = &e == scared ? 1.f : (lockOn && lockPos.dist(e.p) < e.R + 2.f ? .35f : 0.f);
    if (tgt > .9f && !e.shocked) { e.shocked = true; e.eyeV += 16.f; }
    if (tgt < .5f) e.shocked = false;
    e.eyeK += (tgt - e.eyeK) * std::min(1.f, dt * 9.f);
    float want = e.shocked ? 1.f : 0.f; e.eyeV += ((want - e.eyeP) * 190.f - e.eyeV * 6.5f) * dt; e.eyeP += e.eyeV * dt;   // springy: overshoots, wobbles, settles
    e.blink -= dt; if (e.blink < -.12f) e.blink = 1.8f + frand() * 3.f;
  }
}
