// ---- aircraft customisation: ~290 procedurally generated parts in 9 categories.
// The airframe (RK[]) is the chassis; equipped parts add to its stats and change the look.
enum { CT_ENGINE, CT_ARMOR, CT_WING, CT_MISSILE, CT_PAINT, CT_ACCENT, CT_FLAME, CT_GLASS, CT_DECAL, CT_N };
static const char* const CT_NAME[CT_N] = {"ENGINE", "ARMOR", "WINGS", "MISSILE", "PAINT", "ACCENT", "FLAME", "GLASS", "DECAL"};
struct GearPart {
  int cat = 0, fam = 0, tier = 1, cost = 0, hull = 0, shape = 0; std::string name, note;
  float dSpeed = 0, dBoost = 0, dTurn = 0, dUse = 0, dRegen = 0, dHit = 0, blast = 1, mSpd = 1, mRel = 1; uint32_t col = 0;
};
static std::vector<GearPart> PARTS; static int CAT_FIRST[CT_N], CAT_COUNT[CT_N];
static const char* const ROMAN[7] = {"", "I", "II", "III", "IV", "V", "VI"};
static const int TIER_COST[7] = {0, 120, 260, 520, 900, 1500, 2400};
static uint32_t hsv(float h, float s, float v) {
  h -= std::floor(h); float c = v * s, x = c * (1 - std::fabs(std::fmod(h * 6, 2.f) - 1)), m = v - c, r = 0, g = 0, b = 0; int k = (int)(h * 6);
  switch (k) { case 0: r = c; g = x; break; case 1: r = x; g = c; break; case 2: g = c; b = x; break; case 3: g = x; b = c; break; case 4: r = x; b = c; break; default: r = c; b = x; }
  return ((uint32_t)((r + m) * 255) << 16) | ((uint32_t)((g + m) * 255) << 8) | (uint32_t)((b + m) * 255);
}
static std::string fmtd(float v, const char* k, bool pct = false) { if (std::fabs(v) < .005f) return ""; char b[48]; std::snprintf(b, sizeof b, pct ? "%s%+.0f%% " : "%s%+.1f ", k, pct ? v * 100 : v); return b; }
static void partNote(GearPart& p) {
  std::string s;
  s += fmtd(p.dSpeed, "SPD "); s += fmtd(p.dBoost, "BST "); s += fmtd(p.dTurn, "TRN ", true); s += fmtd(-p.dUse, "EFF ", true); s += fmtd(p.dRegen, "RGN ", true); s += fmtd(-p.dHit, "HIT ", true);
  if (p.hull) { s += "HULL " + std::string(p.hull > 0 ? "+" : "") + std::to_string(p.hull) + " "; }
  s += fmtd(p.blast - 1, "BLAST ", true); s += fmtd(p.mSpd - 1, "MSL SPD ", true); s += fmtd(1 - p.mRel, "RELOAD ", true);
  p.note = s.empty() ? "Cosmetic" : s;
}
static void partsInit() {
  if (!PARTS.empty()) return;
  auto add = [&](GearPart p) { partNote(p); PARTS.push_back(p); };
  for (int c = 0; c < CT_N; c++) CAT_FIRST[c] = 0;
  // ---- engines: 8 families x 6 tiers   (speed, boost, turn, efficiency, regen)
  { CAT_FIRST[CT_ENGINE] = (int)PARTS.size();
    struct F { const char* n; float s, b, t, u, r, cm; } F[8] = {{"Ion Drive", 1.0f, 1.5f, 0, .5f, 0, 1}, {"Turbo Core", .5f, 3.2f, 0, .5f, .6f, 1.1f}, {"Plasma Jet", 1.1f, 2.4f, 0, 0, 0, 1.3f}, {"Ramjet", 1.8f, .8f, -.01f, 0, 0, 1.3f},
      {"Fusion Cell", .4f, 1.0f, 0, 1.6f, 1.4f, 1.4f}, {"Photon Thrust", .9f, 1.4f, .015f, .4f, .3f, 1.5f}, {"Quantum Core", 1.1f, 2.0f, .01f, .8f, .7f, 2.0f}, {"Void Engine", .8f, 3.4f, .01f, 1.1f, 1.0f, 2.2f}};
    for (auto& f : F) for (int t = 1; t <= 6; t++) { GearPart p; p.cat = CT_ENGINE; p.tier = t; p.name = std::string(f.n) + " " + ROMAN[t]; p.cost = (int)(TIER_COST[t] * f.cm);
      p.dSpeed = f.s * t * .85f; p.dBoost = f.b * t * 1.6f; p.dTurn = f.t * t; p.dUse = -f.u * t * .03f; p.dRegen = f.r * t * .04f; add(p); }
    CAT_COUNT[CT_ENGINE] = (int)PARTS.size() - CAT_FIRST[CT_ENGINE]; }
  // ---- armor: 8 families x 6 tiers   (hull, hitbox, handling)
  { CAT_FIRST[CT_ARMOR] = (int)PARTS.size();
    struct F { const char* n; float h, hit, t, r, cm; } F[8] = {{"Steel Plate", 1.0f, 0, -.01f, 0, 1}, {"Ceramic Skin", .7f, .02f, 0, 0, 1.1f}, {"Titan Shell", 1.3f, 0, -.02f, 0, 1.3f}, {"Reactive Plating", .8f, 0, 0, .4f, 1.4f},
      {"Carbon Weave", .8f, .01f, .01f, 0, 1.4f}, {"Nano Mesh", .7f, 0, 0, .9f, 1.6f}, {"Aegis Barrier", 1.1f, .01f, .005f, .3f, 2.0f}, {"Obsidian Ghost", .5f, .045f, .005f, 0, 1.8f}};
    for (auto& f : F) for (int t = 1; t <= 6; t++) { GearPart p; p.cat = CT_ARMOR; p.tier = t; p.name = std::string(f.n) + " " + ROMAN[t]; p.cost = (int)(TIER_COST[t] * f.cm);
      p.hull = (int)std::lround(f.h * t * .6f); p.dHit = -f.hit * t; p.dTurn = f.t * t; p.dRegen = f.r * t * .05f; add(p); }
    CAT_COUNT[CT_ARMOR] = (int)PARTS.size() - CAT_FIRST[CT_ARMOR]; }
  // ---- wings: 6 shapes x 5 tiers   (shape changes the model)
  { CAT_FIRST[CT_WING] = (int)PARTS.size();
    struct F { const char* n; float s, t, h, b; } F[6] = {{"Delta", .8f, .02f, 0, 0}, {"Swept", 1.5f, -.01f, 0, 1}, {"Straight", 0, .045f, 0, 0}, {"Forward", .3f, .07f, -.2f, 0}, {"Wide Span", 0, .03f, .5f, 0}, {"Razor", 1.2f, .02f, -.2f, 2}};
    for (int sh = 0; sh < 6; sh++) for (int t = 1; t <= 5; t++) { auto& f = F[sh]; GearPart p; p.cat = CT_WING; p.fam = sh; p.shape = sh + 1; p.tier = t; p.name = std::string(f.n) + " Wing " + ROMAN[t]; p.cost = (int)(TIER_COST[t] * 1.1f) + 60;
      p.dSpeed = f.s * t * .7f; p.dTurn = f.t * t; p.hull = (int)std::lround(f.h * t); p.dBoost = f.b * t; add(p); }
    CAT_COUNT[CT_WING] = (int)PARTS.size() - CAT_FIRST[CT_WING]; }
  // ---- missiles: 6 types x 5 tiers   (blast radius, speed, reload)
  { CAT_FIRST[CT_MISSILE] = (int)PARTS.size();
    struct F { const char* n; float bl, sp, rl; } F[6] = {{"Standard", .12f, .05f, .06f}, {"Heavy", .3f, -.02f, -.03f}, {"Rapid", .04f, .04f, .14f}, {"Swift", -.02f, .12f, .04f}, {"Breaker", .2f, .06f, .05f}, {"Titan", .4f, -.03f, -.06f}};
    for (auto& f : F) for (int t = 1; t <= 5; t++) { GearPart p; p.cat = CT_MISSILE; p.tier = t; p.name = std::string(f.n) + " Missile " + ROMAN[t]; p.cost = (int)(TIER_COST[t] * 1.15f) + 80;
      p.blast = 1 + f.bl * t; p.mSpd = 1 + f.sp * t; p.mRel = std::max(.3f, 1 - f.rl * t); add(p); }
    CAT_COUNT[CT_MISSILE] = (int)PARTS.size() - CAT_FIRST[CT_MISSILE]; }
  // ---- paints & accents: 12 hues x 4 shades each
  { static const char* const H[12] = {"Red", "Orange", "Amber", "Lime", "Green", "Teal", "Cyan", "Azure", "Blue", "Violet", "Magenta", "Rose"};
    static const char* const PS[4] = {"Polished", "Anodized", "Gunmetal", "Black Chrome"}; static const char* const AS[4] = {"Satin", "Bright", "Rich", "Dusk"};   // paints are metallic tones: low saturation, the shader adds the sheen
    static const float PSat[4] = {.14f, .36f, .34f, .26f}, PVal[4] = {.86f, .72f, .46f, .2f};
    for (int c = 0; c < 2; c++) { CAT_FIRST[c ? CT_ACCENT : CT_PAINT] = (int)PARTS.size();
      for (int s = 0; s < 4; s++) for (int h = 0; h < 12; h++) { GearPart p; p.cat = c ? CT_ACCENT : CT_PAINT; p.fam = h; p.tier = s + 1; p.name = std::string(c ? AS[s] : PS[s]) + " " + H[h];
        p.cost = 40 + s * 25 + (c ? 20 : 0); p.col = hsv(h / 12.f + .005f, c ? std::min(1.f, PSat[s] + .3f) : PSat[s], c ? std::min(1.f, PVal[s] + .1f) : PVal[s]); add(p); }
      CAT_COUNT[c ? CT_ACCENT : CT_PAINT] = (int)PARTS.size() - CAT_FIRST[c ? CT_ACCENT : CT_PAINT]; } }
  // ---- exhaust flames
  { CAT_FIRST[CT_FLAME] = (int)PARTS.size();
    static const struct { const char* n; uint32_t c; } F[16] = {{"Ice", 0x9ad0ff}, {"Plasma", 0xff40ff}, {"Toxic", 0x7aff30}, {"Gold", 0xffd860}, {"Crimson", 0xff3030}, {"Azure", 0x3090ff}, {"Violet", 0x9a50ff}, {"White Hot", 0xffffff},
      {"Cyan", 0x30ffe0}, {"Rose", 0xff70b0}, {"Lime", 0xc0ff40}, {"Sunset", 0xff6030}, {"Aqua", 0x40d0ff}, {"Magma", 0xff4a10}, {"Ghost", 0xc0c8ff}, {"Emerald", 0x30ff80}};
    for (int i = 0; i < 16; i++) { GearPart p; p.cat = CT_FLAME; p.name = std::string(F[i].n) + " Flame"; p.cost = 90 + (i % 4) * 60; p.col = F[i].c; add(p); }
    CAT_COUNT[CT_FLAME] = (int)PARTS.size() - CAT_FIRST[CT_FLAME]; }
  // ---- cockpit glass
  { CAT_FIRST[CT_GLASS] = (int)PARTS.size();
    static const struct { const char* n; uint32_t c; } F[12] = {{"Amber", 0xffb040}, {"Emerald", 0x40e08a}, {"Ruby", 0xff4a5a}, {"Violet", 0xa070ff}, {"Smoke", 0x30343c}, {"Gold", 0xffd870}, {"Ice", 0xd8f4ff}, {"Rose", 0xff8ac0}, {"Lime", 0xb8ff50}, {"Ocean", 0x2080c0}, {"Copper", 0xd08050}, {"Stealth", 0x14161a}};
    for (int i = 0; i < 12; i++) { GearPart p; p.cat = CT_GLASS; p.name = std::string(F[i].n) + " Canopy"; p.cost = 70 + (i % 3) * 50; p.col = F[i].c; add(p); }
    CAT_COUNT[CT_GLASS] = (int)PARTS.size() - CAT_FIRST[CT_GLASS]; }
  // ---- decals (drawn in the accent colour)
  { CAT_FIRST[CT_DECAL] = (int)PARTS.size();
    static const char* const D[12] = {"Racing Stripe", "Twin Stripes", "Chevrons", "Checker Wings", "Shark Teeth", "Flame Licks", "Camo Blotches", "Fuselage Bands", "Star Wings", "Tiger Stripes", "Polka Dots", "Hex Armor"};
    for (int i = 0; i < 12; i++) { GearPart p; p.cat = CT_DECAL; p.shape = i + 1; p.name = D[i]; p.cost = 120 + (i % 4) * 70; add(p); }
    CAT_COUNT[CT_DECAL] = (int)PARTS.size() - CAT_FIRST[CT_DECAL]; }
}
