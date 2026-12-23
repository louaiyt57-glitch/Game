// ---- sfx.inc (owner: sfx): the sound hooks other files call (see iface.inc): boss abilities, boss intro / phase / down, chapter cards, UI, loops.
// Everything is made in code from the audio.inc voices: filtered-noise voices (low-pass or band-pass, cutoff glide) and sine voices (pitch glide).
// On top of those, this file adds two things the plain one-shots cannot do:
//  * scheduled one-shots (sxEv with a delay): little melodies, staggered volleys, echoes of a hit;
//  * sculpted voices (sxSc): one audio.inc voice held open whose gain and pitch this file moves every 32 samples: slow swells (wind-ups that
//    grow), long releases, vibrato, tremolo, and the four loops of sLoop with smooth gain. Gain only moves in small steps, so nothing clicks.
// Both run from sfxMix(), a thin wrapper that splits each audio buffer at the moments something has to start or move and calls audioMix() for
// each piece. api.inc's gameAudioMix() calls audioMix(); the #define at the end of this file routes that call through sfxMix() (sfx.inc is
// included before api.inc). Requested at integration: call sfxMix() in gameAudioMix() and drop the #define.
// The calm rule: round low-passed bodies, soft band-passed air, sine bells; no raw white noise, nothing above ~7 kHz on purpose, short attacks only
// on small sounds. Each hook uses at most 4 voices at once, so a busy fight does not steal the guns' voices.

static int gSong = MU_MENU;   // read by the music director (snddir.inc); sSetSong stays exactly as in the contract
static void sSetSong(int song) { gSong = song; }

// ---------- engine
enum { SX_LP, SX_BP, SX_TONE };
static int64_t sxClockV = 0;                        // audio samples mixed so far (sfxMix advances it on the audio thread; this file sits in
static inline int64_t sxNow() { return __atomic_load_n(&sxClockV, __ATOMIC_RELAXED); }   //  game.cpp's anonymous namespace, so no <atomic>)
struct SxEv { int64_t at; float f0, f1, dur, g; uint8_t k; };
static const int SXQ = 128; static SxEv sxQ[SXQ]; static int sxQn = 0;
struct SxSc { bool on = false; int vi = -1; float tag = 0; int64_t start = 0; uint8_t k = 0; signed char loop = -1;
  float f0 = 0, f1 = 0, sweep = 0, rise = 0, hold = 0, rel = 0, g = 0, vibR = 0, vibD = 0, trR = 0, trD = 0; };
static const int SXS = 24; static SxSc sxSc_[SXS];
struct SxLoop { bool on = false; float target = 0, level = 0; int64_t last = 0; };
static SxLoop sxL[LP_N];
static int64_t sxLastPump = 0;
static float sxP = 1.f;      // pitch factor of the sound being built (chapter colour)
static const int SXCH = 32;  // samples between updates of the sculpted voices

// one-shot now (d <= 0) or after d seconds; k = SX_LP / SX_BP / SX_TONE
static float sxG = 1.f;      // gain trim of the sound being built (per hook / per ability kind, from sound_report measurements)
static const float SX_BPMAX = 900.f;    // band-passed noise above this centre leaks air over 12 kHz through the filter's wide skirts: such sounds
                                        // are played as low-passed noise instead (a little darker, the calmer choice anyway)
