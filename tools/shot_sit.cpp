// Pictures of the ground vehicles, the transformation and the drive screen.   shot_veh <outdir> [name-prefix]   (VW / VH env: size)
//   model_K_front / _rear / _side   the five vehicles on a studio floor
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <unistd.h>
static int VW = getenv("VW") ? atoi(getenv("VW")) : 1230, VH = getenv("VH") ? atoi(getenv("VH")) : 540; static std::string outDir = "/tmp", only;
static void save(const std::string& n) {
  std::vector<unsigned char> px(VW * VH * 4); glReadPixels(0, 0, VW, VH, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); FILE* f = fopen((outDir + "/" + n + ".ppm").c_str(), "wb"); fprintf(f, "P6\n%d %d\n255\n", VW, VH);
  for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&px[(y * VW + x) * 4], 1, 3, f); fclose(f); GLenum e = glGetError(); if (e) printf("%s gl error %x\n", n.c_str(), e);
}
static bool want(const std::string& n) { return only.empty() || n.compare(0, only.size(), only) == 0; }
#include "shot_veh_body.inc"
static float seenH(float x, float z) { const double sp = T_SP0, X = (gOX + x) / sp, Z = (gOZ + z) / sp, ix = std::floor(X), iz = std::floor(Z); const float u = X - ix, v = Z - iz; auto H = [&](int a, int b) { return terrainH((float)((ix + a) * sp - gOX), (float)((iz + b) * sp - gOZ)); }; const float a = H(0, 0), b = H(1, 0), c = H(0, 1), d = H(1, 1); return u + v <= 1 ? a + (b - a) * u + (c - a) * v : d + (c - d) * (1 - u) + (b - d) * (1 - v); }
// sit KIND MAP N: the same places in every build, where the drawn land lies above what terrainH says
static void sit(int k, int m, int nth) { vsStage(m, k); int hit = 0; for (int i = 0; i < 60000; i++) { const float x = -300 * WK + (i * 137) % (int)(600 * WK) + .37f, z = -310 * WK + (i * 219) % (int)(620 * WK) + .61f, a = i * .7f; const V3 f(std::sin(a), 0, -std::cos(a)); if (!dryAt(x, z, 3.f)) continue; const float e = seenH(x, z) - terrainH(x, z); if (e < .55f || e > 1.3f) continue; const V3 n = terrainN(x, z); if (n.y < .93f || boxAt(V3(x, terrainH(x, z) + 3, z), 14.f)) continue;
      bool near = false; for (Chunk* ch : chunks) { for (const TreeCell& c : ch->trees) for (const TInst& t : c.t) if (std::hypot(t.pos.x - x, t.pos.z - z) < 16) near = true; } if (near || hit++ < nth) continue;
      shipPos = V3(x, gH(x, z) + 3, z); fwdV = f; rgtV = f.cross(V3(0, 1, 0)).norm(); upV = V3(0, 1, 0); vel = f * 4.f; enemies.clear(); driveIn(); S.snap = true; vsFrames(1); dr.st = DV_ON; dr.t = 0; dr.p = V3(x, terrainH(x, z), z); dr.hv = V3(); dr.hd = std::atan2(-f.x, -f.z); setAtt(f, V3(0, 1, 0)); for (int q = 0; q < 30; q++) { dr.hv = V3(); dr.p.x = x; dr.p.z = z; vsFrames(1); } dr.hv = V3(); toastS.t = 0; pSmoke.p.clear();
      const V3 r = dr.r; for (float s : {1.f, -1.f}) { const V3 o = V3(x, seenH(x, z) + .6f, z), e2 = o + r * (s * (k == 1 ? 13.f : k == 4 ? 12.f : 8.5f)) + f * 3.f; camPos = V3(e2.x, std::max(seenH(e2.x, e2.z) + 1.5f, o.y + 1.2f), e2.z); camLook = o; camFwd = (camLook - camPos).norm(); camUp = V3(0, 1, 0); camFov = 48; prevOk = false; renderScene(); renderScene(); char b[64]; snprintf(b, 64, "sit_%d%d%d%c", k, m, nth, s > 0 ? 'a' : 'b'); save(b); } printf("%d %d: err %.2f at %.0f %.0f\n", k, m, e, x, z); return; } printf("none\n"); }
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0); if (argc > 1) outDir = argv[1]; if (argc > 2) only = argv[2];
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE}; EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa); EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  std::string sv = "/tmp/br_veh_" + std::to_string((long)getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(VW, VH); SAVE.owned = 31; SAVE.elec = 1;
  if (getenv("SIT")) { int k, m, n; sscanf(getenv("SIT"), "%d %d %d", &k, &m, &n); sit(k, m, n); } else vehShots(); remove(sv.c_str()); fflush(stdout); return 0;
}
