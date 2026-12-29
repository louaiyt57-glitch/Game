// ---- procedural audio: engine saw + wind noise + noise-burst one-shots, mixed on the audio thread
static const float AR = 44100.f;
// Voices: one-shots. Noise voices run white noise through a 2-pole state-variable filter whose cutoff glides f0 -> f1 (low-pass for blasts and
// thumps, band-pass for cracks and hiss, so nothing is raw fizz); tone voices are sine sweeps with a touch of 2nd harmonic. Every voice gets a
// short attack ramp (no clicks), a hold, then an exponential tail. The glide is a per-sample multiply (no pow per sample).
struct Voice { bool on = false; float t = 0, dur = 1, f0 = 1000, f1 = 100, gain = 1; bool hp = false; float lp = 0; bool tone = false; float ph = 0;   // tone: a sine sweep f0 -> f1 instead of filtered noise
  float fc = 1000, fmul = 1, atk = .002f, hold = .05f, dk = 5, bp = 0; };
static const int NVOICE = 16; static Voice voices[NVOICE];
static std::mutex audMx;
static volatile float aEngOn = 0, aEngFreq = 60, aWind = 0, aMusic = 0, aMusicBpm = 100, aBurn = 0; static volatile bool aMuted = false;   // aBurn: afterburner roar 0..1
static volatile float aVeh = 0, aVehF = 60, aVehLoad = 0, aSkid = 0; static volatile bool aVehEl = false;   // the vehicle: engine level, firing rate in Hz, load 0..1, tyre noise 0..1, electric
static volatile float aRain = 0; static float aRainG = 0, aRnL = 0, aRnB = 0;   // rain and blowing sand of the open world
static float aVehG = 0, aVehFs = 60, aVPh = 0, aVPh2 = 0, aVLp = 0, aVLp2 = 0, aVHp = 0, aSkG = 0, aSkL = 0, aSkB = 0, aVLd = 0; static int aVN = 0;
static float aPh2 = 0, aPh3 = 0, aMusLv = 0, aMusT = 0, aBassPh = 0, aArpPh = 0, aBassF = 55, aArpF = 220, aBassE = 0, aArpE = 0; static int aMusStep = -1;
static float aBurnG = 0, aLpB = 0, aLpB2 = 0, aKickE = 0, aKickPh = 0, aHatE = 0, aHatLp = 0; static float aDly[9000]; static int aDlyI = 0;
static float aEngG = 0, aWindG = 0, aPh = 0, aLpE = 0, aLpW = 0, aLpW2 = 0; static uint32_t aSeed = 777; static float aMaster = .7f;
static float aLpE2 = 0, aSubPh = 0, aBassLp = 0, aOutLp = 0, aDcX = 0, aDcY = 0, aPk = 0;   // engine 2nd filter stage, sub tone, bass filter, output tone/DC/limiter state
static Voice& grabVoice() {   // a free voice, else the one closest to its end (stealing a fading tail is inaudible; stealing slot 0 clicked)
  int slot = -1; float best = -1; for (int i = 0; i < NVOICE; i++) { if (!voices[i].on) return voices[i]; float p = voices[i].t / std::max(.01f, voices[i].dur); if (p > best) { best = p; slot = i; } }
  return voices[slot < 0 ? 0 : slot];
}
static void voiceEnv(Voice& v, float dur, bool tone) {
  v.t = 0; v.dur = dur + .1f; v.atk = tone ? (dur < .12f ? .0015f : .006f) : (dur < .12f ? .001f : .003f);
  v.hold = std::min(tone ? .02f : .1f, dur * .3f); v.dk = (tone ? 4.f : 5.f) / std::max(.03f, dur + .1f - v.hold);
  v.fc = v.f0; v.fmul = std::pow(std::max(1.f, v.f1) / std::max(1.f, v.f0), 1.f / (std::max(.01f, dur) * AR));
}
static void noiseHit(float f0, float f1, float dur, float gain, bool hp) {
  if (aMuted) return;
  std::lock_guard<std::mutex> lk(audMx);
  Voice& v = grabVoice(); v.on = true; v.f0 = f0; v.f1 = f1; v.gain = gain; v.hp = hp; v.lp = 0; v.bp = 0; v.tone = false; voiceEnv(v, dur, false);
}
static void toneHit(float f0, float f1, float dur, float gain) {
  if (aMuted) return; std::lock_guard<std::mutex> lk(audMx);
  Voice& v = grabVoice(); v.on = true; v.f0 = f0; v.f1 = f1; v.gain = gain; v.hp = false; v.lp = 0; v.bp = 0; v.tone = true; v.ph = 0; voiceEnv(v, dur, true);
}
static void sBoom(float size) { noiseHit(2200, 70, 1.1f + size * .2f, std::min(1.f, .3f + size * .25f), false); toneHit(110, 28, .6f + size * .12f, std::min(.9f, .35f + size * .15f)); if (size > 1.4f) noiseHit(3600, 700, .35f + size * .05f, .16f + size * .03f, true); }   // blast + sub thump + crackle
static void sCrackle() { noiseHit(3800, 900, .3f, .22f, true); }
static void sThud() { noiseHit(700, 60, .35f, .8f, false); }
static void sWhoosh() { noiseHit(450, 2400, .35f, .38f, true); }
static void sGun() { noiseHit(4000, 1400, .05f, .3f, true); toneHit(210, 70, .055f, .26f); }   // tight crack + low punch (was a thin hiss)
static void sEnemyGun() { noiseHit(2300, 800, .07f, .13f, true); }
static void sShell() { noiseHit(1200, 140, .3f, .55f, false); }
static void sAlarm() { toneHit(1046, 1046, .11f, .2f); }   // clean warning beep (was a burst of hiss)
static void sBossWarn() { toneHit(220, 208, .6f, .34f); toneHit(330, 311, .6f, .22f); noiseHit(300, 90, .7f, .3f, false); }   // low ominous chord + rumble
static void sLaser() { noiseHit(2200, 900, .5f, .22f, true); toneHit(880, 330, .45f, .14f); }   // hissing beam with a falling hum
static void sThunder(float near) { noiseHit(260 + 900 * near, 42, 2.6f + 1.4f * (1 - near), .35f + .5f * near, false); toneHit(62, 26, 1.6f, .25f + .3f * near); if (near > .6f) noiseHit(3400, 500, .4f, .35f * near, true); }
static void sPing() { toneHit(880, 1320, .16f, .3f); }                                  // ring / pickup
static void sWin() { toneHit(523, 523, .14f, .3f); toneHit(659, 659, .3f, .28f); toneHit(784, 784, .5f, .28f); }
static void sFail() { toneHit(300, 90, .8f, .4f); }
static inline float rn() { return (float)((int32_t)mulberry(aSeed)) / 2147483648.f; }
static inline float lpCoef(float fc) { return 1.f - std::exp(-2.f * PI_ * fc / AR); }

