// What a frame costs the phone, counted on a desktop: geometry sent to the GPU per pass, bytes uploaded, and the main thread's own time per frame
// (draw calls are swallowed, so only the game's work is timed). Runs on any version of the game, for before / after comparisons.
//   WHEELS=1..5 in the environment: drive that plane's vehicle instead of flying (needs drive.inc); LOW=1: fly 12 m above the ground, to compare with it
//   For the open world SEED=n: the same world each time. DRAW=1: really draw, and time the whole frame. LITE=1: with PERFORMANCE on
//   perf_probe <map 0-8, 9 = the open world> [seconds] [level]     build like shot_gfx (README)
#define BR_DBG 1
#include <GLES2/gl2.h>
#include <cstdint>
#include <chrono>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
static long nV[64], nD[64], upB = 0; static GLuint curP = 0, curF = 0; static bool swallow = true;
static void cnt(long n) { nV[curP & 63] += n; nD[curP & 63]++; }
static void xDA(GLenum m, GLint a, GLsizei n) { cnt(n); if (!swallow) glDrawArrays(m, a, n); }
static std::map<GLuint, double> uniq; static GLuint curI = 0;   // index buffers: distinct vertices per index, what the GPU really transforms
static void xBB(GLenum t, GLuint b) { if (t == GL_ELEMENT_ARRAY_BUFFER) curI = b; glBindBuffer(t, b); }
static void xDE(GLenum m, GLsizei n, GLenum t, const void* p) { cnt((long)(n * (uniq.count(curI) ? uniq[curI] : 1))); if (!swallow) glDrawElements(m, n, t, p); }
static void xSS(GLuint sh, GLsizei n, const char* const* src, const GLint* len) { static const bool hp = getenv("HIGHP") != nullptr; std::string t; for (int i = 0; i < n; i++) t += len ? std::string(src[i], len[i]) : std::string(src[i]); if (hp) for (size_t p = 0; (p = t.find("mediump", p)) != std::string::npos;) t.replace(p, 7, "highp"); const char* c = t.c_str(); glShaderSource(sh, 1, &c, nullptr); }   // HIGHP=1: a desktop pays for half precision instead of gaining from it, so compare versions without it
static void xUP(GLuint p) { curP = p; glUseProgram(p); }
static void xBD(GLenum t, GLsizeiptr n, const void* d, GLenum u) { upB += n; if (t == GL_ELEMENT_ARRAY_BUFFER && d) { static std::vector<uint8_t> seen; seen.assign(65536, 0); long u = 0; const unsigned short* q = (const unsigned short*)d; for (long i = 0; i < n / 2; i++) if (!seen[q[i]]) { seen[q[i]] = 1; u++; } uniq[curI] = u / std::max(1.0, n / 2.0); } glBufferData(t, n, d, u); }
#define glShaderSource xSS
#define glDrawArrays xDA
#define glDrawElements xDE
#define glBindBuffer xBB
#define glUseProgram xUP
#define glBufferData xBD
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <unistd.h>
int main(int argc, char** argv) {
  const int W = 1230, H = 540, map = argc > 1 ? atoi(argv[1]) : 0, open = map == 9; const float secs = argc > 2 ? atof(argv[2]) : 20; const int lvl = argc > 3 ? atoi(argv[3]) : 0;
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE}; EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa); EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  std::string sv = "/tmp/br_probe_" + std::to_string((long)getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(W, H);
#if __has_include("../native/app/src/main/cpp/bgwork.inc")
  bgSync = false;   // as on the phone
#endif
  const int wheels = getenv("WHEELS") ? atoi(getenv("WHEELS")) : 0; const float alt = getenv("LOW") ? 12.f : 70.f; if (wheels) { SAVE.owned = 31; SAVE.rocket = wheels - 1; }
  settingsOpen = false; S.pause = false; S.state = 0; if (open && getenv("SEED")) dbgSeed = strtoull(getenv("SEED"), 0, 0); if (getenv("DRAW")) swallow = false; if (getenv("LITE")) SAVE.set.lite = 1; SAVE.mode = open ? 5 : MD_CAMPAIGN; setMap(open ? 0 : map); gameFrame(1 / 60.f); gfxSeed = 777; gameTouch(0, 1, rLaunch().x + 5, rLaunch().y + 5); gameTouch(2, 1, 0, 0); gameFrame(1 / 60.f);
  std::map<GLuint, const char*> nm = {{progW[WV_GROUND], "ground"}, {progW[WV_WATER], "water"}, {progW[WV_OBJECT], "objects"}, {progW[WV_FOLIAGE], "trees"}, {progSh, "shadow solid"}, {progShF, "shadow trees"}};
  std::vector<double> ms; std::vector<long> up; const int N = (int)(secs * 60); V3 dir = V3(.25f, 0, -1).norm(), p(0, 0, 500); memset(nV, 0, sizeof nV); memset(nD, 0, sizeof nD);
  for (int i = 0; i < N; i++) { perf.lvl = lvl; perf.warm = 9; p += dir * (75.f / 60); V3 a = dir; if (i % 1200 > 600) a = V3(-dir.x, 0, -dir.z); if (i % 1200 == 601) {} dir = rotAxis(dir, V3(0, 1, 0), .0025f);
    if (i == 0 && open) p = shipPos; float h = -1e9f; for (int k = 0; k < 6; k++) h = std::max(h, gH(p.x + dir.x * k * 40, p.z + dir.z * k * 40)); p.y += (h + alt - p.y) * .02f; if (i == 0) p.y = h + alt;
#if __has_include("../native/app/src/main/cpp/drive.inc")
    if (wheels) { S.hull = 5; S.invuln = 0; if (dr.st == DV_PLANE) for (int k = 0; k < 4000; k++) { const V3 q((mulberry(gfxSeed) % 1000 - 500.f) * .5f * WK, 0, (mulberry(gfxSeed) % 1000 - 500.f) * .5f * WK); shipPos = V3(q.x, gH(q.x, q.z) + 12, q.z); if (terrainN(q.x, q.z).y > .97f && canDrive() && !boxAt(shipPos, 9.f)) { driveButton(); break; } } btnGas = true; stick.id = 1; stick.x = std::sin(i * .02f) * .5f; } else
#endif
    { shipPos = p; fwdV = dir; rgtV = fwdV.cross(V3(0, 1, 0)).norm(); upV = rgtV.cross(fwdV).norm(); vel = dir * 75; S.speed = 75; S.hull = 5; S.invuln = 9; } if (S.state != 1) break; if (getenv("PACE")) usleep(9000); upB = 0;
    auto t0 = std::chrono::steady_clock::now(); gameFrame(1 / 60.f); if (!swallow) { unsigned char q[4]; glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, q); } ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); up.push_back(upB); }
  ms.erase(ms.begin(), ms.begin() + 30); up.erase(up.begin(), up.begin() + 30); std::vector<double> q = ms; std::sort(q.begin(), q.end()); double av = 0; for (double v : ms) av += v; av /= ms.size(); int hit = 0; for (double v : ms) hit += v > 4 * q[q.size() / 2]; std::vector<long> u = up; std::sort(u.begin(), u.end());
  printf("map %d  frames %zu  main thread ms: median %.2f avg %.2f p95 %.2f p99 %.2f max %.2f  hitches(>4x median) %d | upload KB: median %ld p99 %ld max %ld\n", map, ms.size(), q[q.size() / 2], av, q[q.size() * 95 / 100], q[q.size() * 99 / 100], q.back(), hit, u[u.size() / 2] / 1024, u[u.size() * 99 / 100] / 1024, u.back() / 1024);
  long tot = 0; for (int i = 0; i < 64; i++) tot += nV[i]; printf("  vertices per frame %ldk:", tot / N / 1000); for (int i = 0; i < 64; i++) if (nV[i] / N > 500) printf("  %s %ldk/%ld", nm.count(i) ? nm[i] : "other", nV[i] / N / 1000, nD[i] / N); printf("\n");
  remove(sv.c_str()); fflush(stdout); return 0;
}
