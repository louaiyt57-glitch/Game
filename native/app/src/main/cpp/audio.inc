// ---- audio.inc (owner: music): the mixer on the audio thread. Engine / wind / burner layers, one-shot voices (the primitives sfx.inc
// builds on), and the song sequencer with its 12 songs. Everything is synthesized here; nothing is loaded.
// Rules: no pow / exp / sin per sample (tables and per-sample multiplies), work in small blocks, nothing allocates on the audio thread.
static const float AR = 44100.f;

// ---------- wavetables (built once). Band-limited sums of a few harmonics, so even the bright ones stay soft on a phone speaker.
enum { WT_SINE, WT_TONE, WT_WARM, WT_SOFTSQ, WT_SAW, WT_ORGAN, WT_HOLLOW, WT_K };
static const int WT_N = 1024; static float gWt[WT_K][WT_N + 1]; static bool gWtOk = false;
static void wtInit() {
  if (gWtOk) return;
  for (int k = 0; k < WT_K; k++) {
    float pk = 0;
    for (int i = 0; i <= WT_N; i++) {
      double a = 2.0 * 3.14159265358979 * i / WT_N, s = 0;
      auto H = [&](int h, double g) { s += g * std::sin(a * h); };
      auto sig = [](int h, int top) { double x = 3.14159265358979 * h / (top + 1); return std::sin(x) / x; };   // Lanczos taper: no ringing edges
      switch (k) {
        case WT_SINE: H(1, 1); break;
        case WT_TONE: H(1, 1); H(2, .12); break;                                               // the one-shot tone voice (unchanged sound)
        case WT_WARM: H(1, 1); H(2, .38); H(3, .2); H(4, .09); H(5, .04); break;               // round, still audible on a small speaker
        case WT_SOFTSQ: for (int h = 1; h <= 11; h += 2) H(h, sig(h, 11) / h); break;          // hollow square, rounded off
        case WT_SAW: for (int h = 1; h <= 12; h++) H(h, sig(h, 12) / h); break;                // soft saw
        case WT_ORGAN: H(1, 1); H(2, .55); H(3, .3); H(4, .22); H(6, .1); H(8, .06); break;    // drawbar-ish
        case WT_HOLLOW: H(1, 1); H(3, .32); H(5, .14); H(7, .06); H(2, .08); break;            // reed / flute body
      }
      gWt[k][i] = (float)s; pk = std::max(pk, (float)std::fabs(s));
    }
    if (k >= WT_WARM) for (int i = 0; i <= WT_N; i++) gWt[k][i] /= pk;
  }
  gWtOk = true;
}
static inline float wt(const float* t, float ph) { float x = ph * WT_N; int i = (int)x; float f = x - i; return t[i] + (t[i + 1] - t[i]) * f; }   // ph in [0,1)
static inline float wrap1(float p) { float q = p + 1.f; return q - (float)(int)q; }   // p > -1 (phase plus a bounded offset); no libm floor in the inner loops

// ---------- one-shot voices: noise through a gliding state-variable filter, or a sine sweep. Short attack ramp, hold, exponential tail.
struct Voice { bool on = false; float t = 0, dur = 1, f0 = 1000, f1 = 100, gain = 1; bool hp = false; float lp = 0; bool tone = false; float ph = 0;
  float fc = 1000, fmul = 1, atk = .002f, hold = .05f, dk = 5, bp = 0, env = 1, dmul = 1; };
static const int NVOICE = 20; static Voice voices[NVOICE];
static std::mutex audMx;
static volatile float aEngOn = 0, aEngFreq = 60, aWind = 0, aMusic = 0, aMusicBpm = 100, aBurn = 0; static volatile bool aMuted = false;   // aBurn: afterburner roar 0..1; aMusicBpm: tempo of the song playing (read only)
static uint32_t aSeed = 777; static float aMaster = .7f;
static float aBurnG = 0, aLpB = 0, aLpB2 = 0, aEngG = 0, aWindG = 0, aPh = 0, aPh2 = 0, aPh3 = 0, aSubPh = 0, aLpE = 0, aLpE2 = 0, aLpW = 0, aLpW2 = 0;
static float aDly[8192]; static int aDlyI = 0; static float aOutLp = 0, aDcX = 0, aDcY = 0, aPk = 0, aFxEnv = 0;
// sfx.inc may hook its own continuous layers (loops) into the mix: called on the audio thread with audMx held; adds n (<= 256) samples into buf (-1..1 scale, like the voices).
static void (*aSfxHook)(float* buf, int n) = nullptr;
static Voice& grabVoice() {   // a free voice, else the one closest to its end (stealing a fading tail is inaudible)
  int slot = -1; float best = -1; for (int i = 0; i < NVOICE; i++) { if (!voices[i].on) return voices[i]; float p = voices[i].t / std::max(.01f, voices[i].dur); if (p > best) { best = p; slot = i; } }
  return voices[slot < 0 ? 0 : slot];
}
static void voiceEnv(Voice& v, float dur, bool tone) {
  v.t = 0; v.dur = dur + .1f; v.atk = tone ? (dur < .12f ? .0015f : .006f) : (dur < .12f ? .001f : .003f);
  v.hold = std::max(v.atk, std::min(tone ? .02f : .1f, dur * .3f)); v.dk = (tone ? 4.f : 5.f) / std::max(.03f, dur + .1f - v.hold); v.dmul = std::exp(-v.dk / AR); v.env = 1;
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
static void sGun() { noiseHit(4000, 1400, .05f, .3f, true); toneHit(210, 70, .055f, .26f); }   // tight crack + low punch
static void sEnemyGun() { noiseHit(2300, 800, .07f, .13f, true); }
static void sShell() { noiseHit(1200, 140, .3f, .55f, false); }
static void sAlarm() { toneHit(1046, 1046, .11f, .2f); }   // clean warning beep
static void sBossWarn() { toneHit(220, 208, .6f, .34f); toneHit(330, 311, .6f, .22f); noiseHit(300, 90, .7f, .3f, false); }   // low ominous chord + rumble
static void sLaser() { noiseHit(2200, 900, .5f, .22f, true); toneHit(880, 330, .45f, .14f); }   // hissing beam with a falling hum
static void sPing() { toneHit(880, 1320, .16f, .3f); }                                  // ring / pickup
static void sWin() { toneHit(523, 523, .14f, .3f); toneHit(659, 659, .3f, .28f); toneHit(784, 784, .5f, .28f); }
static void sFail() { toneHit(300, 90, .8f, .4f); }
// Flush denormals to zero while mixing: decaying filters, echoes and the reverb would otherwise crawl through denormal numbers, which are
// very slow on many CPUs. Restored when the mix returns, so the rest of the game is untouched.
struct AudFtz {
#if defined(__aarch64__)
  uint64_t old; AudFtz() { asm volatile("mrs %0, fpcr" : "=r"(old)); uint64_t n = old | (1ull << 24); asm volatile("msr fpcr, %0" ::"r"(n)); } ~AudFtz() { asm volatile("msr fpcr, %0" ::"r"(old)); }
#elif defined(__arm__) && defined(__ARM_FP)
  uint32_t old; AudFtz() { asm volatile("vmrs %0, fpscr" : "=r"(old)); uint32_t n = old | (1u << 24); asm volatile("vmsr fpscr, %0" ::"r"(n)); } ~AudFtz() { asm volatile("vmsr fpscr, %0" ::"r"(old)); }
#elif defined(__SSE__)
  unsigned old; AudFtz() { old = __builtin_ia32_stmxcsr(); __builtin_ia32_ldmxcsr(old | 0x8040); } ~AudFtz() { __builtin_ia32_ldmxcsr(old); }
#endif
};
static inline float rn() { aSeed = aSeed * 1664525u + 1013904223u; return (float)(int32_t)aSeed * (1.f / 2147483648.f); }   // white noise -1..1 (a plain LCG: its top bits are plenty for audio)
static inline float lpCoef(float fc) { return 1.f - std::exp(-2.f * PI_ * fc / AR); }

// =====================================================================================================================================
// ---------- the song sequencer. A song = tempo, key, scale, four instrument patches, a drum kit, effect amounts, and sections. A section =
// bars of chords (scale degrees), a melody line, and which parts play with which patterns. Melodies are "degree:length" tokens (length in
// 16th steps; '+' / '-' octave, '#' / 'b' sharp / flat, 'r' rest), so every line stays in key and is easy to change.
enum { SC_ION, SC_DOR, SC_PHR, SC_LYD, SC_MIX, SC_AEO, SC_HMIN, SC_N };
static const int8_t SCALES[SC_N][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10}, {0, 2, 4, 6, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 8, 11}};
// instrument patch: carrier wave + optional phase modulation (bell / pluck / e-piano), ADSR, a one-pole tone filter, vibrato, detune (cents), glide
struct MPatch { uint8_t wave; float mRatio, mIdx, mDec, mBase; float atk, dec, sus, rel; float lpHz; float vib, vibHz; float det; float glide; float gate; };
// drum kit: kick (pitch-swept warm tone), snare (tone + band noise), hats, toms, levels
struct MKit { float kickF, kickSw, kickDec, kickLv; float snTone, snBp, snDec, snLv; float hatDec, hatLv, openDec; float tomF, tomLv; float crashLv; };
enum { IN_LEAD = 1, IN_ARP = 2, IN_BASS = 4, IN_PAD = 8, IN_DRUM = 16, IN_WIND = 32, IN_CRASH = 64, IN_HALF = 128 };   // IN_CRASH: cymbal on the first beat; IN_HALF: drums at half time
struct MSec { uint8_t bars; const char* chords; const char* mel; uint8_t inst, dp, fill, bp, ap; int8_t key; int8_t scale; };   // key / scale -1: the song's
struct MSong { const char* name; float bpm, swing; int8_t key; int8_t scale;
  MPatch lead, arp, bass, pad; MKit kit;
  int8_t leadOct, arpOct, bassOct, padOct;            // octaves from the key note
  float lvLead, lvArp, lvBass, lvPad, lvDrum, lvWind;  // part levels
  float echoBeats, echoFb, echoLead, echoArp;          // tempo echo: time in beats, feedback, sends
  float vLead, vArp, vPad, vDrum;                      // reverb sends
  float gain;                                          // song level (loudness matched across songs)
  const MSec* sec; uint8_t nSec; uint8_t order[10]; uint8_t nOrder, loopTo; };

