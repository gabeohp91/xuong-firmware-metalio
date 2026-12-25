#include "kg_ve.h"

#include <HalDisplay.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#ifndef SIMULATOR
#include <esp_heap_caps.h>
#endif
#include <Logging.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#ifdef SIMULATOR
#include <SimScreenText.h>
#else
extern "C" bool freeink_panel_pass_busy();
#endif
#include "kg_the.h"

namespace kg {
namespace {
Khoi kPx, kRa, kMo;     // khung vẽ, ảnh 4 bit gửi ra màn, hình nền làm mờ (đủ cỡ, tính sẵn để vẽ kính cho nhanh)
Anh nenAnh;
O cat{0, 0, MAN_W, MAN_H};
int huong = 0;
constexpr int MO = 8, MW = MAN_W / MO + 2, MH = MAN_H / MO + 1;
uint32_t lanDay = 0;
unsigned long lucDay = 0;

inline void diem(int x, int y, int phu, int mau) {  // phu 0..255
  uint8_t& p = kPx.p[y * RONG + x];
  p = uint8_t(p + ((mau - p) * phu + (mau > p ? 127 : -127)) / 255);
}
inline int kep(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
inline float kepf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

struct MucHinh { const char* ten; const char* d; };
const MucHinh HINH[] = {
#include "bieu_tuong.inc"
};

// Độ phủ của điểm (x,y) trong hình chữ nhật bo góc.
inline float phuGoc(float x, float y, const O& o, float r, int goc) {
  const float cx = o.x + o.w * .5f, cy = o.y + o.h * .5f;
  const int bit = y < cy ? (x < cx ? 1 : 2) : (x < cx ? 8 : 4);
  const float R = (goc & bit) ? r : 0;
  const float qx = std::fabs(x - cx) - o.w * .5f + R, qy = std::fabs(y - cy) - o.h * .5f + R;
  const float ax = qx > 0 ? qx : 0, ay = qy > 0 ? qy : 0;
  const float d = std::sqrt(ax * ax + ay * ay) + std::min(std::max(qx, qy), 0.f) - R;
  return kepf(.5f - d, 0, 1);
}

// Duyệt điểm của hình bo góc: phần giữa mỗi hàng tô thẳng, chỉ góc mới tính độ phủ.
template <typename F, typename H>
void duyetTron(const O& o, int r, int goc, F giua, H le) {
  r = std::min(r, std::min(o.w, o.h) / 2);
  const int y0 = std::max(o.y, cat.y), y1 = std::min(o.d(), cat.d());
  for (int y = y0; y < y1; ++y) {
    const bool vungGoc = r > 0 && (y < o.y + r || y >= o.d() - r);
    int a = std::max(o.x, cat.x), b = std::min(o.p(), cat.p());
    if (a >= b) return;
    if (vungGoc) {
      const int g0 = std::min(o.x + r, b), g1 = std::max(o.p() - r, a);
      for (int x = a; x < g0; ++x) le(x, y, phuGoc(x + .5f, y + .5f, o, r, goc));
      for (int x = std::max(g1, a); x < b; ++x) le(x, y, phuGoc(x + .5f, y + .5f, o, r, goc));
      a = std::max(a, g0); b = std::min(b, g1);
    }
    if (a < b) giua(a, b, y);
  }
}
}  // namespace

bool moVe() {
  if (kPx) return true;
  if (!kPx.cap(MAN_W * MAN_H) || !kRa.cap(MAN_W * MAN_H / 2) || !kMo.cap(MAN_W * MAN_H)) return false;
  std::memset(kPx.p, 255, kPx.n);
  return true;
}
uint8_t* khung() { return kPx.p; }
static Khoi kSan[2], raSan_[2]; static int dangSan = -1, sanRa = -1; static bool kin = false; static O manh[2];   // raSan_: khung chờ đã đổi sang 4 bit; sanRa: bản nào dùng được cho lượt đẩy tới
void kinChu(bool k) { kin = k; }
bool vaoSan(int i) {
  if (!kSan[i]) {
#ifndef SIMULATOR
    if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < 3u << 20) return false;   // chừa chỗ cho ảnh lớn và giọng đọc
#endif
    if (!kSan[i].cap(MAN_W * MAN_H) || !raSan_[i].cap(MAN_W * MAN_H / 2)) { kSan[i].tra(); return false; }
  }
  std::swap(kPx.p, kSan[i].p); dangSan = i; kin = true; boCat();
  return true;
}
void raSan() { if (dangSan >= 0) std::swap(kPx.p, kSan[dangSan].p); dangSan = -1; kin = false; boCat(); }
void dungSan_(int i, const O& a, const O& b) { std::swap(kPx.p, kSan[i].p); sanRa = i; manh[0] = a; manh[1] = b; }
void boSanRa() { sanRa = -1; }
bool giongSan(int i, int y0, int y1) { return kSan[i] && !std::memcmp(kPx.p + y0 * RONG, kSan[i].p + y0 * RONG, size_t(y1 - y0) * RONG); }
void traSan() { raSan(); sanRa = -1; for (int i = 0; i < 2; ++i) { kSan[i].tra(); raSan_[i].tra(); } }
int huongMan() { return huong; }
void datHuong(int h) {
  h &= 3; if (h == huong) return;
  const bool doiKho = (h ^ huong) & 1; huong = h;
  if (doiKho) { RONG = h & 1 ? MAN_H : MAN_W; CAO = h & 1 ? MAN_W : MAN_H; if (kPx) std::memset(kPx.p, 255, kPx.n); }
  boCat();
}
O raDoc(const O& o) {
  switch (huong) {
    case 1: return {MAN_W - o.d(), o.x, o.h, o.w};
    case 2: return {MAN_W - o.p(), MAN_H - o.d(), o.w, o.h};
    case 3: return {o.y, MAN_H - o.p(), o.h, o.w};
    default: return o;
  }
}
void tuDoc(int px, int py, int& x, int& y) {
  switch (huong) {
    case 1: x = py; y = MAN_W - 1 - px; break;
    case 2: x = MAN_W - 1 - px; y = MAN_H - 1 - py; break;
    case 3: x = MAN_H - 1 - py; y = px; break;
    default: x = px; y = py;
  }
}
void datCat(const O& o) {
  const int x = std::max(0, o.x), y = std::max(0, o.y);
  cat = {x, y, std::min(RONG, o.p()) - x, std::min(CAO, o.d()) - y};
  if (cat.w < 0) cat.w = 0;
  if (cat.h < 0) cat.h = 0;
}
void boCat() { cat = {0, 0, RONG, CAO}; }
O vungCat() { return cat; }

void to(const O& o, int mau) {
  const int x0 = std::max(o.x, cat.x), x1 = std::min(o.p(), cat.p());
  if (x0 >= x1) return;
  for (int y = std::max(o.y, cat.y), e = std::min(o.d(), cat.d()); y < e; ++y) std::memset(kPx.p + y * RONG + x0, mau, x1 - x0);
}
void gach(int x, int y, int w, int day, int mau) { to({x, y, w, day}, mau); }

void tron(const O& o, int r, int nen, int vien, int mauVien, int goc) {
  if (vien > 0) {
    const O t = o.thu(vien);
    const int rt = std::max(0, std::min(r, std::min(o.w, o.h) / 2) - vien);
    duyetTron(o, r, goc,
              [&](int a, int b, int y) {
                if (y < t.y || y >= t.d()) { std::memset(kPx.p + y * RONG + a, mauVien, b - a); return; }
                // hàng đi qua ruột: viền trái, phải; ruột tô sau
                uint8_t* h = kPx.p + y * RONG;
                for (int x = a, e = std::min(b, t.x); x < e; ++x) h[x] = uint8_t(mauVien);
                for (int x = std::max(a, t.p()); x < b; ++x) h[x] = uint8_t(mauVien);
              },
              [&](int x, int y, float c) {
                if (c <= 0) return;
                const float tr = t.co(x, y) ? phuGoc(x + .5f, y + .5f, t, rt, goc) : 0;
                const float v = c - tr;
                if (v > 0) diem(x, y, int(kepf(v, 0, 1) * 255), mauVien);
              });
    if (nen >= 0) duyetTron(t, rt, goc, [&](int a, int b, int y) { std::memset(kPx.p + y * RONG + a, nen, b - a); },
                            [&](int x, int y, float c) { if (c > 0) diem(x, y, int(c * 255), nen); });
    return;
  }
  if (nen >= 0)
    duyetTron(o, r, goc, [&](int a, int b, int y) { std::memset(kPx.p + y * RONG + a, nen, b - a); },
              [&](int x, int y, float c) { if (c > 0) diem(x, y, int(c * 255), nen); });
}

void hinhTron(float cx, float cy, float r, int nen, float vien, int mauVien) {
  for (int y = std::max(cat.y, int(cy - r - 1)), ye = std::min(cat.d() - 1, int(cy + r + 1)); y <= ye; ++y)
    for (int x = std::max(cat.x, int(cx - r - 1)), xe = std::min(cat.p() - 1, int(cx + r + 1)); x <= xe; ++x) {
      const float dx = x + .5f - cx, dy = y + .5f - cy, d = std::sqrt(dx * dx + dy * dy);
      const float c = kepf(r - d + .5f, 0, 1);
      if (c <= 0) continue;
      const float tr = vien > 0 ? kepf(r - vien - d + .5f, 0, 1) : c;
      if (nen >= 0 && tr > 0) diem(x, y, int((vien > 0 ? 1.f : c) * 255 * (vien > 0 ? c : 1)), nen);
      if (vien > 0 && c - tr > 0) diem(x, y, int((nen >= 0 && tr > 0 ? (c - tr) / c : c - tr) * 255), mauVien);
    }
}

// Hình nét vẽ một lần vào mặt nạ rồi giữ lại, các lần sau chỉ dán: tính khoảng cách tới từng đoạn rất tốn.
static struct { uint8_t* p = nullptr; int w = 0; } matNa;
void doan(float x0, float y0, float x1, float y1, float day, int mau) {
  const float r = day * .5f, dx = x1 - x0, dy = y1 - y0, L = dx * dx + dy * dy;
  const int ax = std::max(cat.x, int(std::floor(std::min(x0, x1) - r - 1))), bx = std::min(cat.p() - 1, int(std::max(x0, x1) + r + 1));
  const int ay = std::max(cat.y, int(std::floor(std::min(y0, y1) - r - 1))), by = std::min(cat.d() - 1, int(std::max(y0, y1) + r + 1));
  for (int y = ay; y <= by; ++y)
    for (int x = ax; x <= bx; ++x) {
      const float px = x + .5f - x0, py = y + .5f - y0, t = L > 0 ? kepf((px * dx + py * dy) / L, 0, 1) : 0;
      const float ex = px - t * dx, ey = py - t * dy, c = kepf(r + .5f - std::sqrt(ex * ex + ey * ey), 0, 1);
      if (c <= 0) continue;
      if (matNa.p) { uint8_t& m = matNa.p[y * matNa.w + x]; m = uint8_t(m + ((255 - m) * int(c * 255) + 127) / 255); }
      else diem(x, y, int(c * 255), mau);
    }
}
void netDut(int x, int y, int w, int day, int dai, int ho, int mau) {
  for (int i = 0; i < w; i += dai + ho) to({x + i, y, std::min(dai, w - i), day}, mau);
}
void toCheo(const O& o, int day, int ho) {
  for (int y = std::max(o.y, cat.y); y < std::min(o.d(), cat.d()); ++y)
    for (int x = std::max(o.x, cat.x); x < std::min(o.p(), cat.p()); ++x)
      kPx.p[y * RONG + x] = (x + y) % (day + ho) < day ? DEN : TRANG;
}
void toCham(const O& o, int b, float r) {
  for (int y = std::max(o.y, cat.y); y < std::min(o.d(), cat.d()); ++y)
    for (int x = std::max(o.x, cat.x); x < std::min(o.p(), cat.p()); ++x) {
      const float dx = (x - o.x) % b + .5f - b * .5f, dy = (y - o.y) % b + .5f - b * .5f;
      kPx.p[y * RONG + x] = uint8_t(255 - 255 * kepf(r + .5f - std::sqrt(dx * dx + dy * dy), 0, 1));
    }
}
void moNhat(const O& o, int f) {
  for (int y = std::max(o.y, cat.y); y < std::min(o.d(), cat.d()); ++y)
    for (int x = std::max(o.x, cat.x); x < std::min(o.p(), cat.p()); ++x) {
      uint8_t& p = kPx.p[y * RONG + x];
      p = uint8_t(p + ((255 - p) * f >> 8));
    }
}
void daoMau(const O& o) {
  for (int y = std::max(o.y, cat.y); y < std::min(o.d(), cat.d()); ++y)
    for (int x = std::max(o.x, cat.x); x < std::min(o.p(), cat.p()); ++x) kPx.p[y * RONG + x] ^= 0xFF;
}

// ---------------------------------------------------------------- đường SVG
void duongSvg(const char* d, float X, float Y, float s, float day, int mau, int quay) {
  float x = 0, y = 0, dx0 = 0, dy0 = 0;
  const auto noi = [&](float a, float b, float c, float e) {
    if (quay) { float t = a; a = 24 - b; b = t; t = c; c = 24 - e; e = t; }
    doan(X + a * s, Y + b * s, X + c * s, Y + e * s, day * s, mau);
  };
  const char* p = d;
  const auto so = [&]() -> float {
    while (*p == ' ' || *p == ',') ++p;
    bool am = false;
    if (*p == '-') { am = true; ++p; } else if (*p == '+') ++p;
    float v = 0, h = .1f;
    while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
    if (*p == '.') { ++p; while (*p >= '0' && *p <= '9') { v += (*p++ - '0') * h; h *= .1f; } }
    return am ? -v : v;
  };
  const auto con = [&]() { while (*p == ' ' || *p == ',') ++p; return *p && (*p == '-' || *p == '.' || (*p >= '0' && *p <= '9')); };
  char L = 0;
  float kx = 0, ky = 0;  // tay đòn cuối của nét cong trước, cho lệnh s nối tiếp
  bool vuaCong = false;
  while (*p) {
    while (*p == ' ') ++p;
    if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')) L = *p++;
    else if (!con()) break;
    const bool r = L >= 'a', noiCong = vuaCong;
    vuaCong = false;
    switch (L | 32) {
      case 'm': { float a = so(), b = so(); if (r) { a += x; b += y; } x = dx0 = a; y = dy0 = b; L = r ? 'l' : 'L'; break; }
      case 'l': { float a = so(), b = so(); if (r) { a += x; b += y; } noi(x, y, a, b); x = a; y = b; break; }
      case 'h': { float a = so(); if (r) a += x; noi(x, y, a, y); x = a; break; }
      case 'v': { float b = so(); if (r) b += y; noi(x, y, x, b); y = b; break; }
      case 'z': noi(x, y, dx0, dy0); x = dx0; y = dy0; if (con()) return; break;
      case 's':
      case 'c': {
        float v[6]; int i0 = 0;
        if ((L | 32) == 's') { v[0] = noiCong ? 2 * x - kx : x; v[1] = noiCong ? 2 * y - ky : y; i0 = 2; }
        for (int i = i0; i < 6; ++i) { v[i] = so(); if (r) v[i] += i & 1 ? y : x; }
        float px = x, py = y;
        for (int i = 1; i <= 10; ++i) {
          const float t = i / 10.f, u = 1 - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, e = t * t * t;
          const float qx = a * x + b * v[0] + c * v[2] + e * v[4], qy = a * y + b * v[1] + c * v[3] + e * v[5];
          noi(px, py, qx, qy); px = qx; py = qy;
        }
        x = v[4]; y = v[5]; kx = v[2]; ky = v[3]; vuaCong = true; break;
      }
      case 'a': {
        float rx = so(), ry = so(); so();
        while (*p == ' ' || *p == ',') ++p; const bool lon = *p++ == '1';
        while (*p == ' ' || *p == ',') ++p; const bool thuan = *p++ == '1';
        float a = so(), b = so(); if (r) { a += x; b += y; }
        const float hx = (x - a) / 2, hy = (y - b) / 2;
        float l = hx * hx / (rx * rx) + hy * hy / (ry * ry);
        if (l > 1) { l = std::sqrt(l); rx *= l; ry *= l; }
        const float n = rx * rx * ry * ry - rx * rx * hy * hy - ry * ry * hx * hx, m = rx * rx * hy * hy + ry * ry * hx * hx;
        float k = m > 0 ? std::sqrt(std::max(0.f, n / m)) : 0;
        if (lon == thuan) k = -k;
        const float cx1 = k * rx * hy / ry, cy1 = -k * ry * hx / rx, cx = cx1 + (x + a) / 2, cy = cy1 + (y + b) / 2;
        const float t0 = std::atan2((hy - cy1) / ry, (hx - cx1) / rx);
        float dt = std::atan2((-hy - cy1) / ry, (-hx - cx1) / rx) - t0;
        constexpr float PI2 = 6.2831853f;
        if (thuan && dt < 0) dt += PI2;
        if (!thuan && dt > 0) dt -= PI2;
        const int bc = std::max(3, int(std::fabs(dt) * std::sqrt(std::max(rx, ry) * s) * 1.6f));
        float px = x, py = y;
        for (int i = 1; i <= bc; ++i) {
          const float t = t0 + dt * i / bc, qx = cx + rx * std::cos(t), qy = cy + ry * std::sin(t);
          noi(px, py, qx, qy); px = qx; py = qy;
        }
        x = a; y = b; break;
      }
      default: return;
    }
  }
}

struct HinhSan { const MucHinh* h; int co, quay; float day; uint32_t luc; Khoi px; };
static std::vector<HinhSan> hinhSan;
static size_t hinhTong = 0;
void hinh(const char* ten, int x, int y, int co, int mau, float day, int quay) {
  const MucHinh* m = nullptr;
  for (const MucHinh& h : HINH) if (!std::strcmp(h.ten, ten)) { m = &h; break; }
  if (!m) { LOG_ERR("KG", "không có hình %s", ten); return; }
  static uint32_t dem = 0;
  constexpr int LE = 4; const int w = co + 2 * LE;
  HinhSan* s = nullptr;
  for (HinhSan& q : hinhSan) if (q.h == m && q.co == co && q.quay == quay && q.day == day) { s = &q; break; }
  if (!s && co <= 200) {
    while (!hinhSan.empty() && (hinhSan.size() >= 128 || hinhTong + size_t(w) * w > 768 * 1024)) {
      auto cu = std::min_element(hinhSan.begin(), hinhSan.end(), [](const HinhSan& a, const HinhSan& b) { return a.luc < b.luc; });
      hinhTong -= cu->px.n; if (&*cu != &hinhSan.back()) std::swap(*cu, hinhSan.back()); hinhSan.pop_back();
    }
    Khoi k;
    if (k.cap(size_t(w) * w)) {
      std::memset(k.p, 0, k.n);
      const O cu = cat; cat = {0, 0, w, w}; matNa.p = k.p; matNa.w = w;
      duongSvg(m->d, LE, LE, co / 24.f, day, 0, quay);
      matNa.p = nullptr; cat = cu;
      hinhTong += k.n; hinhSan.push_back({m, co, quay, day, 0, std::move(k)}); s = &hinhSan.back();
    }
  }
  if (!s) { duongSvg(m->d, x, y, co / 24.f, day, mau, quay); return; }
  s->luc = ++dem;
  const int gx = x - LE, gy = y - LE;
  for (int j = std::max(gy, cat.y), e = std::min(gy + w, cat.d()); j < e; ++j) {
    const uint8_t* q = s->px.p + (j - gy) * w - gx; uint8_t* h = kPx.p + j * RONG;
    for (int i = std::max(gx, cat.x), f = std::min(gx + w, cat.p()); i < f; ++i) { const int a = q[i]; if (!a) continue; if (a == 255) h[i] = uint8_t(mau); else diem(i, j, a, mau); }
  }
}

// ---------------------------------------------------------------- ảnh
void ganPhan(const Anh& a, const O& o, float x0, float y0, float x1, float y1, int bo) {
  if (!a || o.w <= 0 || o.h <= 0) return;
  const float sx = (x1 - x0) * a.w / o.w, sy = (y1 - y0) * a.h / o.h;
  const int nx = std::max(1, int(sx + .3f)), ny = std::max(1, int(sy + .3f));
  const auto mau = [&](int x, int y) -> int {
    const float fx = x0 * a.w + (x - o.x + .5f) * sx - .5f, fy = y0 * a.h + (y - o.y + .5f) * sy - .5f;
    if (nx > 1 || ny > 1) {  // thu nhỏ: trung bình ô
      int t = 0, n = 0;
      const int ax = int(fx - sx * .5f + 1), ay = int(fy - sy * .5f + 1);
      for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) {
        t += a.d.p[kep(ay + j, 0, a.h - 1) * a.w + kep(ax + i, 0, a.w - 1)]; ++n;
      }
      return t / n;
    }
    const int ix = int(std::floor(fx)), iy = int(std::floor(fy));
    const int u = int((fx - ix) * 256), v = int((fy - iy) * 256);
    const int xa = kep(ix, 0, a.w - 1), xb = kep(ix + 1, 0, a.w - 1), ya = kep(iy, 0, a.h - 1), yb = kep(iy + 1, 0, a.h - 1);
    const uint8_t *r0 = a.d.p + ya * a.w, *r1 = a.d.p + yb * a.w;
    return ((r0[xa] * (256 - u) + r0[xb] * u) * (256 - v) + (r1[xa] * (256 - u) + r1[xb] * u) * v) >> 16;
  };
  const bool nguyen = std::fabs(sx - 1) < 1e-4f && std::fabs(sy - 1) < 1e-4f;
  const int gx = int(std::lround(x0 * a.w)) - o.x, gy = int(std::lround(y0 * a.h)) - o.y;
  duyetTron(o, bo, 15,
            [&](int p, int q, int y) {
              uint8_t* h = kPx.p + y * RONG;
              if (nguyen && y + gy >= 0 && y + gy < a.h && p + gx >= 0 && q + gx <= a.w) { std::memcpy(h + p, a.d.p + (y + gy) * a.w + p + gx, q - p); return; }
              for (int x = p; x < q; ++x) h[x] = uint8_t(mau(x, y));
            },
            [&](int x, int y, float c) { if (c > 0) diem(x, y, int(c * 255), mau(x, y)); });
}
void ganAnh(const Anh& a, const O& o, bool phu, int bo, float giuaY) {
  if (!a) return;
  const float ta = float(a.w) / a.h, to_ = float(o.w) / o.h;
  if (phu) {
    if (ta > to_) { const float f = to_ / ta; ganPhan(a, o, .5f - f / 2, 0, .5f + f / 2, 1, bo); }
    else { const float f = ta / to_, y0 = (1 - f) * giuaY; ganPhan(a, o, 0, y0, 1, y0 + f, bo); }
  } else {
    O t = o;
    if (ta > to_) { t.h = std::max(1, int(o.w / ta + .5f)); t.y += (o.h - t.h) / 2; }
    else { t.w = std::max(1, int(o.h * ta + .5f)); t.x += (o.w - t.w) / 2; }
    ganPhan(a, t, 0, 0, 1, 1, bo);
  }
}
void biaNghieng(const Anh& a, int xT, int xP, int caoT, int caoP, int gy) {
  if (!a || xP <= xT) return;
  const float zT = 1.f / caoT, zP = 1.f / caoP;
  for (int x = std::max(xT, cat.x); x < std::min(xP, cat.p()); ++x) {
    const float t = (x + .5f - xT) / (xP - xT), h = caoT + (caoP - caoT) * t;
    // phối cảnh: 1/z tuyến tính trên màn, chiều cao tỉ lệ với 1/z
    const float u = t * (1 / zP) / ((1 - t) * (1 / zT) + t * (1 / zP));
    const int y0 = int(gy - h / 2), y1 = int(gy + h / 2);
    for (int y = std::max(y0, cat.y); y < std::min(y1, cat.d()); ++y) {
      const float v = (y + .5f - (gy - h / 2)) / h;
      uint8_t m;
      const int vien = 3;
      if (y - y0 < vien || y1 - y <= vien || x - xT < vien || xP - x <= vien) m = 0;
      else {
        const int sx = kep(int(u * a.w), 0, a.w - 2), sy = kep(int(v * a.h), 0, a.h - 2);
        const uint8_t* q = a.d.p + sy * a.w + sx;
        m = uint8_t((q[0] + q[1] + q[a.w] + q[a.w + 1]) / 4);
      }
      kPx.p[y * RONG + x] = m;
    }
  }
}
void boBongDuoi(int x, int y, int w, int h, int cao) {
  (void)h;
  for (int j = 0; j < cao; ++j) {
    const int nguon = y - 1 - j, dich = y + 6 + j;
    if (nguon < 0 || dich >= cat.d()) break;
    const int f = 90 - 90 * j / cao;  // phần giữ lại, trên 256
    for (int i = std::max(x, cat.x); i < std::min(x + w, cat.p()); ++i)
      kPx.p[dich * RONG + i] = uint8_t(255 - ((255 - kPx.p[nguon * RONG + i]) * f >> 8));
  }
}

