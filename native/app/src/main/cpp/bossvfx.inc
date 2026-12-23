// ---- bossvfx.inc (owner: graphics): visual effects for the boss abilities, the boss-fight atmosphere and camera cues.
// Called from update code every frame while an effect lives (same as the boss beams). Contract version: minimal stand-ins.
static int gCamCue = CC_NONE; static V3 gCamCueAt; static float gCamCueT = 0, gCamCueDur = 0;
static void vfxTelegraph(V3 c, float r, uint32_t col, float k) { if (frand() < .3f) addFlare(c, r * (.2f + .2f * k), col, .06f); }
static void vfxTornado(V3 base, float r, float h, uint32_t col, float spin, float al) { (void)spin; for (int i = 0; i < 3; i++) addFlare(base + V3(0, h * frand(), 0), r * .3f * al, col, .06f); }
static void vfxShockRing(V3 c, float r, uint32_t col, float al) { for (int i = 0; i < 4; i++) { float a = frand() * 6.2832f; addFlare(c + V3(std::cos(a) * r, 1.5f, std::sin(a) * r), 6.f * al, col, .06f); } }
static void vfxBolt(V3 a, V3 b, uint32_t col, float w, float al) { beams.push_back({a, b, w, al, col}); }
static void vfxBubble(V3 c, float r, uint32_t col, float al) { addFlare(c, r * 1.2f, col, .05f * al); }
static void vfxGust(V3 p, V3 dir, float w, uint32_t col, float al) { (void)dir; (void)w; (void)col; (void)p; (void)al; }
static void vfxGhost(V3 p, float r, uint32_t col, float al) { addFlare(p, r * (al < 0 ? 1.5f : .4f), col, al < 0 ? .2f : .05f); }
static void vfxBurst(V3 p, float r, uint32_t col) { addFlare(p, r, col, .2f); }
static void vfxBossArena(float k, uint32_t col) { (void)k; (void)col; }
static void camCue(int cue, V3 at, float dur) { gCamCue = cue; gCamCueAt = at; gCamCueT = 0; gCamCueDur = dur; }
