// ---- lowfly.inc: what a jet close to the water does to it. A foaming wake with spreading arms and ripples stays on the surface along the path flown; sheets of spray
// and a rooster tail rise under the plane. Everything grows with speed and with how low you fly. Not on ice, not on lava.
struct WakePt { V3 p, side; float s, age, d, dep; };   // s: strength, d: metres flown, dep: water depth
static std::vector<WakePt> wakeT; static float wakeK = 0, wakeD = 0, sprayAcc = 0;
static const float WAKE_TL = 3.4f;
static void lowFlyReset() { wakeT.clear(); wakeK = wakeD = sprayAcc = 0; }
static float swellAt(float x, float z, float dep) {   // the same rolling swell the water vertex shader makes
  const float k = tsm(270.f, 60.f, std::hypot(x - camPos.x, z - camPos.z)) * clampf(dep * .12f, 0.f, 1.f), t = terrTime;
  return k * (std::sin(x * .071f + z * .043f + t * 1.05f) * .55f + std::sin(-x * .052f + z * .092f + t * 1.3f) * .4f + std::sin(x * .148f - z * .071f + t * 1.75f) * .22f);
}
static float lowFlyStrength(V3 p, float sp, float& dep) {   // 0 .. 1: how hard the plane works the water below it
  dep = gTP.wl - terrainH(p.x, p.z); if (terrIce || gTPal.lava || dep < .4f) return 0;
  const float a = p.y - gTP.wl, v = clampf((sp - 16.f) / 90.f, 0.f, 1.f); return tsm(30.f + 14.f * v, 7.f, a) * (.04f + .96f * v) * std::min(1.f, dep * .5f);
}
static void updateLowFly(float dt) {
  size_t w = 0; for (size_t i = 0; i < wakeT.size(); i++) { wakeT[i].age += dt; if (wakeT[i].age < WAKE_TL) wakeT[w++] = wakeT[i]; } wakeT.resize(w);
  float dep = 0; const float sp = vel.len(), want = S.state == 1 && shipVisible && !driving() ? lowFlyStrength(shipPos, sp, dep) : 0.f; wakeK += (want - wakeK) * std::min(1.f, dt * 6.f); if (want <= 0 && dep < .4f) wakeK = 0;
  if (S.state != 1) return; V3 dir(vel.x, 0, vel.z); const float hs = dir.len(); if (hs < 4.f) return; dir = dir * (1.f / hs); const V3 side(-dir.z, 0, dir.x);
  wakeD += hs * dt; const V3 g(shipPos.x, gTP.wl, shipPos.z);
  if ((wakeK > .015f || !wakeT.empty()) && (wakeT.empty() || wakeT.back().p.dist(g) > 2.f + hs * .03f)) { if (!wakeT.empty() && wakeT.back().p.dist(g) > 40.f) wakeT.clear(); if (wakeT.size() < 110) wakeT.push_back({g, side, wakeK, 0, wakeD, std::max(dep, 0.f)}); }
  const float q = Q(); if (q <= 0 || wakeK < .03f) return; const float sk = shipScale, k = wakeK, wy = swellAt(g.x, g.z, dep);
  sprayAcc += dt * (10.f + 60.f * k) * q; while (sprayAcc >= 1.f) { sprayAcc -= 1.f; const float r = frand(), u = frand(); const float back = hs * dt * frand();
    if (r < .30f) {   // two sheets thrown out from under the wings
      const float sg = frand() < .5f ? -1.f : 1.f; PEmit e; e.life = .45f + .55f * k * (.5f + u); e.s0 = 1.4f + 1.6f * k; e.s1 = 5.f + 8.f * k; e.ease = true; e.spin = 1.2f; e.c0 = 0xf6fbff; e.c1 = 0xd6e6f2; e.a = .05f + .13f * k; e.g = -13.f; e.drag = 1.3f;
      const float out = 5.f + 13.f * k * (.4f + frand()), up = 3.f + 12.f * k * (.35f + .65f * frand()), fw = hs * (.12f + .22f * frand()); const V3 p = g - dir * (2.f + back + 3.f * frand()) + side * (sg * (1.2f + 1.6f * frand()) * sk) + V3(0, wy + .3f, 0);
      pSmoke.emit(p, side.x * sg * out + dir.x * fw, up, side.z * sg * out + dir.z * fw, e);
    } else if (r < .48f) {   // rooster tail behind the engines, only at real speed
      const float hot = tsm(.35f, 1.f, k); if (hot <= .02f || frand() > hot) continue; PEmit e; e.life = .6f + .6f * hot; e.s0 = 2.f; e.s1 = 7.f + 7.f * hot; e.ease = true; e.spin = 1.f; e.c0 = 0xffffff; e.c1 = 0xdce9f3; e.a = .06f + .14f * hot; e.g = -12.f; e.drag = 1.1f;
      const V3 p = g - dir * (6.f + back + 5.f * frand()) + side * ((frand() - .5f) * 2.6f) + V3(0, wy + .4f, 0); pSmoke.emit(p, dir.x * hs * .30f + (frand() - .5f) * 4.f, 7.f + 13.f * hot * frand(), dir.z * hs * .30f + (frand() - .5f) * 4.f, e);
    } else {   // single drops that catch the light
      PEmit e; e.life = .35f + .4f * u; e.s0 = .28f; e.s1 = .10f; e.stretch = .035f; e.c0 = 0xffffff; e.c1 = 0xbfdcf0; e.a = .55f * std::min(1.f, .3f + k); e.g = -22.f; e.drag = .5f; const float an = frand() * 6.283f, o = 5.f + 12.f * k * frand();
      const V3 p = g - dir * (3.f + back + 5.f * frand()) + side * ((frand() - .5f) * 5.f) + V3(0, wy + .4f, 0); pGlow.emit(p, std::cos(an) * o + dir.x * hs * .3f, 5.f + 15.f * k * frand(), std::sin(an) * o + dir.z * hs * .3f, e); } }
}
static void drawWake() {   // a grid along the path, bent onto the swell. Runs first in the smoke-and-fire block; the spray is drawn over it.
  if (wakeT.size() < 2 || S.state == 0 || S.state == 3) return; struct WV { float x, y, z, u, v, s, age; }; static std::vector<WV> v, up; up.clear(); static GLuint vb = 0; static int ep = -1; if (ep != glEpoch) { vb = 0; ep = glEpoch; } v.clear();
  float dNow; std::vector<WakePt>& T = wakeT; const float U_[7] = {-1.f, -.72f, -.36f, 0, .36f, .72f, 1.f}; static WV row[2][7]; const size_t n = T.size();
  WakePt head = T.back(); const V3 hg(shipPos.x, gTP.wl, shipPos.z); if (S.state == 1 && head.p.dist(hg) < 40.f) { head.p = hg; head.age = 0; head.s = lowFlyStrength(shipPos, vel.len(), dNow) > 0 ? wakeK : 0.f; head.d = wakeD; }
  for (size_t i = 0; i <= n; i++) { const WakePt& t = i < n ? T[i] : head; const float half = 2.6f + (4.f + 9.f * t.s) * std::pow(t.age, .75f) + 1.6f * t.s, fade = t.s * (1.f - t.age / WAKE_TL);
    for (int k = 0; k < 7; k++) { const V3 p = t.p + t.side * (U_[k] * half); row[1][k] = {p.x, gTP.wl + swellAt(p.x, p.z, t.dep) + .16f, p.z, U_[k] * half, t.d, fade, t.age}; }
    if (i > 0 && (T[i - 1].s > .01f || t.s > .01f)) for (int k = 0; k < 6; k++) for (const WV& q : {row[0][k], row[0][k + 1], row[1][k + 1], row[0][k], row[1][k + 1], row[1][k]}) v.push_back(q);
    std::memcpy(row[0], row[1], sizeof row[0]);
    for (int sd = 0; sd < 2; sd++) { static WV cu[2][2][4]; const float a = t.age, sg = sd ? 1.f : -1.f, H = t.s * t.s * 13.f * std::pow(std::max(0.f, std::sin(std::min(1.f, a / 1.25f) * PI_)), .75f) + t.s * 1.2f, x0 = half * .70f, lean = (1.5f + 5.f * t.s) * a + .5f;   // the two sheets of spray: up, outward and back down
      for (int k = 0; k < 4; k++) { const float h = k / 3.f; const V3 p = t.p + t.side * (sg * (x0 + lean * h * (.6f + .7f * h))); cu[sd][1][k] = {p.x, gTP.wl + swellAt(p.x, p.z, t.dep) - .25f + H * h, p.z, 1000.f + h, t.d + sd * 37.f, t.s, a}; }
      if (i > 0 && a < 1.25f && T[i - 1].age < 1.6f) for (int k = 0; k < 3; k++) for (const WV& q : {cu[sd][0][k], cu[sd][0][k + 1], cu[sd][1][k + 1], cu[sd][0][k], cu[sd][1][k + 1], cu[sd][1][k]}) up.push_back(q); std::memcpy(cu[sd][0], cu[sd][1], sizeof cu[sd][0]); } }
  v.insert(v.end(), up.begin(), up.end());
  if (v.empty()) return; if (!vb) glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(WV), v.data(), GL_STREAM_DRAW);
  glUseProgram(progWk); glUniformMatrix4fv(uLoc(progWk, "u_vp"), 1, GL_FALSE, gVP.m); glUniform1i(uLoc(progWk, "u_wav"), 0); glUniform3f(uLoc(progWk, "u_cam"), camPos.x, camPos.y, camPos.z); glUniform1f(uLoc(progWk, "u_time"), std::fmod(terrTime, 200.f)); glUniform1f(uLoc(progWk, "u_fogD"), linFogD);
  const V3 lit = linSun * (.30f * std::max(.25f, env.sunD.y)) + linHemi * .75f, sky = linHemi * .9f, f1 = engLightC * env.pi1; glUniform3f(uLoc(progWk, "u_lit"), lit.x, lit.y, lit.z); glUniform3f(uLoc(progWk, "u_sky"), sky.x, sky.y, sky.z); glUniform4f(uLoc(progWk, "u_pl"), env.pl1.x, env.pl1.y, env.pl1.z, env.pr1); glUniform3f(uLoc(progWk, "u_plc"), f1.x, f1.y, f1.z);
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tWav); glEnable(GL_BLEND); sceneBlend(false); glDepthMask(GL_FALSE); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-2.f, -6.f);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(WV), (void*)0); glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(WV), (void*)12);
  glDrawArrays(GL_TRIANGLES, 0, (int)v.size()); drawCalls++; glDisable(GL_POLYGON_OFFSET_FILL);
}