static void sxEv(float d, int k, float f0, float f1, float dur, float g) {
  g *= sxG; if (aMuted || g <= 0) return; f0 *= sxP; f1 *= sxP; if (k == SX_BP && std::max(f0, f1) > SX_BPMAX) { k = SX_LP; f0 *= .8f; f1 *= .8f; g *= .5f; }
  if (d <= 0) { if (k == SX_TONE) toneHit(f0, f1, dur, g); else noiseHit(f0, f1, dur, g, k == SX_BP); return; }
  std::lock_guard<std::mutex> lk(audMx); if (sxQn >= SXQ) return;
  sxQ[sxQn++] = SxEv{sxNow() + (int64_t)(d * AR), f0, f1, dur, g, (uint8_t)k};
}
// sculpted voice (caller holds audMx): starts after d s, pitch / cutoff glides f0 -> f1 over `sweep` s (0 = stays at f0), gain rises over `rise` s
// (a soft curve, so long rises are real crescendos), holds `hold` s, then falls to -40 dB over `rel` s. Vibrato vibR Hz / vibD (share of the
// frequency), tremolo trR Hz / trD (0..1 dip). loop >= 0: holds while that loop is on, gain follows the loop's level.
static void sxScU(float d, int k, float f0, float f1, float sweep, float rise, float hold, float rel, float g, float vibR, float vibD, float trR, float trD, int loop) {
  g *= sxG; if (aMuted || g <= 0) return;
  if (k == SX_BP && std::max(f0, f1) * sxP > SX_BPMAX) { k = SX_LP; f0 *= .8f; f1 *= .8f; g *= .5f; }
  for (int i = 0; i < SXS; i++) if (!sxSc_[i].on) {
    SxSc& s = sxSc_[i]; s = SxSc(); s.on = true; s.vi = -1; s.tag = 3.0e7f + 16.f * i; s.start = sxNow() + (int64_t)(std::max(0.f, d) * AR);
    s.k = (uint8_t)k; s.loop = (signed char)loop; s.f0 = f0 * sxP; s.f1 = f1 * sxP; s.sweep = sweep; s.rise = std::max(.02f, rise); s.hold = hold;
    s.rel = std::max(.03f, rel); s.g = g; s.vibR = vibR; s.vibD = vibD; s.trR = trR; s.trD = std::min(.9f, trD); return; }
}
static void sxSc(float d, int k, float f0, float f1, float sweep, float rise, float hold, float rel, float g, float vibR = 0, float vibD = 0, float trR = 0, float trD = 0) {
  std::lock_guard<std::mutex> lk(audMx); sxScU(d, k, f0, f1, sweep, rise, hold, rel, g, vibR, vibD, trR, trD, -1);
}
// audio thread, audMx held: hand back due events (due[]), move loops and sculpted voices; returns how many samples may be mixed before the next
// thing has to happen
static int64_t sxPump(int64_t now, SxEv* due, int& nDue) {
  int64_t next = INT64_MAX;
  for (int i = 0; i < sxQn;) { if (sxQ[i].at <= now) { if (nDue < 32) due[nDue++] = sxQ[i]; sxQ[i] = sxQ[--sxQn]; } else { next = std::min(next, sxQ[i].at); i++; } }
  float dtc = (float)(now - sxLastPump) / AR; sxLastPump = now; bool active = false;
  float kL = 1.f - std::exp(-std::min(1.f, dtc) / .07f);
  for (int l = 0; l < LP_N; l++) { SxLoop& L = sxL[l]; if (!L.on) continue; active = true;
    if (now - L.last > (int64_t)(.2f * AR)) L.target = 0;                       // not called for 0.2 s: fade out by itself
    L.level += (L.target - L.level) * kL; if (L.target <= 0 && L.level < .002f) { L.on = false; L.level = 0; } }
  for (int i = 0; i < SXS; i++) { SxSc& s = sxSc_[i]; if (!s.on) continue;
    float t = (float)(now - s.start) / AR;
    if (t < 0) { next = std::min(next, s.start); continue; }
    active = true; bool end = false; float a;
    if (s.loop >= 0) { const SxLoop& L = sxL[s.loop]; end = !L.on; a = L.level * std::min(1.f, t / s.rise); }
    else if (t < s.rise) { float u = t / s.rise; a = u * u * (3 - 2 * u) * .5f + u * u * .5f; }   // soft start, then a real crescendo
    else if (t < s.rise + s.hold) a = 1;
    else { float u = (t - s.rise - s.hold) / s.rel; a = std::exp(-4.6f * u); end = u > 1.5f; }
    if (s.trD > 0) a *= 1.f - s.trD * .5f + s.trD * .5f * std::sin(6.2832f * s.trR * t);
    float u = s.sweep > 0 ? std::min(1.f, t / s.sweep) : 0.f, f = s.f0 * std::pow(s.f1 / s.f0, u);
    if (s.vibD > 0) f *= 1.f + s.vibD * std::sin(6.2832f * s.vibR * t);
    if (s.vi < 0) { if (end) { s.on = false; continue; }
      Voice& v = grabVoice(); v.on = true; v.tone = s.k == SX_TONE; v.hp = s.k == SX_BP; v.lp = 0; v.bp = 0; v.ph = 0; v.t = 0; v.atk = 1e-6f;
      v.hold = 1e9f; v.dur = s.tag; v.dk = 0; v.f0 = v.f1 = v.fc = f; v.fmul = 1; v.gain = 0; s.vi = (int)(&v - voices); }
    Voice& v = voices[s.vi];
    if (!v.on || v.dur != s.tag) { s.on = false; continue; }                       // stolen by a one-shot: let it go
    v.gain = a * s.g; v.fc = f;
    if (end) { v.on = false; s.on = false; }
  }
  return active ? SXCH : next == INT64_MAX ? INT64_MAX : next - now;
}
static void audioMixRaw(short* out, int n) { audioMix(out, n); }
static void sfxMix(short* out, int n) {
  int pos = 0;
  while (pos < n) {
    SxEv due[32]; int nd = 0; int64_t now = sxNow(), w;
    { std::lock_guard<std::mutex> lk(audMx); w = sxPump(now, due, nd); }
    for (int i = 0; i < nd; i++) { const SxEv& e = due[i]; if (e.k == SX_TONE) toneHit(e.f0, e.f1, e.dur, e.g); else noiseHit(e.f0, e.f1, e.dur, e.g, e.k == SX_BP); }
    int len = (int)std::min<int64_t>(w, n - pos); if (len < 1) len = 1;
    audioMixRaw(out + pos, len); pos += len; __atomic_store_n(&sxClockV, now + len, __ATOMIC_RELAXED);
  }
}