// drum patterns: kick, snare, hat, perc (16 steps; x full, o soft, '.' none; perc: t low tom, T high tom, h open hat, s shaker, r rim, c crash)
struct MDrum { const char *k, *s, *h, *p; };
static const MDrum DRUMS[] = {
  /*0 none*/      {"................", "................", "................", "................"},
  /*1 calm*/      {"x.........x.....", "........r.......", "o.o.o.o.o.o.o.o.", "..s...s...s...s."},
  /*2 calm fill*/ {"x.........x.....", "........r...r.r.", "o.o.o.o.o.o.o...", "..s...s.....T.t."},
  /*3 pop*/       {"x.....x.x.......", "....x.......x...", "o.x.o.x.o.x.o.x.", "................"},
  /*4 pop fill*/  {"x.....x.x.......", "....x.......x.ox", "o.x.o.x.o.x.....", "............T.t."},
  /*5 drive*/     {"x...x...x...x...", "....x.......x...", "oxoxoxoxoxoxoxox", "................"},
  /*6 drive fill*/{"x...x...x...x.x.", "....x.......xoxx", "oxoxoxoxox......", "..........T.T.t."},
  /*7 heavy*/     {"x..x..x...x..x..", "....x.......x...", "x.o.x.o.x.o.x.o.", "t.......t......."},
  /*8 heavy fill*/{"x..x..x...x..x..", "....x.......x...", "x.o.x.o.x.......", "........TTtTtttt"},
  /*9 night*/     {"x.......x..x....", "........x.......", "..o...o...o...oo", "r.....r........."},
  /*10 nightfill*/{"x.......x..x....", "........x...o.o.", "..o...o...o.....", "r...........T.t."},
  /*11 airy*/     {"x.........x.....", "........o.......", "..o...o...o...o.", "s...s...s...s.s."},
  /*12 airyfill*/ {"x.........x.....", "........o...o.oo", "..o...o...o.....", "s...s...s...T.t."},
  /*13 gallop*/   {"x.xxx.xxx.xxx.xx", "....x.......x...", "x...x...x...x...", "................"},
  /*14 build*/    {"x...x...x...x...", "............x.xx", "................", "t...t...t...tTtT"},
  /*15 fanfare*/  {"x.......x.......", "....o.......o...", "o...o...o...o...", "c..............."},
  /*16 ending*/   {"x.........x.....", "........r.......", "....o.......o...", "s.s.s.s.s.s.s.s."},
  /*17 boss4*/    {"x..x....x..x..x.", "....x.......x...", "oxooxooxoxooxoox", "r.....r........."},
};
// bass and arp patterns (16 steps): digits pick chord tones, '-' holds, '.' rests. Bass: 1 root 3 third 5 fifth 7 seventh 8 octave.
// Arp: 1 root 2 third 3 fifth 4 top (7th or octave) 5 third + octave 6 fifth + octave.
static const char* const BASSP[] = {
  /*0*/ "................", /*1 long*/ "1-------5-------", /*2 calm*/ "1-----1-5---3---", /*3 pop*/ "1-..1-..1-.51-8-",
  /*4 eighths*/ "1-1-1-1-1-1-5-8-", /*5 drive*/ "1111111111115588", /*6 gallop*/ "1-111-111-111-11", /*7 heavy*/ "1-.1-.1-5-.1-.8-",
  /*8 night*/ "1-------1--5-8--", /*9 airy*/ "1---5---8---5---", /*10 whole*/ "1---------------", /*11 walk*/ "1---3---5---8---",
  /*12 boss16*/ "1.1.1.1.8.1.5.1.", /*13 fanfare*/ "1---5---1---5---"};
static const char* const ARPP[] = {
  /*0*/ "................", /*1 up*/ "1.2.3.4.5.4.3.2.", /*2 pluck*/ "1...3...4...3...", /*3 eighth*/ "1.3.5.3.4.3.5.3.",
  /*4 16th*/ "1235123512351235", /*5 bell*/ "3.....5.....4...", /*6 wide*/ "1.5.3.6.4.6.5.3.", /*7 drive*/ "1356135613561356",
  /*8 sparse*/ "5.......6...4...", /*9 chime*/ "6.5.4.3.6.5.4.5.", /*10 piano*/ "1.3.5...4.3.5...", /*11 ostinato*/ "1.1.3.1.4.1.3.1.",
  /*12 dark*/ "1..3..5..3..1..6", /*13 sixteenth2*/ "1325132513251325"};

// ---- the 12 songs (indexes = MU_*)
// MENU: calm D major, 90 bpm, soft e-piano arp, warm pad, light brushes; a gentle tune that invites you in.
static const MSec SEC_MENU[] = {
  {4, "17 67 47 5s4", "", IN_ARP | IN_PAD | IN_BASS, 0, 0, 1, 2, -1, -1},
  {8, "1 6 4 5 1 3 4 1", "3:4 5:4 6:6 5:2 3:8 2:4 1:4 6:4 +1:4 +2:6 +1:2 5:12 r:4 3:4 5:4 6:6 +1:2 7:8 6:4 5:4 4:4 3:4 2:6 3:2 1:12 r:4",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM, 1, 2, 2, 2, -1, -1},
  {8, "1 5 4 2 1 6 4,5 1", "5:4 +1:4 +2:6 +1:2 7:8 6:8 4:4 6:4 +1:6 7:2 6:12 r:4 5:4 +1:4 +3:6 +2:2 +1:6 7:2 6:8 5:4 4:4 3:4 2:4 1:16",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM, 1, 2, 2, 10, -1, -1},
  {4, "47 37 27 5s4", "", IN_ARP | IN_PAD | IN_BASS, 0, 0, 1, 5, -1, -1}};
// CH1 GOLDEN FRONTIER: warm adventure, 116 bpm, the old Am-F-C-G cheer in C major, plucked arp, the chapter-1 motif on a round lead.
static const MSec SEC_CH1[] = {
  {4, "6 4 1 5", "", IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_HALF, 1, 2, 1, 3, -1, -1},
  {8, "6 4 1 5 6 4 1 5", "3:2 5:2 +1:4 7:2 +1:2 5:4 6:2 5:2 3:2 5:2 6:8 5:2 +1:2 +3:4 +2:2 +1:2 5:4 7:2 +1:2 +2:2 7:2 5:8 "
   "3:2 5:2 +1:4 7:2 +1:2 +2:4 +3:4 +2:2 +1:2 6:8 5:2 6:2 +1:2 +2:2 +3:4 +1:4 +2:12 r:4", IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 3, 4, 3, 3, -1, -1},
  {8, "4 5 3 6 4 5 1 1", "+1:6 7:2 6:8 7:6 6:2 5:8 5:4 7:4 +2:4 7:4 +1:16 6:4 +1:4 +3:4 +1:4 +2:8 7:4 5:4 5:2 +1:2 +3:2 +5:2 +3:4 +2:4 +1:16",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 3, 4, 4, 1, -1, -1},
  {4, "6 4 1 5s4", "", IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_HALF, 1, 2, 2, 2, -1, -1}};
// CH2 STORM WASTES: airy D dorian, 108 bpm, wind in the background, glassy bells, open fifths; the motif rises like a gust and settles.
static const MSec SEC_CH2[] = {
  {4, "1 4 1 4", "", IN_ARP | IN_PAD | IN_WIND | IN_BASS, 0, 0, 1, 5, -1, -1},
  {8, "17 4 17 4 7 4 1 5", "1:4 5:4 4:2 5:2 6:4 6:8 5:4 4:4 3:4 4:2 5:2 +1:8 7:8 6:8 +2:4 +1:2 7:2 4:8 6:4 5:4 4:8 3:4 5:4 1:8 2:4 7:4 5:8",
   IN_LEAD | IN_ARP | IN_PAD | IN_WIND | IN_BASS | IN_DRUM, 11, 12, 9, 6, -1, -1},
  {8, "3 4 1 1 3 4 5 5", "+3:8 +2:8 +1:12 7:4 +1:16 5:16 +3:8 +4:8 +5:12 +4:4 +2:16 r:16",
   IN_LEAD | IN_ARP | IN_PAD | IN_WIND | IN_BASS | IN_DRUM | IN_HALF, 11, 12, 1, 9, -1, -1},
  {4, "1 4 7 1", "", IN_ARP | IN_PAD | IN_WIND | IN_BASS, 0, 0, 9, 8, -1, -1}};
