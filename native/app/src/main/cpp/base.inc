// ---- math, rng, helpers
static const float PI_ = 3.14159265358979f;
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
struct V3 {
  float x = 0, y = 0, z = 0;
  V3() {}
  V3(float a, float b, float c) : x(a), y(b), z(c) {}
  V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  V3 operator*(float s) const { return {x * s, y * s, z * s}; }
  V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
  float dot(const V3& o) const { return x * o.x + y * o.y + z * o.z; }
  V3 cross(const V3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
  float len2() const { return x * x + y * y + z * z; }
  float len() const { return std::sqrt(len2()); }
  V3 norm() const { float l = len(); return l > 1e-9f ? *this * (1.0f / l) : V3(0, 0, 0); }
  float dist(const V3& o) const { return (*this - o).len(); }
};
struct M4 {
  float m[16];
  M4() { for (int i = 0; i < 16; i++) m[i] = (i % 5 == 0) ? 1.f : 0.f; }
};
static M4 mul(const M4& a, const M4& b) {   // a * b, column-major
  M4 r;
  for (int c = 0; c < 4; c++) for (int rr = 0; rr < 4; rr++) {
    float s = 0; for (int k = 0; k < 4; k++) s += a.m[k * 4 + rr] * b.m[c * 4 + k];
    r.m[c * 4 + rr] = s;
  }
  return r;
}
static M4 mTrans(float x, float y, float z) { M4 r; r.m[12] = x; r.m[13] = y; r.m[14] = z; return r; }
static M4 mScale(float x, float y, float z) { M4 r; r.m[0] = x; r.m[5] = y; r.m[10] = z; return r; }
static M4 mRotX(float a) { M4 r; float c = std::cos(a), s = std::sin(a); r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c; return r; }
static M4 mRotY(float a) { M4 r; float c = std::cos(a), s = std::sin(a); r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c; return r; }
static M4 mRotZ(float a) { M4 r; float c = std::cos(a), s = std::sin(a); r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c; return r; }
static M4 mPersp(float fovDeg, float asp, float n, float f) {
  M4 r; for (int i = 0; i < 16; i++) r.m[i] = 0;
  float t = 1.0f / std::tan(fovDeg * PI_ / 360.0f);
  r.m[0] = t / asp; r.m[5] = t; r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f);
  return r;
}
static M4 mOrtho(float l, float r, float bt, float t, float n, float f) {
  M4 o; for (int i = 0; i < 16; i++) o.m[i] = 0;
  o.m[0] = 2 / (r - l); o.m[5] = 2 / (t - bt); o.m[10] = -2 / (f - n); o.m[12] = -(r + l) / (r - l); o.m[13] = -(t + bt) / (t - bt); o.m[14] = -(f + n) / (f - n); o.m[15] = 1; return o;
}
static M4 mLookAt(V3 e, V3 c, V3 up) {
  V3 f = (c - e).norm(); if (std::fabs(f.dot(up.norm())) > .998f) up = V3(0, 0, f.y > 0 ? -1.f : 1.f);
  V3 s = f.cross(up).norm(), u = s.cross(f);
  M4 r;
  r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
  r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
  r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
  r.m[12] = -s.dot(e); r.m[13] = -u.dot(e); r.m[14] = f.dot(e);
  return r;
}
// ship orientation: Euler YXZ (yaw, pitch, roll) like three.js
static M4 mEulerYXZ(float pitch, float yaw, float roll) { return mul(mRotY(yaw), mul(mRotX(pitch), mRotZ(roll))); }
static V3 mDir(const M4& r, V3 v) { return {r.m[0] * v.x + r.m[4] * v.y + r.m[8] * v.z, r.m[1] * v.x + r.m[5] * v.y + r.m[9] * v.z, r.m[2] * v.x + r.m[6] * v.y + r.m[10] * v.z}; }

static uint32_t mulberry(uint32_t& a) {
  a += 0x6D2B79F5u; uint32_t t = a;
  t = (t ^ (t >> 15)) * (t | 1u);
  t ^= t + (t ^ (t >> 7)) * (t | 61u);
  return t ^ (t >> 14);
}
struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed = 1) : s(seed) {}
  float operator()() { return (float)(mulberry(s) / 4294967296.0); }
};
static uint32_t gfxSeed = 12345;
static float frand() { return (float)(mulberry(gfxSeed) / 4294967296.0); }   // effects randomness

static inline void unpackRGB(uint32_t c, float* o) { o[0] = ((c >> 16) & 255) / 255.f; o[1] = ((c >> 8) & 255) / 255.f; o[2] = (c & 255) / 255.f; }
static inline V3 rgbV(uint32_t c) { float o[3]; unpackRGB(c, o); return {o[0], o[1], o[2]}; }
static uint32_t parseHex(const char* s) { if (*s == '#') s++; return (uint32_t)std::strtoul(s, nullptr, 16); }