// ---------------------------------------------------------------- chữ
void ghiChuMan(int x, int y, int w, int h, const std::string& s) {
#ifdef SIMULATOR
  if (kin) return;
  if (!huong) { simulatorScreenText(x, y, s.c_str(), w, h, RONG); return; }
  const O o = raDoc({x, y, w, h}); simulatorScreenText(o.x, o.y, s.c_str(), o.w, o.h, MAN_W);   // kịch bản chạm theo toạ độ cầm dọc
#else
  (void)x; (void)y; (void)w; (void)h; (void)s;
#endif
}
int32_t chuTho(int32_t X, int yg, const char* s, int n, const KieuNet& k, int mau, int32_t them) {
  const char *p = s, *het = s + n;
  while (p < het) {
    const uint32_t c = maTiep(p, het);
    if (c < 32) continue;
    const Net g = *layNet(k, c);
    if (g.px) {
      const int gx = ((X + 32) >> 6) + g.x, gy = yg + g.y;
      const int x0 = std::max(gx, cat.x), x1 = std::min(gx + g.w, cat.p());
      for (int y = std::max(gy, cat.y), e = std::min(gy + g.h, cat.d()); y < e; ++y) {
        const uint8_t* q = g.px + (y - gy) * g.w - gx;
        uint8_t* h = kPx.p + y * RONG;
        for (int x = x0; x < x1; ++x) {
          const int a = q[x];
          if (!a) continue;
          if (a == 255) h[x] = uint8_t(mau); else diem(x, y, a, mau);
        }
      }
    }
    X += g.tien + (c == ' ' ? them : 0);
  }
  return X;
}
int chu(int x, int y, const std::string& s0, const KieuNet& k, int mau, Canh c, int rong, int dong) {
  if (s0.empty()) return 0;
  const std::string s = rong > 0 ? catVua(s0, k, rong) : s0;
  int len, xuong;
  thuocDong(k.f, k.co, len, xuong);
  if (!dong) dong = len + xuong;
  const int w = doRong(s, k);
  if (c == GIUA) x += (rong > 0 ? rong - w : -w) / 2;
  else if (c == PHAI) x += rong > 0 ? rong - w : -w;
  chuTho(x * 64, y + (dong - len - xuong) / 2 + len, s.data(), int(s.size()), k, mau);
  ghiChuMan(x, y, w, dong, s0 == s ? s : s0);
  return w;
}
int chuNhieu(int x, int y, const std::string& s, const KieuNet& k, int rong, int dong, int toiDa, Canh c, int mau) {
  std::vector<std::string> d;
  nganDong(s, k, rong, toiDa, d);
  for (const auto& t : d) { chu(x, y, t, k, mau, c, rong, dong); y += dong; }
  return y;
}