// ---------- small instruments
static inline float sxHz(float semi) { return 440.f * std::pow(2.f, semi / 12.f); }       // semitones from A4
static void sxBell(float d, float f, float dur, float g) { sxEv(d, SX_TONE, f, f, dur, g); sxEv(d, SX_TONE, f * 2.76f, f * 2.76f, dur * .3f, g * .14f); }   // soft chime: sine + a faint metal partial
static void sxPuff(float d, float f, float dur, float g) { sxEv(d, SX_LP, f, f * .18f, dur, g); }                  // round air puff
static void sxThump(float d, float f, float dur, float g) { sxEv(d, SX_TONE, f, f * .4f, dur, g); sxEv(d, SX_LP, f * 9, f * .9f, dur * .9f, g * .8f); }   // soft low body hit
static void sxChord(float d, const float* semi, int n, float step, float dur, float g) { for (int i = 0; i < n; i++) sxBell(d + i * step, sxHz(semi[i]), dur, g); }
// chapter colour: 1 bright, 2 airy (a step up), 3 heavy (lower), 4 mysterious (a little lower, wider vibrato)
static float sxChP(int ch) { static const float P[CH_N] = {1.f, 1.12f, .8f, .9f}; return P[std::max(0, std::min(CH_N - 1, ch))]; }
static float sxVib = 0;
static void sxSetCh(int ch) { ch = std::max(0, std::min(CH_N - 1, ch)); sxP = sxChP(ch); sxVib = ch == 3 ? .012f : ch == 1 ? .006f : .004f; }