// CH3 FIRE RING: heavy E phrygian, 124 bpm, deep kick and toms, chugging power-chord bass, a chant-like low lead. Weighty, not harsh.
static const MSec SEC_CH3[] = {
  {4, "15 15 25 15", "", IN_PAD | IN_BASS | IN_DRUM, 14, 8, 7, 0, -1, -1},
  {8, "15 2 3 2 6 7 2 15", "1:3 1:3 2:2 3:4 2:4 2:8 1:4 6:4 3:3 3:3 4:2 5:4 4:4 2:8 1:8 5:2 6:2 +1:4 6:4 5:4 +2:4 +1:2 7:2 6:4 4:4 6:4 +2:4 +1:8 +1:12 r:4",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 7, 8, 7, 12, -1, -1},
  {8, "15 2 15 2 4 2 15 15", "1:2 1:2 2:2 1:2 5:4 4:2 3:2 2:2 2:2 3:2 2:2 6:4 5:4",
   IN_LEAD | IN_PAD | IN_BASS | IN_DRUM, 7, 8, 7, 0, -1, -1},
  {4, "6 7 2 15", "", IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_HALF, 7, 8, 1, 12, -1, -1}};
// CH4 NIGHT CITADEL: mysterious B harmonic minor, 100 bpm, bell arp with a long echo, soft choir pad, slow wide melody. Calm, not scary.
static const MSec SEC_CH4[] = {
  {4, "1 6 4 5", "", IN_ARP | IN_PAD | IN_BASS, 0, 0, 8, 5, -1, -1},
  {8, "1 6 4 5 6 4 5 5", "5:6 3:2 1:8 2:4 3:4 6:8 4:6 6:2 +1:8 7:8 +2:4 7:4 +3:6 +2:2 +1:8 6:4 5:4 4:8 5:6 7:2 +2:8 +1:4 7:4 r:8",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM, 9, 10, 8, 12, -1, -1},
  {8, "1 1 6 6 4 4 5 5", "+5:16 +3:16 +1:16 6:16 4:16 6:16 7:16 r:16", IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_HALF, 9, 10, 1, 9, -1, -1},
  {4, "6 4 5 1", "", IN_ARP | IN_PAD | IN_BASS, 0, 0, 8, 5, -1, -1}};
// BOSS1: the chapter-1 motif at 136 bpm with a driving bass and four-on-the-floor; A minor colour.
static const MSec SEC_B1[] = {
  {2, "6 6", "", IN_BASS | IN_DRUM | IN_PAD, 14, 14, 4, 0, -1, -1},
  {8, "6 4 1 5 6 4 5 5", "3:2 5:2 +1:4 7:2 +1:2 5:4 6:2 5:2 3:2 5:2 6:8 5:2 +1:2 +3:4 +2:2 +1:2 5:4 7:2 +1:2 +2:2 7:2 5:8 "
   "+1:2 7:2 6:2 5:2 6:4 +1:4 +1:2 +2:2 +3:4 +2:4 +1:4 7:4 +2:4 5:8 7:2 +1:2 +2:2 +4:2 +2:8", IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 5, 6, 4, 3, -1, -1},
  {8, "4 5 6 6 4 5 3 3", "6:8 +1:8 7:8 +2:8 +1:16 +3:16 +1:8 6:8 +2:8 7:8 7:16 +3:16", IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 5, 6, 12, 7, -1, -1}};
// BOSS2: dorian storm at 128 bpm, 16th bells and a racing bass under the chapter-2 motif.
static const MSec SEC_B2[] = {
  {2, "1 1", "", IN_BASS | IN_DRUM | IN_WIND | IN_PAD, 14, 14, 4, 0, -1, -1},
  {8, "17 4 17 4 7 4 1 5", "1:4 5:4 4:2 5:2 6:4 6:8 5:4 4:4 3:4 4:2 5:2 +1:8 7:8 6:8 +2:4 +1:2 7:2 4:8 6:4 5:4 4:8 3:4 5:4 1:8 2:4 7:4 5:8",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_WIND | IN_CRASH, 5, 6, 5, 13, -1, -1},
  {8, "3 4 5 5 3 4 1 1", "+3:4 +2:4 +1:8 +2:4 +1:4 7:8 +2:16 7:8 5:8 +3:4 +4:4 +5:8 +4:8 +2:8 +1:16 5:16",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_WIND | IN_CRASH, 5, 6, 12, 4, -1, -1}};
// BOSS3: phrygian war drums at 144 bpm, galloping bass, the chapter-3 chant and a heavy riff.
static const MSec SEC_B3[] = {
  {2, "15 15", "", IN_BASS | IN_DRUM, 14, 14, 6, 0, -1, -1},
  {8, "15 2 3 2 6 7 2 15", "1:3 1:3 2:2 3:4 2:4 2:8 1:4 6:4 3:3 3:3 4:2 5:4 4:4 2:8 1:8 5:2 6:2 +1:4 6:4 5:4 +2:4 +1:2 7:2 6:4 4:4 6:4 +2:4 +1:8 +1:12 r:4",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 13, 8, 6, 12, -1, -1},
  {8, "15 2 15 2 15 2 4 2", "1:2 1:2 2:2 1:2 5:4 4:2 3:2 2:2 2:2 3:2 2:2 6:4 5:4", IN_LEAD | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 7, 8, 6, 11, -1, -1}};
// BOSS4: night pursuit at 120 bpm, B harmonic minor, ticking bells and a restless bass under the chapter-4 line.
static const MSec SEC_B4[] = {
  {2, "1 5", "", IN_BASS | IN_DRUM | IN_PAD, 14, 14, 12, 0, -1, -1},
  {8, "1 6 4 5 6 4 5 5", "5:6 3:2 1:8 2:4 3:4 6:8 4:6 6:2 +1:8 7:8 +2:4 7:4 +3:6 +2:2 +1:8 6:4 5:4 4:8 5:6 7:2 +2:8 +1:4 7:4 r:8",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 17, 10, 12, 4, -1, -1},
  {8, "1 1 6 6 4 4 5 5", "+1:2 +2:2 +3:4 +2:4 +1:4 7:8 5:8 6:2 7:2 +1:4 7:4 6:4 4:8 3:8 4:2 5:2 6:4 5:4 4:4 6:8 +1:8 7:2 +1:2 +2:4 +1:4 7:4 5:16",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 17, 10, 5, 12, -1, -1}};
// FINAL (OMEGA): 150 bpm, the four chapter motifs in turn, each in its own key and mode, over one relentless groove.
static const MSec SEC_FIN[] = {
  {2, "1 5", "", IN_BASS | IN_DRUM | IN_PAD, 14, 14, 5, 0, 47, SC_HMIN},
  {8, "6 4 1 5", "3:2 5:2 +1:4 7:2 +1:2 5:4 6:2 5:2 3:2 5:2 6:8 5:2 +1:2 +3:4 +2:2 +1:2 5:4 7:2 +1:2 +2:2 7:2 5:8", IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 5, 6, 4, 3, 48, SC_ION},
  {8, "17 4 17 4", "1:4 5:4 4:2 5:2 6:4 6:8 5:4 4:4 3:4 4:2 5:2 +1:8 7:8 6:8", IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_WIND | IN_CRASH, 5, 6, 5, 13, 50, SC_DOR},
  {8, "15 2 3 2", "1:3 1:3 2:2 3:4 2:4 2:8 1:4 6:4 3:3 3:3 4:2 5:4 4:4 2:8 1:8", IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 13, 8, 6, 12, 52, SC_PHR},
  {8, "1 6 4 5", "5:6 3:2 1:8 2:4 3:4 6:8 4:6 6:2 +1:8 7:8 +2:4 7:4", IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 17, 6, 12, 4, 47, SC_HMIN}};
// CLEAR: a short bright fanfare, then a soft looping "well done" in C major.
static const MSec SEC_CLR[] = {
  {2, "1,4 5,1", "1:2 1:1 1:1 3:2 5:2 4:2 6:2 +1:4 7:2 +2:2 +2:4 +1:8", IN_LEAD | IN_PAD | IN_BASS | IN_DRUM, 15, 15, 13, 0, -1, -1},
  {4, "1 4 6 5", "5:4 3:4 5:8 6:4 4:4 6:8 +1:4 6:4 3:8 2:8 5:8", IN_LEAD | IN_ARP | IN_PAD | IN_BASS, 0, 0, 2, 10, -1, -1}};
// ENDING: slow, warm G major, 76 bpm, piano arp, airy pad, a flute singing the thanks.
static const MSec SEC_END[] = {
  {4, "1 5 6 4", "", IN_ARP | IN_PAD | IN_BASS, 0, 0, 1, 10, -1, -1},
  {8, "1 5 6 4 1 5 4 5,1", "3:4 2:2 1:2 5:8 6:4 5:4 2:8 3:4 5:4 +1:8 +1:6 7:2 6:8 5:4 +1:4 +3:8 +2:6 +1:2 7:8 6:4 5:4 3:4 5:4 2:8 1:8",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM, 16, 16, 2, 10, -1, -1},
  {8, "4 5 3 6 2 5 1 1", "6:4 +1:4 +3:8 +2:6 7:2 5:8 3:4 5:4 7:8 6:6 5:2 3:8 2:4 4:4 6:8 5:4 7:4 +2:8 +1:12 7:2 6:2 5:16",
   IN_LEAD | IN_ARP | IN_PAD | IN_BASS | IN_DRUM | IN_CRASH, 16, 16, 11, 10, -1, -1},
  {4, "4 1 4 1", "", IN_ARP | IN_PAD | IN_BASS, 0, 0, 1, 10, -1, -1}};