static void audioMix(short* out, int n) {
  std::lock_guard<std::mutex> lk(audMx);
  float eg = aEngOn > .5f ? .09f : 0, ef = aEngFreq, wg = aWind;
  float kE = lpCoef(380.f), kE2 = lpCoef(760.f), kW1 = lpCoef(1400.f), kW2 = lpCoef(500.f), kB1 = lpCoef(260.f), kB2 = lpCoef(90.f), kBass = lpCoef(800.f), kHat = lpCoef(6000.f), kOut = lpCoef(11000.f);
  for (int i = 0; i < n; i++) {
    aEngG += (eg - aEngG) * .0003f; aWindG += (wg - aWindG) * .0003f;
    aPh += ef / AR; if (aPh > 1) aPh -= 1;
    float saw = aPh * 2 - 1; aLpE += (saw - aLpE) * kE; aLpE2 += (aLpE - aLpE2) * kE2;   // two gentle stages: warm, not buzzy
    float nz = rn(); aLpW += (nz - aLpW) * kW1; aLpW2 += (aLpW - aLpW2) * kW2; float band = aLpW - aLpW2;
    aPh2 += ef * 1.012f / AR; if (aPh2 > 1) aPh2 -= 1; aPh3 += ef * 3.1f / AR; if (aPh3 > 1) aPh3 -= 1; aSubPh += ef * .5f / AR; if (aSubPh > 1) aSubPh -= 1;   // detuned second saw, turbine whine, sub octave
    float s = (aLpE2 * 1.15f + (aPh2 * 2 - 1) * .22f + std::sin(aSubPh * 6.2832f) * .3f) * aEngG + std::sin(aPh3 * 6.2832f) * aEngG * .08f + band * 2.2f * aWindG;
    aBurnG += (aBurn - aBurnG) * .0004f; if (aBurnG > .001f) { aLpB += (nz - aLpB) * kB1; aLpB2 += (aLpB - aLpB2) * kB2; s += (aLpB - aLpB2 * .6f) * 1.6f * aBurnG; }   // afterburner: deep rumbling roar
    aVehG += (aVeh - aVehG) * .0006f; aSkG += (aSkid - aSkG) * .0012f;
    if (aVehG > .001f) {   // piston engine: a short burst for every firing stroke, uneven from one cylinder to the next, through a pipe. The electric bike hums and whines instead.
      aVehFs += (aVehF - aVehFs) * .0010f; aVLd += (aVehLoad - aVLd) * .0008f; float e;
      if (aVehEl) { aVPh += aVehFs / AR; if (aVPh >= 1) aVPh -= 1; aVPh2 += aVehFs * 7.03f / AR; if (aVPh2 >= 1) aVPh2 -= 1; const float a = aVPh * 6.2832f, w = aVPh2 * 6.2832f; e = std::sin(a) * .34f + std::sin(2 * a + .5f * std::sin(a)) * .20f + (std::sin(w) + .4f * std::sin(w * 1.5f + 1)) * (.05f + .09f * aVLd); }
      else { aVPh += aVehFs / AR; if (aVPh >= 1) { aVPh -= 1; aVN = (aVN + 1) & 3; } static const float cyl[4] = {1.f, .72f, .90f, .66f}; const float p = aVPh, pulse = std::exp(-p * 7.f) * (1.f - std::exp(-p * 60.f)) * cyl[aVN]; const float x = pulse * (1.5f + .7f * aVLd) + nz * pulse * (.35f + .5f * aVLd) - .19f; const float k1 = .075f + .10f * aVLd; aVLp += (x - aVLp) * k1; aVLp2 += (aVLp - aVLp2) * (k1 * 1.6f); aVHp += (aVLp2 - aVHp) * .004f; aVPh2 += aVehFs * .5f / AR; if (aVPh2 >= 1) aVPh2 -= 1; e = std::tanh((aVLp2 - aVHp) * 3.4f) * .85f + std::sin(aVPh2 * 6.2832f) * .16f; }
      s += e * aVehG * .22f; }
    aRainG += (aRain - aRainG) * .0001f; if (aRainG > .001f) { aRnL += (nz - aRnL) * .55f; aRnB += (nz - aRnB) * .10f; s += (aRnL - aRnB) * aRainG * .16f; }
    if (aSkG > .002f) { aSkL += (nz - aSkL) * .23f; aSkB += (aSkL - aSkB) * .055f; s += (aSkL - aSkB) * aSkG * .55f; }   // tyres tearing at loose ground
    for (auto& v : voices) if (v.on) {
      float env = v.t < v.atk ? v.t / v.atk : v.t < v.hold ? 1.f : std::exp(-(v.t - v.hold) * v.dk); env *= v.gain;
      if (v.tone) { v.ph += v.fc / AR; if (v.ph > 1) v.ph -= 1; float a = v.ph * 6.2832f; s += (std::sin(a) + .12f * std::sin(2 * a)) * env * .6f; }
      else { float fc = std::min(v.fc, 7000.f), w = PI_ * fc / AR, f = 2.f * (w - w * w * w * (1.f / 6.f)), x = rn();   // Chamberlin SVF
        float q = v.hp ? .9f : 1.25f, hpo = x - v.lp - q * v.bp; v.bp += f * hpo; v.lp += f * v.bp;
        s += (v.hp ? v.bp * .55f : v.lp * 1.5f) * env; }
      if (v.t < v.dur - .1f) v.fc *= v.fmul; v.t += 1.f / AR; if (v.t >= v.dur) v.on = false;
    }
    aMusLv += (aMusic - aMusLv) * .00004f;
    if (aMusLv > .002f) {   // chiptune: Am - F - C - G, filtered square bass + triangle arpeggio
      aMusT += 1.f / AR; float stepLen = 60.f / (aMusicBpm * 2.f);
      if (aMusT >= stepLen) { aMusT -= stepLen; aMusStep = (aMusStep + 1) & 31; int bar = (aMusStep >> 3) & 3, st = aMusStep & 7;
        if ((st & 3) == 0) { aKickE = 1; aKickPh = 0; } if ((st & 1) == 1) aHatE = 1;   // drums: kick on the beat, hi-hat on the off-beats
        static const int root[4] = {0, -4, 3, -2}; static const int iv[4][3] = {{0, 3, 7}, {0, 4, 7}, {0, 4, 7}, {0, 4, 7}}; static const int ap[8] = {0, 1, 2, 1, 0, 1, 2, 2};
        if ((st & 1) == 0) { aBassF = 55.f * std::pow(2.f, root[bar] / 12.f); aBassE = 1; }
        aArpF = 220.f * std::pow(2.f, (root[bar] + iv[bar][ap[st]]) / 12.f) * (st >= 4 ? 2.f : 1.f); aArpE = 1; }
      aBassE *= .99985f; aArpE *= .9993f; aBassPh += aBassF / AR; if (aBassPh > 1) aBassPh -= 1; aArpPh += aArpF / AR; if (aArpPh > 1) aArpPh -= 1;
      aBassLp += ((aBassPh < .5f ? .5f : -.5f) - aBassLp) * kBass; float bass = aBassLp * aBassE * 1.3f, arp = (std::fabs(aArpPh * 4 - 2) - 1) * aArpE * .6f;
      aKickE *= .99975f; aKickPh += (45.f + 110.f * aKickE * aKickE) / AR; if (aKickPh > 1) aKickPh -= 1; float kick = std::sin(aKickPh * 6.2832f) * aKickE * aKickE;
      aHatE *= .9990f; float hn = rn(); aHatLp += (hn - aHatLp) * kHat; float hat = (hn - aHatLp) * aHatE * .28f;
      s += (bass * .5f + arp + kick * .9f + hat) * aMusLv * .1f;
    }
    { float d = aDly[aDlyI]; aDly[aDlyI] = s + d * .32f; aDlyI = (aDlyI + 1) % 7600; s += d * .22f; }   // short echo: explosions and shots sound bigger, like over open land
    if (aMuted) s = 0;
    aOutLp += (s - aOutLp) * kOut; s = aOutLp;                          // round off the very top: no digital fizz
    aDcY = s - aDcX + .9995f * aDcY; aDcX = s; s = aDcY;                // DC blocker
    s *= aMaster; float m = std::fabs(s); aPk = m > aPk ? m : aPk * .99992f; if (aPk > .8f) s *= .8f / aPk;   // gentle limiter: big pile-ups get quieter instead of crushed
    s = std::tanh(s);   // soft clip as the last safety
    out[i] = (short)(s * 28000);
  }
}
