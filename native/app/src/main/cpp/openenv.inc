// ---- openenv.inc: the open world while you are in it: what grows and stands around you, sky, time of day and weather, and the moving origin. The ground itself: openworld.inc.
// ---------- shaders and textures of its own, made the first time the mode is entered. The ordinary ground and water programs step aside while it runs.
struct OwVar { int v; const char* d; };   // the versions of the land and water shaders (gfx.inc) that need a twin here
static const OwVar OWV[] = {{WV_GROUND, "#define NEAR\n#define WET\n#define LIT\n#define ROAD\n#define BASE\n#define OPEN\n"}, {WV_G0, "#define OPEN\n"}, {WV_G1, "#define WET\n#define OPEN\n"}, {WV_G2, "#define NEAR\n#define OPEN\n"}, {WV_G3, "#define NEAR\n#define WET\n#define OPEN\n"}, {WV_G4, "#define NEAR\n#define WET\n#define LIT\n#define OPEN\n"},
  {WV_G5, "#define NEAR\n#define WET\n#define ROAD\n#define OPEN\n"}, {WV_G6, "#define NEAR\n#define WET\n#define ROAD\n#define BASE\n#define OPEN\n"}, {WV_WATER, "#define WATER\n#define RINGS\n#define LIT\n#define ODD\n#define OPEN\n"}, {WV_WAT0, "#define WATER\n#define RINGS\n#define OPEN\n"}, {WV_WAT1, "#define WATER\n#define RINGS\n#define LIT\n#define OPEN\n"}};
static const int OWV_N = sizeof OWV / sizeof OWV[0];
static GLuint owPrg[OWV_N], owPrgSky = 0, owPrgC[2] = {0, 0}, tOwBio = 0, tOwCir = 0; static GLint owUL[OWV_N][U_N]; static int owPEpoch = -1; static bool owPOn = false;
static void owProgs() {   // before each frame: the right set of land and water programs is in place
  if (owPEpoch != glEpoch) { owPEpoch = glEpoch; owPOn = false; for (GLuint& q : owPrg) q = 0; owPrgSky = owPrgC[0] = owPrgC[1] = tOwBio = tOwCir = 0; }
  if (owOn && !owPrg[0]) { for (int k = 0; k < OWV_N; k++) { const bool wt = OWV[k].v == WV_WATER || OWV[k].v == WV_WAT0 || OWV[k].v == WV_WAT1; owPrg[k] = makeProg(wt ? WVS : GVS, wt ? WFS : GFS, {"a_pos", "a_nrm", "a_uv", "a_col"}, OWV[k].d); for (int i = 0; i < U_N; i++) owUL[k][i] = glGetUniformLocation(owPrg[k], wNames[i]); }
    owPrgSky = makeProg(SVS, OSFS, {"a_pos", "a_uv"}); owPrgC[0] = makeProg(CVS, CFS, {"a_pos"}, "#define STEPS 40\n#define FINE .017\n#define OPEN\n"); owPrgC[1] = makeProg(CVS, CFS, {"a_pos"}, "#define STEPS 24\n#define FINE .028\n#define LOWQ\n#define OPEN\n"); warmAgain = true; }
  if (owOn != owPOn && owPrg[0]) { owPOn = owOn; curW = -1; for (int k = 0; k < OWV_N; k++) { std::swap(progW[OWV[k].v], owPrg[k]); for (int i = 0; i < U_N; i++) std::swap(wUV[OWV[k].v][i], owUL[k][i]); } }
}
static GLuint owCloudProg(int q) { return owPrgC[q]; } static GLuint owSkyProg() { return owPrgSky; }

// ---------- the map of rock and water colours around you (see bioW / bioR in shaders.inc)
static const int BIO_N = 128; static const float BIO_S = 96.f, BIO_L = BIO_N * BIO_S;
struct BioJob : BgJob { std::vector<uint8_t> px; double x = 0, z = 0; }; static BioJob bioJob; static bool bioOn = false; static double bioX = 0, bioZ = 0;
static void bioMake(BioJob& J) {
  J.px.assign((size_t)BIO_N * BIO_N * 2 * 4, 255); for (int j = 0; j < BIO_N; j++) for (int i = 0; i < BIO_N; i++) { OwW W; owLands(J.x + (i + .5) * BIO_S, J.z + (j + .5) * BIO_S, W); V3 rk, wt; float ws = 0, ice, lava; owKinds(W, ice, lava);
    for (int k = 0; k < W.n; k++) { const TPal& P = TPAL[W.c[k]->land]; rk += rgbV(P.rock) * W.w[k]; if (!P.lava) { wt += rgbV(P.water) * W.w[k]; ws += W.w[k]; } } wt = ws > .01f ? wt * (1.f / ws) : rgbV(0x2e5870);
    auto put = [&](uint8_t* o, V3 c, float a) { o[0] = (uint8_t)(255 * clampf(c.x, 0, 1)); o[1] = (uint8_t)(255 * clampf(c.y, 0, 1)); o[2] = (uint8_t)(255 * clampf(c.z, 0, 1)); o[3] = (uint8_t)(255 * clampf(a, 0, 1)); };
    put(&J.px[((size_t)j * BIO_N + i) * 4], rk, 1); put(&J.px[((size_t)(j + BIO_N) * BIO_N + i) * 4], wt, .5f + .5f * (ice - lava)); }
}
static int bioSum[(BIO_N + 1) * (BIO_N + 1)];   // how many spots of lava or ice lie up and left of each corner: answers "any in this square?" at once
static void bioUpload(BioJob& J) {
  freeTex(tOwBio); tOwBio = makeTex(BIO_N, BIO_N * 2, J.px.data(), false, false, true); bioX = J.x; bioZ = J.z;
  for (int j = 0; j < BIO_N; j++) for (int i = 0; i < BIO_N; i++) { const int a = J.px[((size_t)(j + BIO_N) * BIO_N + i) * 4 + 3]; bioSum[(j + 1) * (BIO_N + 1) + i + 1] = (a < 104 || a > 151) + bioSum[j * (BIO_N + 1) + i + 1] + bioSum[(j + 1) * (BIO_N + 1) + i] - bioSum[j * (BIO_N + 1) + i]; }
}
static bool owOddWater(V3 c, V3 h) {
  auto T = [](double w, double o, int e) { return std::max(0, std::min(BIO_N - 1, (int)std::floor((w - o) / BIO_S) + e)); }; const int i0 = T(gOX + c.x - h.x, bioX, -1), i1 = T(gOX + c.x + h.x, bioX, 1) + 1, j0 = T(gOZ + c.z - h.z, bioZ, -1), j1 = T(gOZ + c.z + h.z, bioZ, 1) + 1, W = BIO_N + 1;
  return bioSum[j1 * W + i1] - bioSum[j0 * W + i1] - bioSum[j1 * W + i0] + bioSum[j0 * W + i0] > 0;
}
static void owBioUniforms(GLuint p, int unit) { glActiveTexture(GL_TEXTURE0 + unit); glBindTexture(GL_TEXTURE_2D, tOwBio); glActiveTexture(GL_TEXTURE0); glUniform1i(uLoc(p, "u_bio"), unit); glUniform3f(uLoc(p, "u_bic"), (float)(bioX - gOX), (float)(bioZ - gOZ), 1.f / BIO_L); }
static void owGroundUniforms(int v) { const GLuint p = progW[v]; owBioUniforms(p, 1); glUniform1f(uLoc(p, "u_bw"), oe.wet); }   // the land does not read the shadow map itself, so its place is free
static void owWaterUniforms(int v) { owBioUniforms(progW[v], 7); }                                                          // nor the water the hull texture
static void owUnbind() { glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, gShadowOn ? shMap.t : tWhite); glActiveTexture(GL_TEXTURE0 + 7); glBindTexture(GL_TEXTURE_2D, tHull); glActiveTexture(GL_TEXTURE0); }