#define SEC(a) a, (uint8_t)(sizeof(a) / sizeof(a[0]))
//                                 wave        mRat  mIdx mDec  mBase  atk    dec   sus   rel   lpHz  vib    vibHz det   glide  gate
static const MPatch P_EPIANO    = {WT_SINE, 1.f, 1.6f, 6.f, .3f, .003f, .9f, .25f, .35f, 4200, 0, 0, 0, 0, .9f};
static const MPatch P_PLUCK     = {WT_WARM, 2.f, 1.6f, 14.f, 0, .002f, .35f, .0f, .2f, 5000, 0, 0, 0, 0, .6f};
static const MPatch P_BELL      = {WT_SINE,    3.5f, 2.2f, 4.f,  .05f, .002f, 1.4f, .0f,  .9f,  5200, 0,     0,    0,    0,     .9f};
static const MPatch P_GLASS     = {WT_SINE,    2.76f,1.4f, 5.f,  .1f,  .003f, 1.1f, .0f,  .8f,  5600, 0,     0,    0,    0,     .9f};
static const MPatch P_LEAD_ROUND= {WT_ORGAN, 1.f, .5f, 8.f, .2f, .012f, .3f, .7f, .12f, 4600, .006f, 5.2f, 0, .03f, .92f};
static const MPatch P_LEAD_FLUTE= {WT_SINE, 2.f, .8f, 5.f, .35f, .045f, .4f, .8f, .25f, 5000, .008f, 5.f, 0, .05f, .95f};
static const MPatch P_LEAD_SQ   = {WT_SOFTSQ, 1.f, 0, 0, 0, .006f, .25f, .65f, .1f, 4200, .005f, 5.8f, 4.f, .02f, .85f};
static const MPatch P_LEAD_HORN = {WT_SAW, 1.f, 0, 0, 0, .02f, .5f, .75f, .15f, 3800, .005f, 5.f, 5.f, .03f, .9f};
static const MPatch P_LEAD_CHANT= {WT_ORGAN, 1.f, 0, 0, 0, .03f, .6f, .7f, .2f, 3400, .004f, 4.5f, 6.f, .04f, .95f};
static const MPatch P_PAD_WARM  = {WT_WARM, 1.f, 0, 0, 0, .35f, 1.5f, .8f, .8f, 2000, 0, 0, 7.f, .025f, 1.f};
static const MPatch P_PAD_AIR   = {WT_HOLLOW, 1.f, 0, 0, 0, .6f, 2.f, .75f, 1.2f, 2600, 0, 0, 9.f, .025f, 1.f};
static const MPatch P_PAD_DARK  = {WT_SAW, 1.f, 0, 0, 0, .25f, 1.f, .8f, .6f, 1300, 0, 0, 6.f, .025f, 1.f};
static const MPatch P_PAD_CHOIR = {WT_ORGAN, 1.f, 0, 0, 0, .5f, 2.f, .8f, 1.2f, 1800, .004f, 4.f, 8.f, .025f, 1.f};
static const MPatch P_BASS_ROUND= {WT_WARM, 1.f, .8f, 9.f, .2f, .004f, .4f, .55f, .08f, 1400, 0, 0, 0, 0, .85f};
static const MPatch P_BASS_PICK = {WT_SAW, 1.f, 0, 0, 0, .003f, .25f, .45f, .06f, 1200, 0, 0, 0, 0, .7f};
static const MPatch P_BASS_HEAVY= {WT_SOFTSQ, .5f, .9f, 7.f, .25f, .003f, .2f, .5f, .05f, 1000, 0, 0, 0, 0, .75f};
static const MPatch P_BASS_SOFT = {WT_SINE, 2.f, .6f, 4.f, .25f, .01f, .8f, .6f, .2f, 1100, 0, 0, 0, 0, .95f};
//                         kickF kickSw kickDec kickLv  snTone snBp  snDec snLv  hatDec hatLv openDec tomF tomLv crash
static const MKit K_SOFT  = {50, 90, .28f, 0.64f, 200, 1950, .12f, .35f, .03f, .256f, .2f, 110, .4f, .15f};
static const MKit K_POP   = {52, 120, .3f, 0.72f, 190, 2340, .15f, .5f, .035f, .32f, .22f, 120, .5f, .2f};
static const MKit K_HEAVY = {44, 140, .38f, 0.8f, 170, 1950, .18f, .55f, .04f, .288f, .25f, 85, .7f, .22f};
static const MKit K_AIR   = {54, 80, .25f, 0.56f, 220, 3120, .14f, .35f, .03f, .272f, .3f, 130, .4f, .15f};
static const MKit K_NIGHT = {48, 100, .32f, 0.64f, 180, 1690, .16f, .4f, .03f, .256f, .3f, 100, .45f, .15f};
static const MKit K_DRIVE = {50, 150, .26f, 0.8f, 200, 2470, .14f, .55f, .03f, .336f, .2f, 115, .6f, .2f};

static const MSong SONGS[MU_N] = {
  // name    bpm   swing key scale    lead          arp       bass          pad          kit      lO aO  bO  pO   lvL   lvA   lvB   lvP   lvD   lvW   echo: beats fb   lead  arp   verb: lead arp  pad   drum  gain
  {"MENU", 90, .08f, 62, SC_ION, P_LEAD_FLUTE, P_EPIANO, P_BASS_SOFT, P_PAD_WARM, K_SOFT, 0, 0, -2, -1, .55f, .588f, 0.35f, .24f, .85f, 0, .75f, .3f, .2f, .25f, .3f, .35f, .4f, .1f, .607f, SEC(SEC_MENU), {0, 1, 2, 1, 3}, 5, 1},
  {"CH1", 116, .0f, 60, SC_ION, P_LEAD_ROUND, P_PLUCK, P_BASS_ROUND, P_PAD_WARM, K_POP, 0, 0, -2, -1, .5f, .476f, 0.39f, .208f, .55f, 0, .75f, .28f, .18f, .25f, .25f, .25f, .35f, .08f, .889f, SEC(SEC_CH1), {0, 1, 2, 3}, 4, 1},
  {"CH2", 108, .0f, 62, SC_DOR, P_LEAD_FLUTE, P_GLASS, P_BASS_SOFT, P_PAD_AIR, K_AIR, 0, 1, -2, -1, .5f, .42f, 0.35f, .256f, .8f, .5f, .75f, .38f, .25f, .35f, .35f, .4f, .45f, .1f, .555f, SEC(SEC_CH2), {0, 1, 2, 1, 3}, 5, 1},
  {"CH3", 124, .0f, 52, SC_PHR, P_LEAD_CHANT, P_PLUCK, P_BASS_HEAVY, P_PAD_DARK, K_HEAVY, 1, 1, -1, 0, .608f, .549f, 0.42f, .208f, .6f, 0, .5f, .25f, .12f, .2f, .2f, .2f, .3f, .1f, .914f, SEC(SEC_CH3), {0, 1, 2, 1, 3}, 5, 1},
  {"CH4", 100, .06f, 59, SC_HMIN, P_LEAD_FLUTE, P_BELL, P_BASS_SOFT, P_PAD_CHOIR, K_NIGHT, 0, 1, -2, -1, .45f, .42f, 0.35f, .24f, .7f, 0, .75f, .45f, .3f, .4f, .4f, .45f, .5f, .12f, .674f, SEC(SEC_CH4), {0, 1, 2, 1, 3}, 5, 1},
  {"BOSS1", 136, .0f, 60, SC_ION, P_LEAD_SQ, P_PLUCK, P_BASS_PICK, P_PAD_WARM, K_DRIVE, 0, 0, -2, -1, .42f, .392f, 0.39f, .176f, .6f, 0, .75f, .22f, .12f, .15f, .2f, .2f, .3f, .06f, .982f, SEC(SEC_B1), {0, 1, 2}, 3, 1},
  {"BOSS2", 128, .0f, 62, SC_DOR, P_LEAD_SQ, P_GLASS, P_BASS_PICK, P_PAD_AIR, K_DRIVE, 0, 1, -2, -1, .483f, .273f, 0.39f, .192f, .6f, .35f, .75f, .25f, .12f, .2f, .2f, .25f, .3f, .06f, .834f, SEC(SEC_B2), {0, 1, 2}, 3, 1},
  {"BOSS3", 144, .0f, 52, SC_PHR, P_LEAD_HORN, P_PLUCK, P_BASS_HEAVY, P_PAD_DARK, K_HEAVY, 1, 1, -1, 0, .54f, .51f, 0.42f, .176f, .62f, 0, .5f, .2f, .1f, .15f, .18f, .2f, .25f, .06f, .948f, SEC(SEC_B3), {0, 1, 2}, 3, 1},
  {"BOSS4", 120, .0f, 59, SC_HMIN, P_LEAD_SQ, P_BELL, P_BASS_PICK, P_PAD_CHOIR, K_NIGHT, 0, 1, -2, -1, .483f, .273f, 0.39f, .192f, .58f, 0, .75f, .3f, .15f, .25f, .25f, .3f, .35f, .08f, 1.f, SEC(SEC_B4), {0, 1, 2}, 3, 1},
  {"FINAL", 150, .0f, 47, SC_HMIN, P_LEAD_HORN, P_PLUCK, P_BASS_PICK, P_PAD_DARK, K_DRIVE, 1, 1, -1, 0, .4f, .364f, 0.42f, .176f, .62f, .3f, .75f, .2f, .1f, .15f, .18f, .2f, .25f, .06f, 1.11f, SEC(SEC_FIN), {0, 1, 2, 3, 4}, 5, 1},
  {"CLEAR", 120, .0f, 60, SC_ION, P_LEAD_HORN, P_EPIANO, P_BASS_ROUND, P_PAD_WARM, K_POP, 0, 0, -2, -1, .5f, .532f, 0.35f, .24f, .7f, 0, .75f, .25f, .15f, .25f, .3f, .3f, .4f, .12f, .752f, SEC(SEC_CLR), {0, 1}, 2, 1},
  {"ENDING", 76, .06f, 55, SC_ION, P_LEAD_FLUTE, P_EPIANO, P_BASS_SOFT, P_PAD_AIR, K_SOFT, 1, 1, -1, 0, .5f, .56f, .5f, .256f, .6f, 0, .75f, .35f, .25f, .3f, .4f, .4f, .5f, .15f, .551f, SEC(SEC_END), {0, 1, 2, 1, 3}, 5, 1}};