// ---------- boss abilities: stage 0 = wind-up / telegraph (grows toward the release), stage 1 = release
// level trim per kind (from sound_report: loudest 400 ms of wind-up + release at about -18 dBFS for the heavy kinds, -20 middle, -22 light ones)
static const float SX_KG[AK_N] = {1.00f, 2.26f, 2.15f, 3.72f, 4.00f, 3.12f, 4.00f, 1.97f, 3.04f, 4.00f, 4.00f, 3.38f, 3.15f, 7.00f, 1.58f, 1.67f, 2.23f, 4.00f, 2.03f, 3.50f, 4.00f, 3.22f, 1.36f, 3.37f, 2.76f, 3.80f, 3.27f, 3.35f, 3.45f, 3.99f, 1.75f, 1.51f, 4.00f, 1.76f, 3.02f, 2.84f};
static void sAbility(int kind, int stage) {
  if (aMuted) return; sxSetCh(curChapter()); const float V = sxVib; sxG = kind > 0 && kind < AK_N ? SX_KG[kind] : 1.f;
  const bool w = stage == 0;
  switch (kind) {
  case AK_LASER:
    if (w) { sxSc(0, SX_TONE, 180, 540, .9f, .8f, .05f, .15f, .30f, 6, V); sxSc(0, SX_BP, 600, 2400, .9f, .8f, .05f, .12f, .09f); sxEv(0, SX_TONE, 880, 880, .07f, .07f); sxEv(.32f, SX_TONE, 880, 880, .07f, .07f); }
    else { sxEv(0, SX_BP, 2600, 700, .35f, .26f); sxEv(0, SX_TONE, 620, 240, .4f, .24f); sxPuff(0, 1400, .5f, .34f); }
    break;
  case AK_RING:
    if (w) { sxSc(0, SX_TONE, 330, 495, .5f, .45f, .05f, .2f, .17f, 5, V); sxBell(.25f, 990, .5f, .07f); }
    else { sxThump(0, 190, .45f, .38f); sxBell(0, 660, .7f, .11f); }
    break;
  case AK_PODBURST:
    if (w) { sxEv(0, SX_TONE, 520, 520, .06f, .13f); sxEv(.18f, SX_TONE, 700, 700, .06f, .13f); }
    else { sxPuff(0, 1800, .18f, .34f); sxEv(0, SX_TONE, 240, 110, .14f, .2f); sxPuff(.09f, 1700, .18f, .28f); sxEv(.09f, SX_TONE, 260, 120, .14f, .16f); }
    break;
  case AK_FAN:
    if (w) sxSc(0, SX_BP, 500, 1600, .5f, .45f, 0, .12f, .13f);
    else { for (int i = 0; i < 3; i++) sxEv(i * .045f, SX_BP, 900 + i * 300.f, 2600, .18f, .18f); sxEv(0, SX_TONE, 500, 300, .2f, .13f); }
    break;
  case AK_SHELLFAN:
    if (w) sxEv(0, SX_TONE, 300, 420, .25f, .15f);
    else for (int i = 0; i < 3; i++) { sxPuff(i * .065f, 1300, .25f, .3f - i * .04f); sxEv(i * .065f, SX_TONE, 170, 80, .2f, .18f); }
    break;
  case AK_SEEKERS:
    if (w) { sxEv(0, SX_TONE, 1046, 1046, .07f, .11f); sxEv(.14f, SX_TONE, 1046, 1046, .07f, .11f); sxEv(.28f, SX_TONE, 1318, 1318, .1f, .12f); }
    else { sxEv(0, SX_BP, 500, 2200, .45f, .2f); sxEv(.12f, SX_BP, 520, 2300, .45f, .18f); sxPuff(0, 900, .3f, .24f); }
    break;
  case AK_SHIELD:
    if (w) { sxSc(0, SX_TONE, 440, 660, .6f, .55f, .1f, .4f, .15f, 5, V); sxSc(.1f, SX_TONE, 660, 990, .6f, .5f, .1f, .4f, .09f, 5, V); sxSc(0, SX_BP, 1500, 3500, .6f, .5f, .1f, .3f, .05f); }
    else { sxBell(0, 523, 1.f, .13f); sxBell(.05f, 784, 1.f, .1f); sxThump(0, 260, .4f, .26f); }
    break;
  case AK_LATTICE:
    if (w) { static const float s[4] = {3, 7, 10, 15}; sxChord(0, s, 4, .09f, .3f, .075f); }
    else { sxEv(0, SX_TONE, 220, 200, .5f, .2f); sxPuff(0, 700, .35f, .2f); }
    break;
  case AK_MINES:
    if (w) for (int i = 0; i < 3; i++) sxEv(i * .1f, SX_TONE, 400 + i * 120.f, (400 + i * 120.f) * 1.5f, .12f, .11f);
    else for (int i = 0; i < 4; i++) { sxPuff(i * .05f, 1500, .12f, .15f); sxEv(i * .05f, SX_TONE, 600 - i * 60.f, 300, .1f, .09f); }
    break;
  case AK_LASH:
    if (w) sxSc(0, SX_BP, 1200, 3200, .6f, .55f, 0, .1f, .1f);
    else { sxEv(0, SX_BP, 3200, 900, .14f, .3f); sxEv(0, SX_TONE, 520, 140, .2f, .2f); sxEv(.1f, SX_BP, 2800, 800, .12f, .2f); }
    break;
  case AK_SUMMON:
    if (w) { sxEv(0, SX_TONE, 220, 220, .3f, .18f); sxEv(0, SX_TONE, 330, 330, .3f, .1f); sxEv(.32f, SX_TONE, 262, 262, .45f, .18f); sxEv(.32f, SX_TONE, 392, 392, .45f, .1f); }
    else { sxEv(0, SX_BP, 400, 1800, .5f, .18f); sxPuff(0, 600, .4f, .22f); }
    break;
  case AK_SPIRAL:
    if (w) sxSc(0, SX_TONE, 300, 600, .6f, .5f, .05f, .15f, .13f, 7, .02f);
    else { static const float r[6] = {1, 1.26f, 1.5f, 1.68f, 1.5f, 1.26f}; for (int i = 0; i < 6; i++) sxEv(i * .05f, SX_TONE, 500 * r[i], 520 * r[i], .1f, .085f); sxEv(0, SX_BP, 700, 1800, .35f, .11f); }
    break;
  case AK_RAIN:
    if (w) { static const float s[4] = {27, 24, 22, 19}; sxChord(0, s, 4, .08f, .3f, .055f); }
    else { for (int i = 0; i < 6; i++) sxEv(i * .07f + (i & 1) * .02f, SX_BP, 2400, 1200, .08f, .11f); sxPuff(0, 600, .3f, .12f); }
    break;
  case AK_METEORS:
    if (w) { sxSc(0, SX_TONE, 1400, 500, .9f, .7f, .1f, .1f, .11f); sxSc(0, SX_BP, 2000, 700, .9f, .7f, .1f, .1f, .07f); }
    else { sxPuff(0, 1600, .9f, .46f); sxEv(0, SX_TONE, 95, 32, .7f, .42f); sxPuff(.18f, 1300, .6f, .28f); }
    break;
  case AK_RAM:
    if (w) { sxSc(0, SX_TONE, 70, 190, .9f, .85f, .05f, .12f, .32f, 0, 0, 14, .25f); sxSc(0, SX_LP, 300, 1400, .9f, .85f, .05f, .12f, .28f); }
    else { sxEv(0, SX_BP, 600, 2600, .35f, .28f); sxPuff(.05f, 1800, .6f, .42f); sxEv(.05f, SX_TONE, 110, 40, .5f, .36f); }
    break;
  case AK_BOMBS:
    if (w) { sxEv(0, SX_TONE, 180, 120, .2f, .23f); sxEv(.22f, SX_TONE, 160, 105, .22f, .23f); }
    else sxThump(0, 120, .5f, .42f);
    break;
  case AK_SNIPER:
    if (w) sxSc(0, SX_TONE, 1200, 1250, .8f, .1f, .6f, .1f, .07f, 0, 0, 10, .4f);
    else { sxEv(0, SX_TONE, 2000, 260, .16f, .28f); sxEv(0, SX_BP, 4500, 1500, .1f, .24f); sxPuff(0, 1200, .25f, .2f); }
    break;
  case AK_GRAVITY:
    if (w) sxSc(0, SX_TONE, 160, 60, .8f, .6f, .1f, .2f, .3f, 3, .03f);
    else { sxEv(0, SX_TONE, 70, 140, .35f, .32f); sxEv(0, SX_LP, 400, 1600, .35f, .28f); }
    break;
  case AK_BLINKFAN:
    if (w) { sxEv(0, SX_TONE, 1300, 180, .16f, .18f); sxEv(0, SX_BP, 3000, 600, .15f, .11f); }
    else { sxEv(0, SX_TONE, 200, 1100, .14f, .18f); sxEv(.05f, SX_BP, 900, 2600, .18f, .18f); }
    break;
  case AK_CURTAIN:
    if (w) sxSc(0, SX_BP, 400, 900, .6f, .5f, 0, .1f, .11f);
    else { sxSc(0, SX_BP, 700, 1600, .7f, .06f, .3f, .3f, .2f); sxSc(0, SX_LP, 500, 250, .7f, .06f, .3f, .3f, .24f); }
    break;
  case AK_PRISM:
    if (w) { sxSc(0, SX_TONE, 523, 523, 0, .6f, .1f, .3f, .09f, 6, V); sxSc(.08f, SX_TONE, 659, 659, 0, .55f, .1f, .3f, .07f, 6, V); sxSc(.16f, SX_TONE, 784, 784, 0, .5f, .1f, .3f, .07f, 6, V); }
    else { sxBell(0, 1568, .8f, .09f); sxBell(.06f, 2093, .8f, .07f); sxSc(0, SX_BP, 2500, 4000, .6f, .05f, .2f, .3f, .07f); }
    break;
  case AK_BLACKHOLE:
    if (w) { sxSc(0, SX_TONE, 90, 45, 1.2f, 1.f, .1f, .25f, .42f, 2, .02f); sxSc(0, SX_LP, 500, 150, 1.2f, 1.f, .1f, .2f, .24f); }
    else { sxEv(0, SX_TONE, 45, 160, .3f, .36f); sxEv(0, SX_LP, 300, 2200, .25f, .3f); sxPuff(.25f, 1500, .8f, .38f); }
    break;
  case AK_SAWSPIN:
    if (w) { sxSc(0, SX_TONE, 140, 420, 1.f, .9f, .05f, .15f, .18f, 0, 0, 18, .35f); sxSc(0, SX_BP, 800, 2200, 1.f, .9f, .05f, .15f, .07f, 0, 0, 18, .4f); }
    else { sxEv(0, SX_BP, 1200, 2400, .25f, .18f); sxEv(0, SX_TONE, 420, 300, .3f, .14f); }
    break;
  case AK_TORNADO:   // rising wind, then the roar layer under the tornado's own LP_WIND
    if (w) { sxSc(0, SX_LP, 250, 1100, .9f, .8f, .05f, .2f, .38f, .5f, .1f); sxSc(0, SX_TONE, 110, 150, .9f, .8f, .05f, .2f, .11f, 4, .03f); }
    else { sxSc(0, SX_LP, 700, 400, 2.5f, .15f, 1.6f, .8f, .42f, .7f, .25f, .9f, .3f); sxSc(0, SX_BP, 1200, 700, 2.5f, .2f, 1.4f, .7f, .11f, 0, 0, 3, .4f); sxPuff(0, 1000, .6f, .28f); }
    break;
  case AK_GUST:
    if (w) sxSc(0, SX_BP, 500, 1500, .9f, .85f, 0, .15f, .17f);
    else { sxSc(0, SX_BP, 1600, 500, 1.6f, .08f, .9f, .6f, .28f, .8f, .15f); sxSc(0, SX_LP, 900, 300, 1.6f, .08f, .9f, .6f, .28f); }
    break;
  case AK_CLONES:    // fade out, then the decoys pop in one by one
    if (w) { sxSc(0, SX_TONE, 880, 330, .5f, .04f, .2f, .25f, .12f, 7, .03f); sxEv(0, SX_BP, 3000, 1000, .4f, .07f); }
    else { static const float m[3] = {1, 1.19f, 1.5f}; for (int i = 0; i < 3; i++) { sxEv(i * .12f, SX_TONE, 520 * m[i], 780 * m[i], .14f, .13f); sxEv(i * .12f, SX_BP, 1600, 2800, .1f, .07f); } }
    break;
  case AK_MIRROR:
    if (w) { sxSc(0, SX_TONE, 600, 1200, .6f, .55f, .05f, .2f, .11f, 6, .005f); sxSc(0, SX_BP, 2500, 4500, .6f, .5f, .05f, .2f, .045f); }
    else { sxBell(0, 1568, 1.f, .14f); sxBell(.03f, 2349, .9f, .09f); }
    break;
  case AK_SPLITTER:
    if (w) sxSc(0, SX_TONE, 200, 320, .8f, .75f, .05f, .1f, .2f, 0, 0, 8, .2f);
    else { sxEv(0, SX_BP, 4000, 1200, .12f, .32f); sxPuff(0, 1500, .35f, .32f); sxEv(0, SX_TONE, 700, 200, .18f, .18f); }
    break;
  case AK_CHAIN:     // pylons drop and blink, then the lightning hums between them
    if (w) for (int i = 0; i < 3; i++) { sxEv(i * .3f, SX_TONE, 1568, 1568, .06f, .11f); sxPuff(i * .3f, 600, .15f, .14f); }
    else { sxSc(0, SX_BP, 3000, 2200, 1.6f, .03f, 1.2f, .3f, .2f, 0, 0, 31, .45f); sxSc(0, SX_TONE, 120, 120, 0, .03f, 1.2f, .3f, .15f, 0, 0, 50, .4f); sxEv(0, SX_BP, 5000, 1500, .12f, .22f); }
    break;
  case AK_EMP:       // charge, then a thump and a falling tone
    if (w) { sxSc(0, SX_TONE, 120, 900, 1.2f, 1.1f, .02f, .1f, .28f, 5, .01f); sxSc(0, SX_BP, 600, 3000, 1.2f, 1.1f, .02f, .1f, .09f); }
    else { sxPuff(0, 900, .8f, .5f); sxEv(0, SX_TONE, 90, 35, .6f, .42f); sxSc(.05f, SX_TONE, 820, 60, 1.4f, .03f, .1f, .9f, .18f); }
    break;
  case AK_SHOCKWAVE: // ground rumble grows, then the slam and the rolling ring
    if (w) sxSc(0, SX_LP, 90, 180, .8f, .75f, 0, .1f, .5f, 0, 0, 11, .3f);
    else { sxPuff(0, 700, 1.2f, .55f); sxEv(0, SX_TONE, 70, 30, 1.f, .46f); sxSc(.1f, SX_LP, 300, 120, 1.5f, .05f, .4f, .6f, .28f, 0, 0, 9, .3f); }
    break;
  case AK_BOOMERANG:
    if (w) { sxEv(0, SX_TONE, 800, 800, .05f, .11f); sxEv(.15f, SX_TONE, 1000, 1000, .05f, .11f); }
    else { sxSc(0, SX_BP, 900, 1300, 1.6f, .1f, 1.f, .4f, .19f, 0, 0, 12, .45f); sxSc(0, SX_TONE, 260, 300, 1.6f, .1f, 1.f, .4f, .09f, 0, 0, 12, .4f); }
    break;
  case AK_TETHER:
    if (w) sxSc(0, SX_TONE, 440, 440, 0, .6f, .1f, .1f, .075f, 7, .01f);
    else { sxSc(0, SX_TONE, 110, 116, 2.5f, .05f, 2.2f, .25f, .26f, 0, 0, 7, .25f); sxSc(0, SX_TONE, 220, 232, 2.5f, .05f, 2.2f, .25f, .11f, 5, .004f, 7, .25f); sxEv(0, SX_BP, 3000, 1200, .15f, .18f); }
    break;
  case AK_DIVEBOMB:  // climbs away, then the dive whistle and the bomb line
    if (w) { sxSc(0, SX_BP, 400, 1600, 1.f, .9f, 0, .2f, .14f); sxEv(0, SX_TONE, 300, 600, .8f, .09f); }
    else { sxSc(0, SX_TONE, 2200, 450, 1.f, .8f, .05f, .25f, .18f, 6, .006f); sxSc(0, SX_BP, 2600, 700, 1.f, .8f, .05f, .2f, .09f); sxPuff(.95f, 1500, .7f, .42f); }
    break;
  case AK_SATELLITES:
    if (w) { static const float m[3] = {1, 1.25f, 1.5f}; for (int i = 0; i < 3; i++) sxBell(i * .12f, 660 * m[i], .4f, .09f); }
    else { sxSc(0, SX_TONE, 330, 330, 0, .2f, .6f, .4f, .11f, 0, 0, 5, .3f); sxBell(0, 1320, .6f, .09f); }
    break;
  default: if (w) sxEv(0, SX_TONE, 880, 880, .1f, .12f); else sxPuff(0, 1200, .3f, .3f); break;
  }
  sxP = 1; sxG = 1;
}

