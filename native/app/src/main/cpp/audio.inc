// ---- procedural audio: engine saw + wind noise + noise-burst one-shots, mixed on the audio thread
static const float AR = 44100.f;
struct Voice { bool on = false; float t = 0, dur = 1, f0 = 1000, f1 = 100, gain = 1; bool hp = false; float lp = 0; bool tone = false; float ph = 0; };   // tone: a sine sweep f0 -> f1 instead of filtered noise
static const int NVOICE = 16; static Voice voices[NVOICE];
static std::mutex audMx;
static volatile float aEngOn = 0, aEngFreq = 60, aWind = 0, aMusic = 0, aMusicBpm = 100, aBurn = 0; static volatile bool aMuted = false;   // aBurn: afterburner roar 0..1
static float aPh2 = 0, aPh3 = 0, aMusLv = 0, aMusT = 0, aBassPh = 0, aArpPh = 0, aBassF = 55, aArpF = 220, aBassE = 0, aArpE = 0; static int aMusStep = -1;
static float aBurnG = 0, aLpB = 0, aLpB2 = 0, aKickE = 0, aKickPh = 0, aHatE = 0, aHatLp = 0; static float aDly[9000]; static int aDlyI = 0;
static float aEngG = 0, aWindG = 0, aPh = 0, aLpE = 0, aLpW = 0, aLpW2 = 0; static uint32_t aSeed = 777; static float aMaster = .7f;
static void noiseHit(float f0, float f1, float dur, float gain, bool hp) {
  if (aMuted) return;
  std::lock_guard<std::mutex> lk(audMx);
  int slot = -1; for (int i = 0; i < NVOICE; i++) if (!voices[i].on) { slot = i; break; }
  if (slot < 0) slot = 0;
  Voice& v = voices[slot]; v.on = true; v.t = 0; v.dur = dur + .1f; v.f0 = f0; v.f1 = f1; v.gain = gain; v.hp = hp; v.lp = 0; v.tone = false;
}
static void toneHit(float f0, float f1, float dur, float gain) {
  if (aMuted) return; std::lock_guard<std::mutex> lk(audMx);
  int slot = -1; for (int i = 0; i < NVOICE; i++) if (!voices[i].on) { slot = i; break; } if (slot < 0) slot = 0;
  Voice& v = voices[slot]; v.on = true; v.t = 0; v.dur = dur + .1f; v.f0 = f0; v.f1 = f1; v.gain = gain; v.hp = false; v.lp = 0; v.tone = true; v.ph = 0;
}
static void sBoom(float size) { noiseHit(2200, 70, 1.1f + size * .2f, std::min(1.f, .3f + size * .25f), false); toneHit(110, 28, .6f + size * .12f, std::min(.9f, .35f + size * .15f)); if (size > 1.4f) noiseHit(3600, 700, .35f + size * .05f, .16f + size * .03f, true); }   // blast + sub thump + crackle
static void sCrackle() { noiseHit(3800, 900, .3f, .22f, true); }
static void sThud() { noiseHit(700, 60, .35f, .8f, false); }
static void sWhoosh() { noiseHit(500, 3200, .35f, .35f, true); }
static void sGun() { noiseHit(4800, 1800, .045f, .22f, true); toneHit(700, 180, .035f, .18f); }   // crack + punch
static void sEnemyGun() { noiseHit(3000, 900, .06f, .1f, true); }
static void sShell() { noiseHit(1200, 140, .3f, .55f, false); }
static void sAlarm() { noiseHit(1700, 1700, .13f, .3f, true); }
static void sBossWarn() { noiseHit(520, 520, .5f, .55f, false); noiseHit(780, 780, .5f, .35f, false); }
static void sLaser() { noiseHit(2600, 1500, .5f, .3f, true); }
static void sPing() { toneHit(880, 1320, .16f, .3f); }                                  // ring / pickup
static void sWin() { toneHit(523, 523, .14f, .3f); toneHit(659, 659, .3f, .28f); toneHit(784, 784, .5f, .28f); }
static void sFail() { toneHit(300, 90, .8f, .4f); }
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
    aPh2 += ef * 1.012f / AR; if (aPh2 > 1) aPh2 -= 1; aPh3 += ef * 3.1f / AR; if (aPh3 > 1) aPh3 -= 1;   // detuned second saw + a turbine whine
    float s = (aLpE + (aPh2 * 2 - 1) * .35f) * aEngG + std::sin(aPh3 * 6.2832f) * aEngG * .12f + band * 2.2f * aWindG;
    aBurnG += (aBurn - aBurnG) * .0004f; if (aBurnG > .001f) { aLpB += (nz - aLpB) * lpCoef(260.f); aLpB2 += (aLpB - aLpB2) * lpCoef(90.f); s += (aLpB - aLpB2 * .6f) * 1.6f * aBurnG; }   // afterburner: deep rumbling roar
    for (auto& v : voices) if (v.on) {
      float p = v.t / std::max(.01f, v.dur - .1f); if (p > 1) p = 1;
      float fc = v.f0 * std::pow(v.f1 / v.f0, p);
      if (v.tone) { v.ph += fc / AR; if (v.ph > 1) v.ph -= 1; float env = v.t < .01f ? v.t * 100.f : v.gain * std::exp(-v.t * 4.f / std::max(.1f, v.dur - .1f)); s += std::sin(v.ph * 6.2832f) * env * (v.t < .01f ? v.gain : 1.f) * .6f; v.t += 1.f / AR; if (v.t >= v.dur) v.on = false; continue; }
      float x = rn(), k = lpCoef(std::min(fc, 18000.f));
      v.lp += (x - v.lp) * k; float y = v.hp ? x - v.lp : v.lp;
      float env = v.t < .1f ? v.gain : v.gain * std::exp(-(v.t - .1f) * 5.f / std::max(.1f, v.dur - .1f));
      s += y * env * (v.hp ? .5f : 1.6f);
      v.t += 1.f / AR; if (v.t >= v.dur) v.on = false;
    }
    aMusLv += (aMusic - aMusLv) * .00004f;
    if (aMusLv > .002f) {   // chiptune: Am - F - C - G, square bass + triangle arpeggio
      aMusT += 1.f / AR; float stepLen = 60.f / (aMusicBpm * 2.f);
      if (aMusT >= stepLen) { aMusT -= stepLen; aMusStep = (aMusStep + 1) & 31; int bar = (aMusStep >> 3) & 3, st = aMusStep & 7;
        if ((st & 3) == 0) { aKickE = 1; aKickPh = 0; } if ((st & 1) == 1) aHatE = 1;   // drums: kick on the beat, hi-hat on the off-beats
        static const int root[4] = {0, -4, 3, -2}; static const int iv[4][3] = {{0, 3, 7}, {0, 4, 7}, {0, 4, 7}, {0, 4, 7}}; static const int ap[8] = {0, 1, 2, 1, 0, 1, 2, 2};
        if ((st & 1) == 0) { aBassF = 55.f * std::pow(2.f, root[bar] / 12.f); aBassE = 1; }
        aArpF = 220.f * std::pow(2.f, (root[bar] + iv[bar][ap[st]]) / 12.f) * (st >= 4 ? 2.f : 1.f); aArpE = 1; }
      aBassE *= .99985f; aArpE *= .9993f; aBassPh += aBassF / AR; if (aBassPh > 1) aBassPh -= 1; aArpPh += aArpF / AR; if (aArpPh > 1) aArpPh -= 1;
      float bass = (aBassPh < .5f ? .5f : -.5f) * aBassE, arp = (std::fabs(aArpPh * 4 - 2) - 1) * aArpE * .6f;
      aKickE *= .99975f; aKickPh += (45.f + 110.f * aKickE * aKickE) / AR; if (aKickPh > 1) aKickPh -= 1; float kick = std::sin(aKickPh * 6.2832f) * aKickE * aKickE;
      aHatE *= .9990f; float hn = rn(); aHatLp += (hn - aHatLp) * lpCoef(6000.f); float hat = (hn - aHatLp) * aHatE * .35f;
      s += (bass * .5f + arp + kick * .9f + hat) * aMusLv * .1f;
    }
    { float d = aDly[aDlyI]; aDly[aDlyI] = s + d * .32f; aDlyI = (aDlyI + 1) % 7600; s += d * .22f; }   // short echo: explosions and shots sound bigger, like over open land
    if (aMuted) s = 0;
    s *= aMaster; s = std::tanh(s);   // soft clip: stacked sounds saturate smoothly instead of crackling
    out[i] = (short)(s * 28000);
  }
}