#undef SEC

// ---------- parsed song data (filled once by musInit from the strings above)
struct MNote { int16_t at; int8_t deg, oct, acc; uint8_t len; };        // deg 0 = rest
struct MChord { int8_t deg, kind; };                                    // kind: 0 triad, 1 seventh, 2 sus4, 3 sus2, 4 power
struct MSecP { int n0, nN, len, c0; };                                 // notes [n0, n0 + nN), melody loop length in steps, chords from c0 (2 per bar)
static const int MNOTE_MAX = 1400, MCHORD_MAX = 700; static MNote gNotes[MNOTE_MAX]; static MChord gChords[MCHORD_MAX]; static int gNoteN = 0, gChordN = 0;
static MSecP gSecP[MU_N][8]; static bool gMusOk = false; static int gMusWarn = 0;
static void musParse() {
  for (int s = 0; s < MU_N; s++) {
    const MSong& SG = SONGS[s];
    for (int k = 0; k < SG.nSec && k < 8; k++) {
      const MSec& sec = SG.sec[k]; MSecP& P = gSecP[s][k]; P.n0 = gNoteN; P.nN = 0; P.len = 0; P.c0 = gChordN;
      const char* c = sec.chords; int bars = 0;   // chords: one token per bar, "a,b" splits the bar
      while (*c && bars < sec.bars && gChordN + 2 <= MCHORD_MAX) {
        while (*c == ' ') c++; if (!*c) break;
        MChord half[2] = {{1, 0}, {1, 0}}; int nh = 0;
        while (*c && *c != ' ') {
          const char* c0 = c; MChord ch = {1, 0};
          if (*c >= '1' && *c <= '7') ch.deg = (int8_t)(*c++ - '0');
          if (*c == '7') { ch.kind = 1; c++; } else if (*c == 's' && c[1] == '4') { ch.kind = 2; c += 2; } else if (*c == 's' && c[1] == '2') { ch.kind = 3; c += 2; } else if (*c == '5') { ch.kind = 4; c++; }
          if (nh < 2) half[nh++] = ch;
          if (*c == ',') c++; else if (c == c0) { c++; gMusWarn++; }
        }
        if (nh == 1) half[1] = half[0];
        gChords[gChordN++] = half[0]; gChords[gChordN++] = half[1]; bars++;
      }
      for (; bars < sec.bars && gChordN >= 2 && gChordN + 2 <= MCHORD_MAX; bars++) { gChords[gChordN] = gChords[gChordN - 2]; gChords[gChordN + 1] = gChords[gChordN - 1]; gChordN += 2; }
      const char* m = sec.mel; int at = 0;   // melody tokens "deg:len"
      while (*m) {
        while (*m == ' ') m++; if (!*m) break;
        int oct = 0, deg = 0, acc = 0, len = 4;
        while (*m == '+' || *m == '-') { oct += *m == '+' ? 1 : -1; m++; }
        if (*m == 'r') { deg = 0; m++; } else if (*m >= '1' && *m <= '7') deg = *m++ - '0'; else gMusWarn++;
        while (*m == '#' || *m == 'b') { acc += *m == '#' ? 1 : -1; m++; }
        if (*m == ':') { m++; len = 0; while (*m >= '0' && *m <= '9') len = len * 10 + (*m++ - '0'); }
        while (*m && *m != ' ') m++;
        if (gNoteN < MNOTE_MAX && len > 0) { gNotes[gNoteN++] = {(int16_t)at, (int8_t)deg, (int8_t)oct, (int8_t)acc, (uint8_t)len}; P.nN++; }
        at += len;
      }
      P.len = at;
      if (at > 0 && (sec.bars * 16) % at) gMusWarn++;   // a melody must fit its section a whole number of times
    }
  }
}
static void musInit() { if (gMusOk) return; wtInit(); musParse(); gMusOk = true; }
static inline float midiHz(float m) { return 440.f * std::exp2((m - 69.f) / 12.f); }   // note-on only

// ---------- music voices. The music runs at half the output rate (MR): its parts sit below 9 kHz anyway, so this halves the cost. Only the
// noisy drums (snare, hats, shaker, cymbal) run at the full rate, where their air lives. A 4-point interpolator brings the rest back up.
static const float MR = AR * .5f;
static inline float lpCoefM(float fc) { return 1.f - std::exp(-2.f * PI_ * fc / MR); }
struct MVoice { bool on = false; uint8_t st = 0; float f = 440, fT = 440, ph = 0, mph = 0, ph2 = 0, env = 0, atkInc = 1, decMul = 1, sus = 1, relMul = .99f,
  fm = 0, fmMul = 1, fmBase = 0, fmA = 0, lp = 0, lpK = 1, gain = 1, vibPh = 0, vibT = 0; int gate = -1; bool solo = false; const MPatch* p = nullptr; };   // solo: skip the detuned twin   // st: 1 attack, 2 decay / sustain, 3 release