// ---------- boss moments
// chapter keys (root of each chapter's music: A, D, E, B) as semitones from A4, two octaves down
static float sxRoot(int ch) { static const float R[CH_N] = {-24, -19, -29, -22}; return sxHz(R[std::max(0, std::min(CH_N - 1, ch))]); }
static void sBossIntro(int id) {
  if (aMuted) return; int ch = std::max(0, std::min(CH_N - 1, id / BOSSES_PER_CH)), slot = id % BOSSES_PER_CH; sxP = 1;
  float r = sxRoot(ch) * (1.f + .03f * slot), v = ch == 3 ? .012f : .004f; sxG = 1.16f;
  sxThump(0, 110, .9f, .4f);                                                                     // arrival thump
  sxSc(0, SX_TONE, r, r, 0, .5f, .8f, 1.f, .3f, 4, v); sxSc(.06f, SX_TONE, r * 1.19f, r * 1.19f, 0, .5f, .75f, 1.f, .16f, 4, v);   // low minor swell
  sxSc(0, SX_LP, 200, 420, 1.2f, .5f, .5f, .8f, .22f);                                           // rumble under it
  sxEv(.35f, SX_TONE, r * 4, r * 4 * .99f, .45f, .16f); sxEv(.95f, SX_TONE, r * 4, r * 4 * .99f, .45f, .16f);   // two soft warning horns
  sxEv(.35f, SX_TONE, r * 6, r * 6 * .99f, .45f, .07f); sxEv(.95f, SX_TONE, r * 4.76f, r * 4.76f * .99f, .55f, .07f);
  if (slot == 4) sxSc(.5f, SX_BP, 300, 1200, 1.2f, .8f, .2f, .6f, .1f);                         // chapter finale: a wind rises over it
  if (id == B_OMEGA) for (int c = 0; c < CH_N; c++) sxBell(1.5f + c * .22f, sxRoot(c) * 8, .9f, .07f);   // OMEGA: the four chapter keys ring in turn
  sxG = 1;
}
static void sBossPhase(int phase) {   // 1 = 66 %, 2 = 33 %: a rising sting, a step higher the second time
  if (aMuted) return; sxSetCh(curChapter()); float b = phase >= 2 ? 1.335f : 1.f; sxG = 2.16f;
  sxSc(0, SX_TONE, 220 * b, 330 * b, .5f, .45f, .05f, .3f, .2f, 6, sxVib); sxSc(0, SX_BP, 500, 1800, .5f, .45f, .05f, .2f, .08f);
  sxBell(.5f, 660 * b, .6f, .1f); sxBell(.58f, 880 * b, .7f, .08f); sxThump(.5f, 160, .4f, .25f); sxP = 1; sxG = 1;
}
static void sBossDown(int id) {      // big round boom, a long power-down, then a short victory chime in the chapter's key
  if (aMuted) return; int ch = std::max(0, std::min(CH_N - 1, id / BOSSES_PER_CH)); sxP = 1;
  sBoom(3.f); sxSc(.05f, SX_TONE, 620, 70, 1.4f, .04f, .25f, 1.2f, .2f, 5, .02f); sxSc(.1f, SX_LP, 1200, 150, 2.f, .05f, .6f, 1.4f, .22f);
  float r = sxRoot(ch) * 8; static const float m[4] = {1, 1.26f, 1.5f, 2.f};
  for (int i = 0; i < 4; i++) sxBell(1.5f + i * .13f, r * m[i], 1.f + i * .25f, .1f);
}

