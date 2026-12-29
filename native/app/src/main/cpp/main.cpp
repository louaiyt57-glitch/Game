// Android NativeActivity platform layer: EGL context, touch input, main loop.
#include <EGL/egl.h>
#include <jni.h>
#include <android/input.h>
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <android/log.h>
#include <cstdlib>
#include <algorithm>
#include <android_native_app_glue.h>
#include <time.h>
#include <dlfcn.h>
#include <string>

#include "game.h"
#include <android/multinetwork.h>
#include <android/window.h>
#include <cstring>


// ---- audio: one OpenSL ES buffer-queue player fed by gameAudioMix()
static SLObjectItf slEng = nullptr, slMix = nullptr, slPlayer = nullptr;
static SLAndroidSimpleBufferQueueItf slQ = nullptr;
static const int ABUF = 1024;
static short abuf[3][ABUF];
static int aidx = 0;
static void audioCb(SLAndroidSimpleBufferQueueItf q, void*) {
  short* b = abuf[aidx]; aidx = (aidx + 1) % 3;
  gameAudioMix(b, ABUF);
  (*q)->Enqueue(q, b, ABUF * 2);
}
static void audioStart() {
  if (slEng) return;
  if (slCreateEngine(&slEng, 0, nullptr, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) { slEng = nullptr; return; }
  (*slEng)->Realize(slEng, SL_BOOLEAN_FALSE);
  SLEngineItf eng; (*slEng)->GetInterface(slEng, SL_IID_ENGINE, &eng);
  (*eng)->CreateOutputMix(eng, &slMix, 0, nullptr, nullptr);
  (*slMix)->Realize(slMix, SL_BOOLEAN_FALSE);
  SLDataLocator_AndroidSimpleBufferQueue loc = {SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 3};
  SLDataFormat_PCM fmt = {SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_44_1, SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16, SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN};
  SLDataSource src = {&loc, &fmt};
  SLDataLocator_OutputMix om = {SL_DATALOCATOR_OUTPUTMIX, slMix};
  SLDataSink snk = {&om, nullptr};
  const SLInterfaceID ids[1] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE}; const SLboolean req[1] = {SL_BOOLEAN_TRUE};
  if ((*eng)->CreateAudioPlayer(eng, &slPlayer, &src, &snk, 1, ids, req) != SL_RESULT_SUCCESS) { slPlayer = nullptr; return; }
  (*slPlayer)->Realize(slPlayer, SL_BOOLEAN_FALSE);
  SLPlayItf play; (*slPlayer)->GetInterface(slPlayer, SL_IID_PLAY, &play);
  (*slPlayer)->GetInterface(slPlayer, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &slQ);
  (*slQ)->RegisterCallback(slQ, audioCb, nullptr);
  for (int i = 0; i < 2; i++) audioCb(slQ, nullptr);
  (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
}

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "breakerrun", __VA_ARGS__)

struct Platform {
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLSurface surface = EGL_NO_SURFACE;
  EGLContext context = EGL_NO_CONTEXT;
  int width = 0, height = 0;
  bool ready = false;
  bool focused = false;
  float hzMax = 0, hzNow = 0, hzAsked = 0; double hzT = -10;
};