static void mvOn(MVoice& v, const MPatch& p, float midi, float vel, float durSec, bool legato) {
  float hz = midiHz(midi);
  if (legato && v.on && v.st != 3 && p.glide > 0) v.fT = hz;   // slur: keep the envelope, glide to the new pitch
  else { v.f = v.fT = hz; if (!v.on || v.env < .02f) { v.ph = 0; v.mph = 0; v.ph2 = .37f; v.env = 0; } v.st = 1; v.vibT = 0; v.fm = p.mIdx; v.fmA = 0; }   // a still-sounding voice ramps up from where it is: no click
  v.on = true; v.p = &p; v.gain = vel;
  v.atkInc = 1.f / std::max(8.f, p.atk * MR); v.decMul = std::exp(-4.6f / std::max(16.f, p.dec * MR)); v.sus = p.sus; v.relMul = std::exp(-6.9f / std::max(16.f, p.rel * MR));
  v.fmMul = std::exp(-p.mDec / MR); v.fmBase = p.mBase; v.lpK = p.lpHz > 0 ? lpCoefM(std::min(p.lpHz * (.7f + hz / 1400.f), 9000.f)) : 1.f;   // a little key tracking
  v.gate = durSec > 0 ? (int)(durSec * MR) : -1;
}
static inline void mvOff(MVoice& v) { if (v.on && v.st != 3) v.st = 3; }
static void mvRender(MVoice& v, float* out, int n) {   // adds n (<= 64) music-rate samples of the voice into out
  if (!v.on) return; const MPatch& p = *v.p;
  if (v.gate >= 0) { v.gate -= n; if (v.gate < 0) { v.gate = -1; mvOff(v); } }
  if (v.f != v.fT) { float k = p.glide > 0 ? std::min(1.f, n / (p.glide * MR)) : 1.f; v.f += (v.fT - v.f) * k; if (std::fabs(v.f - v.fT) < .01f) v.f = v.fT; }
  float f = v.f; v.vibT += n / MR;
  if (p.vib > 0 && v.vibT > .25f) { v.vibPh = wrap1(v.vibPh + p.vibHz * n / MR); float d = std::min(1.f, (v.vibT - .25f) * 2.f); f *= 1.f + p.vib * d * wt(gWt[WT_SINE], v.vibPh); }   // vibrato eases in after a quarter second
  const float inc = f / MR, minc = inc * p.mRatio, inc2 = inc * (1.f + p.det * .000578f);
  const float* T = gWt[p.wave]; const float* SN = gWt[WT_SINE]; const bool fm = p.mIdx > 0 || p.mBase > 0, two = p.det > 0 && !v.solo;
  float ph = v.ph, mph = v.mph, ph2 = v.ph2, env = v.env, lp = v.lp, fmv = v.fm, fa = v.fmA;
  const float lpK = v.lpK, g = v.gain, sus = v.sus, dm = v.decMul, rm = v.relMul, ai = v.atkInc, fb = v.fmBase, fmm = v.fmMul; uint8_t st = v.st;
  for (int i = 0; i < n; i++) {
    if (st == 1) { env += ai; if (env >= 1) { env = 1; st = 2; } } else if (st == 2) env = sus + (env - sus) * dm; else env *= rm;
    float o;
    if (fm) { mph += minc; if (mph >= 1) mph -= 1; fa += (1.f - fa) * .016f; float md = (fmv * fa + fb) * wt(SN, mph) * .159f; fmv *= fmm;   // the index rises over ~3 ms, then fades
      o = wt(T, wrap1(ph + md)); if (two) { ph2 += inc2; if (ph2 >= 1) ph2 -= 1; o = (o + wt(T, wrap1(ph2 + md))) * .5f; } }
    else { o = wt(T, ph); if (two) { ph2 += inc2; if (ph2 >= 1) ph2 -= 1; o = (o + wt(T, ph2)) * .5f; } }
    ph += inc; if (ph >= 1) ph -= 1;
    lp += (o - lp) * lpK; out[i] += lp * env * g;
  }
  v.ph = ph; v.mph = mph; v.ph2 = ph2; v.env = env; v.lp = lp; v.fm = fmv; v.fmA = fa; v.st = st;
  if (env < 1e-3f && (st == 3 || (st == 2 && sus <= 0))) v.on = false;
}
// drums: one small synth each. Kick and toms at the music rate; snare, hats, shaker and cymbal at the full rate ("air" drums).
struct MDrumV { bool on = false; float t = 0, a = 0, rs = 0, aMul = 1, ph = 0, f = 50, fe = 0, feMul = 1, sw = 0, lp = 0, bp = 0, lp2 = 0; int kind = 0, rN = 0; };
enum { DK_KICK, DK_TOM, DK_SNARE, DK_RIM, DK_HAT, DK_OPEN, DK_SHAKE, DK_CRASH };   // from DK_SNARE on: full rate
static uint32_t gMusSeed = 4242; static inline float mrn() { gMusSeed = gMusSeed * 1664525u + 1013904223u; return (float)(int32_t)gMusSeed * (1.f / 2147483648.f); }
static void drumOn(MDrumV& d, int kind, const MKit& K, float vel, float pitch = 1) {
  const float R = kind >= DK_SNARE ? AR : MR; const int ramp = kind >= DK_SNARE ? 44 : 22;   // ~1 ms
  if (!d.on) { d.a = 0; d.ph = 0; } d.on = true; d.kind = kind; d.t = 0; d.fe = 1; float a0 = d.a, pk = 0;
  switch (kind) {
    case DK_KICK: d.f = K.kickF; d.sw = K.kickSw; d.feMul = std::exp(-1.f / (.035f * R)); d.aMul = std::exp(-1.f / (K.kickDec * .45f * R)); pk = K.kickLv; break;
    case DK_TOM: d.f = K.tomF * pitch; d.sw = K.tomF * pitch * .5f; d.feMul = std::exp(-1.f / (.08f * R)); d.aMul = std::exp(-1.f / (.22f * R)); pk = K.tomLv; break;
    case DK_SNARE: case DK_RIM: d.f = K.snTone; d.sw = 0; d.aMul = std::exp(-1.f / ((kind == DK_RIM ? .04f : K.snDec * .5f) * R)); pk = K.snLv * (kind == DK_RIM ? .55f : 1.f); d.feMul = std::exp(-1.f / (.03f * R)); break;
    case DK_HAT: d.aMul = std::exp(-1.f / (K.hatDec * .5f * R)); pk = K.hatLv; break;
    case DK_OPEN: d.aMul = std::exp(-1.f / (K.openDec * .5f * R)); pk = K.hatLv * .8f; break;
    case DK_SHAKE: d.aMul = std::exp(-1.f / (.03f * R)); pk = K.hatLv * .7f; break;
    case DK_CRASH: d.aMul = std::exp(-1.f / (.9f * R)); pk = K.crashLv; break;
  }
  d.rN = ramp; d.rs = (pk * vel - a0) / ramp; d.a = a0;   // a short ramp from the current level: a retriggered drum keeps its phase and never clicks
}
static void drumRender(MDrumV& d, const MKit& K, float* out, int n) {   // n samples at the drum's own rate
  if (!d.on) return;
  float a = d.a, rs = d.rs; int rN = d.rN; float ph = d.ph, fe = d.fe, lp = d.lp, bp = d.bp, lp2 = d.lp2;
  switch (d.kind) {
    case DK_KICK: case DK_TOM: {   // warm tone with a falling pitch (its harmonics carry the thump on a small speaker), a tiny click on the kick
      const float* W = gWt[WT_WARM]; const float iR = 1.f / MR;
      for (int i = 0; i < n; i++) { ph += (d.f + d.sw * fe * fe) * iR; if (ph >= 1) ph -= 1; fe *= d.feMul; float o = wt(W, ph); if (d.kind == DK_KICK && d.t < .004f) o += mrn() * .25f * (1 - d.t * 250); d.t += iR;
        out[i] += o * a; if (rN) { a += rs; rN--; } else a *= d.aMul; }
      break; }
    case DK_SNARE: case DK_RIM: {   // body tone + band-passed noise (Chamberlin SVF, fixed cutoff)
      float w = PI_ * std::min(6000.f, d.kind == DK_RIM ? K.snBp * 1.6f : K.snBp) / AR, f = 2.f * (w - w * w * w * (1.f / 6.f)), q = d.kind == DK_RIM ? .5f : .9f;
      for (int i = 0; i < n; i++) { ph += d.f * (1.f / AR); if (ph >= 1) ph -= 1; float tone = wt(gWt[WT_SINE], ph) * fe; fe *= d.feMul; float x = mrn(); float hp = x - lp - q * bp; bp += f * hp; lp += f * bp;
        out[i] += (tone * .6f + bp * 1.1f) * a; if (rN) { a += rs; rN--; } else a *= d.aMul; }
      break; }
    default: {   // hats, shaker, crash: noise minus its low part, then rounded off at the top
      float kLo = d.kind == DK_SHAKE ? .25f : d.kind == DK_CRASH ? .35f : .5f, kHi = d.kind == DK_CRASH ? .55f : .7f;
      for (int i = 0; i < n; i++) { float x = mrn(); lp += (x - lp) * kLo; float h = x - lp; lp2 += (h - lp2) * kHi; out[i] += lp2 * a; if (rN) { a += rs; rN--; } else a *= d.aMul; }
      break; }
  }
  d.a = a; d.rN = rN; d.ph = ph; d.fe = fe; d.lp = lp; d.bp = bp; d.lp2 = lp2; if (a < 6e-4f && !rN) d.on = false;
}

