// ---- procedural audio: engine saw + wind noise + noise-burst one-shots, mixed on the audio thread
static const float AR = 44100.f;
struct Voice { bool on = false; float t = 0, dur = 1, f0 = 1000, f1 = 100, gain = 1; bool hp = false; float lp = 0; };
static Voice voices[10];
static std::mutex audMx;
static volatile float aEngOn = 0, aEngFreq = 60, aWind = 0; static volatile bool aMuted = false;
static float aEngG = 0, aWindG = 0, aPh = 0, aLpE = 0, aLpW = 0, aLpW2 = 0; static uint32_t aSeed = 777; static float aMaster = .7f;
static void noiseHit(float f0, float f1, float dur, float gain, bool hp) {
  if (aMuted) return;
  std::lock_guard<std::mutex> lk(audMx);
  int slot = -1; for (int i = 0; i < 10; i++) if (!voices[i].on) { slot = i; break; }
  if (slot < 0) slot = 0;
  Voice& v = voices[slot]; v.on = true; v.t = 0; v.dur = dur + .1f; v.f0 = f0; v.f1 = f1; v.gain = gain; v.hp = hp; v.lp = 0;
}
static void sBoom(float size) { noiseHit(2200, 70, 1.1f + size * .2f, std::min(1.f, .3f + size * .25f), false); }
static void sThud() { noiseHit(700, 60, .35f, .8f, false); }
static void sWhoosh() { noiseHit(500, 3200, .35f, .35f, true); }
static void sGun() { noiseHit(4200, 1500, .05f, .2f, true); }
static void sEnemyGun() { noiseHit(3000, 900, .06f, .1f, true); }
static void sShell() { noiseHit(1200, 140, .3f, .55f, false); }
static void sAlarm() { noiseHit(1700, 1700, .13f, .3f, true); }
static void sBossWarn() { noiseHit(520, 520, .5f, .55f, false); noiseHit(780, 780, .5f, .35f, false); }
static void sLaser() { noiseHit(2600, 1500, .5f, .3f, true); }
static inline float rn() { return (float)((int32_t)mulberry(aSeed)) / 2147483648.f; }
static inline float lpCoef(float fc) { return 1.f - std::exp(-2.f * PI_ * fc / AR); }

static void audioMix(short* out, int n) {
  std::lock_guard<std::mutex> lk(audMx);
  float eg = aEngOn > .5f ? .09f : 0, ef = aEngFreq, wg = aWind;
  float kE = lpCoef(380.f), kW1 = lpCoef(1400.f), kW2 = lpCoef(500.f);
  for (int i = 0; i < n; i++) {
    aEngG += (eg - aEngG) * .0003f; aWindG += (wg - aWindG) * .0003f;
    aPh += ef / AR; if (aPh > 1) aPh -= 1;
    float saw = aPh * 2 - 1; aLpE += (saw - aLpE) * kE;
    float nz = rn(); aLpW += (nz - aLpW) * kW1; aLpW2 += (aLpW - aLpW2) * kW2; float band = aLpW - aLpW2;
    float s = aLpE * aEngG + band * 2.2f * aWindG;
    for (auto& v : voices) if (v.on) {
      float p = v.t / std::max(.01f, v.dur - .1f); if (p > 1) p = 1;
      float fc = v.f0 * std::pow(v.f1 / v.f0, p);
      float x = rn(), k = lpCoef(std::min(fc, 18000.f));
      v.lp += (x - v.lp) * k; float y = v.hp ? x - v.lp : v.lp;
      float env = v.t < .1f ? v.gain : v.gain * std::exp(-(v.t - .1f) * 5.f / std::max(.1f, v.dur - .1f));
      s += y * env * (v.hp ? .5f : 1.6f);
      v.t += 1.f / AR; if (v.t >= v.dur) v.on = false;
    }
    if (aMuted) s = 0;
    s *= aMaster; s = s > 1 ? 1 : s < -1 ? -1 : s;
    out[i] = (short)(s * 28000);
  }
}