// ---------- what grows and lies on it: squares of 240 m, made on the second background thread, nearest first
static const double OWC = 240.0; static const float OWR = 1080.f;
static void owScenery(Gen& G, Rng& rnd, double X0, double Z0) {
  G.setCell(0); const int N = 18; const float st = (float)OWC / N, lx = (float)(X0 - gOX), lz = (float)(Z0 - gOZ); const std::shared_ptr<OwSite> S0 = owSiteAt((int64_t)std::floor((X0 + 120) / OW_SITE), (int64_t)std::floor((Z0 + 120) / OW_SITE)); const OwSite& Q0 = *S0; const float sx = (float)(X0 - Q0.x), sz = (float)(Z0 - Q0.z); const bool nearS = Q0.ok && std::fabs(sx + 120) < 900 && std::fabs(sz + 120) < 900;
  auto road = [&](float x, float z, float m) { if (!nearS || Q0.road.empty()) return false; const int i = (int)((x + 700.f) / RD_S * RD_N), j = (int)((z + 700.f) / RD_S * RD_N); return i >= 0 && j >= 0 && i < RD_N && j < RD_N && Q0.road[j * RD_N + i] < (uint8_t)std::min(254.f, m / RD_R * 255.f); };
  auto base = [&](float x, float z, float m) { return nearS && owNearBase(Q0, x, z, m); };
  OwW C; owLands(X0 + OWC / 2, Z0 + OWC / 2, C); bool wood = false; for (int i = 0; i < C.n; i++) wood = wood || LSTYLE[C.c[i]->land].tree; float rk = 0; for (int i = 0; i < C.n; i++) rk += LSTYLE[C.c[i]->land].rock * C.w[i];
  auto pick = [&](const OwW& W, float q) { int k = 0; for (int i = 0; i < W.n; i++) { k = i; if ((q -= W.w[i]) <= 0) break; } return W.c[k]->land; };   // near a border plants of both lands stand mixed
  if (wood) for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { const float u = (i + rnd()) * st, v = (j + rnd()) * st, a = rnd(), q = rnd(), e = rnd(); const double X = X0 + u, Z = Z0 + v; const float w = oFbm(X * .0052 + 40., Z * .0052 + 12., 3, owS(50)), p = tsm(.47f, .60f, w); if (a > .74f && w < .40f) continue; if (a > p * .66f + .012f + .05f) continue;
      OwW W; owLands(X, Z, W); const LandStyle& L = LSTYLE[pick(W, e)]; if (!L.tree) continue; const float x = lx + u, z = lz + v, want = (p * .66f + .012f) * L.density; const bool bush = a > want; if (bush && !(a < want + .05f * tsm(.40f, .5f, w) && q < .8f)) continue;
      const float h = terrainH(x, z); if (h < OW_WL + (bush ? 2.f : 3.f) || h > L.treeMaxH + (bush ? 0.f : (q - .5f) * 40.f) || base(sx + u, sz + v, bush ? 8.f : 16.f) || road(sx + u, sz + v, 7.f) || terrainN(x, z).y < .80f) continue;
      if (bush) landBush(G, rnd, L, x, z, .7f + rnd() * .7f); else landTree(G, rnd, L, x, z, (.72f + .75f * q * q) * (.8f + .3f * p)); }
  const int rocks = (int)std::lround((3.f + rnd() * 5.f) * rk); for (int i = 0; i < rocks; i++) { const float u = rnd() * (float)OWC, v = rnd() * (float)OWC, x = lx + u, z = lz + v, r = 1.4f + rnd() * rnd() * rnd() * 11; if (terrainH(x, z) < OW_WL + .5f || base(sx + u, sz + v, 12.f) || road(sx + u, sz + v, 9.f)) continue; rock(G, rnd, LSTYLE[C.c[0]->land], x, z, r);
    const int peb = 2 + (int)(rnd() * 5.f); for (int q = 0; q < peb; q++) { const float a = rnd() * 6.283f, d = r * (1.0f + rnd() * 1.6f) + 1.f, px = x + std::cos(a) * d, pz = z + std::sin(a) * d; if (terrainH(px, pz) > OW_WL + .5f) rock(G, rnd, LSTYLE[C.c[0]->land], px, pz, r * (.12f + rnd() * .3f)); } }
  // the same thinning as on the maps (landThin): crowns that stand too close lose a neighbour, some groves stay close, others open into clearings
  std::vector<TInst>& T = G.trees; if (T.size() > 1) { struct Ord { float key, gap; int i; }; std::vector<Ord> o; for (int i = 0; i < (int)T.size(); i++) { const TInst& t = T[i]; const bool edge = t.pos.y < OW_WL + 7.f; const float open = tsm(.40f, .66f, oNoise((gOX + t.pos.x) * .0085, (gOZ + t.pos.z) * .0085, owS(51))); o.push_back({(edge ? 1.f : 0.f) + .8f * t.tint + t.h * .012f, (t.kind == TR_BUSH ? 9.f : 13.5f + 9.f * open) * (edge ? .72f : 1.f), i}); }
    std::sort(o.begin(), o.end(), [](const Ord& a, const Ord& b) { return a.key != b.key ? a.key > b.key : a.i < b.i; }); std::vector<char> keep(T.size(), 0); std::vector<int> in; for (const Ord& q : o) { bool ok = true; for (int k : in) { const float dx = T[k].pos.x - T[q.i].pos.x, dz = T[k].pos.z - T[q.i].pos.z; if (dx * dx + dz * dz < q.gap * q.gap) { ok = false; break; } } if (ok) { keep[q.i] = 1; in.push_back(q.i); } }
    size_t w = 0; for (size_t i = 0; i < T.size(); i++) if (keep[i]) T[w++] = T[i]; T.resize(w); }
}
struct OwCellData { TreeCell c; MeshData far; };
struct OwJob : BgJob { int64_t ci = 0, cj = 0; std::vector<OwCellData> cells; std::vector<std::pair<int, MeshData>> rocks; std::vector<Stone> stones; };
static OwJob owJob; static bool owJobOn = false;
static void owChunkMake(OwJob& J) {   // everything but the upload
#ifdef BR_DBG
  gDbgTrees.clear();
#endif
  J.cells.clear(); J.rocks.clear(); J.stones.clear(); Rng rnd(owMix(((uint64_t)owS(52) << 32) ^ ((uint64_t)J.ci * 73856093ull) ^ ((uint64_t)J.cj * 19349663ull))); Gen G(rnd, MAPS[0], 1); const double X0 = J.ci * OWC, Z0 = J.cj * OWC; owScenery(G, rnd, X0, Z0);
  const float mx = (float)(X0 + OWC / 2 - gOX), mz = (float)(Z0 + OWC / 2 - gOZ); std::vector<Vert> v;
  for (int q = 0; q < 4; q++) { OwCellData D; v.clear(); V3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f); float sn = 0; for (const TInst& T : G.trees) { if (((T.pos.x > mx) | (T.pos.z > mz) << 1) != q) continue; D.c.t.push_back(T); stampFar(v, T); sn += T.snow; const float w = T.w * .5f; lo = V3(std::min(lo.x, T.pos.x - w), std::min(lo.y, T.pos.y), std::min(lo.z, T.pos.z - w)); hi = V3(std::max(hi.x, T.pos.x + w), std::max(hi.y, T.pos.y + T.h), std::max(hi.z, T.pos.z + w)); }
    if (v.empty()) continue; D.c.c = (lo + hi) * .5f; D.c.r = (hi - lo).len() * .5f; D.c.snow = sn / D.c.t.size(); OwW W; owLands(gOX + D.c.c.x, gOZ + D.c.c.z, W); V3 tr; float s = 0; for (int i = 0; i < W.n; i++) if (LSTYLE[W.c[i]->land].tree) { tr += rgbV(LSTYLE[W.c[i]->land].trunk) * W.w[i]; s += W.w[i]; } D.c.trunk = s > .001f ? tr * (1.f / s) : rgbV(0x5a3f2a); weldMesh(v, D.far); J.cells.push_back(std::move(D)); }
  for (auto& e : G.acc) if (!e.second.empty()) { J.rocks.emplace_back(e.first % 16, MeshData()); weldMesh(e.second, J.rocks.back().second); } J.stones = G.stones;
}
static void owAdopt(OwJob& J, bool fade) {
  Chunk* c = newChunk("", (int)J.ci, (int)J.cj); for (OwCellData& D : J.cells) { D.c.far = uploadMesh(D.far.v, D.far.i); D.c.born = fade ? S.t : -1e9f; c->trees.push_back(std::move(D.c)); } J.cells.clear();
  for (auto& r : J.rocks) { StaticMesh m; m.key = r.first; m.m = uploadMesh(r.second.v, r.second.i, r.second.s); m.m.c = m.m.c * WK; m.m.r *= WK; c->meshes.push_back(m); } c->stones = J.stones;
}
static void owDrawTree(const TreeCell& q, bool near) {   // every group has its own bark and snow; a group that has just been made rises out of the ground, a kilometre away
  glUniform3f(wU[U_TINT], q.trunk.x, q.trunk.y, q.trunk.z); glUniform3f(wU[U_EMIS], q.snow, 0, 0); const float k = clampf((S.t - q.born) / 1.6f, 0.f, 1.f), y = -26.f * (1 - k) * (1 - k); drawMesh(near ? q.near : q.far, near ? mTrans(q.nx, y, q.nz) : mTrans(q.fx, y, q.fz));
}