// ---------------------------------------------------------------- nền và kính
bool coNen() { return bool(nenAnh); }
// Đưa ảnh cỡ bất kỳ về đúng khổ màn: phóng cho phủ kín rồi cắt đều hai bên.
static bool phuKin(Anh& a) {
  if (!a) return false;
  if (a.w == MAN_W && a.h == MAN_H) return true;
  Anh b; if (!b.cap(MAN_W, MAN_H)) return false;
  const bool vua = a.w >= MAN_W && a.h >= MAN_H && (a.w == MAN_W || a.h == MAN_H);  // chỉ cần cắt, không làm nhoè
  const float s = vua ? 1.f : std::max(float(MAN_W) / a.w, float(MAN_H) / a.h);
  const auto cho = [s](int i, int dich, int goc) { return kep(int((((i + .5f) / s - .5f) + (goc - dich / s) / 2) * 256), 0, (goc - 1) * 256); };
  if (vua) { for (int y = 0; y < MAN_H; ++y) std::memcpy(b.d.p + y * MAN_W, a.d.p + (y + (a.h - MAN_H) / 2) * a.w + (a.w - MAN_W) / 2, MAN_W); a = std::move(b); return true; }
  std::vector<int> cx(MAN_W); for (int x = 0; x < MAN_W; ++x) cx[x] = cho(x, MAN_W, a.w);
  for (int y = 0; y < MAN_H; ++y) {
    const int fy = cho(y, MAN_H, a.h), v = fy & 255; const uint8_t *q = a.d.p + (fy >> 8) * a.w, *q1 = (fy >> 8) + 1 < a.h ? q + a.w : q;
    uint8_t* r = b.d.p + y * MAN_W;
    for (int x = 0; x < MAN_W; ++x) { const int i = cx[x] >> 8, k = i + 1 < a.w ? i + 1 : i, u = cx[x] & 255; r[x] = uint8_t(((q[i] * (256 - u) + q[k] * u) * (256 - v) + (q1[i] * (256 - u) + q1[k] * u) * v + 32768) >> 16); }
  }
  a = std::move(b); return true;
}
static bool nenToi = false;
int mauNen() { return nenAnh && nenToi ? TRANG : DEN; }
bool datNen(Anh&& a, bool cua) {
  if (!phuKin(a)) return false;
  nenAnh = std::move(a);
  // thu 1/8 rồi làm mờ hai lượt: đủ mờ như kính 20 điểm mà chỉ tốn 13 KB
  std::vector<int> t(MW * MH), b(MW * MH);
  for (int j = 0; j < MH; ++j) for (int i = 0; i < MW; ++i) {
    int s = 0, n = 0;
    for (int y = j * MO; y < std::min(MAN_H, j * MO + MO); y += 2) for (int x = i * MO; x < std::min(MAN_W, i * MO + MO); x += 2) { s += nenAnh.d.p[y * MAN_W + x]; ++n; }
    t[j * MW + i] = n ? s / n : (i ? t[j * MW + i - 1] : 255);
  }
  for (int lan = 0; lan < 2; ++lan) {
    for (int j = 0; j < MH; ++j) for (int i = 0; i < MW; ++i) { int s = 0; for (int q = -2; q <= 2; ++q) s += t[j * MW + kep(i + q, 0, MW - 1)]; b[j * MW + i] = s / 5; }
    for (int j = 0; j < MH; ++j) for (int i = 0; i < MW; ++i) { int s = 0; for (int q = -2; q <= 2; ++q) s += b[kep(j + q, 0, MH - 1) * MW + i]; t[j * MW + i] = s / 5; }
  }
  // phóng lên đủ cỡ, số nguyên phần 16
  for (int y = 0; y < MAN_H; ++y) {
    const int fy = std::max(0, 2 * y + 1 - MO), iy = std::min(fy / (2 * MO), MH - 2), v = std::min(fy - iy * 2 * MO, 2 * MO);
    const int *q = t.data() + iy * MW, *q1 = q + MW;
    uint8_t* h = kMo.p + y * MAN_W;
    for (int x = 0; x < MAN_W; ++x) {
      const int fx = std::max(0, 2 * x + 1 - MO), ix = fx / (2 * MO), u = fx - ix * 2 * MO;
      h[x] = uint8_t(((q[ix] * (16 - u) + q[ix + 1] * u) * (16 - v) + (q1[ix] * (16 - u) + q1[ix + 1] * u) * v + 128) >> 8);
    }
  }
  nenToi = false;
  if (!cua) return true;
  // Giờ và thanh trạng thái nằm thẳng trên ảnh: ảnh tối thì chữ trắng. Chỗ nào ngược với phần chung thì kéo về cho đủ tương phản, nhạt dần tới hàng ô.
  constexpr int HET = 350, TAN = 420;
  uint32_t tong = 0; int dem = 0;
  for (int y = 0; y < HET; y += 8) for (int x = 0; x < MAN_W; x += 8) { tong += kMo.p[y * MAN_W + x]; ++dem; }
  nenToi = tong < uint32_t(dem) * 128;
  for (int y = 0; y < TAN; ++y) {
    const int phan = y < HET ? 256 : 256 * (TAN - y) / (TAN - HET);
    const uint8_t* m = kMo.p + y * MAN_W; uint8_t* r = nenAnh.d.p + y * MAN_W;
    for (int x = 0; x < MAN_W; ++x) {
      const int xa = nenToi ? m[x] : 255 - m[x];   // cách màu nền mong muốn bao xa
      if (xa <= 90) continue;
      const int p = nenToi ? r[x] : 255 - r[x], q = p - (p - p * 90 / xa) * phan / 256;
      r[x] = uint8_t(nenToi ? q : 255 - q);
    }
  }
  return true;
}
void veNen(int nhat) {
  if (!nenAnh || (huong & 1)) { to({0, 0, RONG, CAO}, TRANG); return; }  // hình nền chỉ có khổ dọc
  std::memcpy(kPx.p, nenAnh.d.p, RONG * CAO);
  if (nhat) moNhat({0, 0, RONG, CAO}, nhat);
}
void kinh(const O& o, int r, bool giay) {
  if (giay || !nenAnh || (huong & 1)) { tron(o, r, TRANG); tron({o.x - 3, o.y - 3, o.w + 6, o.h + 6}, r + 3, KHONG, 3, DEN); return; }
  // kính: nền mờ phủ trắng .86 → .62 (giữa) → .72, viền trong trắng, viền ngoài đậm
  tron({o.x - 2, o.y - 2, o.w + 4, o.h + 4}, r + 2, KHONG, 2, 0x3a);
  int hang = -1, con = 0;
  const auto phu = [&](int y) {  // phần nền còn thấy, trên 65536
    if (y == hang) return;
    const float t = float(y - o.y) / o.h; hang = y;
    con = int((t < .55f ? .14f + .24f * t / .55f : .38f - .10f * (t - .55f) / .45f) * 65536);
  };
  const auto mau = [&](int x, int y) { return 255 - int((uint32_t(255 - kMo.p[y * RONG + x]) * uint32_t(con) + 32768) >> 16); };
  duyetTron(o, r, 15, [&](int p, int q, int y) {
              phu(y);
              uint8_t *h = kPx.p + y * RONG; const uint8_t* m = kMo.p + y * RONG; const uint32_t c = uint32_t(con);
              for (int x = p; x < q; ++x) h[x] = uint8_t(255 - (((255 - m[x]) * c + 32768) >> 16));
            },
            [&](int x, int y, float c) { if (c > 0) { phu(y); diem(x, y, int(c * 255), mau(x, y)); } });
  tron(o, r, KHONG, 2, TRANG);
}

