// ---------- electric cannon (bought in UPGRADES): hold ZAP to charge, let go to fire. The bolt strikes the target ahead
// (or the boss), then arcs on to nearby enemies; a longer charge hits harder and jumps further and more times.
static void sZap(float c) { noiseHit(5200, 900, .18f + .25f * c, .35f + .25f * c, true); toneHit(1400, 220, .2f + .2f * c, .25f); }
static void zapHitFx(V3 p, float c) {
  addFlare(p, 8.f + 10.f * c, 0xbfe8ff, .12f);
  PEmit g; g.life = .25f; g.s0 = 3.f; g.s1 = 10.f + 8.f * c; g.ease = true; g.c0 = 0xe8f6ff; g.c1 = 0x3a8aff; g.a = .9f; pGlow.emit(p, 0, 0, 0, g);
  for (int i = 0; i < (int)(6 + 10 * c); i++) { V3 d = V3(frand() - .5f, frand() - .5f, frand() - .5f).norm(); float sp = 15 + frand() * 35; PEmit e; e.life = .3f + frand() * .3f; e.s0 = .45f; e.s1 = .1f; e.stretch = .05f; e.c0 = 0xffffff; e.c1 = 0x4a9aff; e.g = -10; e.pw = 1.3f; pGlow.emit(p, d.x * sp, d.y * sp, d.z * sp, e); }
}
static void fireZap(float c) {
  const float dmg = (3.f + 12.f * c) * upDmgK(); V3 from = shipPos + fwdV * (5.f * shipK());
  V3 hitP; bool hit = false; std::vector<Enemy*> done;
  Enemy* first = nullptr; float best = 1e9f;   // the enemy closest to the line of the nose, within range
  for (Enemy& e : enemies) { if (!e.alive) continue; V3 d = e.p - from; float dl = d.len(); if (dl < 5.f || dl > 480.f) continue; float cs = d.dot(fwdV) / dl; if (cs < .9f) continue; float sc = (1 - cs) * 60.f + dl * .002f; if (sc < best) { best = sc; first = &e; } }
  if (bossActive()) { V3 bp = bossAimPoint(); V3 d = bp - from; float dl = d.len(); if (dl < 900.f && d.dot(fwdV) / dl > .9f && (!first || dl < first->p.dist(from))) { first = nullptr; bossHitSeg(from, bp, 3.f, dmg * 1.6f); bolts.push_back({from, bp}); zapHitFx(bp, c); hit = true; hitP = bp; } }
  if (!hit && first) { damageEnemy(*first, dmg, first->p); bolts.push_back({from, first->p}); zapHitFx(first->p, c); done.push_back(first); hit = true; hitP = first->p; }
  if (!hit) for (Target* t : targets) if (t->alive && t->tank && t->visible) { V3 tp = t->center + V3(0, 1.8f, 0), d = tp - from; float dl = d.len(); if (dl < 420.f && d.dot(fwdV) / dl > .93f) { t->armor -= .35f * (1 + 2 * c) * upDmgK(); if (t->armor <= 0) destroyTarget(t); bolts.push_back({from, tp}); zapHitFx(tp, c); hit = true; hitP = tp; break; } }
  if (!hit) { V3 end = from + fwdV * 260.f; bolts.push_back({from, end}); addFlare(end, 6.f, 0xbfe8ff, .1f); }
  else {   // chain lightning
    int jumps = 1 + (int)std::lround(c * 3.f); float range = 70.f + 70.f * c, d2 = dmg * .7f; V3 at = hitP;
    for (int j = 0; j < jumps; j++) {
      Enemy* nx = nullptr; float nb = range;
      for (Enemy& e : enemies) { if (!e.alive || std::find(done.begin(), done.end(), &e) != done.end()) continue; float dl = e.p.dist(at); if (dl < nb) { nb = dl; nx = &e; } }
      if (!nx) break; V3 np = nx->p; bolts.push_back({at, np}); zapHitFx(np, c * .7f); done.push_back(nx); damageEnemy(*nx, d2, np); at = np; d2 *= .7f;
    }
  }
  for (auto& b : bolts) if (b.t == 0) b.seed = (uint32_t)(frand() * 1e6f);
  sZap(c); hitMarkT = hit ? .14f : 0; hitMarkP = hitP; flash(0x9ad8ff, .08f + .12f * c);
  zapCd = .9f;
}
static void updateZap(float dt) {
  zapCd = std::max(0.f, zapCd - dt);
  for (auto& b : bolts) b.t += dt; bolts.erase(std::remove_if(bolts.begin(), bolts.end(), [](const Bolt& b) { return b.t > .22f; }), bolts.end());
  if (!SAVE.elec || S.state != 1) { zapCharge = 0; return; }
  if (btnZap && zapCd <= 0) { zapCharge = std::min(1.f, zapCharge + dt / 1.2f); if (Q() > 0 && frand() < dt * 30.f) { V3 n = shipPos + fwdV * (5.f * shipK()) + V3(frand() - .5f, frand() - .5f, frand() - .5f) * 3.f; PEmit e; e.life = .15f; e.s0 = .8f + 2.f * zapCharge; e.s1 = .2f; e.c0 = 0xffffff; e.c1 = 0x4a9aff; e.a = .9f; pGlow.emit(n, 0, 0, 0, e); } }
  else if (!btnZap && zapCharge > 0) { fireZap(std::max(.15f, zapCharge)); zapCharge = 0; }
}
static void pushBolts() {   // jagged, flickering polylines, drawn with the laser ribbons
  for (const Bolt& b : bolts) {
    uint32_t h = b.seed + (uint32_t)(S.t * 40.f) * 7919u; V3 d = b.b - b.a; float L = d.len(); if (L < 1) continue; V3 dn = d * (1 / L), s1 = dn.cross(V3(0, 1, 0)); if (s1.len2() < 1e-4f) s1 = V3(1, 0, 0); s1 = s1.norm(); V3 s2 = dn.cross(s1);
    int n = std::max(3, std::min(14, (int)(L / 18.f))); V3 prev = b.a; float al = 1.f - b.t / .22f;
    for (int i = 1; i <= n; i++) { h = h * 1664525u + 1013904223u; float r1 = ((h >> 8) & 1023) / 1023.f - .5f; h = h * 1664525u + 1013904223u; float r2 = ((h >> 8) & 1023) / 1023.f - .5f;
      float k = i / (float)n, amp = (i == n ? 0.f : std::min(9.f, L * .06f)); V3 q = b.a + d * k + s1 * (r1 * amp) + s2 * (r2 * amp);
      beams.push_back({prev, q, 1.1f, al, 0x7ac4ff}); prev = q; }
  }
}