// ---------- the airfield you are close to: found and its roads laid on the background thread, built when you are 3 km away
struct SiteJob : BgJob { double x = 0, z = 0; std::shared_ptr<OwSite> s; }; static SiteJob siteJob; static bool siteJobOn = false; static std::shared_ptr<OwSite> owBaseOn; static Chunk* owBaseChunk = nullptr; static double siteAskX = 1e18, siteAskZ = 0;
static void owSiteJobRun(SiteJob& J) {
  const int64_t cx = (int64_t)std::floor(J.x / OW_SITE), cz = (int64_t)std::floor(J.z / OW_SITE); double bd = 1e18; J.s = nullptr; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { auto s = owSiteAt(cx + i, cz + j); if (!s->ok) continue; const double d = std::hypot(s->x - J.x, s->z - J.z); if (d < bd) { bd = d; J.s = s; } }
  if (!J.s || J.s->roadOk) return; OwSite& Q0 = *J.s; std::vector<V3> e; for (int i = 0; i < Q0.np; i++) e.push_back(V3(Q0.p[i].x, 0, Q0.p[i].z)); std::vector<uint8_t> rd; roadsInto(rd, Q0.b, -700.f, -700.f, OW_WL, e, [&](float x, float z) { return owHAbs(Q0.x + x, Q0.z + z); });
  Q0.px.assign((size_t)RD_N * RD_N * 4, 255); for (int i = 0; i < RD_N * RD_N; i++) Q0.px[i * 4] = Q0.px[i * 4 + 1] = Q0.px[i * 4 + 2] = rd[i]; Q0.road.swap(rd); Q0.roadOk = true;
}
static void owBasePlace() { if (!owBaseOn) return; const float x = (float)(owBaseOn->x - gOX), z = (float)(owBaseOn->z - gOZ); gBase = owBaseOn->b; gBase.x += x; gBase.z += z; gPads.clear(); for (int i = 0; i < owBaseOn->np; i++) { Pad p = owBaseOn->p[i]; p.x += x; p.z += z; gPads.push_back(p); } gRdX = x - 700.f; gRdZ = z - 700.f; }
static void owBaseDrop() { if (!owBaseChunk) return; unloadChunk(owBaseChunk); owBaseChunk = nullptr; rebuildTargets(); }
static void owBaseBuild(const std::shared_ptr<OwSite>& s) {
  owBaseDrop(); owBaseOn = s; owBasePlace(); gRoadPx = &s->px; roadDirty = true; Rng rnd(owMix(((uint64_t)owS(62) << 32) ^ ((uint64_t)s->cx * 73856093ull) ^ ((uint64_t)s->cz * 19349663ull))); Gen G(rnd, MAPS[0], 1); buildBase(G, rnd); for (const Pad& p : gPads) outpost(G, rnd, p.x, p.z, (int)(rnd() * 4) & 3, false);
  owBaseChunk = newChunk("base", INT32_MIN, 0); G.flush(*owBaseChunk); rebuildTargets();
}