// ---------------------------------------------------------------- ra màn
void choMan() { display.waitRefreshComplete(); }
#ifdef SIMULATOR
void sanNguonMan() {}
uint32_t msLuotQuet() { return 0; }
#else
extern "C" void freeink_panel_prepower();
extern "C" volatile uint32_t freeink_panel_last_ms;
extern "C" volatile uint8_t freeink_panel_speed;
void sanNguonMan() { freeink_panel_prepower(); }
uint32_t msLuotQuet() { return freeink_panel_last_ms; }
#endif
uint32_t soLanDay() { return lanDay; }
// Một lượt quét dài nhất 1,2 giây và chạy ngầm. Hạ xung chip giữa lượt thì tấm nền thiếu dữ liệu, hình hỏng nửa chừng.
bool dangQuet() { return millis() - lucDay < 2000; }

static void rai(uint8_t* p, int w, int h, int buoc) {
  std::vector<int16_t> e(size_t(w + 2) * 2, 0);
  for (int y = 0; y < h; ++y, p += buoc) {
    int16_t *a = e.data() + (y & 1) * (w + 2), *b = e.data() + (~y & 1) * (w + 2);
    std::memset(b, 0, size_t(w + 2) * 2);
    int t = 0;
    for (int x = 0; x < w; ++x) {
      const int g = p[x];
      if (g == 0 || g == 255) { t = 0; continue; }
      const int v = g + ((a[x + 1] + t) >> 4), m = kep((v + 8) / 17, 0, 15), s = v - m * 17;
      p[x] = uint8_t(m * 17);
      t = s * 7; b[x] = int16_t(b[x] + s * 3); b[x + 1] = int16_t(b[x + 1] + s * 5); b[x + 2] = int16_t(b[x + 2] + s);
    }
  }
}
void raiHat(const O& q) { const int x = kep(q.x, 0, RONG), y = kep(q.y, 0, CAO); rai(kPx.p + y * RONG + x, kep(q.p(), 0, RONG) - x, kep(q.d(), 0, CAO) - y, RONG); }
void raiHat(Anh& a) { if (a) rai(a.d.p, a.w, a.h, a.w); }

