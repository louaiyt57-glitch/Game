// ---- net.inc: fights between phones on one hotspot or Wi-Fi, without internet, server or account. One phone hosts: it keeps the health, the score and the clock.
// The others talk only to the host, over UDP. Nothing here is ever "delivered for sure": every packet carries the whole present state (and hits are repeated until the
// host has counted them), so a lost packet costs nothing but a few milliseconds. Whatever arrives is checked before use: size, magic word, session, sender, ranges.
// Raise NET_VER with every change that both phones must agree on (packets, damage, maps, terrain).
static const int NET_VER = 1, NP = 6, NET_PORT = 47655; static const uint32_t NET_MAGIC = 0x314e5242u;
enum { PK_FIND = 1, PK_HERE, PK_HELLO, PK_WELCOME, PK_DENY, PK_STATE, PK_SNAP, PK_INFO, PK_BYE };
enum { PH_LOBBY, PH_LOAD, PH_PLAY, PH_OVER };
enum { DN_FULL = 1, DN_VERSION, DN_WORLD };
static double netNow() { static const auto t0 = std::chrono::steady_clock::now(); return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); }
static uint32_t netRand() { static std::mt19937 g{[] { std::random_device d; return d() ^ (uint32_t)std::chrono::steady_clock::now().time_since_epoch().count(); }()}; uint32_t v = g(); return v ? v : 1; }

struct WBuf { uint8_t b[1300]; int n = 0;
  void u8(int v) { if (n < (int)sizeof b) b[n++] = (uint8_t)v; }
  void u16(int v) { u8(v); u8(v >> 8); } void u32(uint32_t v) { u16(v & 0xffff); u16(v >> 16); }
  void f32(float v) { uint32_t u; std::memcpy(&u, &v, 4); u32(u); } void v3(V3 v) { f32(v.x); f32(v.y); f32(v.z); }
  void q16(float v, float k) { u16((int)std::lround(clampf(v * k, -32767.f, 32767.f)) & 0xffff); } void dir(V3 v) { q16(v.x, 32767); q16(v.y, 32767); q16(v.z, 32767); }
  void str(const std::string& s) { const int l = std::min(12, (int)s.size()); u8(l); for (int i = 0; i < l; i++) u8(s[i]); } };
struct RBuf { const uint8_t* b; int n, i = 0; bool bad = false; RBuf(const uint8_t* p, int l) : b(p), n(l) {}
  int u8() { if (i >= n) { bad = true; return 0; } return b[i++]; } int u16() { int a = u8(); return a | u8() << 8; } int i16() { return (int16_t)u16(); } uint32_t u32() { uint32_t a = u16(); return a | (uint32_t)u16() << 16; }
  float f32(float lim) { uint32_t u = u32(); float f; std::memcpy(&f, &u, 4); if (!std::isfinite(f) || std::fabs(f) > lim) { bad = true; return 0; } return f; }
  V3 v3(float lim) { float x = f32(lim), y = f32(lim), z = f32(lim); return {x, y, z}; }
  V3 dir() { float x = i16() / 32767.f, y = i16() / 32767.f, z = i16() / 32767.f; V3 v(x, y, z); const float l = v.len(); if (l < .5f || l > 1.8f) { bad = true; return V3(0, 0, -1); } return v * (1 / l); }
  std::string str() { std::string s; int l = u8(); if (l > 12) { bad = true; return s; } while (l-- > 0) { int c = u8(); if (c >= 'a' && c <= 'z') c -= 32; s += (c >= 32 && c < 95) ? (char)c : '-'; } return s; } };