// ---------- keeping the surroundings filled
static bool owHave(int64_t ci, int64_t cj) { for (const Chunk* c : chunks) if (c->ci == ci && c->cj == cj) return true; return false; }
static void owJobsDrop() { owJobOn = bioOn = siteJobOn = false; owBaseChunk = nullptr; owBaseOn = nullptr; gRoadPx = nullptr; }
static void owForgetGl() { owJobsDrop(); }
static bool owNext(double X, double Z, float R, int64_t& bi, int64_t& bj) { double bd = R; bool ok = false; const int64_t ci = (int64_t)std::floor(X / OWC), cj = (int64_t)std::floor(Z / OWC); const int n = (int)(R / OWC) + 1; for (int j = -n; j <= n; j++) for (int i = -n; i <= n; i++) { const double d = std::hypot((ci + i + .5) * OWC - X, (cj + j + .5) * OWC - Z); if (d < bd && !owHave(ci + i, cj + j)) { bd = d; bi = ci + i; bj = cj + j; ok = true; } } return ok; }
static void owChunks(bool force) {
  const double X = gOX + shipPos.x, Z = gOZ + shipPos.z; int64_t ci, cj;
  if (force) { bgWait(); owJobOn = bioOn = siteJobOn = false; bioJob.x = std::floor(X / 768) * 768 - BIO_L / 2; bioJob.z = std::floor(Z / 768) * 768 - BIO_L / 2; bioMake(bioJob); bioUpload(bioJob); siteJob.x = X; siteJob.z = Z; siteAskX = X; siteAskZ = Z; owSiteJobRun(siteJob); if (siteJob.s && std::hypot(siteJob.s->x - X, siteJob.s->z - Z) < 3200) owBaseBuild(siteJob.s); static OwJob J; while (owNext(X, Z, OWR, ci, cj)) { J.ci = ci; J.cj = cj; owChunkMake(J); owAdopt(J, false); } return; }
  for (size_t i = chunks.size(); i-- > 0;) { Chunk* c = chunks[i]; if (c == owBaseChunk) continue; if (std::hypot((c->ci + .5) * OWC - X, (c->cj + .5) * OWC - Z) > OWR + 260) { unloadChunk(c); break; } }   // one a frame
  if (owJobOn && owJob.done.load(std::memory_order_acquire)) { owJobOn = false; if (!owHave(owJob.ci, owJob.cj)) owAdopt(owJob, true); }
  else if (bioOn && bioJob.done.load(std::memory_order_acquire)) { bioOn = false; bioUpload(bioJob); }
  else if (siteJobOn && siteJob.done.load(std::memory_order_acquire)) { siteJobOn = false; if (siteJob.s && siteJob.s != owBaseOn && std::hypot(siteJob.s->x - X, siteJob.s->z - Z) < 3200) owBaseBuild(siteJob.s); }
  if (owBaseChunk && std::hypot(owBaseOn->x - X, owBaseOn->z - Z) > 3900) { owBaseDrop(); owBaseOn = nullptr; gBase = AirBase(); gPads.clear(); gRoadPx = nullptr; roadDirty = true; }
  if (owWantShift) return; const V3 v = driving() ? dr.hv : vel; const double AX = X + clampf(v.x * 1.5f, -200, 200), AZ = Z + clampf(v.z * 1.5f, -200, 200);
  if (!bioOn && std::max(std::fabs(X - bioX - BIO_L / 2), std::fabs(Z - bioZ - BIO_L / 2)) > 900) { bioOn = true; bioJob.x = std::floor(X / 768 + .5) * 768 - BIO_L / 2; bioJob.z = std::floor(Z / 768 + .5) * 768 - BIO_L / 2; bioJob.run = [] { bioMake(bioJob); }; bgStart(bioJob, 1); }
  if (!siteJobOn && std::hypot(X - siteAskX, Z - siteAskZ) > 350) { siteJobOn = true; siteAskX = siteJob.x = X; siteAskZ = siteJob.z = Z; siteJob.run = [] { owSiteJobRun(siteJob); }; bgStart(siteJob, 1); }
  if (!owJobOn && owNext(AX, AZ, OWR, ci, cj)) { owJobOn = true; owJob.ci = ci; owJob.cj = cj; owJob.run = [] { owChunkMake(owJob); }; bgStart(owJob, 1); }
}

// ---------- the origin follows you: everything that has a place moves back by the same distance, between two frames
static void radarShift(float dx, float dz);
static float owLim = 15500.f;   // metres from the origin before it moves
static void owRebase() {
  const float lim = owLim; const bool far = std::fabs(shipPos.x) > lim || std::fabs(shipPos.z) > lim; owWantShift = far && !ms.on; if (!owWantShift) return;
  if (std::max(std::fabs(shipPos.x), std::fabs(shipPos.z)) < 24000.f && shipPos.y < OW_WL + 90.f && terrainH(shipPos.x, shipPos.z) < OW_WL && landId() != 2) { owWantShift = false; return; }   // not while the waves right under you would be seen to jump
  if (!bgIdle() || tJobOn || nearJobOn || owJobOn || bioOn || siteJobOn) { if (std::max(std::fabs(shipPos.x), std::fabs(shipPos.z)) < 29000.f) return; bgWait(); tJobOn = nearJobOn = owJobOn = bioOn = siteJobOn = false; }
  const float dx = std::fabs(shipPos.x) > lim ? (shipPos.x > 0 ? 1.f : -1.f) * (float)OW_SHIFT : 0.f, dz = std::fabs(shipPos.z) > lim ? (shipPos.z > 0 ? 1.f : -1.f) * (float)OW_SHIFT : 0.f; const V3 d(dx, 0, dz); gOX += dx; gOZ += dz; owWantShift = false; worldGen++;
  auto mv = [&](V3& p) { p.x -= dx; p.z -= dz; }; auto bx = [&](AABB& b) { b.x0 -= dx; b.x1 -= dx; b.z0 -= dz; b.z1 -= dz; };
  for (V3* p : {&shipPos, &camPos, &camLook, &chP, &chL, &vCamP, &vCamL, &ms.p, &expLightPos, &env.pl0, &env.pl1, &lockPos, &prevLock, &hitMarkP, &dr.p, &dr.safeP, &dr.known, &ramp.p, &wave.p, &wxCam, &wxDrift, &clAt, &shAt}) mv(*p);
  for (TLevel& T : tlv) { T.cx -= dx; T.cz -= dz; T.ox -= dx; T.oz -= dz; } for (auto& L : tBlk) for (TBlk& b : L) mv(b.c);
  for (Chunk* c : chunks) { c->ox -= dx; c->oz -= dz; for (StaticMesh& m : c->meshes) mv(m.m.c); for (Stone& s : c->stones) mv(s); for (AABB& b : c->ob) bx(b); for (TreeCell& q : c->trees) { mv(q.c); q.fx -= dx; q.fz -= dz; q.nx -= dx; q.nz -= dz; for (TInst& t : q.t) mv(t.pos); }
    for (Target* t : c->tg) { t->px -= dx; t->pz -= dz; mv(t->center); bx(t->b); bx(t->b0); } }
  for (Pool* p : {&pFire, &pSmoke, &pRing, &pGlow, &pDust}) for (Particle& q : p->p) mv(q.pos); for (Trail& t : trails) for (TrPt& q : t.t) mv(q.p); for (Frag& f : frags) mv(f.p); for (Scorch& s : scorch) { mv(s.c); for (int i = 0; i < s.n; i++) { s.v[i].x -= dx; s.v[i].z -= dz; } } for (Shell& s : shells) mv(s.p);
  for (auto& T : tipTrail) for (TrailPt& q : T) mv(q.p); for (WakePt& q : wakeT) mv(q.p); for (auto& T : vTracks) for (TrackPt& q : T) mv(q.p); for (Debris& q : debris) mv(q.pos); for (Delayed& q : delayed) mv(q.pos); for (Clone& q : clones) mv(q.p); for (WreckBit& q : wreck) mv(q.pos); for (Shot& q : shots) mv(q.p); for (Flare& q : flares) mv(q.p); for (Bolt& q : bolts) { mv(q.a); mv(q.b); }
  for (LmRt& q : lmap) { q.x -= dx; q.z -= dz; } for (M4* q : {&gShVP, &gSsVP, &gDsVP}) *q = mul(*q, mTrans(dx, 0, dz));   // the stored shadows move along, nothing is drawn again
  owBasePlace(); radarShift(dx, dz);
}

