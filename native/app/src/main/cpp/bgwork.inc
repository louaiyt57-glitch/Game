// ---- bgwork.inc: one background thread for work that used to stop a frame: terrain rings and detailed trees are computed there, and the main thread only
// uploads the finished arrays. Jobs may read the terrain parameters, so whoever changes those (map, level, airbase, pads) calls bgWait() first.
struct BgJob { std::function<void()> run; std::atomic<bool> done{false}; };
struct BgWorker { std::mutex m; std::condition_variable cv, idle; std::vector<BgJob*> q; int open = 0; bool started = false; };
static BgWorker& bgw() { static BgWorker* w = new BgWorker(); return *w; }   // never destroyed: the thread may outlive static destructors
#if defined(BR_DBG) && !defined(BR_ASYNC)
static bool bgSync = true;    // desktop harnesses want the same picture every time: run jobs on the spot unless a test is built with -DBR_ASYNC
#else
static bool bgSync = false;
#endif
static void bgLoop() {
  BgWorker& w = bgw(); for (;;) { BgJob* j; { std::unique_lock<std::mutex> l(w.m); w.cv.wait(l, [&] { return !w.q.empty(); }); j = w.q.front(); w.q.erase(w.q.begin()); }
    j->run(); { std::lock_guard<std::mutex> l(w.m); j->done.store(true, std::memory_order_release); w.open--; } w.idle.notify_all(); }
}
static void bgStart(BgJob& j) {
  j.done = false; if (bgSync) { j.run(); j.done = true; return; }
  BgWorker& w = bgw(); { std::lock_guard<std::mutex> l(w.m); if (!w.started) { w.started = true; std::thread(bgLoop).detach(); } w.q.push_back(&j); w.open++; } w.cv.notify_one();
}
static void bgWait() { BgWorker& w = bgw(); std::unique_lock<std::mutex> l(w.m); w.idle.wait(l, [&] { return w.open == 0; }); }