static const uint8_t B8[64] = {0, 32, 8, 40, 2, 34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26, 12, 44, 4, 36, 14, 46, 6, 38, 60, 28, 52, 20, 62, 30, 54, 22,
                               3, 35, 11, 43, 1, 33, 9, 41, 51, 19, 59, 27, 49, 17, 57, 25, 15, 47, 7, 39, 13, 45, 5, 37, 63, 31, 55, 23, 61, 29, 53, 21};
static unsigned long lucHoan = 0;         // lúc cần đẩy lượt hoàn thiện, 0 là không cần

// Khung phim: rải hai màu rồi ghi thẳng ra bộ nhớ tấm nền, không qua khung vẽ. Mỗi lượt lấy 8 hàng ảnh thành một byte cho từng hàng của tấm nền.
void dayPhim(const Anh& a) {
  uint8_t ng[8][8]; for (int i = 0; i < 64; ++i) ng[i >> 3][i & 7] = uint8_t(B8[i] * 4 + 2);
  // dựng ở chỗ riêng trong lúc khung trước còn đang quét, quét xong chỉ còn việc chép sang
  constexpr int BUOC = MAN_H / 8; static Khoi tam; if (!tam.p && !tam.cap(size_t(MAN_W) * BUOC)) return;
  uint8_t* fb = tam.p; powerManager.setPowerSaving(false);
  if (huong) {
    // Xoay: đi theo từng điểm của tấm nền, tra bảng để biết lấy điểm nào của ảnh. Khổ ngang thì phóng phim vừa kín màn.
    int w = a.w, h = a.h; if (huong & 1) { w = RONG; h = a.h * RONG / a.w; if (h > CAO) { h = CAO; w = a.w * CAO / a.h; } }
    const int dx = (RONG - w) / 2, dy = (CAO - h) / 2; static int16_t tx[MAN_H], ty[MAN_H];
    for (int x = 0; x < RONG; ++x) { const int u = x - dx; tx[x] = int16_t(u >= 0 && u < w ? u * a.w / w : -1); }
    for (int y = 0; y < CAO; ++y) { const int u = y - dy; ty[y] = int16_t(u >= 0 && u < h ? u * a.h / h : -1); }
    for (int r = 0; r < MAN_W; ++r) for (int c = 0; c < MAN_H; c += 8) {
      uint8_t v = 0;
      if (huong & 1) {  // một hàng tấm nền là một hàng của khung ngang
        const int j = ty[huong == 1 ? r : MAN_W - 1 - r]; const uint8_t* p = j < 0 ? nullptr : a.d.p + j * a.w;
        if (p) for (int k = 0; k < 8; ++k) { const int i = tx[huong == 1 ? c + k : MAN_H - 1 - c - k]; v = uint8_t(v << 1 | (i >= 0 && p[i] > ng[k][r & 7])); }
        fb[r * BUOC + c / 8] = v; continue;
      }
      for (int k = 0; k < 8; ++k) { int x, y; tuDoc(MAN_W - 1 - r, c + k, x, y); const int i = tx[x], j = ty[y]; v = uint8_t(v << 1 | (i >= 0 && j >= 0 && a.d.p[j * a.w + i] > ng[k][r & 7])); }
      fb[r * BUOC + c / 8] = v;
    }
  } else {
  const int x0 = (MAN_W - a.w) / 2, y0 = (MAN_H - a.h) / 2, x1 = std::min(MAN_W, x0 + a.w);
  for (int y = 0; y < MAN_H; y += 8) {
    const uint8_t* p[8]; for (int k = 0; k < 8; ++k) { const int h = y + k - y0; p[k] = h >= 0 && h < a.h ? a.d.p + h * a.w - x0 : nullptr; }
    uint8_t* q = fb + (MAN_W - 1) * BUOC + y / 8;
    for (int x = 0; x < MAN_W; ++x, q -= BUOC) {
      uint8_t v = 0;
      if (x >= x0 && x < x1) for (int k = 0; k < 8; ++k) v = uint8_t(v << 1 | (p[k] && p[k][x] > ng[k][x & 7]));
      *q = v;
    }
  }
  }
  choMan(); std::memcpy(display.getFrameBuffer(), tam.p, size_t(MAN_W) * BUOC);
  ++lanDay; lucDay = millis(); lucHoan = 0;
#ifdef SIMULATOR
  sim_screen_text::flush();
#endif
  display.displayBufferAsync(HalDisplay::FAST_REFRESH);
}
// ---------------------------------------------------------------- đẩy ra tấm nền
// Tấm nền nằm ngang 1216 x 684. Cầm dọc: cột c của tấm nền là hàng c của khung, hàng r là cột RONG-1-r. Hướng khác thì chỉ đổi điểm gốc và hai bước đi.
namespace {
constexpr int HANG = MAN_H / 2, DAI = 16;   // byte một hàng tấm nền; số hàng làm một lượt cho vừa bộ nhớ đệm
uint8_t dai[DAI][HANG];                   // nằm ở RAM trong
uint8_t MN[256], MX[256]; uint16_t DX[256]; bool coBang = false;   // xám 8 bit sang mực 0..15: làm tròn, và phần nguyên + dư khi rải
float bong = 0;                           // mực cũ còn đọng, tính bằng số lần đổi cả màn từ lượt quét sạch gần nhất
void lapBang() {
  if (coBang) return;
  for (int q = 0; q < 256; ++q) { const int u = 255 - q; MN[q] = uint8_t((u + 8) / 17); MX[q] = uint8_t(u * 64 / 1088); DX[q] = uint16_t(u * 64 % 1088); }
  coBang = true;
}
// Đổi các hàng tấm nền r0..r1 (cột c0..c1 chẵn) từ khung sang 4 bit. Trả về số byte khác lần đẩy trước; haiMau: chỉ có đen và trắng.
uint32_t doiKhung(int r0, int r1, int c0, int c1, bool rai8, bool& haiMau, uint8_t* ra = nullptr) {
  lapBang();
  uint32_t khac = 0; uint8_t trung = 0;
  static const int GOC[4] = {MAN_W - 1, 0, (MAN_H - 1) * MAN_W, MAN_W * MAN_H - 1}, DC[4] = {MAN_W, 1, -MAN_W, -1}, DR[4] = {-1, MAN_H, 1, -MAN_H};
  const int dc = DC[huong], dr = DR[huong]; const uint8_t* const goc = kPx.p + GOC[huong];
  for (int r = r0; r < r1; r += DAI) {
    const int n = std::min(DAI, r1 - r);
    for (int c = c0; c < c1; c += 2) {
      const uint8_t *p = goc + c * dc + r * dr, *q = p + dc;
      for (int k = 0; k < n; ++k) {
        int a, b;
        if (rai8) {
          const uint8_t* t = B8 + ((r + k) & 7) * 8; const uint8_t u = p[k * dr], v = q[k * dr];
          a = MX[u] + (DX[u] + t[c & 7] * 17 + 8 >= 1088); b = MX[v] + (DX[v] + t[(c + 1) & 7] * 17 + 8 >= 1088);
        } else { a = MN[p[k * dr]]; b = MN[q[k * dr]]; }
        dai[k][c / 2] = uint8_t(a << 4 | b); trung |= uint8_t(((a + 1) | (b + 1)) & 14);
      }
    }
    for (int k = 0; k < n; ++k) {
      uint8_t *d = (ra ? ra : kRa.p) + (r + k) * HANG + c0 / 2; const uint8_t* m = dai[k] + c0 / 2;
      for (int i = 0; i < (c1 - c0) / 2; ++i) khac += d[i] != m[i];
      std::memcpy(d, m, (c1 - c0) / 2);
    }
  }
  haiMau = haiMau && !trung;
  return khac;
}
// Trang dựng sẵn đã đổi rồi: chỉ đổi hai mảng vừa vẽ thêm, phần còn lại đổi chỗ bộ đệm.
uint32_t layRa() {
  uint8_t* cu = kRa.p; const int i = sanRa; sanRa = -1;
  std::swap(kRa.p, raSan_[i].p);
  bool hai = false;
  for (const O& m : manh) { const O o = raDoc(m); doiKhung(kep(MAN_W - o.p(), 0, MAN_W), kep(MAN_W - o.x, 0, MAN_W), kep(o.y, 0, MAN_H) & ~1, kep(o.d() + 1, 0, MAN_H) & ~1, false, hai); }
  const auto *a = reinterpret_cast<const uint32_t*>(cu), *b = reinterpret_cast<const uint32_t*>(kRa.p); uint32_t khac = 0;
  for (int n = MAN_W * HANG / 4, k = 0; k < n; k += 4) khac += a[k] != b[k];   // ước lượng: xem một phần tư
#ifdef SIMULATOR
  { Khoi t(size_t(MAN_W) * HANG); if (t) { doiKhung(0, MAN_W, 0, MAN_H, false, hai, t.p); if (std::memcmp(t.p, kRa.p, t.n)) LOG_ERR("KG", "trang dung san lech"); } }
#endif
  return khac * 12;   // mỗi từ khác thường lệch khoảng ba byte
}
void henHoan(unsigned long sau) { lucHoan = millis() + sau; if (!lucHoan) lucHoan = 1; }
}  // namespace