// ---------- light, time of day, weather
struct OwLook { V3 sky[5], fog, hemiS, hemiG, sunC, shT, hiT, disc, cl, cd; float fd, haze, cloud, con, vib, bloom, expo, vig, thr; };
static OwLook owLook(int i) {
  const MapDef& M = MAPS[i]; const MapFx& F = MAPFX[i]; OwLook L; for (int k = 0; k < 5; k++) L.sky[k] = rgbV(M.sky[k]); L.fog = rgbV(M.fog); L.hemiS = rgbV(M.hemiS) * M.hemiI; L.hemiG = rgbV(M.hemiG) * M.hemiI; L.sunC = rgbV(M.sunC) * M.sunI; L.shT = rgbV(F.shT); L.hiT = rgbV(F.hiT); L.disc = rgbV(F.disc); L.cl = rgbV(F.cloudLit) * F.cloudH; L.cd = rgbV(F.cloudDark) * F.cloudH;
  L.fd = M.fd * .7f; L.haze = F.haze; L.cloud = F.cloud; L.con = F.con * .7f; L.vib = 1.f + (F.vib - 1.f) * .7f; L.bloom = F.bloom; L.expo = F.expo; L.vig = F.vig * .62f; L.thr = .55f + F.thr * .55f; return L;
}
static void owAdd(OwLook& a, const OwLook& b, float k) { float* p = (float*)&a; const float* q = (const float*)&b; for (size_t i = 0; i < sizeof(OwLook) / 4; i++) p[i] += q[i] * k; }
static OwLook owMixL(const OwLook& a, const OwLook& b, float t) { OwLook o; std::memset((void*)&o, 0, sizeof o); owAdd(o, a, 1 - t); owAdd(o, b, t); return o; }
static const float OW_DAY = 620.f, OW_SUN = .68f;   // seconds for a day and a night; share of it with the sun up
enum { OW_CLEAR, OW_CLOUDY, OW_FALL, OW_STORM, OW_MIST }; enum { FALL_RAIN, FALL_SNOW, FALL_SAND, FALL_ASH };
struct OwSkyS { float lw[9]; int cls = 0, kind = 0; float left = 30, cover = 0, pr = 0, mist = 0, wind = 0, wet = 0, bolt = 5, thAt = -1, thNear = 0; Rng r{1}; int named = -1; float hereT = 0; };
static OwSkyS os; static V3 owCl, owCd;
static const char* const OW_NAME[9] = {"GOLDEN HIGHLANDS", "DUNE SEA", "FROSTBITE", "MIDNIGHT PEAKS", "ASH CALDERA", "SUNSET VALLEY", "THE GAUNTLET", "RAZOR BADLANDS", "ARCHIPELAGO"};
static const char* const OW_SUB[9] = {"Green hills and blue lakes", "Dunes, mesas and oases", "Snow peaks and frozen lakes", "Dark ridges and pine woods", "Black ash and lava lakes", "Autumn woods and wide lakes", "A winding canyon", "Red needles and cliffs", "Islands in the open sea"};
static int owFallOf(int land) { static const int F[9] = {FALL_RAIN, FALL_SAND, FALL_SNOW, FALL_RAIN, FALL_ASH, FALL_RAIN, FALL_RAIN, FALL_SAND, FALL_RAIN}; return F[land]; }
static void owNewWeather(bool first) {
  const float a = os.r(); os.cls = first ? (a < .6f ? OW_CLEAR : OW_CLOUDY) : a < .32f ? OW_CLEAR : a < .50f ? OW_CLOUDY : a < .76f ? OW_FALL : a < .90f ? OW_STORM : OW_MIST; static int last = -1; if (!first && os.cls == last) os.cls = last == OW_CLEAR ? OW_FALL : OW_CLEAR; last = os.cls; os.left = first ? 26.f + 14.f * os.r() : 48.f + 46.f * os.r();
}
static float owSunEl() { return oe.tod < OW_SUN ? std::sin(PI_ * oe.tod / OW_SUN) * 1.02f : -.2f; }
static void owTick(float dt) {   // once per frame, before anything moves
  if (S.state != 1 && S.state != 2) return; if (S.state == 1) owRebase(); oe.tod = std::fmod(oe.tod + dt / OW_DAY, 1.f); OwW W; owLands(gOX + shipPos.x, gOZ + shipPos.z, W); float w[9] = {0}; for (int i = 0; i < W.n; i++) w[W.c[i]->land] += W.w[i];
  const float k = 1 - std::exp(-dt / 1.6f); int best = 0; for (int i = 0; i < 9; i++) { os.lw[i] += (w[i] - os.lw[i]) * k; if (w[i] > w[best]) best = i; } if (w[best] > w[owHere] + .06f) owHere = best;
  float ice, lava; owKinds(W, ice, lava); terrIce = ice > .5f; owPal(W, gTPal); gTPal.lava = lava > .5f;
  if (os.named == owHere) os.hereT = 0; else if ((os.hereT += dt) > 1.6f && toastS.t <= 0) { os.named = owHere; os.hereT = 0; toast(OW_NAME[owHere], OW_SUB[owHere], 2.4f); }
  // weather: a new kind every minute or so; what falls depends on the land, and one kind fades out before the next begins
  if ((os.left -= dt) <= 0) owNewWeather(false); const bool on = SAVE.set.weather; const float k5 = 1 - std::exp(-dt / 5.f), k2 = 1 - std::exp(-dt / 2.2f);
  const int want = owFallOf(owHere); const bool fall = on && (os.cls == OW_FALL || os.cls == OW_STORM); if (os.kind != want && os.pr < .02f) os.kind = want; const float pT = fall && os.kind == want ? (os.cls == OW_STORM ? 1.f : .55f) : 0.f;
  os.pr += (pT - os.pr) * (pT < os.pr && os.kind != want ? k2 : k5); static const float CV[5] = {-.12f, .45f, .72f, 1.f, .30f}; float cT = CV[os.cls]; if (want == FALL_SAND && fall) cT = .25f; os.cover += (cT - os.cover) * k5; os.mist += ((on && os.cls == OW_MIST ? 1.f : 0.f) - os.mist) * k5; const bool rain = os.kind == FALL_RAIN;
  os.wind += ((os.cls == OW_STORM ? 1.f : os.cls == OW_FALL ? .5f : .1f) - os.wind) * k5; oe.wind = os.wind * (.75f + .25f * std::sin(S.t * .7f) * std::sin(S.t * .31f + 1)); os.wet = clampf(os.wet + (rain && os.pr > .15f ? dt * .07f * os.pr : -dt * .02f), 0.f, 1.f); oe.wet = os.wet;
  // clouds close from the holes outwards
  const float c = os.cover; oe.cvA = 1.f + .15f * c; oe.cvB = c < 0 ? c * .9f : c * .52f; oe.cover = std::max(0.f, c); if (c < 0) oe.cvA = 1.f + c * .8f;
  static const float FG[4] = {.0024f, .0042f, .0066f, .0042f}; oe.fog = FG[os.kind] * std::pow(os.pr, 1.3f) + os.mist * .0052f; oe.fog *= tsm(620.f, 330.f, camPos.y) * .75f + .25f; if (oe.fog < 2e-5f) oe.fog = 0;
  const float below = tsm(CL_BASE + 60.f, CL_BASE - 30.f, camPos.y); if (os.pr > .03f) { static const int X[4] = {7, 9, 8, 4}; oe.wx = X[os.kind]; oe.wxN = 40.f * os.pr * (os.kind == FALL_SAND ? 1.f : below); } else { oe.wx = MAPS[owHere].wx; oe.wxN = on && !fall ? MAPS[owHere].wr * .5f * clampf(1 - os.pr * 30, 0, 1) : 0; if (oe.wx == WX_SNOW) oe.wxN *= .5f; }
  oe.rain = os.pr * (rain ? below : os.kind == FALL_SAND ? .55f : .08f);
  // lightning and its thunder. It strikes the land, never you
  oe.flash = std::max(0.f, oe.flash - dt * 3.4f); if (os.cls == OW_STORM && rain && os.pr > .6f && S.state == 1) { if ((os.bolt -= dt) <= 0) { os.bolt = 4.f + 9.f * os.r(); const float a = std::atan2(camFwd.x, camFwd.z) + (os.r() - .5f) * 1.5f, R = 520.f + 900.f * os.r(); const V3 g(camPos.x + std::sin(a) * R, 0, camPos.z + std::cos(a) * R); const float y = gH(g.x, g.z); if (Q() > 0) { Bolt b; b.a = V3(g.x + 60 * (os.r() - .5f), CL_BASE + 40, g.z + 60 * (os.r() - .5f)); b.b = V3(g.x, y, g.z); b.seed = (uint32_t)(os.r() * 1e6f); bolts.push_back(b); } oe.flash = .55f + .45f * (1 - R / 1500); os.thAt = R / 700.f; os.thNear = clampf(1 - (R - 400) / 1100.f, 0, 1); } }
  if (os.thAt > 0 && (os.thAt -= dt) <= 0) sThunder(os.thNear);
}
static void owSky() {   // colours of this moment
  if (S.state == 3) return; static OwLook base[9]; static bool have = false; if (!have) { have = true; for (int i = 0; i < 9; i++) base[i] = owLook(i); }
  static const int DAY[9] = {0, 1, 2, 2, 4, 0, 6, 7, 8}; OwLook D; std::memset((void*)&D, 0, sizeof D); float s = 0; for (int i = 0; i < 9; i++) s += os.lw[i]; for (int i = 0; i < 9; i++) if (os.lw[i] > .001f) owAdd(D, base[DAY[i]], os.lw[i] / s);
  const float el = owSunEl(), nt = (oe.tod - OW_SUN) / (1 - OW_SUN), dusk = 1 - tsm(.12f, .52f, el), night = oe.tod < OW_SUN ? .42f * (1 - tsm(.0f, .15f, el)) : .42f + .58f * tsm(0.f, .14f, nt) * tsm(1.f, .86f, nt);
  OwLook L = owMixL(owMixL(D, base[5], dusk * .82f), base[3], night);
  // sun or moon: the one that is up, sinking into the haze before the other takes over. Light never comes flatter than 7 degrees, so shadows stay sane
  const float az = ow.sunAz + (oe.tod < OW_SUN ? (oe.tod / OW_SUN - .5f) * 2.5f : (nt - .5f) * 1.0f + 2.4f), e = oe.tod < OW_SUN ? el : .20f + .30f * std::sin(PI_ * clampf(nt, 0, 1)); auto dir = [&](float el_) { return V3(std::sin(az) * std::cos(el_), std::sin(el_), std::cos(az) * std::cos(el_)); };
  const float up = oe.tod < OW_SUN ? tsm(-.01f, .13f, el) : tsm(.03f, .16f, nt) * tsm(.97f, .84f, nt); oe.discD = dir(e); env.sunD = dir(std::max(e, .135f)); L.sunC = L.sunC * up;
  // what the weather does to it
  const float cv = oe.cover, ov = tsm(.25f, 1.f, cv) * (os.kind == FALL_SAND && os.pr > .1f ? .4f : 1.f); auto lum = [](V3 c) { return c.x * .3f + c.y * .59f + c.z * .11f; }; auto grey = [&](V3& c, float k, V3 to) { c = tmixv(c, to, k); }; const float bright = lum(L.fog);
  { const V3 g0 = V3(.80f, .86f, .92f) * (bright * .86f), g1 = V3(.94f, .97f, 1.f) * (bright * 1.02f); grey(L.sky[0], ov * .85f, g0 * .72f); grey(L.sky[1], ov * .85f, g0); grey(L.sky[2], ov * .75f, g1); grey(L.fog, ov * .55f, g1 * .94f); L.hemiS = tmixv(L.hemiS, V3(.92f, .97f, 1.02f) * (lum(L.hemiS) * .92f), ov * .7f); L.sunC = L.sunC * (1 - .72f * ov); L.vib *= 1 - .10f * ov; }
  const float day = clampf(bright * 1.25f, .12f, 1.f); if (os.pr > .01f) { static const uint32_t C[4] = {0x9aa6b0, 0xd4dfe8, 0xd9a868, 0x6a564a}; static const float A[4] = {.35f, .75f, .92f, .75f}; const V3 c = rgbV(C[os.kind]) * day; const float a = A[os.kind] * std::min(1.f, os.pr * 1.25f); grey(L.fog, a, c); grey(L.sky[2], a, c); grey(L.sky[1], a * .8f, c * .96f); grey(L.sky[0], a * .6f, c * .8f); L.sunC = L.sunC * (1 - (os.kind == FALL_SAND ? .45f : .25f) * os.pr); if (os.kind == FALL_SAND) L.hemiS = tmixv(L.hemiS, c * .95f, a * .5f); }
  if (os.mist > .01f) { const V3 c = V3(.90f, .94f, .97f) * (bright * 1.03f); grey(L.fog, os.mist * .7f, c); grey(L.sky[2], os.mist * .8f, c); grey(L.sky[1], os.mist * .45f, c); L.sunC = L.sunC * (1 - .35f * os.mist); }
  const float fl = oe.flash * oe.flash * (.6f + .4f * std::sin(S.t * 71.f)); if (fl > 0) { const V3 c(.75f, .82f, 1.f); L.hemiS += c * (fl * .55f); L.fog += c * (fl * .22f); for (V3& q : L.sky) q += c * (fl * .20f); }
  for (int i = 0; i < 5; i++) oe.sky[i] = L.sky[i]; oe.haze = L.haze; oe.cirrus = clampf(L.cloud + cv * .3f, 0.f, 1.f); oe.star = tsm(.45f, .95f, night) * (1 - ov); oe.disc = L.sunC; oe.discK = 1 - .9f * ov;
  env.fogC = L.fog; env.fogD = L.fd; env.hemiS = L.hemiS; env.hemiG = L.hemiG; env.sunC = L.sunC; post.shT = L.shT; post.hiT = L.hiT; post.con = L.con; post.vib = L.vib; post.bloom = L.bloom; post.expo = L.expo; post.vig = L.vig; post.thr = L.thr; post.sunCol = L.disc * .95f; owCl = L.cl * lerpf(1.f, .8f, ov); owCd = L.cd;
  // reflections: the same sky without its clouds, folded onto a square the way envc() in shaders.inc looks it up. 32 x 32, every fourth frame
  const int EN = 32; static uint8_t row[EN * EN]; static bool rows = false; if (!rows) { rows = true; for (int y = 0; y < EN; y++) for (int x = 0; x < EN; x++) { float u = (x + .5f) / EN * 2 - 1, v = (y + .5f) / EN * 2 - 1, ry = 1 - std::fabs(u) - std::fabs(v); if (ry < 0) { const float a = u, b = v; u = 1 - std::fabs(b); v = 1 - std::fabs(a); } row[y * EN + x] = (uint8_t)clampf(std::acos(clampf(V3(u, ry, v).norm().y, -1.f, 1.f)) * .3183099f * 64.f, 0.f, 63.f); } }
  static int ep = -1; static GLuint mine = 0; if (ep != glEpoch || mine != tEnv || !tEnv) { ep = glEpoch; freeTex(tEnv); std::vector<uint8_t> z(EN * EN * 4, 128); tEnv = mine = makeTex(EN, EN, z.data(), false, false, true); }
  static int n = 0; if ((n++ & 3) == 0) { uint8_t lut[64][4]; static uint8_t px[EN * EN * 4]; const V3 g = env.hemiG * .55f + env.fogC * .2f; static const float P[5] = {0, .42f, .5f, .54f, 1}; for (int y = 0; y < 64; y++) { V3 c; for (int q = -1; q <= 1; q++) { const float v = clampf((y + .5f + q * 2) / 64.f, 0, 1); int k = 0; while (k < 3 && v > P[k + 1]) k++; V3 a = tmixv(L.sky[k], L.sky[k + 1], clampf((v - P[k]) / (P[k + 1] - P[k]), 0, 1)); const float ey = std::cos(v * PI_); a = tmixv(a, L.fog, std::min(1.f, std::exp(-std::fabs(ey) * 6.5f) * L.haze)); c += tmixv(a, g, fxSmooth(.5f, .56f, v)) * (1 / 3.f); } lut[y][0] = (uint8_t)(255 * clampf(c.x * .664f, 0, 1)); lut[y][1] = (uint8_t)(255 * clampf(c.y * .664f, 0, 1)); lut[y][2] = (uint8_t)(255 * clampf(c.z * .664f, 0, 1)); lut[y][3] = 255; }
    for (int i = 0; i < EN * EN; i++) std::memcpy(&px[i * 4], lut[row[i]], 4); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tEnv); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, EN, EN, GL_RGBA, GL_UNSIGNED_BYTE, px); }
}
static void owSkyUniforms(GLuint p) {
  static const char* const K[5] = {"u_k0", "u_k1", "u_k2", "u_k3", "u_k4"}; for (int i = 0; i < 5; i++) glUniform3f(uLoc(p, K[i]), oe.sky[i].x, oe.sky[i].y, oe.sky[i].z); const V3 f = env.fogC, d = sq3(oe.disc) * 1.85f; glUniform3f(uLoc(p, "u_hzc"), f.x, f.y, f.z); glUniform4f(uLoc(p, "u_ci"), oe.cirrus, oe.haze, oe.discK, 0); glUniform3f(uLoc(p, "u_cl"), owCl.x, owCl.y, owCl.z); glUniform3f(uLoc(p, "u_cd"), owCd.x, owCd.y, owCd.z);
  glUniform1f(uLoc(p, "u_star"), oe.star); glUniform3f(uLoc(p, "u_sunD"), oe.discD.x, oe.discD.y, oe.discD.z); glUniform3f(uLoc(p, "u_sunC"), d.x, d.y, d.z);
}
static GLuint owSkyTex() {   // high clouds and Milky Way of this world: upper half of the sky, 512 x 256
  static uint32_t gen = 0; if (tOwCir && gen == ow.gen) return tOwCir; gen = ow.gen; freeTex(tOwCir); const int W = 512, H_ = 256; std::vector<uint8_t> px((size_t)W * H_ * 4, 255); const float rot = owHash(3, 4, 71) * 6.2832f, ofs = owHash(5, 6, 71) * 60.f; const V3 ax = V3(.55f, .45f, .70f).norm(); std::vector<std::thread> th;
  auto rows = [&](int y0, int y1) { for (int y = y0; y < y1; y++) for (int x = 0; x < W; x++) { const float phi = (y + .5f) / H_ * PI_ * .5f, t = (x + .5f) / W * 6.2831853f + rot, ey = std::cos(phi), sp = std::sin(phi), dx = sp * std::cos(t), dz = sp * std::sin(t), u = dx / (ey + .16f) + ofs, v = dz / (ey + .16f) + ofs * .7f, wa = fxFbm(u * .55f + 3.f, v * .55f + 9.f, 3) - .5f;
      const float d = fxFbm(u * .55f + v * .35f + wa * 1.6f + 11.7f, v * 2.1f - u * .8f + wa * 2.4f + 3.1f, 5) * .6f + fxFbm(u * .8f + 31.f, v * .8f + 7.f, 4) * .4f; const V3 q(dx, ey, dz); const float b = q.dot(ax), al = std::atan2(q.x * ax.z - q.z * ax.x, q.y); float m = std::exp(-b * b * 26.f); if (m > .01f) m *= fxSmooth(.30f, .72f, fxFbm(al * 3.f + 5.f, b * 9.f + 3.f, 5)) * (1.f - .75f * std::exp(-b * b * 420.f) * fxSmooth(.40f, .62f, fxFbm(al * 7.f + 31.f, b * 26.f + 11.f, 4))) * fxSmooth(.02f, .35f, ey);
      uint8_t* o = &px[((size_t)y * W + x) * 4]; o[0] = (uint8_t)(255 * clampf(d, 0, 1)); o[1] = (uint8_t)(255 * clampf(.62f + .38f * fxSmooth(.82f, .52f, d), 0, 1)); o[2] = (uint8_t)(255 * clampf(m, 0, 1)); } };
  for (int i = 0; i < 4; i++) th.emplace_back(rows, i * H_ / 4, (i + 1) * H_ / 4); for (auto& q : th) q.join();
  GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H_, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); return tOwCir = t;
}
static void owHud(std::string& tl, std::string& lb) {
  tl = OW_NAME[owHere]; static const char* const F[4] = {"RAIN", "SNOW", "SANDSTORM", "ASH FALL"}; const char* w = os.pr > .2f ? (os.kind == FALL_RAIN && os.cls == OW_STORM ? "STORM" : os.kind == FALL_SNOW && os.pr > .75f ? "BLIZZARD" : F[os.kind]) : os.mist > .4f ? "MIST" : os.cover > .35f ? "CLOUDY" : "CLEAR";
  const float h = std::fmod(oe.tod < OW_SUN ? 6 + 14 * oe.tod / OW_SUN : 20 + 10 * (oe.tod - OW_SUN) / (1 - OW_SUN), 24.f); char b[40]; std::snprintf(b, 40, "%s  %02d:%02d", w, (int)h, (int)(h * 6) % 6 * 10); lb = b;
}