// ---------- chapter cards and clear: a soft pad swell and a 4-note motif in the chapter's own mode
static void sChapterCard(int ch) {
  if (aMuted) return; ch = std::max(0, std::min(CH_N - 1, ch)); sxP = 1;
  static const float M[CH_N][4] = {{0, 3, 7, 12}, {5, 8, 12, 14}, {7, 8, 14, 19}, {2, 5, 9, 12}};   // A minor bright, D dorian, E phrygian, B minor (from A)
  float r = sxRoot(ch) * 2, v = ch == 3 ? .01f : .004f; static const float G[CH_N] = {1.51f, 1.86f, 1.93f, 1.9f}; sxG = G[ch];
  sxSc(0, SX_TONE, r, r, 0, .7f, .9f, 1.f, .16f, 4, v); sxSc(.1f, SX_TONE, r * 1.5f, r * 1.5f, 0, .7f, .8f, 1.f, .09f, 4, v);
  sxSc(0, SX_BP, 600, 1400, 1.5f, .8f, .5f, .8f, ch == 1 ? .08f : .04f, .3f, .2f);          // air (more of it in the storm chapter)
  if (ch == 2) sxThump(.05f, 70, .9f, .3f);                                                    // fire chapter: one deep drum
  for (int i = 0; i < 4; i++) sxBell(.45f + i * .26f, sxHz(M[ch][i]), .9f, .1f);
  if (ch == 3) for (int i = 0; i < 2; i++) sxBell(1.6f + i * .26f, sxHz(M[ch][2 + i]), .9f, .035f);   // night: a faint echo of the motif
  sxG = 1;
}
static void sChapterClear() {
  if (aMuted) return; sxP = 1; sxG = 2.44f; static const float s[5] = {-9, -5, -2, 3, 7};    // C E G C E (major, warm)
  sxChord(0, s, 5, .13f, 1.f, .11f);
  sxSc(.5f, SX_TONE, sxHz(-21), sxHz(-21), 0, .5f, 1.f, 1.2f, .14f, 4, .004f); sxSc(.55f, SX_TONE, sxHz(-14), sxHz(-14), 0, .5f, .9f, 1.2f, .08f, 4, .004f);
  sxSc(.5f, SX_BP, 2500, 4000, 1.f, .4f, .6f, .8f, .04f);                                     // shimmer
  sxG = 1;
}

