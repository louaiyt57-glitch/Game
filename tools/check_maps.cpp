// Checks around the retired volcanic map: old saves load, the map list steps over the gap, the open world never brings it up.   check_maps SAVEFILE
#define BR_DBG 1
#include "../native/app/src/main/cpp/game.cpp"
#include <EGL/egl.h>
#include <unistd.h>
static int bad = 0; static void ck(bool ok, const char* n) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }
int main(int argc, char** argv) {
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API); EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE}; EGLConfig c; EGLint n; eglChooseConfig(d, ca, &c, 1, &n);
  EGLint pa[] = {EGL_WIDTH, 64, EGL_HEIGHT, 36, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, c, pa); EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext x = eglCreateContext(d, c, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, x);
  const std::string sv = argc > 1 ? argv[1] : "/tmp/br_ck.dat";
  for (int m = 0; m < 9; m++) {   // a save as the older versions wrote it, last played on each of the nine maps
    FILE* f = fopen(sv.c_str(), "w"); fprintf(f, "coins 4321\nowned 31\nrocket 2\nmap %d\nmode 0\ndiff 2\nbest 11 22 33\nstage 46 41\nsize 100\nrace 1.5 2.5 3.5 4.5 5.5 6.5 7.5 8.5 9.5 0.0 0.0 0.0\nset 0 2 1 1 1 100 4 0 1 0\ngfx 1 1 1\nfog 0\nlite 0\nrate 1\nperf 0\nworlds 7\nupg 3 2 1 4 1\nequip", m); for (int i = 0; i < CT_N; i++) fprintf(f, " -1"); fprintf(f, "\nparts 2 1 5\n"); fclose(f);
    SAVE = Save(); gameSetSavePath(sv.c_str()); if (!m) gameGlInit(640, 288); char b[96]; snprintf(b, 96, "save last on map %d opens on map %d (%s)", m, SAVE.map, MAPS[SAVE.map].name); ck(SAVE.map == (m == MAP_GONE ? 0 : m), b);
    ck(SAVE.coins == 4321 && SAVE.owned == 31 && SAVE.rocket == 2 && SAVE.cp == 46 && SAVE.stage == 41 && SAVE.up[3] == 4 && SAVE.elec == 1 && SAVE.raceBest[8] == 9.5f && SAVE.own[1] && SAVE.own[5], "  coins, planes, stages, upgrades, parts and best times kept");
    startRun(); for (int i = 0; i < 5; i++) gameFrame(1 / 60.f); ck(S.state == 1 && S.level == 41 && !targets.empty(), "  campaign starts at the saved stage"); S.state = 0; }
  std::string l; SAVE.map = 0; int k = 0; do { l += MAPS[SAVE.map].name; l += " > "; setMap(mapStep(SAVE.map, 1)); k++; } while (SAVE.map && k < 20); printf("%s\n", l.c_str()); ck(k == 8, "forward: eight maps, then round again"); k = 0; bool hit = false; do { setMap(mapStep(SAVE.map, -1)); hit |= SAVE.map == MAP_GONE; k++; } while (SAVE.map && k < 20); ck(k == 8 && !hit, "backward: eight maps"); setMap(MAP_GONE); ck(SAVE.map != MAP_GONE, "asked for by number: goes to the next one");
  long cnt[9] = {0}, fall[4] = {0}; for (int w = 0; w < 40; w++) { dbgSeed = 1000 + w; SAVE.mode = MD_OPEN; startRun(); for (int j = 0; j < 150; j++) for (int i = 0; i < 150; i++) { OwW W; owLands((i - 75) * 1000.0, (j - 75) * 1000.0, W); for (int q = 0; q < W.n; q++) cnt[W.c[q]->land]++; } } printf("open world, 40 worlds of 150 x 150 km: "); for (int i = 0; i < 9; i++) printf("%d:%ld ", i, cnt[i]); puts(""); bool all = true; for (int i = 0; i < 9; i++) all = all && (cnt[i] > 0) == (i != MAP_GONE); ck(all, "no volcanic land anywhere, all eight others there"); for (int i = 0; i < 9; i++) if (i != MAP_GONE) fall[owFallOf(i)]++; ck(fall[3] == 0, "no ash in the weather");
  remove(sv.c_str()); printf("%s\n", bad ? "FAILED" : "all good"); fflush(stdout); _exit(bad != 0);
}