// ---------- sockets. Phones have several networks at once (their own hotspot, somebody's Wi-Fi, mobile data) and Android sends plain traffic to the one with internet.
// So every packet names the interface whose subnet holds the receiver, and a second socket is tied to the Wi-Fi network by the system (gPlat.bindWifi).
struct NAddr { uint32_t ip = 0; uint16_t port = 0; bool operator==(const NAddr& o) const { return ip == o.ip && port == o.port; } };   // both in network byte order
struct NIface { uint32_t ip = 0, mask = 0; int idx = 0; bool wifi = false; };
static GamePlatform gPlat; static int nSock = -1, nWifi = -1; static std::vector<NIface> nIf; static double nIfT = -1e9; static bool nSearch = false; static uint32_t nSweep = 0; static double nFindT = -1e9; static uint32_t nNonce = 0;
#ifdef BR_DBG
static float dbgLoss = 0, dbgLag = 0, dbgJit = 0; struct DbgPkt { double t; NAddr a; std::vector<uint8_t> d; }; static std::vector<DbgPkt> dbgQ; static long dbgSent = 0, dbgBytes = 0; static bool dbgLocal = false, dbgNoCall = false;   // desktop tests: a bad connection; dbgLocal: other programs on this machine count as neighbours
#endif
static int netSocket(int port, bool twin = false) {   // twin: a second door on the same port, so the address others know stays the same whichever network a packet leaves by
  int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0); if (s < 0) return -1; int on = 1, sz = 256 * 1024; setsockopt(s, SOL_SOCKET, SO_BROADCAST, &on, sizeof on); setsockopt(s, SOL_SOCKET, SO_RCVBUF, &sz, sizeof sz); if (twin) setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
  sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = INADDR_ANY; a.sin_port = htons((uint16_t)port); if (bind(s, (sockaddr*)&a, sizeof a) != 0) { close(s); return -1; } return s;
}
static bool privateIp(uint32_t ip) { const uint32_t h = ntohl(ip); return h >> 24 == 10 || h >> 16 == 0xc0a8 || h >> 20 == 0xac1 || h >> 16 == 0xa9fe; }
static void netIfaces(bool force = false) {   // which local networks is this phone on? Mobile data is left out by its flags and its names: nothing is ever sent there
  nIfT = netNow(); std::vector<NIface> v; std::vector<std::string> names; static char wn[IF_NAMESIZE] = "";
  ifaddrs* l = nullptr; if (getifaddrs(&l) == 0) { for (ifaddrs* p = l; p; p = p->ifa_next) {
      if (!p->ifa_addr || !p->ifa_netmask || p->ifa_addr->sa_family != AF_INET) continue; const unsigned f = p->ifa_flags; if (!(f & IFF_UP) || !(f & IFF_BROADCAST) || (f & (IFF_LOOPBACK | IFF_POINTOPOINT | IFF_NOARP))) continue;
      bool cell = false; for (const char* k : {"rmnet", "ccmni", "v4-", "clat", "tun", "ppp", "pdp", "dummy", "ccinet"}) cell |= std::strstr(p->ifa_name, k) != nullptr; if (cell) continue;
      NIface q; q.ip = ((sockaddr_in*)p->ifa_addr)->sin_addr.s_addr; q.mask = ((sockaddr_in*)p->ifa_netmask)->sin_addr.s_addr; q.idx = (int)if_nametoindex(p->ifa_name); if (!privateIp(q.ip) || v.size() >= 6) continue; v.push_back(q); names.push_back(p->ifa_name); }
    freeifaddrs(l); }
#ifdef BR_DBG
  if (dbgLocal) { v.clear(); names.clear(); }
#endif
  bool same = v.size() == nIf.size(); for (size_t i = 0; same && i < v.size(); i++) same = v[i].ip == nIf[i].ip && v[i].idx == nIf[i].idx && v[i].mask == nIf[i].mask;
  if (gPlat.bindWifi && nSock >= 0 && (force || !same || nWifi < 0)) { sockaddr_in me{}; socklen_t ml = sizeof me; getsockname(nSock, (sockaddr*)&me, &ml); const int old = nWifi; wn[0] = 0; nWifi = netSocket(ntohs(me.sin_port), true); if (nWifi >= 0 && !gPlat.bindWifi(nWifi, wn, sizeof wn)) { close(nWifi); nWifi = -1; } if (old >= 0) close(old); }
  for (size_t i = 0; i < v.size(); i++) v[i].wifi = nWifi >= 0 && names[i] == wn; nIf.swap(v);
}
static void netRaw(NAddr to, const uint8_t* b, int n) {
  sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = to.ip; a.sin_port = to.port; const NIface* q = nullptr; for (const NIface& f : nIf) if ((to.ip & f.mask) == (f.ip & f.mask)) { q = &f; break; }
  if (q && q->wifi && nWifi >= 0) { if (sendto(nWifi, b, n, MSG_NOSIGNAL, (sockaddr*)&a, sizeof a) == n) return; }
  if (q && q->idx > 0) { iovec io{(void*)b, (size_t)n}; alignas(cmsghdr) char c[CMSG_SPACE(sizeof(in_pktinfo))] = {}; msghdr m{}; m.msg_name = &a; m.msg_namelen = sizeof a; m.msg_iov = &io; m.msg_iovlen = 1; m.msg_control = c; m.msg_controllen = sizeof c;
    cmsghdr* h = CMSG_FIRSTHDR(&m); h->cmsg_level = IPPROTO_IP; h->cmsg_type = IP_PKTINFO; h->cmsg_len = CMSG_LEN(sizeof(in_pktinfo)); in_pktinfo pi{}; pi.ipi_ifindex = q->idx; std::memcpy(CMSG_DATA(h), &pi, sizeof pi); if (sendmsg(nSock, &m, MSG_NOSIGNAL) == n) return; }
  (void)!sendto(nSock, b, n, MSG_NOSIGNAL, (sockaddr*)&a, sizeof a);
}
static void netSend(NAddr to, const WBuf& w) {
  if (nSock < 0 || !to.ip) return;
#ifdef BR_DBG
  dbgSent++; dbgBytes += w.n; if (frand() < dbgLoss) return; if (dbgLag > 0 || dbgJit > 0) { dbgQ.push_back({netNow() + dbgLag + dbgJit * frand(), to, std::vector<uint8_t>(w.b, w.b + w.n)}); return; }
#endif
  netRaw(to, w.b, w.n);
}
static void netHead(WBuf& w, int type) { w.u32(NET_MAGIC); w.u8(type); w.u8(NET_VER); }   // magic, type and version keep their place in every version, so different versions can at least tell each other apart
static void netClose() { if (nSock >= 0) close(nSock); if (nWifi >= 0) close(nWifi); nSock = nWifi = -1; nSearch = false; nIf.clear();
#ifdef BR_DBG
  dbgQ.clear();
#endif
}
static bool netOpen(bool host) {
  netClose(); if (host) for (int k = 0; k < 4 && nSock < 0; k++) nSock = netSocket(NET_PORT + k, gPlat.bindWifi != nullptr); else nSock = netSocket(0, gPlat.bindWifi != nullptr); if (nSock < 0) return false; nNonce = netRand(); netIfaces(); return true;
}
static std::string ipText(uint32_t ip) { char b[20]; const uint32_t h = ntohl(ip); std::snprintf(b, 20, "%u.%u.%u.%u", h >> 24, h >> 16 & 255, h >> 8 & 255, h & 255); return b; }
static void netFind(NAddr to) { WBuf w; netHead(w, PK_FIND); w.u32(nNonce); netSend(to, w); }
// Looking for a match: call out to everyone twice a second, and knock on every address of the subnet one by one, because some phones swallow broadcasts.
static void netSearchTick() {
  const double t = netNow(); if (!nSearch || nSock < 0) return;
  if (t - nFindT > .5
#ifdef BR_DBG
      && !dbgNoCall
#endif
  ) { nFindT = t; for (const NIface& f : nIf) for (int k = 0; k < 2; k++) { NAddr a; a.ip = f.ip | ~f.mask; a.port = htons((uint16_t)(NET_PORT + k)); netFind(a); }
#ifdef BR_DBG
    if (dbgLocal) for (int k = 0; k < 2; k++) { NAddr a; a.ip = htonl(INADDR_LOOPBACK); a.port = htons((uint16_t)(NET_PORT + k)); netFind(a); }
#endif
  }
  for (int k = 0; k < 3; k++) { const uint32_t i = nSweep++ % 720u; if (i >= 254u) break; for (const NIface& f : nIf) { const uint32_t h = (ntohl(f.ip) & 0xffffff00u) | (i + 1); NAddr a; a.ip = htonl(h); a.port = htons(NET_PORT); if (a.ip != f.ip && ((a.ip ^ f.ip) & f.mask) == 0 && a.ip != (f.ip | ~f.mask)) netFind(a); } }
}
static bool parseIp(const std::string& s, uint32_t& ip) { unsigned a, b, c, d; char x; if (std::sscanf(s.c_str(), "%3u.%3u.%3u.%3u%c", &a, &b, &c, &d, &x) != 4 || a > 255 || b > 255 || c > 255 || d > 255 || !a) return false; ip = htonl(a << 24 | b << 16 | c << 8 | d); return true; }