// ---- refresh rate. The screen's rates are read from the system; the game then asks for the one chosen in the settings (Android 11 and later; before that the phone decides).
static JNIEnv* jni(android_app* app) {
  JNIEnv* e = nullptr; JavaVM* vm = app->activity->vm; if (vm->GetEnv((void**)&e, JNI_VERSION_1_6) == JNI_OK) return e;
  return vm->AttachCurrentThread(&e, nullptr) == JNI_OK ? e : nullptr;   // detached again when android_main returns
}
static void readScreen(android_app* app, float& highest, float& current) {
  JNIEnv* e = jni(app); if (!e || e->PushLocalFrame(32) < 0) return;
  auto call = [&](jobject o, const char* name, const char* sig) -> jobject { if (!o || e->ExceptionCheck()) return nullptr; jmethodID m = e->GetMethodID(e->GetObjectClass(o), name, sig); return m ? e->CallObjectMethod(o, m) : nullptr; };
  auto num = [&](jobject o, const char* name) -> float { if (!o || e->ExceptionCheck()) return 0; jmethodID m = e->GetMethodID(e->GetObjectClass(o), name, "()F"); const float v = m ? e->CallFloatMethod(o, m) : 0; return e->ExceptionCheck() ? 0 : v; };
  auto width = [&](jobject o) -> int { if (!o || e->ExceptionCheck()) return 0; jmethodID m = e->GetMethodID(e->GetObjectClass(o), "getPhysicalWidth", "()I"); const int v = m ? e->CallIntMethod(o, m) : 0; return e->ExceptionCheck() ? 0 : v; };
  jobject disp = call(call(app->activity->clazz, "getWindowManager", "()Landroid/view/WindowManager;"), "getDefaultDisplay", "()Landroid/view/Display;");
  current = num(disp, "getRefreshRate");
  if (highest <= 0) { jobject mode = call(disp, "getMode", "()Landroid/view/Display$Mode;"); jobjectArray all = (jobjectArray)call(disp, "getSupportedModes", "()[Landroid/view/Display$Mode;"); const int w = width(mode);
    highest = std::max(current, num(mode, "getRefreshRate")); if (all && !e->ExceptionCheck()) for (int i = 0, n = e->GetArrayLength(all); i < n; i++) { jobject m = e->GetObjectArrayElement(all, i); if (width(m) == w) highest = std::max(highest, num(m, "getRefreshRate")); e->DeleteLocalRef(m); } }
  if (e->ExceptionCheck()) e->ExceptionClear(); e->PopLocalFrame(nullptr);
}
static void askRate(ANativeWindow* win, float hz) {
  typedef int32_t (*SetRate)(ANativeWindow*, float, int8_t); static void* lib = dlopen("libandroid.so", RTLD_NOW); static SetRate setRate = lib ? (SetRate)dlsym(lib, "ANativeWindow_setFrameRate") : nullptr;
  if (setRate && win) setRate(win, hz, 0);
}