// ---------- a player = one song playing; two players let songs cross-fade
static const int ECHO_N = 16384;   // music-rate samples (0.74 s)
struct MPlayer {
  int song = -1; float gain = 0, gT = 0, gStep = 0;   // gStep per music-rate sample
  int ord = 0, sec = 0, bar = 0, step = 0, toStep = 0, barsDone = 0;
  MVoice lead, arp[3], bass, pad[4]; int arpI = 0, padChord = -1;
  MDrumV kick, tom, snare, hat, shk, crash;
  float windLp = 0, windBp = 0, windLfo = 0, windG = 0;
  float echo[ECHO_N]; int ei = 0; float eLp = 0;
};
static MPlayer gPl[2]; static int gPlCur = 0, gPendSong = -2; static float gPendFade = 1.5f;
static float gMusLv = 0; static int gSongNow = MU_SILENT;
static uint8_t gMusMask = 0xff;   // harness: mute parts (IN_* bits)
static const float MUS_BUS = .43f;   // music bus level in the final mix (music sits under the effects)
// shared reverb on the music bus (Freeverb style: 4 damped combs + 2 allpasses, music rate), so tails carry across a cross-fade
static const int RV_C[4] = {557, 593, 641, 677}, RV_A[2] = {277, 219};
static float gRvC[4][680], gRvA[2][280], gRvLp[4]; static int gRvCi[4], gRvAi[2];
static inline float reverb(float x) {
  float o = 0;
  for (int k = 0; k < 4; k++) { float& y = gRvC[k][gRvCi[k]]; o += y; gRvLp[k] += (y - gRvLp[k]) * .6f; y = x + gRvLp[k] * .8f; if (++gRvCi[k] >= RV_C[k]) gRvCi[k] = 0; }
  o *= .25f;
  for (int k = 0; k < 2; k++) { float& b = gRvA[k][gRvAi[k]]; float y = b - o; b = o + b * .5f; o = y; if (++gRvAi[k] >= RV_A[k]) gRvAi[k] = 0; }
  return o;
}
static const MSec& plSec(const MPlayer& P) { return SONGS[P.song].sec[P.sec]; }
static void plStart(MPlayer& P, int song) {
  P.song = song; P.ord = 0; P.sec = SONGS[song].order[0]; P.bar = 0; P.step = 0; P.toStep = 0; P.barsDone = 0; P.arpI = 0; P.padChord = -1;
  P.lead = MVoice(); P.bass = MVoice(); for (auto& v : P.arp) v = MVoice(); for (auto& v : P.pad) v = MVoice();
  P.kick = P.tom = P.snare = P.hat = P.shk = P.crash = MDrumV(); P.windG = 0;
  std::fill(P.echo, P.echo + ECHO_N, 0.f); P.ei = 0; P.eLp = 0;
}
static void chordTones(int key, int sc, MChord c, int t[4]) {   // root, third, fifth, top (7th, or the root an octave up), in semitones
  const int8_t* SC = SCALES[sc]; int d = c.deg - 1; auto deg = [&](int k) { int i = d + k; return SC[i % 7] + 12 * (i / 7); };
  t[0] = deg(0); t[1] = deg(2); t[2] = deg(4); t[3] = deg(6);
  if (c.kind == 2) t[1] = deg(3); else if (c.kind == 3) t[1] = deg(1);
  if (c.kind == 4) { t[1] = deg(4); t[2] = deg(7); t[3] = deg(11); } else if (c.kind != 1) t[3] = deg(7);
  for (int k = 0; k < 4; k++) t[k] += key;
}
static void plStep(MPlayer& P) {   // one 16th step: trigger what the patterns say, then advance
  const MSong& SG = SONGS[P.song]; const MSec& sec = plSec(P); const MSecP& SP = gSecP[P.song][P.sec];
  const int key = sec.key >= 0 ? sec.key : SG.key, sc = sec.scale >= 0 ? sec.scale : SG.scale, inst = sec.inst & gMusMask, st = P.step;
  const bool last = P.bar == sec.bars - 1, half = (inst & IN_HALF) != 0;
  const int chordId = P.bar * 2 + (st >= 8); MChord ch = gChords[SP.c0 + chordId]; int ct[4]; chordTones(key, sc, ch, ct);
  const float stepSec = 60.f / (SG.bpm * 4.f);
  if (inst & IN_DRUM) {
    const MDrum& D = DRUMS[last ? sec.fill : sec.dp]; const int ds = half ? (st >> 1) + (P.bar & 1) * 8 : st;
    if (!half || (st & 1) == 0) {
      auto vel = [](char c) { return c == 'x' ? 1.f : c == 'o' ? .55f : 0.f; }; const float hum = 1.f + mrn() * .06f;   // a little human variation
      if (float v = vel(D.k[ds])) drumOn(P.kick, DK_KICK, SG.kit, v);
      if (float v = vel(D.s[ds])) drumOn(P.snare, DK_SNARE, SG.kit, v * hum);
      if (float v = vel(D.h[ds])) drumOn(P.hat, DK_HAT, SG.kit, v * hum);
      switch (D.p[ds]) { case 't': drumOn(P.tom, DK_TOM, SG.kit, 1, 1); break; case 'T': drumOn(P.tom, DK_TOM, SG.kit, .9f, 1.5f); break; case 'h': drumOn(P.hat, DK_OPEN, SG.kit, 1); break;
        case 's': drumOn(P.shk, DK_SHAKE, SG.kit, hum); break; case 'r': drumOn(P.snare, DK_RIM, SG.kit, hum); break; case 'c': drumOn(P.crash, DK_CRASH, SG.kit, 1); break; }
    }
    if (st == 0 && P.bar == 0 && (inst & IN_CRASH)) drumOn(P.crash, DK_CRASH, SG.kit, 1);
  }
  if (inst & IN_BASS) {
    const char* bp = BASSP[sec.bp]; char c = bp[st];
    if (c == '.') mvOff(P.bass);
    else if (c != '-') {
      int note = c == '3' ? ct[1] : c == '5' ? ct[2] : c == '7' ? ct[3] : ct[0]; const int lo = SG.key + 12 * SG.bassOct - 5;
      while (note < lo) note += 12; while (note >= lo + 12) note -= 12; if (c == '8') note += 12;
      int len = 1; while (st + len < 16 && bp[st + len] == '-') len++;
      mvOn(P.bass, SG.bass, (float)note, SG.lvBass * (c == '8' ? .85f : 1.f), len * stepSec * SG.bass.gate, false); }
  } else mvOff(P.bass);
  if (inst & IN_ARP) {
    const char* ap = ARPP[sec.ap]; char c = ap[st];
    if (c >= '1' && c <= '6') { int k = c - '1'; int note = (k < 4 ? ct[k] : ct[k - 3] + 12) + 12 * SG.arpOct; while (note < SG.key + 12 * SG.arpOct - 2) note += 12;
      int len = 1; while (st + len < 16 && ap[st + len] == '.') len++;
      MVoice& v = P.arp[P.arpI]; P.arpI = (P.arpI + 1) % 3; mvOn(v, SG.arp, (float)note, SG.lvArp * (st % 4 == 0 ? 1.f : .8f), std::min(len, 4) * stepSec * SG.arp.gate, false); }
  }
  if (inst & IN_PAD) {   // pad: four voices follow the chord, each moving to the nearest new tone (sorted voicing inside one octave)
    if (chordId != P.padChord || !P.pad[0].on || P.pad[0].st == 3) {
      P.padChord = chordId; const int base = SG.key + 12 * SG.padOct; int nt[4];
      for (int k = 0; k < 4; k++) { int note = ct[k]; while (note < base) note += 12; while (note >= base + 12) note -= 12; nt[k] = note; }
      std::sort(nt, nt + 4); for (int k = 1; k < 4; k++) if (nt[k] == nt[k - 1]) nt[k] += 12; std::sort(nt, nt + 4);
      for (int k = 0; k < 4; k++) { P.pad[k].solo = k < 2; mvOn(P.pad[k], SG.pad, (float)nt[k], SG.lvPad * (k == 0 ? 1.f : .8f), -1, true); }
    }
  } else for (auto& v : P.pad) mvOff(v);
  if ((inst & IN_LEAD) && SP.len > 0 && SP.nN > 0) {   // lead: the melody loops inside its section
    const int pos = (P.bar * 16 + st) % SP.len;
    for (int i = 0; i < SP.nN; i++) { const MNote& N = gNotes[SP.n0 + i]; if (N.at != pos) continue;
      if (N.deg == 0) { mvOff(P.lead); break; }
      int note = key + 12 * (SG.leadOct + N.oct) + SCALES[sc][N.deg - 1] + N.acc;
      mvOn(P.lead, SG.lead, (float)note, SG.lvLead, N.len * stepSec * SG.lead.gate, true); break; }
  } else mvOff(P.lead);
  if (++P.step >= 16) { P.step = 0; P.barsDone++;
    if (++P.bar >= sec.bars) { P.bar = 0; if (++P.ord >= SG.nOrder) P.ord = SG.loopTo; P.sec = SG.order[P.ord]; P.padChord = -1; } }
}
// adds n music-rate samples of the player: dry and reverb send at the music rate, the air drums at the full rate (2n samples); all faded
static void plRender(MPlayer& P, float* dry, float* vsend, float* air, int n) {
  const MSong& SG = SONGS[P.song]; static float lead[64], arp[64], bass[64], pad[64], drm[64], wnd[64], hi[128];
  const int eLen = std::min(ECHO_N - 1, (int)(SG.echoBeats * 60.f / SG.bpm * MR));
  int done = 0;
  while (done < n) {
    if (P.toStep <= 0) { float stepSec = 60.f / (SG.bpm * 4.f) * (1.f + ((P.step & 1) ? -SG.swing : SG.swing)); plStep(P); P.toStep += (int)(stepSec * MR + .5f); }
    const int m = std::min(std::min(n - done, P.toStep), 64);
    std::fill(lead, lead + m, 0.f); std::fill(arp, arp + m, 0.f); std::fill(bass, bass + m, 0.f); std::fill(pad, pad + m, 0.f); std::fill(drm, drm + m, 0.f); std::fill(hi, hi + 2 * m, 0.f);
    mvRender(P.lead, lead, m); for (auto& v : P.arp) mvRender(v, arp, m); mvRender(P.bass, bass, m); for (auto& v : P.pad) mvRender(v, pad, m);
    drumRender(P.kick, SG.kit, drm, m); drumRender(P.tom, SG.kit, drm, m);
    drumRender(P.snare, SG.kit, hi, 2 * m); drumRender(P.hat, SG.kit, hi, 2 * m); drumRender(P.shk, SG.kit, hi, 2 * m); drumRender(P.crash, SG.kit, hi, 2 * m);
    const float wT = (plSec(P).inst & IN_WIND & gMusMask) ? SG.lvWind : 0.f; bool wind = wT > 0 || P.windG > 1e-4f;   // wind: noise through a slowly sweeping band-pass, swelling in gusts
    if (wind) {
      P.windLfo = wrap1(P.windLfo + .07f * m / MR); const float* SN = gWt[WT_SINE];
      float fc = 500.f + 700.f * (.5f + .5f * wt(SN, P.windLfo)) + 300.f * wt(SN, wrap1(P.windLfo * 3.f + .2f)), w = PI_ * fc / MR, f = 2.f * (w - w * w * w * (1.f / 6.f));
      float sw = .35f + .65f * (.5f + .5f * wt(SN, wrap1(P.windLfo * 2.f + .5f)));
      for (int i = 0; i < m; i++) { P.windG += (wT - P.windG) * .0001f; float x = mrn(); float hp = x - P.windLp - .35f * P.windBp; P.windBp += f * hp; P.windLp += f * P.windBp; wnd[i] = P.windBp * P.windG * sw * .5f; }
    } else std::fill(wnd, wnd + m, 0.f);
    const float lD = SG.lvDrum, eL = SG.echoLead, eA = SG.echoArp, eF = SG.echoFb, vL = SG.vLead, vA = SG.vArp, vP = SG.vPad, vD = SG.vDrum * lD;
    for (int i = 0; i < m; i++) {   // mix: fade, echo (tempo synced, darkened feedback), reverb send
      if (P.gain != P.gT) { P.gain += P.gStep; if ((P.gStep >= 0 && P.gain > P.gT) || (P.gStep < 0 && P.gain < P.gT)) P.gain = P.gT; }
      const float g = P.gain * SG.gain, h0 = hi[2 * i], h1 = hi[2 * i + 1];
      int ri = P.ei - eLen; if (ri < 0) ri += ECHO_N; const float e = P.echo[ri]; P.eLp += (e - P.eLp) * .55f;
      P.echo[P.ei] = lead[i] * eL + arp[i] * eA + P.eLp * eF; if (++P.ei >= ECHO_N) P.ei = 0;
      dry[done + i] += (lead[i] + arp[i] + bass[i] + pad[i] + drm[i] * lD + wnd[i] + e) * g;
      vsend[done + i] += (lead[i] * vL + arp[i] * vA + pad[i] * vP + (drm[i] + h0) * vD + wnd[i] * .5f + e * .3f) * g;
      air[2 * (done + i)] += h0 * lD * g; air[2 * (done + i) + 1] += h1 * lD * g;
    }
    done += m; P.toStep -= m;
  }
}
static bool plQuiet(const MPlayer& P) { return P.song < 0 || (P.gain <= 0 && P.gT <= 0); }
// switch songs (any thread except the audio callback): fade the playing one out and the new one in. A song still fading out comes back where it was.
static void musSetSongLocked(int song, float fade) {
  musInit(); if (song < 0 || song >= MU_N) song = MU_SILENT; fade = std::max(.05f, fade); gPendSong = -2;
  MPlayer& A = gPl[gPlCur]; MPlayer& B = gPl[1 - gPlCur];
  auto fadeTo = [&](MPlayer& P, float t) { P.gT = t; P.gStep = (t - P.gain) / (fade * MR); };
  gSongNow = song;
  if (song < 0) { fadeTo(A, 0); fadeTo(B, 0); return; }
  if (A.song == song) { fadeTo(A, 1); fadeTo(B, 0); return; }
  if (B.song == song && B.gain > 0) { fadeTo(B, 1); fadeTo(A, 0); gPlCur = 1 - gPlCur; return; }
  fadeTo(A, 0);
  if (plQuiet(B) || B.gain < .002f) { plStart(B, song); B.gain = 0; fadeTo(B, 1); gPlCur = 1 - gPlCur; }
  else { B.gT = 0; B.gStep = -std::max(B.gain, .01f) / (.25f * MR); gPendSong = song; gPendFade = fade; }   // both busy: hurry the older tail out, then start
}
static void musSetSong(int song, float fade) { std::lock_guard<std::mutex> lk(audMx); musSetSongLocked(song, fade); }
static int musSong() { return gSongNow; }
// the music bus: renders 128 music-rate samples at a time into a small FIFO of full-rate samples
static float gMusQ[512]; static int gMusQn = 0; static float gUp[4];
static void musFill() {
  static float dry[128], vs[128], air[256]; const int h = 128;
  std::fill(dry, dry + h, 0.f); std::fill(vs, vs + h, 0.f); std::fill(air, air + 2 * h, 0.f);
  if (gPendSong >= 0) { MPlayer& B = gPl[1 - gPlCur]; if (B.gain <= 0) { int s = gPendSong; gPendSong = -2; plStart(B, s); B.gain = 0; B.gT = 1; B.gStep = 1.f / (gPendFade * MR); gPlCur = 1 - gPlCur; } }
  for (auto& P : gPl) if (!plQuiet(P)) plRender(P, dry, vs, air, h);
  if (gPl[gPlCur].song >= 0) aMusicBpm = SONGS[gPl[gPlCur].song].bpm;
  float* q = gMusQ + gMusQn;
  for (int i = 0; i < h; i++) {   // up to the full rate: 4-point midpoint interpolation (two samples of latency at the music rate)
    gUp[0] = gUp[1]; gUp[1] = gUp[2]; gUp[2] = gUp[3]; gUp[3] = dry[i] + reverb(vs[i]) * .9f;
    q[2 * i] = gUp[1] + air[2 * i]; q[2 * i + 1] = (9.f * (gUp[1] + gUp[2]) - gUp[0] - gUp[3]) * (1.f / 16.f) + air[2 * i + 1];
  }
  gMusQn += 2 * h;
}
static void musRender(float* out, int n) {   // n <= 256 full-rate samples
  while (gMusQn < n) musFill();
  std::copy(gMusQ, gMusQ + n, out); gMusQn -= n; std::copy(gMusQ + n, gMusQ + n + gMusQn, gMusQ);
}

