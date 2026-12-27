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
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0); if (argc > 1) outDir = argv[1]; if (argc > 2) only = argv[2];
  EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_ES_API);
  EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE}; EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
  EGLint pa[] = {EGL_WIDTH, VW, EGL_HEIGHT, VH, EGL_NONE}; EGLSurface s = eglCreatePbufferSurface(d, cfg, pa); EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, xa); eglMakeCurrent(d, s, s, c);
  std::string sv = "/tmp/br_veh_" + std::to_string((long)getpid()) + ".dat"; gameSetSavePath(sv.c_str()); gameGlInit(VW, VH); SAVE.owned = 31; SAVE.elec = 1;
  vehShots(); remove(sv.c_str()); fflush(stdout); return 0;
}
