// Does everything stand on the ground?   check_sit   For every map: trees, tanks, airfield and outposts against the land under them, and how many trees and tanks there are. Exit code 1 = something floats or is buried.
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
int main() {
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API); EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE}; EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, 320, EGL_HEIGHT, 144, EGL_NONE}, xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa); EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c); gameSetSavePath("/tmp/br_sit.dat"); gameGlInit(320, 144); int bad = 0;
  for (int m = 0; m < 9; m++) if (m != MAP_GONE) { S.state = 0; SAVE.mode = MD_CAMPAIGN; setMap(m); gameFrame(1 / 30.f); gfxSeed = 777; gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); for (int i = 0; i < 40; i++) { S.hull = 5; gameFrame(1 / 30.f); }
    float tr = 0, tk = 0, bs = 0, pd = 0; long nt = 0; for (Chunk* ch : chunks) for (const TreeCell& q : ch->trees) for (const TInst& t : q.t) { nt++; tr = std::max(tr, std::fabs(t.pos.y - (gH(t.pos.x, t.pos.z) - .5f))); }
    size_t ntk = 0; for (Chunk* ch : chunks) for (Target* t : ch->tg) if (t->tank) { ntk++; tk = std::max(tk, std::fabs(t->gy - gH(t->px, t->pz))); } if (gBase.on) for (int i = -10; i <= 10; i++) for (int j = 0; j <= 10; j++) { const float u = i * AB_HL / 10, v = j * AB_APR / 10; bs = std::max(bs, std::fabs(terrainH(gBase.wx(u, v), gBase.wz(u, v)) - gBase.h)); }
    for (const Pad& p : gPads) pd = std::max(pd, std::fabs(terrainH(p.x, p.z) - p.h)); const bool ok = tr < .05f && tk < .6f && bs < .6f && pd < 6.f; bad += !ok;
    printf("%-18s %s  trees %6ld off by %.2f m | tanks %2zu off by %.2f | airfield (%.0f, %.0f) h %.0f uneven by %.2f | outposts %zu off by %.2f\n", MAPS[m].name, ok ? "ok " : "BAD", nt, tr, ntk, tk, gBase.x, gBase.z, gBase.h, bs, gPads.size(), pd); }
  return bad ? 1 : 0; }