// ---- fights over a hotspot. A Wi-Fi without internet (a friend's hotspot) is not the network Android sends plain traffic to while mobile data is on, so the game's socket is tied to it by hand.
// Everything here is called on the game thread. Any call the phone refuses just leaves the plain socket in use.
static android_app* gApp = nullptr;
struct Jv {   // short, exception-safe calls into the system
  JNIEnv* e; bool ok = true; explicit Jv(JNIEnv* env) : e(env) { ok = e && e->PushLocalFrame(48) >= 0; if (!ok && e) e->ExceptionClear(); } ~Jv() { if (ok) { if (e->ExceptionCheck()) e->ExceptionClear(); e->PopLocalFrame(nullptr); } }
  bool bad() { if (e->ExceptionCheck()) { e->ExceptionClear(); return true; } return false; }
  jmethodID m(jobject o, const char* n, const char* s) { if (!ok || !o) return nullptr; jmethodID id = e->GetMethodID(e->GetObjectClass(o), n, s); return bad() ? nullptr : id; }
  template <class... A> jobject obj(jobject o, const char* n, const char* s, A... a) { jmethodID id = m(o, n, s); if (!id) return nullptr; jobject r = e->CallObjectMethod(o, id, a...); return bad() ? nullptr : r; }
  template <class... A> bool yes(jobject o, const char* n, const char* s, A... a) { jmethodID id = m(o, n, s); if (!id) return false; const bool r = e->CallBooleanMethod(o, id, a...); return bad() ? false : r; }
  template <class... A> void run(jobject o, const char* n, const char* s, A... a) { jmethodID id = m(o, n, s); if (!id) return; e->CallVoidMethod(o, id, a...); bad(); }
  jobject service(const char* name) { return obj(gApp->activity->clazz, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;", e->NewStringUTF(name)); }
};
static bool bindWifi(int fd, char* ifname, int cap) {
  Jv j(jni(gApp)); if (!j.ok) return false; jobject cm = j.service("connectivity"); jobjectArray all = (jobjectArray)j.obj(cm, "getAllNetworks", "()[Landroid/net/Network;"); if (!all) return false;
  for (int i = 0, n = std::min(12, (int)j.e->GetArrayLength(all)); i < n; i++) {
    jobject net = j.e->GetObjectArrayElement(all, i); jobject caps = j.obj(cm, "getNetworkCapabilities", "(Landroid/net/Network;)Landroid/net/NetworkCapabilities;", net); if (!caps || !j.yes(caps, "hasTransport", "(I)Z", (jint)1) || j.yes(caps, "hasTransport", "(I)Z", (jint)4)) continue;   // 1 Wi-Fi, 4 VPN
    jobject lp = j.obj(cm, "getLinkProperties", "(Landroid/net/Network;)Landroid/net/LinkProperties;", net); jstring nm = (jstring)j.obj(lp, "getInterfaceName", "()Ljava/lang/String;"); if (!nm) continue;
    jmethodID h = j.m(net, "getNetworkHandle", "()J"); if (!h) continue; const net_handle_t hd = (net_handle_t)j.e->CallLongMethod(net, h); if (j.bad()) continue; if (android_setsocknetwork(hd, fd) != 0) { LOG("Wi-Fi network refused the socket"); continue; }
    const char* c = j.e->GetStringUTFChars(nm, nullptr); if (!c) { j.bad(); return false; } std::strncpy(ifname, c, cap - 1); ifname[cap - 1] = 0; j.e->ReleaseStringUTFChars(nm, c); LOG("match socket on %s", ifname); return true; }
  return false;
}
static jobject wifiLock = nullptr;
static void netMode(bool on) {   // keep the Wi-Fi radio awake during a match: its power saving adds up to a tenth of a second
  Jv j(jni(gApp)); if (!j.ok) return; if (wifiLock) { if (j.yes(wifiLock, "isHeld", "()Z")) j.run(wifiLock, "release", "()V"); j.e->DeleteGlobalRef(wifiLock); wifiLock = nullptr; } if (!on) return;
  jobject l = j.obj(j.service("wifi"), "createWifiLock", "(ILjava/lang/String;)Landroid/net/wifi/WifiManager$WifiLock;", (jint)(gApp->activity->sdkVersion >= 29 ? 4 : 3), j.e->NewStringUTF("breakerrun")); if (!l) return; j.run(l, "acquire", "()V"); wifiLock = j.e->NewGlobalRef(l);
}

static bool initEgl(android_app* app, Platform& p) {
  p.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if (!eglInitialize(p.display, nullptr, nullptr)) return false;
  const EGLint attrs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_BLUE_SIZE, 8, EGL_GREEN_SIZE, 8,
                          EGL_RED_SIZE, 8, EGL_DEPTH_SIZE, 0, EGL_NONE};   // no depth on the screen itself: the 3D picture has its own buffer
  EGLConfig config = nullptr;
  EGLint num = 0;
  if (!eglChooseConfig(p.display, attrs, &config, 1, &num) || num < 1) return false;
  EGLint format = 0;
  eglGetConfigAttrib(p.display, config, EGL_NATIVE_VISUAL_ID, &format);
  ANativeWindow_setBuffersGeometry(app->window, 0, 0, format);
  p.surface = eglCreateWindowSurface(p.display, config, app->window, nullptr);
  const EGLint ctxAttrs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
  p.context = eglCreateContext(p.display, config, EGL_NO_CONTEXT, ctxAttrs);
  if (p.surface == EGL_NO_SURFACE || p.context == EGL_NO_CONTEXT) return false;
  if (!eglMakeCurrent(p.display, p.surface, p.surface, p.context)) return false;
  eglQuerySurface(p.display, p.surface, EGL_WIDTH, &p.width);
  eglQuerySurface(p.display, p.surface, EGL_HEIGHT, &p.height);
  eglSwapInterval(p.display, 1);
  return true;
}

static void termEgl(Platform& p) {
  if (p.display != EGL_NO_DISPLAY) {
    eglMakeCurrent(p.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (p.context != EGL_NO_CONTEXT) eglDestroyContext(p.display, p.context);
    if (p.surface != EGL_NO_SURFACE) eglDestroySurface(p.display, p.surface);
    eglTerminate(p.display);
  }
  p.display = EGL_NO_DISPLAY; p.context = EGL_NO_CONTEXT; p.surface = EGL_NO_SURFACE;
  p.ready = false; p.hzAsked = 0; p.hzT = -10;
}

static void onCmd(android_app* app, int32_t cmd) {
  Platform* p = (Platform*)app->userData;
  switch (cmd) {
    case APP_CMD_INIT_WINDOW:
      if (app->window) {
        if (initEgl(app, *p)) { audioStart(); if (app->activity->internalDataPath) { static std::string sp; sp = std::string(app->activity->internalDataPath) + "/settings.dat"; gameSetSavePath(sp.c_str()); } gameGlInit(p->width, p->height); p->ready = true; LOG("gl ready %dx%d", p->width, p->height); }
        else LOG("EGL init failed");
      }
      break;
    case APP_CMD_TERM_WINDOW:
      gameGlLost();
      termEgl(*p);
      break;
    case APP_CMD_GAINED_FOCUS: p->focused = true; break;
    case APP_CMD_LOST_FOCUS: p->focused = false; break;
    default: break;
  }
}

static int32_t onInput(android_app*, AInputEvent* ev) {
  if (AInputEvent_getType(ev) == AINPUT_EVENT_TYPE_KEY) {
    if (AKeyEvent_getKeyCode(ev) == AKEYCODE_BACK) { if (AKeyEvent_getAction(ev) == AKEY_EVENT_ACTION_UP) return gameBack() ? 1 : 0; return 0; }
    return 0;
  }
  if (AInputEvent_getType(ev) != AINPUT_EVENT_TYPE_MOTION) return 0;
  int32_t a = AMotionEvent_getAction(ev);
  int act = a & AMOTION_EVENT_ACTION_MASK;
  int idx = (a & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
  if (act == AMOTION_EVENT_ACTION_DOWN || act == AMOTION_EVENT_ACTION_POINTER_DOWN) {
    gameTouch(0, AMotionEvent_getPointerId(ev, idx), AMotionEvent_getX(ev, idx), AMotionEvent_getY(ev, idx));
  } else if (act == AMOTION_EVENT_ACTION_UP || act == AMOTION_EVENT_ACTION_POINTER_UP || act == AMOTION_EVENT_ACTION_CANCEL) {
    if (act == AMOTION_EVENT_ACTION_CANCEL) {
      for (size_t i = 0; i < AMotionEvent_getPointerCount(ev); i++) gameTouch(2, AMotionEvent_getPointerId(ev, i), AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i));
    } else {
      gameTouch(2, AMotionEvent_getPointerId(ev, idx), AMotionEvent_getX(ev, idx), AMotionEvent_getY(ev, idx));
    }
  } else if (act == AMOTION_EVENT_ACTION_MOVE) {
    for (size_t i = 0; i < AMotionEvent_getPointerCount(ev); i++) gameTouch(1, AMotionEvent_getPointerId(ev, i), AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i));
  }
  return 1;
}

static double nowSec() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec * 1e-9;
}

