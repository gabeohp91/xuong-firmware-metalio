// Đọc đầu tệp JPEG thật chặt, và giải loại JPEG tuần tự mà JPEGDEC không nhận: bốn kênh (CMYK, YCCK), tỉ lệ màu lạ, kiểu mở rộng.
#include "kg_jpeg.h"

#include <cmath>
#include <cstring>

namespace kg {
namespace {
constexpr uint8_t ZZ[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
                            35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
struct Huf { int32_t max[18], tro[17], dau[17]; uint8_t dem[16], kh[256]; int tong; bool co; };
struct Kenh { uint8_t ma, h, v, q, dc, ac; int rong; int32_t truoc; uint8_t* p; };

struct May {
  Nguon& ng;
  uint32_t cho = 0;
  uint8_t dem[1024];
  uint32_t n = 0, i = 0, bit = 0;
  int so = 0;
  bool het = false, moc = false;
  Huf hf[2][4] = {};
  uint16_t qt[4][64] = {};
  Kenh k[4] = {};
  float t[64];

  explicit May(Nguon& g) : ng(g) {
    for (int x = 0; x < 8; ++x) for (int u = 0; u < 8; ++u) t[x * 8 + u] = float((u ? 0.5 : 0.35355339059) * std::cos((2 * x + 1) * u * 3.14159265358979 / 16));
  }
  int b1() {
    if (i >= n) { if (het) return -1; n = ng.doc(cho, dem, sizeof dem); cho += n; i = 0; if (!n) { het = true; return -1; } }
    return dem[i++];
  }
  int b2() { const int a = b1(), b = b1(); return a < 0 || b < 0 ? -1 : a << 8 | b; }
  int mot() {
    if (!so) {
      int c = moc ? 0 : b1();
      if (c < 0) { c = 0; moc = true; }
      if (c == 0xFF && !moc) { int d = b1(); while (d == 0xFF) d = b1(); if (d) { moc = true; c = 0; ma = d; } }
      bit = uint32_t(c); so = 8;
    }
    return bit >> --so & 1;
  }
  int ma = 0;  // mốc gặp giữa dữ liệu ảnh
  int w = 0, h = 0, kenh = 0, nk = 0, hm = 1, vm = 1, ri = 0, adobe = -1;  // nk: số kênh trong lượt quét đầu
  bool sof0 = false;

  // Đọc tới hết phần SOS đầu tiên. Sai chỗ nào cũng trả false.
  bool dauTep() {
    if (b2() != 0xFFD8) return false;
    for (;;) {
      int b = b1();
      if (b < 0) return false;
      if (b != 0xFF) continue;
      do b = b1(); while (b == 0xFF);
      if (b < 0 || b == 0xD9) return false;
      if (!b || b == 1 || (b >= 0xD0 && b <= 0xD8)) continue;
      int l = b2() - 2;
      if (l < 0) return false;
      if (b == 0xC4) {
        while (l >= 17) {
          const int x = b1();
          if (x < 0 || (x & 15) > 3 || x >> 4 > 1) return false;
          Huf& f = hf[x >> 4][x & 15];
          f.tong = 0;
          for (auto& d : f.dem) { d = uint8_t(b1()); f.tong += d; }
          l -= 17 + f.tong;
          if (f.tong > 256 || l < 0) return false;
          int32_t c = 0, tro = 0;
          for (int i = 1; i <= 16; ++i) {
            f.tro[i] = tro; f.dau[i] = c; c += f.dem[i - 1]; tro += f.dem[i - 1];
            if (c > 1 << i) return false;
            f.max[i] = f.dem[i - 1] ? c - 1 : -1; c <<= 1;
          }
          for (int i = 0; i < f.tong; ++i) f.kh[i] = uint8_t(b1());
          f.co = true;
        }
      } else if (b == 0xDB) {
        while (l >= 65) {
          const int x = b1();
          if (x < 0 || (x & 15) > 3 || x >> 4 > 1) return false;
          l -= x >> 4 ? 129 : 65;
          if (l < 0) return false;
          for (auto& q : qt[x & 15]) q = uint16_t(x >> 4 ? b2() : b1());
        }
      } else if (b == 0xC0 || b == 0xC1) {
        if (w || b1() != 8) return false;
        sof0 = b == 0xC0;
        h = b2(); w = b2(); kenh = b1();
        if (w <= 0 || h <= 0 || w > 12000 || int64_t(w) * h > 80000000 || (kenh != 1 && kenh != 3 && kenh != 4) || l != 6 + 3 * kenh) return false;
        for (int i = 0; i < kenh; ++i) {
          Kenh& c = k[i];
          c.ma = uint8_t(b1()); const int s = b1(); c.q = uint8_t(b1());
          c.h = uint8_t(s >> 4 & 15); c.v = uint8_t(s & 15);
          if (s < 0 || !c.h || !c.v || c.h > 4 || c.v > 4 || c.q > 3) return false;
          if (kenh == 1) c.h = c.v = 1;
          hm = std::max<int>(hm, c.h); vm = std::max<int>(vm, c.v);
        }
        l = 0;
      } else if (b == 0xDD) {
        if (l < 2) return false;
        ri = b2(); l -= 2;
      } else if (b == 0xEE && l >= 12) {
        uint8_t a[12];
        for (auto& x : a) x = uint8_t(b1());
        l -= 12;
        if (!std::memcmp(a, "Adobe", 5)) adobe = a[11];
      } else if (b == 0xDA) {
        nk = b1();
        // Các kênh đi chung một lượt, hoặc lượt đầu chỉ có kênh sáng (đủ cho ảnh xám).
        if (!w || l != 4 + 2 * nk || (nk != kenh && !(nk == 1 && kenh == 3))) return false;
        for (int i = 0; i < nk; ++i) {
          const int m = b1(), t = b1();
          if (m != k[i].ma || t < 0 || t >> 4 > 3 || (t & 15) > 3) return false;
          k[i].dc = uint8_t(t >> 4); k[i].ac = uint8_t(t & 15);
          if (!hf[0][k[i].dc].co || !hf[1][k[i].ac].co) return false;
        }
        if (nk == 1) { hm = vm = k[0].h = k[0].v = 1; }
        b1(); b1(); return b1() >= 0;
      } else if (b >= 0xC2 && b <= 0xCF && b != 0xC8 && b != 0xCC) return false;
      while (l-- > 0) if (b1() < 0) return false;
    }
  }
  int lay(int s) { int v = 0; while (s--) v = v << 1 | mot(); return v; }
  int kyHieu(const Huf& h) {
    int32_t c = 0;
    for (int l = 1; l <= 16; ++l) { c = c << 1 | mot(); if (h.max[l] >= 0 && c <= h.max[l]) return h.kh[(h.tro[l] + c - h.dau[l]) & 255]; }
    return -1;
  }
  static int moRong(int v, int s) { return s && v < 1 << (s - 1) ? v - (1 << s) + 1 : v; }
  bool khoi(Kenh& c, uint8_t* ra, int buoc) {
    float f[64] = {}, tg[64];
    const uint16_t* q = qt[c.q];
    int s = kyHieu(hf[0][c.dc]);
    if (s < 0 || s > 15) return false;
    c.truoc += moRong(lay(s), s);
    f[0] = float(c.truoc) * q[0];
    int cuoi = 0;
    for (int z = 1; z < 64;) {
      const int rs = kyHieu(hf[1][c.ac]);
      if (rs < 0) return false;
      const int r = rs >> 4; s = rs & 15;
      if (!s) { if (r < 15) break; z += 16; continue; }
      z += r;
      if (z > 63) return false;
      f[ZZ[z]] = float(moRong(lay(s), s)) * q[z]; cuoi = z++;
    }
    if (!cuoi) {
      const float v = f[0] / 8 + 128.5f; const uint8_t g = v <= 0 ? 0 : v >= 255 ? 255 : uint8_t(v);
      for (int y = 0; y < 8; ++y) std::memset(ra + y * buoc, g, 8);
      return true;
    }
    for (int v = 0; v < 8; ++v) for (int x = 0; x < 8; ++x) { float a = 0; for (int u = 0; u < 8; ++u) a += f[v * 8 + u] * t[x * 8 + u]; tg[v * 8 + x] = a; }
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) { float a = 128.5f; for (int v = 0; v < 8; ++v) a += tg[v * 8 + x] * t[y * 8 + v]; ra[y * buoc + x] = a <= 0 ? 0 : a >= 255 ? 255 : uint8_t(a); }
    return true;
  }
};
}  // namespace

bool dauJpeg(Nguon& ng, DauJpeg& r) {
  Khoi cho(sizeof(May));
  if (!cho) return false;
  May* m = new (cho.p) May(ng);
  const bool ok = m->dauTep();
  if (ok) {
    r.w = m->w; r.h = m->h; r.duLieu = m->cho - m->n + m->i;
    const int a = m->k[0].h << 4 | m->k[0].v;
    r.thuong = m->sof0 && m->nk == m->kenh && m->kenh != 4 && (a == 0x11 || a == 0x21 || a == 0x12 || a == 0x22);
    for (int i = 0; i < m->kenh; ++i) { const Kenh& c = m->k[i]; if ((i && (c.h != 1 || c.v != 1)) || c.dc > 1 || c.ac > 1) r.thuong = false; }
    for (const Huf& f : m->hf[0]) for (int i = 0; i < (f.co ? f.tong : 0); ++i) if (f.kh[i] > 11) r.thuong = false;
    if (r.thuong) {
      // Viết lại đầu tệp gọn, chỉ gồm thứ cần để giải: bỏ EXIF, hồ sơ màu và mọi phần lạ.
      std::string& d = r.dau;
      d.clear();
      const auto b1 = [&](int v) { d += char(v); };
      const auto b2 = [&](int v) { d += char(v >> 8); d += char(v); };
      b2(0xFFD8);
      for (int t = 0; t < 4; ++t) { bool dung = false; for (int i = 0; i < m->kenh; ++i) dung |= m->k[i].q == t; if (!dung) continue; b2(0xFFDB); b2(67); b1(t); for (uint16_t q : m->qt[t]) b1(std::min<int>(q, 255)); }
      b2(0xFFC0); b2(8 + 3 * m->kenh); b1(8); b2(m->h); b2(m->w); b1(m->kenh);
      for (int i = 0; i < m->kenh; ++i) { b1(i + 1); b1(m->k[i].h << 4 | m->k[i].v); b1(m->k[i].q); }
      for (int l = 0; l < 2; ++l) for (int t = 0; t < 2; ++t) { const Huf& f = m->hf[l][t]; if (!f.co) continue; b2(0xFFC4); b2(19 + f.tong); b1(l << 4 | t); for (uint8_t x : f.dem) b1(x); for (int i = 0; i < f.tong; ++i) b1(f.kh[i]); }
      if (m->ri) { b2(0xFFDD); b2(4); b2(m->ri); }
      b2(0xFFDA); b2(6 + 2 * m->kenh); b1(m->kenh);
      for (int i = 0; i < m->kenh; ++i) { b1(i + 1); b1(m->k[i].dc << 4 | m->k[i].ac); }
      b1(0); b1(63); b1(0);
    }
  }
  m->~May();
  return ok;
}

bool giaiJpeg4(Nguon& ng, int nguoc, void* c, void (*hang)(void*, int, const uint8_t*), bool (*dungLai)()) {
  Khoi cho(sizeof(May));
  if (!cho) return false;
  struct Huy { May* m; ~Huy() { m->~May(); } } giu{new (cho.p) May(ng)};
  May& m = *giu.m;
  if (!m.dauTep()) return false;
  const int w = m.w, h = m.h, hm = m.hm, vm = m.vm, ri = m.ri, adobe = m.adobe, nk = m.nk;
  const int mw = (w + 8 * hm - 1) / (8 * hm), mh = (h + 8 * vm - 1) / (8 * vm);
  size_t tong = 0;
  for (int i = 0; i < nk; ++i) { Kenh& k = m.k[i]; k.rong = mw * k.h * 8; tong += size_t(k.rong) * k.v * 8; }
  Khoi dai(tong + size_t(w));
  if (!dai) return false;
  uint8_t* p = dai.p;
  for (int i = 0; i < nk; ++i) { Kenh& k = m.k[i]; k.p = p; p += size_t(k.rong) * k.v * 8; }
  const bool dao = nguoc < 0 ? adobe >= 0 : nguoc > 0;  // dao: 255 là không có mực (kiểu Adobe)
  int dem = 0;
  bool hong = false;
  for (int y = 0; y < mh; ++y) {
    if (dungLai && dungLai()) return false;
    for (int x = 0; x < mw && !hong; ++x) {
      if (ri && dem == ri) {
        m.so = 0; dem = 0;
        if (!m.moc) { int b = m.b1(); while (b >= 0 && b != 0xFF) b = m.b1(); while (b == 0xFF) b = m.b1(); m.ma = b; }
        if (m.ma < 0xD0 || m.ma > 0xD7) { hong = true; break; }
        m.moc = false; m.ma = 0;
        for (auto& k : m.k) k.truoc = 0;
      }
      ++dem;
      for (int i = 0; i < nk; ++i) for (int v = 0; v < m.k[i].v && !hong; ++v) for (int u = 0; u < m.k[i].h; ++u) if (Kenh& k = m.k[i]; !m.khoi(k, k.p + size_t(v) * 8 * k.rong + (x * k.h + u) * 8, k.rong)) { hong = true; break; }
    }
    if (y < mh - 1 && (m.het || (m.moc && (m.ma < 0xD0 || m.ma > 0xD7)))) hong = true;  // hết dữ liệu giữa chừng thì thôi, không giải tiếp vùng trống
    if (hong && y <= mh / 4) return false;
    if (hong) return true;  // cụt đuôi: giữ phần đã giải
    for (int r = 0; r < 8 * vm && y * 8 * vm + r < h; ++r) {
      const uint8_t* s[4];
      for (int i = 0; i < nk; ++i) s[i] = m.k[i].p + size_t(r * m.k[i].v / vm) * m.k[i].rong;
      for (int x = 0; x < w; ++x) {
        const auto o = [&](int i) { return int(s[i][x * m.k[i].h / hm]); };
        if (nk < 4) { p[x] = uint8_t(nk == 3 && adobe == 0 ? (o(0) * 77 + o(1) * 150 + o(2) * 29) >> 8 : o(0)); continue; }
        int a = adobe == 2 ? 255 - o(0) : (o(0) * 77 + o(1) * 150 + o(2) * 29) >> 8, b = o(3);
        if (!dao) { a = 255 - a; b = 255 - b; }
        p[x] = uint8_t(a * b / 255);
      }
      hang(c, y * 8 * vm + r, p);
    }
  }
  return true;
}
}  // namespace kg