bool doiSan(int i, int& hang, unsigned long han) {
  if (!vaoSan(i)) return false;
  bool hai = false;
  while (hang < MAN_W && long(millis() - han) < 0) { const int r = std::min(MAN_W, hang + DAI); doiKhung(hang, r, 0, MAN_H, false, hai, raSan_[i].p); hang = r; }
  raSan();
  return hang >= MAN_W;
}
bool manBan() {
#ifdef SIMULATOR
  return false;
#else
  return freeink_panel_pass_busy();
#endif
}
bool canHoan() { return lucHoan && long(millis() - lucHoan) >= 0; }
void huyHoan() { lucHoan = 0; }
float bongMan() { return bong; }
void quetSach() {
  lucHoan = 0; bong = 0;
  choMan(); powerManager.setPowerSaving(false);
  ++lanDay; lucDay = millis();
  LOG_INF("KG", "tu quet sach");
#ifdef SIMULATOR
  sim_screen_text::flush();
#endif
  display.displayGray16ImageAsync(kRa.p, false);
}
void hoanThien() {
  lucHoan = 0;
  powerManager.setPowerSaving(false);
  if (display.displayGray16ImageAsync(kRa.p, true)) lucDay = millis();
}
void dayO(const O& q, Day kieu) {
  const O o = raDoc(q);
  const int r0 = kep(MAN_W - o.p(), 0, MAN_W), r1 = kep(MAN_W - o.x, 0, MAN_W), c0 = kep(o.y, 0, MAN_H) & ~1, c1 = kep(o.d() + 1, 0, MAN_H) & ~1;
  if (r0 >= r1 || c0 >= c1) return;
  choMan(); sanRa = -1;
  powerManager.setPowerSaving(false);
  bool hai = false;
  doiKhung(r0, r1, c0, c1, kieu != NHANH, hai);
  lucDay = millis();
#ifdef SIMULATOR
  sim_screen_text::flush();
#endif
  display.displayGray16ImageAsync(kRa.p, true);
  henHoan(2500);
}
void dayRa(Day kieu) {
  powerManager.setPowerSaving(false);
  choMan();
  const unsigned long t0 = millis();
#ifndef SIMULATOR
  freeink_panel_speed = uint8_t(cd.tocDo);
#endif
  bool haiMau = kieu == NHANH;
  uint32_t khac;
  if (sanRa >= 0 && kieu == NHANH) { haiMau = false; khac = layRa(); }
  else { sanRa = -1; khac = doiKhung(0, MAN_W, 0, MAN_H, kieu != NHANH, haiMau); }
  // Đổi càng nhiều thì mực cũ đọng càng nhiều. Đủ số lần đã chọn thì lượt đổi lớn kế tiếp quét sạch luôn; gõ phím, chỉnh số thì không chớp màn.
  bong += std::min(1.f, khac * 4.f / (RONG * CAO / 2));
  if (kieu != SACH && cd.sachMoi && bong >= cd.sachMoi && khac > uint32_t(RONG * CAO / 2 / 8)) kieu = SACH;
  if (kieu == SACH) bong = 0;
  ++lanDay;
  lucDay = millis();
  LOG_DBG("KG", "day %d: doi %u byte, chuyen %lu ms", int(kieu), unsigned(khac), lucDay - t0);
#ifdef SIMULATOR
  sim_screen_text::flush();
#endif
  if (haiMau && kieu != SACH) {
    // Chỉ có đen và trắng (trang truyện lật nhanh): lối quét ngắn cho cả màn, khoảng 0,18 giây.
    uint8_t* fb = display.getFrameBuffer();
    const uint32_t n = uint32_t(RONG) * CAO / 8;
    for (uint32_t i = 0; i < n; ++i) {
      const uint8_t* q = kRa.p + i * 4;
      fb[i] = uint8_t((q[0] & 0x80 ? 0 : 0x80) | (q[0] & 8 ? 0 : 0x40) | (q[1] & 0x80 ? 0 : 0x20) | (q[1] & 8 ? 0 : 0x10) | (q[2] & 0x80 ? 0 : 8) | (q[2] & 8 ? 0 : 4) | (q[3] & 0x80 ? 0 : 2) | (q[3] & 8 ? 0 : 1));
    }
    lucHoan = 0;
    display.displayBufferAsync(HalDisplay::FAST_REFRESH);
    return;
  }
  display.displayGray16ImageAsync(kRa.p, kieu != SACH);
  // Lượt quét ngắn ép viền xám của chữ thành đen hoặc trắng. Ngơi tay thì đẩy thêm một lượt cho chữ mịn lại; tấm nền tự bỏ qua khi không có gì để làm.
  if (kieu == SACH) lucHoan = 0; else henHoan(cd.tocDo ? 700 : 1000);
}
void giuHoan(unsigned long ms) { if (lucHoan) henHoan(ms); }

bool chupMan(const char* duong) {
  HalFile f;
  if (!Storage.openFileForWrite("KG", duong, f)) return false;
  char d[32];
  const int n = snprintf(d, sizeof(d), "P5\n%d %d\n255\n", RONG, CAO);
  bool ok = f.write(reinterpret_cast<const uint8_t*>(d), n) == size_t(n);
  for (int y = 0; ok && y < CAO; y += 16) ok = f.write(kPx.p + y * RONG, RONG * 16) == RONG * 16u;
  f.close();
  return ok;
}

}  // namespace kg