void android_main(android_app* app) {
  Platform p;
  app->userData = &p;
  app->onAppCmd = onCmd;
  app->onInputEvent = onInput; gApp = app; { GamePlatform g; g.bindWifi = bindWifi; g.netMode = netMode; gameSetPlatform(g); } bool awake = false;
  double last = nowSec(); float smooth = 1.f / 60, owed = 0;
  // Frames are shown at an even pace, but the moments the loop wakes up jitter by several milliseconds. Moving the world by the raw gap makes a steady 60 look shaky,
  // so it moves by a running average, and what that misses is paid back little by little (game time and real time never drift apart).
  auto pace = [&](float dt) { if (dt > .1f) { smooth = std::min(smooth, 1.f / 30); owed = 0; return dt; } smooth += (dt - smooth) * .12f; owed += dt - smooth; const float back = owed * .1f; owed -= back; return std::max(.001f, smooth + back); };
  while (true) {
    int events = 0;
    android_poll_source* src = nullptr;
    while (ALooper_pollAll(p.ready ? 0 : -1, nullptr, &events, (void**)&src) >= 0) {
      if (src) src->process(app, src);
      if (app->destroyRequested) { gameQuit(); gameGlLost(); termEgl(p); app->activity->vm->DetachCurrentThread(); return; }
    }
    if (p.ready) {
      double t = nowSec(); float dt = (float)(t - last); last = t;
      EGLint w = 0, h = 0;
      eglQuerySurface(p.display, p.surface, EGL_WIDTH, &w);
      eglQuerySurface(p.display, p.surface, EGL_HEIGHT, &h);
      if (w != p.width || h != p.height) { p.width = w; p.height = h; gameResize(w, h); }
      if (t - p.hzT > 3) { p.hzT = t; readScreen(app, p.hzMax, p.hzNow); gameScreenRate(p.hzMax, p.hzNow); }
      const float want = gameMaxRate() ? std::max(60.f, p.hzMax) : 60.f; if (want != p.hzAsked) { p.hzAsked = want; askRate(app->window, want); LOG("asked for %.0f Hz (screen: up to %.0f, now %.0f)", want, p.hzMax, p.hzNow); }
      gameFrame(pace(dt), dt); if (gameKeepAwake() != awake) { awake = !awake; ANativeActivity_setWindowFlags(app->activity, awake ? AWINDOW_FLAG_KEEP_SCREEN_ON : 0, awake ? 0 : AWINDOW_FLAG_KEEP_SCREEN_ON); }
      eglSwapBuffers(p.display, p.surface);
    } else {
      last = nowSec();
    }
  }
}