// ---------- menus
static void sUi(int k) {
  if (aMuted || k < UI_TAP || k > UI_PAGE) return; sxP = 1; static const float G[5] = {4.28f, 4.01f, 2.52f, 2.69f, 7.39f}; sxG = G[k];
  switch (k) {
  case UI_TAP: sxEv(0, SX_TONE, 950, 720, .045f, .13f); sxEv(0, SX_LP, 2400, 900, .02f, .05f); break;   // soft wooden "tok"
  case UI_BACK: sxEv(0, SX_TONE, 640, 470, .06f, .13f); sxEv(0, SX_LP, 1600, 600, .02f, .05f); break;
  case UI_LOCKED: sxEv(0, SX_TONE, 220, 200, .14f, .16f); sxEv(.09f, SX_TONE, 196, 180, .16f, .14f); sxPuff(0, 500, .12f, .12f); break;   // gentle "nope"
  case UI_STAR: sxBell(0, 1318.5f, .7f, .12f); sxBell(.07f, 1975.5f, .6f, .07f); break;
  case UI_PAGE: sxEv(0, SX_BP, 800, 2400, .13f, .1f); sxEv(.02f, SX_TONE, 520, 560, .05f, .05f); break;   // soft card slide
  }
  sxG = 1;
}

// ---------- loops: sLoop(id, gain) every frame while it should sound; gain glides (70 ms), silence for 0.2 s fades it out by itself
static void sLoop(int id, float gain) {
  if (id < 0 || id >= LP_N) return;
  std::lock_guard<std::mutex> lk(audMx); SxLoop& L = sxL[id];
  L.target = aMuted ? 0.f : std::max(0.f, std::min(1.5f, gain)); L.last = sxNow();
  if (L.on || L.target <= 0) return;
  L.on = true; L.level = 0; sxSetCh(curChapter()); float v = sxVib; static const float G[LP_N] = {1.93f, 1.76f, 1.15f, 1.88f}; sxG = G[id];
  switch (id) {
  case LP_BEAM:    // warm electric hum with a slow shimmer: two sines and a little band-passed air
    sxScU(0, SX_TONE, 165, 165, 0, .08f, 0, .1f, .22f, 5, .006f + v, 13, .12f, id); sxScU(0, SX_TONE, 330, 330, 0, .08f, 0, .1f, .07f, 3, .004f, 0, 0, id);
    sxScU(0, SX_BP, 1400, 1400, 0, .1f, 0, .1f, .06f, .4f, .2f, 0, 0, id); break;
  case LP_WIND:    // breathing wind: low-passed noise with a slowly moving cutoff and a quieter whistle band
    sxScU(0, SX_LP, 520, 520, 0, .25f, 0, .1f, .42f, .23f, .35f, .31f, .3f, id); sxScU(0, SX_BP, 1100, 1100, 0, .3f, 0, .1f, .09f, .17f, .25f, .2f, .4f, id); break;
  case LP_GRAVITY: // deep slow throb
    sxScU(0, SX_TONE, 55, 55, 0, .2f, 0, .1f, .4f, 0, 0, 2.5f, .45f, id); sxScU(0, SX_TONE, 82.5f, 82.5f, 0, .2f, 0, .1f, .16f, 1.5f, .01f, 2.5f, .5f, id);
    sxScU(0, SX_LP, 220, 220, 0, .3f, 0, .1f, .14f, 0, 0, 2.5f, .5f, id); break;
  case LP_CHARGE:  // a whine that climbs for 2 s and then waits, pulsing
    sxScU(0, SX_TONE, 300, 900, 2.f, .1f, 0, .1f, .16f, 0, 0, 9, .3f, id); sxScU(0, SX_BP, 800, 2400, 2.f, .1f, 0, .1f, .07f, 0, 0, 9, .3f, id); break;
  }
  sxP = 1; sxG = 1;
}

// route api.inc's gameAudioMix() -> audioMix() through sfxMix() (see the top of this file)
#define audioMix sfxMix