// =====================================================================================================================================
static void audioMix(short* out, int n) {
  std::lock_guard<std::mutex> lk(audMx); AudFtz ftz;
  musInit();
  const float eg = aEngOn > .5f ? .09f : 0, ef = aEngFreq, wg = aWind;
  const float kE = lpCoef(380.f), kE2 = lpCoef(760.f), kW1 = lpCoef(1400.f), kW2 = lpCoef(500.f), kB1 = lpCoef(260.f), kB2 = lpCoef(90.f), kOut = lpCoef(11000.f), kMhp = lpCoef(50.f);
  static float mus[256], ext[256], mHp = 0, mHp2 = 0;
  const float* TT = gWt[WT_TONE]; const float* SN = gWt[WT_SINE];
  for (int b0 = 0; b0 < n; b0 += 256) {
    const int m = std::min(256, n - b0); const float mT = aMusic;
    if (gMusLv > .0005f || mT > 0) musRender(mus, m); else std::fill(mus, mus + m, 0.f);   // music bus (skipped entirely while music is off)
    std::fill(ext, ext + m, 0.f); if (aSfxHook) aSfxHook(ext, m);
    int act[NVOICE], na = 0; for (int k = 0; k < NVOICE; k++) if (voices[k].on) act[na++] = k;   // voices only start between calls (noiseHit waits for audMx)
    for (int i = 0; i < m; i++) {
      aEngG += (eg - aEngG) * .0003f; aWindG += (wg - aWindG) * .0003f;
      aPh += ef / AR; if (aPh > 1) aPh -= 1;
      float saw = aPh * 2 - 1; aLpE += (saw - aLpE) * kE; aLpE2 += (aLpE - aLpE2) * kE2;   // engine: two gentle stages, warm, not buzzy
      const bool nzOn = aWindG > 1e-5f || aBurnG > .001f || wg > 0 || aBurn > 0; float nz = 0, band = 0; if (nzOn) { nz = rn(); aLpW += (nz - aLpW) * kW1; aLpW2 += (aLpW - aLpW2) * kW2; band = aLpW - aLpW2; }
      aPh2 += ef * 1.012f / AR; if (aPh2 > 1) aPh2 -= 1; aPh3 += ef * 3.1f / AR; if (aPh3 > 1) aPh3 -= 1; aSubPh += ef * .5f / AR; if (aSubPh > 1) aSubPh -= 1;   // detuned second saw, turbine whine, sub octave
      float s = 0;
      if (aEngG > 1e-5f) s += (aLpE2 * 1.15f + (aPh2 * 2 - 1) * .22f + wt(SN, aSubPh) * .3f) * aEngG + wt(SN, aPh3) * aEngG * .08f;
      s += band * 2.2f * aWindG;
      aBurnG += (aBurn - aBurnG) * .0004f; if (aBurnG > .001f) { aLpB += (nz - aLpB) * kB1; aLpB2 += (aLpB - aLpB2) * kB2; s += (aLpB - aLpB2 * .6f) * 1.6f * aBurnG; }   // afterburner: deep rumbling roar
      float fx = 0;
      for (int j = 0; j < na; j++) { Voice& v = voices[act[j]]; if (!v.on) continue;
        float env; if (v.t < v.hold) { env = v.t < v.atk ? v.t / v.atk : 1.f; } else env = (v.env *= v.dmul); env *= v.gain;
        if (v.tone) { v.ph += v.fc / AR; if (v.ph > 1) v.ph -= 1; fx += wt(TT, v.ph) * env * .6f; }
        else { float fc = std::min(v.fc, 7000.f), w = PI_ * fc / AR, f = 2.f * (w - w * w * w * (1.f / 6.f)), x = rn();   // Chamberlin SVF
          float q = v.hp ? .9f : 1.25f, hpo = x - v.lp - q * v.bp; v.bp += f * hpo; v.lp += f * v.bp;
          fx += (v.hp ? v.bp * .55f : v.lp * 1.5f) * env; }
        if (v.t < v.dur - .1f) v.fc *= v.fmul; v.t += 1.f / AR; if (v.t >= v.dur) v.on = false;
      }
      fx += ext[i]; s += fx;
      { float d = aDly[aDlyI]; aDly[aDlyI] = s + d * .32f; aDlyI = (aDlyI + 1) % 7600; s += d * .22f; }   // short echo on the effects: blasts sound bigger, like over open land
      // music: smoothed level, a gentle dip under loud effects so they stay clear, no sub rumble a phone cannot play anyway
      gMusLv += (mT - gMusLv) * .00004f; const float a = std::fabs(fx); aFxEnv = a > aFxEnv ? aFxEnv + (a - aFxEnv) * .002f : aFxEnv * .99994f;
      const float mu = mus[i] * gMusLv / (1.f + aFxEnv * .6f); mHp += (mu - mHp) * kMhp; const float mh = mu - mHp; mHp2 += (mh - mHp2) * kMhp; s += (mh - mHp2) * MUS_BUS;   // 12 dB / octave below 50 Hz
      if (aMuted) s = 0;
      aOutLp += (s - aOutLp) * kOut; s = aOutLp;                          // round off the very top: no digital fizz
      aDcY = s - aDcX + .9995f * aDcY; aDcX = s; s = aDcY;                // DC blocker
      s *= aMaster; float pk = std::fabs(s); aPk = pk > aPk ? pk : aPk * .99992f; if (aPk > .8f) s *= .8f / aPk;   // gentle limiter: pile-ups get quieter instead of crushed
      s = s < -3.f ? -1.f : s > 3.f ? 1.f : s * (27.f + s * s) / (27.f + 9.f * s * s);   // soft clip (tanh shape) as the last safety
      out[b0 + i] = (short)(s * 28000);
    }
  }
}