// ---------- one moment of a plane, as its own phone saw it
enum { MF_GUN = 1, MF_BOOST = 2, MF_MSL = 4, MF_SAFE = 8 }; enum { EV_NONE, EV_ZAP, EV_NOVA, EV_CLONES, EV_N };
struct Mot { uint32_t ms = 0; uint8_t life = 0, fl = 0, thr = 0, aim = 7, evId = 0, evType = 0; V3 p, v, f = V3(0, 0, -1), u = V3(0, 1, 0), mp, md = V3(0, 0, -1), evP; };
static void putMot(WBuf& w, const Mot& m) { w.u32(m.ms); w.u8(m.life); w.u8(m.fl); w.u8(m.thr); w.u8(m.aim); w.v3(m.p); w.q16(m.v.x, 64); w.q16(m.v.y, 64); w.q16(m.v.z, 64); w.dir(m.f); w.dir(m.u); if (m.fl & MF_MSL) { w.v3(m.mp); w.dir(m.md); } w.u8(m.evId); w.u8(m.evType); if (m.evType) w.v3(m.evP); }
static Mot getMot(RBuf& r) { Mot m; m.ms = r.u32(); m.life = (uint8_t)r.u8(); m.fl = (uint8_t)r.u8(); m.thr = (uint8_t)r.u8(); m.aim = (uint8_t)r.u8(); m.p = r.v3(6000); const float x = r.i16() / 64.f, y = r.i16() / 64.f, z = r.i16() / 64.f; m.v = V3(x, y, z); m.f = r.dir(); m.u = r.dir(); if (m.fl & MF_MSL) { m.mp = r.v3(9000); m.md = r.dir(); }
  m.evId = (uint8_t)r.u8(); m.evType = (uint8_t)r.u8(); if (m.evType >= EV_N) r.bad = true; else if (m.evType) m.evP = r.v3(9000); return m; }