// ---------- entering: a world that has never been before and will not come again
#ifdef BR_DBG
static uint64_t dbgSeed = 0;   // desktop pictures want the same world twice
#endif
static uint64_t owNewSeed() {   // clock, chance and the number of worlds this phone has seen, stirred into 64 bits. The counter alone already keeps two entries apart
  std::random_device rd; uint64_t s = ((uint64_t)rd() << 32) ^ rd(); s ^= (uint64_t)std::chrono::system_clock::now().time_since_epoch().count() * 0x9e3779b97f4a7c15ull; s += (uint64_t)(++owCount) * 0xd1342543de82ef95ull; saveGame();
#ifdef BR_DBG
  if (dbgSeed) return dbgSeed;
#endif
  return s | 1;
}
static void owBegin() {
  bgWait(); clearWorld(); infActive = true; treesFresh = true; delete job; job = nullptr; needQ.clear(); lastCI = lastCJ = 1000000; owJobsDrop(); tJobOn = nearJobOn = false; owWantShift = false;
  static uint32_t gen = 0; ow = OwWorld(); ow.seed = owNewSeed(); ow.gen = ++gen; Rng r(owS(90)); ow.land = 1900.f + 1100.f * r(); ow.warp = ow.land * (.16f + .12f * r()); ow.band = 460.f + 220.f * r(); ow.amp = .88f + .30f * r(); ow.sunAz = r() * 6.2832f; for (float& q : ow.rar) q = .55f + 1.1f * r() * r() + .3f * r();
  // where to begin: dry open ground where several lands are in sight, looking along the way with the most to see
  double bx = 0, bz = 0; float bs = -1e9f; for (int k = 0; k < 60; k++) { const double X = std::floor((r() - .5f) * 60000.f), Z = std::floor((r() - .5f) * 60000.f); OwW W; const float h = owRaw(X, Z, W); if (h < OW_WL + 2 || h > 75) continue; int m = 0, n = 0; for (int i = 0; i < 24; i++) { const float a = i * .7854f, R = i < 8 ? 700.f : i < 16 ? 1500.f : 2600.f; owLands(X + std::cos(a) * R, Z + std::sin(a) * R, W); m |= 1 << W.c[0]->land; } for (int i = 0; i < 9; i++) n += m >> i & 1; const float s = n * 1.f + r() * 1.4f - h * .01f; if (s > bs) { bs = s; bx = X; bz = Z; } }
  owOn = true; gOX = std::floor(bx / 64) * 64; gOZ = std::floor(bz / 64) * 64; gTP = TERR[0]; gTP.wl = OW_WL; gTP.waterA = .86f; terrMapDirty = true; gBase = AirBase(); gPads.clear(); gRoadD.clear(); roadDirty = true; shipPos = V3((float)(bx - gOX), 0, (float)(bz - gOZ));
  float ba = 0, bh = -1e9f; for (int k = 0; k < 16; k++) { const float a = k * PI_ / 8; float s = 0; int m = 0; for (float d = 250; d < 2700; d += 250) { OwW W; const float h = owRaw(bx + std::sin(a) * d, bz + std::cos(a) * d, W); if (d < 1300) s -= std::max(0.f, h - 90) * .012f; m |= 1 << W.c[0]->land; } for (int i = 0; i < 9; i++) s += m >> i & 1; if (s > bh) { bh = s; ba = a; } }
  { const V3 f(std::sin(ba), 0, std::cos(ba)); float g = gH(shipPos.x, shipPos.z) + 55.f; for (float d = 60; d < 700; d += 60) g = std::max(g, gH(shipPos.x + f.x * d, shipPos.z + f.z * d) + 40.f - d * .06f); shipPos.y = std::min(g, 420.f); fwdV = f; rgtV = f.cross(V3(0, 1, 0)).norm(); upV = V3(0, 1, 0); vel = f * 45.f; S.speed = 45; S.yaw = std::atan2(-f.x, -f.z); S.pitch = 0; AIM = f; S.snap = true; }
  // sky and weather
  oe = OwEnv(); os = OwSkyS(); os.r = Rng(owS(91)); oe.tod = .10f + .42f * os.r(); { OwW W; owLands(bx, bz, W); for (float& q : os.lw) q = 0; for (int i = 0; i < W.n; i++) os.lw[W.c[i]->land] += W.w[i]; owHere = W.c[0]->land; for (int i = 0; i < W.n; i++) if (W.w[i] > .5f) owHere = W.c[i]->land; os.kind = owFallOf(owHere); } owNewWeather(true); os.cover = os.cls == OW_CLOUDY ? .45f : -.12f; os.named = owHere;
  floraBuild(); owChunks(true);
}
static void owStart() { char b[64]; std::snprintf(b, 64, "World %04X-%04X  -  no two are alike", (unsigned)(ow.seed >> 48) & 0xffff, (unsigned)(ow.seed >> 16) & 0xffff); toast(OW_NAME[owHere], b, 3.2f); }