// ---------- playing back somebody else's plane: a little in the past, smoothly between the moments received, with a short guess ahead when packets are missing
struct NetTrack {
  Mot q[24]; int n = 0; bool sync = false; double off = 0; float jit = .02f, delay = .09f;   // off: this phone's clock minus the sender's, plus the fastest trip seen
  void clear() { n = 0; }
  void push(const Mot& m, double now) {
    if (n && (int32_t)(m.ms - q[n - 1].ms) <= 0) { if ((int32_t)(q[n - 1].ms - m.ms) < 3000) return; n = 0; sync = false; }   // old or doubled; a clock that jumped far back is a restarted game
    if (n && m.life != q[n - 1].life) n = 0;
    const double o = now - m.ms * .001; if (!sync || std::fabs(o - off) > 3) { sync = true; off = o; jit = .02f; } else if (o < off) off += (o - off) * .5; else off += (o - off) * .004;
    jit += ((float)std::min(.4, std::fabs(o - off)) - jit) * .06f; const float want = clampf(.05f + jit * 2.2f, .07f, .25f); delay += (want - delay) * .04f;
    if (n == 24) { for (int i = 1; i < 24; i++) q[i - 1] = q[i]; n--; } q[n++] = m;
  }
  bool at(double now, Mot& o, float& late) const {   // late: seconds since the last moment we really know
    if (!n) return false; const double t = (now - off - delay) * 1000.0; const double t1 = q[n - 1].ms; late = (float)((t - t1) * .001);
    if (t >= t1) { o = q[n - 1]; o.p += o.v * std::min(.25f, late); o.mp += o.md * (118.f * std::min(.25f, late)); return true; }
    int i = n - 1; while (i > 0 && q[i - 1].ms > t) i--; if (i == 0) { o = q[0]; return true; }
    const Mot &a = q[i - 1], &b = q[i]; const float h = std::max(.001f, (b.ms - a.ms) * .001f), s = clampf((float)((t - a.ms) * .001) / h, 0.f, 1.f), s2 = s * s, s3 = s2 * s; o = s < .5f ? a : b;
    o.p = h > .5f ? a.p + (b.p - a.p) * s : a.p * (2 * s3 - 3 * s2 + 1) + a.v * (h * (s3 - 2 * s2 + s)) + b.p * (3 * s2 - 2 * s3) + b.v * (h * (s3 - s2)); o.v = a.v + (b.v - a.v) * s;
    V3 f = a.f * (1 - s) + b.f * s, u = a.u * (1 - s) + b.u * s; if (f.len2() < .01f) f = b.f; f = f.norm(); u = u - f * u.dot(f); if (u.len2() < .01f) u = b.u; o.f = f; o.u = u.norm();
    if ((a.fl & MF_MSL) && (b.fl & MF_MSL)) { o.mp = a.mp + (b.mp - a.mp) * s; o.md = (a.md + b.md).len2() > .1f ? (a.md * (1 - s) + b.md * s).norm() : b.md; } return true;
  }
};
// ---------- shared with the rest of the game
static bool pvOn = false, pvDead = false, pvOver = false;   // in a fight between players | shot down, waiting to come back | the round is decided
static int pvMapKeep = -1;                                   // the player's own map choice, kept in the save file while the host's map is flown
static void pvHit(int slot, float dmg); static void pvCrash(float speed);   // pvp.inc
