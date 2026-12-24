// Giải JPEG, PNG, WebP thành ảnh xám, thu nhỏ ngay khi giải để không cần chứa cả ảnh gốc.
#include <JPEGDEC.h>
#include <ProgressiveJpeg.h>
#include <MinizConfig.h>
#include <src/webp/decode.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>

#include "kg_chung.h"
#include "kg_jpeg.h"

namespace kg {
namespace {
inline uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

// Nhận từng hàng ảnh gốc, cộng dồn theo diện tích về cỡ đích.
struct Thu {
  Anh& ra;
  int sw, sh, dw, dh;
  Khoi bx, tich;   // bx: mỗi điểm gốc -> ô đích và phần chia; tich: tổng của hai hàng đích
  int hang = -1;
  bool ok = false;
  Thu(Anh& r, int w, int h, int W, int H) : ra(r), sw(w), sh(h), dw(W), dh(H) {
    ok = ra.cap(dw, dh);
    if (ok) std::memset(ra.d.p, 255, ra.d.n);
    if (ok && (dw != sw || dh != sh)) {
      ok = bx.cap(sw * 6) && tich.cap((dw + 1) * 4 * 2);
      if (!ok) return;
      auto* q = reinterpret_cast<uint16_t*>(bx.p);
      for (int x = 0; x < sw; ++x) {  // điểm x phủ đoạn [x, x+1) * dw/sw
        const uint32_t a = uint64_t(x) * dw * 256 / sw, b = uint64_t(x + 1) * dw * 256 / sw;
        const uint32_t o = a >> 8, cat = (o + 1) << 8;
        q[x * 3] = uint16_t(o);
        q[x * 3 + 1] = uint16_t(b <= cat ? b - a : cat - a);  // phần ở ô o
        q[x * 3 + 2] = uint16_t(b <= cat ? 0 : b - cat);       // phần ở ô o+1
      }
      std::memset(tich.p, 0, tich.n);
    }
  }
  uint32_t* tong(int i) { return reinterpret_cast<uint32_t*>(tich.p) + i * (dw + 1); }
  void chot(int y, uint32_t* t) {
    if (y >= 0 && y < dh) {
      uint8_t* o = ra.d.p + y * dw;
      // tổng trọng số một ô là 256*256
      for (int x = 0; x < dw; ++x) { const uint32_t v = (t[x] + 32768) >> 16; o[x] = uint8_t(v > 255 ? 255 : v); }
    }
    std::memset(t, 0, (dw + 1) * 4);
  }
  void nhan(int y, const uint8_t* s) {
    if (y < 0 || y >= sh) return;
    if (!bx) { std::memcpy(ra.d.p + y * dw, s, dw); return; }
    const uint32_t a = uint64_t(y) * dh * 256 / sh, b = uint64_t(y + 1) * dh * 256 / sh;
    const int o = int(a >> 8);
    const uint32_t cat = uint32_t(o + 1) << 8, w0 = b <= cat ? b - a : cat - a, w1 = b <= cat ? 0 : b - cat;
    if (hang < 0) hang = o;
    while (hang < o) { chot(hang, tong(hang & 1)); ++hang; }
    uint32_t *t0 = tong(o & 1), *t1 = tong(~o & 1);
    const auto* q = reinterpret_cast<const uint16_t*>(bx.p);
    for (int x = 0; x < sw; ++x) {
      const uint32_t i = q[x * 3], v = s[x], h0 = v * q[x * 3 + 1], h1 = v * q[x * 3 + 2];
      t0[i] += h0 * w0; t0[i + 1] += h1 * w0;
      if (w1) { t1[i] += h0 * w1; t1[i + 1] += h1 * w1; }
    }
  }
  void xong() {
    if (bx && hang >= 0) { chot(hang, tong(hang & 1)); if (hang + 1 < dh) chot(hang + 1, tong(~hang & 1)); }
  }
};

void coDich(int w, int h, int W, int H, bool phu, int& dw, int& dh) {
  const float a = float(W) / w, b = float(H) / h;
  float s = phu ? std::max(a, b) : std::min(a, b);
  if (s >= 1) { dw = w; dh = h; return; }
  dw = std::max(1, int(w * s + .5f)); dh = std::max(1, int(h * s + .5f));
}

// ---------------------------------------------------------------- JPEG
struct Jp {
  Nguon* ng; Thu* thu; Khoi dai; int w, h, daiY, daiH; bool (*dungLai)(); bool bo;
};
Jp* jp = nullptr;  // JPEGDEC gọi mở tệp bằng con trỏ hàm không mang ngữ cảnh

int32_t jDoc(JPEGFILE* f, uint8_t* b, int32_t n) {
  if (f->iPos >= f->iSize) return 0;
  const int32_t r = int32_t(static_cast<Jp*>(f->fHandle)->ng->doc(f->iPos, b, n));
  f->iPos += r;
  return r;
}
int32_t jTim(JPEGFILE* f, int32_t c) { f->iPos = c < 0 ? 0 : std::min(c, f->iSize); return f->iPos; }
void* jMo(const char*, int32_t* n) { *n = int32_t(jp->ng->co()); return jp; }
void jDong(void*) {}
void xaDai(Jp& j) {
  for (int i = 0; i < j.daiH; ++i) j.thu->nhan(j.daiY + i, j.dai.p + i * j.w);
  j.daiH = 0;
}
int jVe(JPEGDRAW* d) {
  Jp& j = *static_cast<Jp*>(d->pUser);
  if (j.dungLai && j.dungLai()) { j.bo = true; return 0; }
  if (j.daiH && d->y != j.daiY) xaDai(j);
  j.daiY = d->y;
  const int h = std::min(d->iHeight, 16), w = std::min(d->iWidthUsed > 0 ? d->iWidthUsed : d->iWidth, j.w - d->x);
  if (w <= 0 || d->x < 0) return 1;
  for (int i = 0; i < h; ++i) std::memcpy(j.dai.p + i * j.w + d->x, reinterpret_cast<const uint8_t*>(d->pPixels) + i * d->iWidth, w);
  j.daiH = std::max(j.daiH, h);
  return 1;
}

bool jpegCo(Nguon& ng, int& w, int& h, int& sof, int* kenh = nullptr) {
  uint32_t i = 2;
  uint8_t b[10];
  for (int k = 0; k < 400 && ng.doc(i, b, 10) == 10; ++k) {
    if (b[0] != 0xFF) { ++i; continue; }
    if (b[1] == 0xFF) { ++i; continue; }
    if (b[1] >= 0xC0 && b[1] <= 0xCF && b[1] != 0xC4 && b[1] != 0xC8 && b[1] != 0xCC) {
      sof = b[1]; if (kenh) *kenh = b[9]; h = b[5] << 8 | b[6]; w = b[7] << 8 | b[8];
      return w > 0 && h > 0;
    }
    if (b[1] == 0xD8 || (b[1] >= 0xD0 && b[1] <= 0xD7) || b[1] == 1) { i += 2; continue; }
    if (b[1] == 0xD9 || b[1] == 0xDA) return false;
    i += 2 + (b[2] << 8 | b[3]);
  }
  return false;
}

bool giaiJpeg(Nguon& ng, int W, int H, Anh& ra, bool phu, bool (*dl)(), std::string& loi, int nguocMuc) {
  int w, h, sof = 0, kenh = 0;
  if (!jpegCo(ng, w, h, sof, &kenh)) { loi = "Ảnh hỏng"; return false; }
  int dw, dh;
  coDich(w, h, W, H, phu, dw, dh);
  if (kenh == 4 && sof == 0xC2) { loi = "Kiểu JPEG lạ"; return false; }
  DauJpeg dj;
  if (sof != 0xC2 && !dauJpeg(ng, dj)) { loi = "Ảnh hỏng"; return false; }
  const auto tuGiai = [&] {
    Thu t(ra, w, h, dw, dh);
    if (!t.ok) { ra = Anh(); loi = "Thiếu bộ nhớ"; return false; }
    if (!giaiJpeg4(ng, nguocMuc, &t, [](void* c, int y, const uint8_t* r) { static_cast<Thu*>(c)->nhan(y, r); }, dl)) { ra = Anh(); loi = dl && dl() ? "" : "Ảnh hỏng"; return false; }
    t.xong();
    return true;
  };
  if (sof != 0xC2 && !dj.thuong) return tuGiai();
  if (sof == 0xC2) {
    struct Pr { Nguon* ng; uint32_t cho; Thu* t; bool (*dl)(); } p{&ng, 0, nullptr, dl};
    const auto doc = [](void* c, uint8_t* d, uint32_t n) -> int32_t { auto* q = static_cast<Pr*>(c); const uint32_t r = q->ng->doc(q->cho, d, n); q->cho += r; return int32_t(r); };
    freeink::ProgressiveJpeg pj;
    // Ảnh lớn thì giải ở nửa hoặc một phần tư cỡ, đủ cho màn hình mà tốn ít bộ nhớ hơn nhiều.
    const auto s0 = pj.begin(doc, &p, 9u << 20);
    if (s0 != freeink::ProgressiveJpeg::Status::Ok) { loi = s0 == freeink::ProgressiveJpeg::Status::OutOfMemory ? "Ảnh quá lớn" : "Ảnh hỏng"; return false; }
    w = pj.width(); h = pj.height();
    coDich(w, h, W, H, phu, dw, dh);
    Thu t(ra, w, h, dw, dh);
    if (!t.ok) { ra = Anh(); loi = "Thiếu bộ nhớ"; return false; }
    p.t = &t;
    p.cho = 0;
    const auto s = pj.decode(doc, &p, [](void* u, uint16_t y, const uint8_t* r, uint16_t) { auto* q = static_cast<Pr*>(u); q->t->nhan(y, r); return !(q->dl && q->dl()); }, &p);
    if (s != freeink::ProgressiveJpeg::Status::Ok) { ra = Anh(); loi = s == freeink::ProgressiveJpeg::Status::OutOfMemory ? "Thiếu bộ nhớ" : "Ảnh hỏng"; return false; }
    t.xong();
    return true;
  }
  // JPEGDEC chỉ nhận đầu tệp đã viết lại, vì nó đọc lố bộ nhớ khi gặp đầu tệp hỏng.
  struct Ghep : Nguon {
    const std::string& a; Nguon& b; uint32_t cho;
    Ghep(const std::string& x, Nguon& y, uint32_t c) : a(x), b(y), cho(c) {}
    uint32_t co() override { return uint32_t(a.size()) + b.co() - std::min(b.co(), cho); }
    uint32_t doc(uint32_t i, void* r, uint32_t n) override {
      uint32_t k = 0;
      if (i < a.size()) { k = std::min(n, uint32_t(a.size()) - i); std::memcpy(r, a.data() + i, k); }
      return k == n ? k : k + b.doc(cho + i + k - uint32_t(a.size()), static_cast<uint8_t*>(r) + k, n - k);
    }
  } ghep(dj.dau, ng, dj.duLieu);
  int chia = 1, co = 0;
  while (chia < 8 && w / (chia * 2) >= dw && h / (chia * 2) >= dh) chia *= 2;
  co = chia == 2 ? JPEG_SCALE_HALF : chia == 4 ? JPEG_SCALE_QUARTER : chia == 8 ? JPEG_SCALE_EIGHTH : 0;
  const int sw = (w + chia - 1) / chia, sh = (h + chia - 1) / chia;
  Thu t(ra, sw, sh, dw, dh);
  Jp j{&ghep, &t, Khoi(size_t(sw + 32) * 16), sw, sh, 0, 0, dl, false};
  void* cho = capLon(sizeof(JPEGDEC));
  if (!t.ok || !j.dai || !cho) { traLon(cho); ra = Anh(); loi = "Thiếu bộ nhớ"; return false; }
  std::memset(j.dai.p, 255, j.dai.n);
  auto* d = new (cho) JPEGDEC();
  jp = &j;
  bool ok = false, mo = false;
  if (d->open("a", jMo, jDong, jDoc, jTim, jVe)) {
    mo = true;
    d->setUserPointer(&j);
    d->setPixelType(EIGHT_BIT_GRAYSCALE);
    ok = d->decode(0, 0, co) == 1 && !j.bo;
    if (j.daiH) xaDai(j);
    // ảnh cụt đuôi vẫn cho xem phần đã giải
    if (!ok && !j.bo && j.daiY > j.h / 4) ok = true;
    d->close();
  }
  d->~JPEGDEC();
  traLon(cho);
  jp = nullptr;
  if (!mo) { ra = Anh(); return tuGiai(); }
  if (!ok) { ra = Anh(); loi = j.bo ? "" : "Ảnh hỏng"; return false; }
  t.xong();
  return true;
}

// ---------------------------------------------------------------- PNG
struct Png {
  Nguon& ng; Thu& t; int w, h, sau, kieu, xen; bool (*dl)(); uint8_t bang[256][4] = {}; int soBang = 0; int trong = -1;
  int bpp() const { const int k = kieu == 2 ? 3 : kieu == 4 ? 2 : kieu == 6 ? 4 : 1; return k * sau; }
  void hangXam(const uint8_t* s, uint8_t* o, int n) const {
    const auto xam = [](int r, int g, int b) { return (r * 77 + g * 150 + b * 29) >> 8; };
    const int b = sau == 16 ? 2 : 1;
    for (int x = 0; x < n; ++x) {
      int v, a = 255;
      if (sau < 8) {
        const int m = (1 << sau) - 1, c = s[x * sau >> 3] >> (8 - sau - (x * sau & 7)) & m;
        if (kieu == 3) { v = xam(bang[c][0], bang[c][1], bang[c][2]); a = bang[c][3]; } else { v = c * 255 / m; if (c == trong) a = 0; }
      } else if (kieu == 3) { v = xam(bang[s[x]][0], bang[s[x]][1], bang[s[x]][2]); a = bang[s[x]][3]; }
      else if (kieu == 0) { v = s[x * b]; if (sau == 8 && v == trong) a = 0; }
      else if (kieu == 4) { v = s[x * 2 * b]; a = s[(x * 2 + 1) * b]; }
      else { const int k = kieu == 6 ? 4 : 3; const uint8_t* q = s + x * k * b; v = xam(q[0], q[b], q[2 * b]); if (kieu == 6) a = q[3 * b]; }
      o[x] = uint8_t(a == 255 ? v : (v * a + 255 * (255 - a)) / 255);
    }
  }
};

bool giaiPng(Nguon& ng, int W, int H, Anh& ra, bool phu, bool (*dl)(), std::string& loi) {
  uint8_t h[33];
  loi = "Ảnh hỏng";
  if (ng.doc(0, h, 33) != 33 || std::memcmp(h + 12, "IHDR", 4)) return false;
  const int w = int(be32(h + 16)), c = int(be32(h + 20));
  if (w <= 0 || c <= 0 || w > 12000 || c > 30000) return false;
  const int sau = h[24], kieu = h[25];
  if (!(sau == 1 || sau == 2 || sau == 4 || sau == 8 || sau == 16) || kieu == 1 || kieu == 5 || kieu > 6 || h[26] || h[27] || h[28] > 1) return false;
  int dw, dh;
  coDich(w, c, W, H, phu, dw, dh);
  // PNG xen kẽ phải dựng cả ảnh rồi mới thu
  const bool xen = h[28] == 1;
  Anh day;
  if (xen && (int64_t(w) * c > 6000000 || !day.cap(w, c))) { loi = "Ảnh PNG xen kẽ quá lớn"; return false; }
  Thu t(ra, w, c, dw, dh);
  if (!t.ok) { loi = "Thiếu bộ nhớ"; return false; }
  auto pp = std::unique_ptr<Png>(new (std::nothrow) Png{ng, t, w, c, sau, kieu, xen, dl});
  if (!pp) return false;
  Png& p = *pp;
  for (auto& q : p.bang) q[3] = 255;
  const int bpp = std::max(1, p.bpp() / 8);
  const uint32_t rong = (uint32_t(w) * p.bpp() + 7) / 8;
  Khoi hang(rong + 1), truoc(rong + 1), xam(w), tu(32768), vao(8192);
  auto* z = static_cast<tinfl_decompressor*>(capLon(sizeof(tinfl_decompressor)));
  if (!hang || !truoc || !xam || !tu || !vao || !z) { traLon(z); ra = Anh(); loi = "Thiếu bộ nhớ"; return false; }
  tinfl_init(z);
  std::memset(truoc.p, 0, truoc.n);
  static const uint8_t X0[] = {0, 4, 0, 2, 0, 1, 0}, Y0[] = {0, 0, 4, 0, 2, 0, 1}, DX[] = {8, 8, 4, 4, 2, 2, 1}, DY[] = {8, 8, 8, 4, 4, 2, 2};
  int luot = 0, y = 0;
  uint32_t co = 0, dungTu = 0;
  int lw = w, lh = c;
  const auto coLuot = [&] { lw = (w - X0[luot] + DX[luot] - 1) / DX[luot]; lh = (c - Y0[luot] + DY[luot] - 1) / DY[luot]; };
  if (xen) coLuot();
  bool xong = false, het = false, hong = false;
  const auto nhanByte = [&](const uint8_t* s, uint32_t n) {
    while (n && !xong) {
      const uint32_t can = (uint32_t(lw) * p.bpp() + 7) / 8 + 1, k = std::min(n, can - co);
      std::memcpy(hang.p + co, s, k);
      co += k; s += k; n -= k;
      if (co < can) return;
      co = 0;
      uint8_t* r = hang.p + 1; const uint8_t* u = truoc.p + 1;
      const int m = int(can) - 1;
      switch (hang.p[0]) {
        case 0: break;
        case 1: for (int i = bpp; i < m; ++i) r[i] += r[i - bpp]; break;
        case 2: for (int i = 0; i < m; ++i) r[i] += u[i]; break;
        case 3: for (int i = 0; i < m; ++i) r[i] += uint8_t(((i >= bpp ? r[i - bpp] : 0) + u[i]) >> 1); break;
        case 4: for (int i = 0; i < m; ++i) {
          const int A = i >= bpp ? r[i - bpp] : 0, B = u[i], C = i >= bpp ? u[i - bpp] : 0, P = A + B - C;
          const int a = std::abs(P - A), b = std::abs(P - B), d = std::abs(P - C);
          r[i] += uint8_t(a <= b && a <= d ? A : b <= d ? B : C);
        } break;
        default: hong = xong = true; return;
      }
      p.hangXam(r, xam.p, lw);
      if (!xen) t.nhan(y, xam.p);
      else for (int i = 0; i < lw; ++i) day.d.p[(Y0[luot] + y * DY[luot]) * w + X0[luot] + i * DX[luot]] = xam.p[i];
      std::swap(hang.p, truoc.p);
      if ((y & 31) == 0 && dl && dl()) { hong = xong = true; loi.clear(); return; }
      if (++y == lh) {
        if (!xen) { xong = true; return; }
        do { if (++luot == 7) { xong = true; return; } coLuot(); } while (lw <= 0 || lh <= 0);
        y = 0; std::memset(truoc.p, 0, truoc.n);
      }
    }
  };
  bool coDuLieu = false;
  for (uint32_t i = 33; !xong && !het;) {
    uint8_t d[8];
    if (ng.doc(i, d, 8) != 8) break;
    const uint32_t n = be32(d);
    i += 8;
    if (n > ng.co()) break;
    if (!std::memcmp(d + 4, "PLTE", 4)) {
      p.soBang = std::min<uint32_t>(n / 3, 256);
      for (int k = 0; k < p.soBang; ++k) ng.doc(i + k * 3, p.bang[k], 3);
    } else if (!std::memcmp(d + 4, "tRNS", 4)) {
      if (kieu == 3) for (uint32_t k = 0; k < std::min<uint32_t>(n, 256); ++k) ng.doc(i + k, &p.bang[k][3], 1);
      else if (kieu == 0 && n >= 2) { uint8_t q[2]; ng.doc(i, q, 2); p.trong = q[0] << 8 | q[1]; }
    } else if (!std::memcmp(d + 4, "IDAT", 4)) {
      coDuLieu = true;
      for (uint32_t k = 0; k < n && !xong && !het;) {
        const uint32_t r = ng.doc(i + k, vao.p, std::min<uint32_t>(vao.n, n - k));
        if (!r) { het = true; break; }
        k += r;
        for (uint32_t v = 0; v < r && !xong;) {
          size_t a = r - v, b = 32768 - dungTu;
          const tinfl_status s = tinfl_decompress(z, vao.p + v, &a, tu.p, tu.p + dungTu, &b, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_HAS_MORE_INPUT);
          v += a;
          nhanByte(tu.p + dungTu, b);
          dungTu = (dungTu + b) & 32767;
          if (s == TINFL_STATUS_DONE || s < 0) { het = true; break; }
        }
      }
    } else if (!std::memcmp(d + 4, "IEND", 4)) break;
    i += n + 4;
  }
  traLon(z);
  if (hong || !coDuLieu || (!xong && !xen && y < c / 4) || (!xong && xen && luot < 5)) { ra = Anh(); return false; }
  if (xen) for (int k = 0; k < c; ++k) t.nhan(k, day.d.p + k * w);
  t.xong();
  return true;
}
// ---------------------------------------------------------------- WebP
bool giaiWebp(Nguon& ng, int W, int H, Anh& ra, bool phu, bool (*dl)(), std::string& loi) {
  loi = "Ảnh hỏng";
  uint8_t dau[64] = {};
  WebPDecoderConfig c;
  if (!WebPInitDecoderConfig(&c) || WebPGetFeatures(dau, ng.doc(0, dau, 64), &c.input) != VP8_STATUS_OK) return false;
  if (c.input.has_animation) { loi = "Ảnh WebP động, máy chưa đọc được"; return false; }
  // Loại nén không mất dữ liệu phải giữ cả ảnh màu trong bộ nhớ.
  if (c.input.format == 2 && int64_t(c.input.width) * c.input.height > 2000000) { loi = "Ảnh WebP quá lớn"; return false; }
  int dw, dh;
  coDich(c.input.width, c.input.height, W, H, phu, dw, dh);
  c.options.use_scaling = dw != c.input.width || dh != c.input.height;
  c.options.scaled_width = dw; c.options.scaled_height = dh;
  c.output.colorspace = c.input.has_alpha ? MODE_YUVA : MODE_YUV;
  const uint32_t n = ng.co();
  constexpr uint32_t KHUC = 32768;
  Khoi b(KHUC);
  WebPIDecoder* d = b ? WebPIDecode(nullptr, 0, &c) : nullptr;
  if (!d) { WebPFreeDecBuffer(&c.output); loi = "Thiếu bộ nhớ"; return false; }
  VP8StatusCode s = VP8_STATUS_SUSPENDED;
  bool bo = false;
  for (uint32_t i = 0; i < n && s == VP8_STATUS_SUSPENDED && !bo;) {
    const uint32_t k = ng.doc(i, b.p, std::min(KHUC, n - i));
    if (!k) break;
    i += k;
    s = WebPIAppend(d, b.p, k);
    bo = dl && dl();
  }
  int cuoi = 0;
  const bool co = WebPIDecGetYUVA(d, &cuoi, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) != nullptr;
  const bool ok = !bo && (s == VP8_STATUS_OK || (co && cuoi > dh / 4));
  if (s == VP8_STATUS_OK) cuoi = dh;
  if (ok && ra.cap(dw, dh)) {
    std::memset(ra.d.p, 255, ra.d.n);
    const WebPYUVABuffer& o = c.output.u.YUVA;
    for (int y = 0; y < std::min(cuoi, dh); ++y) {
      const uint8_t *q = o.y + y * o.y_stride, *a = o.a ? o.a + y * o.a_stride : nullptr;
      uint8_t* r = ra.d.p + size_t(y) * dw;
      for (int x = 0; x < dw; ++x) {
        const int v = std::max(0, std::min(255, (int(q[x]) - 16) * 298 / 256));
        r[x] = uint8_t(a ? (v * a[x] + 255 * (255 - a[x])) / 255 : v);
      }
    }
    loi.clear();
  } else if (bo) loi.clear();
  else if (s == VP8_STATUS_OUT_OF_MEMORY || ok) loi = "Thiếu bộ nhớ";
  WebPIDelete(d);
  WebPFreeDecBuffer(&c.output);
  return ok && ra;
}
bool laWebp(const uint8_t* b) { return !std::memcmp(b, "RIFF", 4) && !std::memcmp(b + 8, "WEBP", 4); }
}  // namespace

bool coAnh(Nguon& ng, int& w, int& h) {
  uint8_t b[24];
  if (ng.doc(0, b, 24) != 24) return false;
  if (b[0] == 0xFF && b[1] == 0xD8) { int s; return jpegCo(ng, w, h, s); }
  if (!std::memcmp(b, "\x89PNG", 4)) { w = int(be32(b + 16)); h = int(be32(b + 20)); return w > 0 && h > 0; }
  if (laWebp(b)) { uint8_t d[64]; return WebPGetInfo(d, ng.doc(0, d, 64), &w, &h) && w > 0 && h > 0; }
  return false;
}
bool giaiAnh(Nguon& ng, int W, int H, Anh& ra, bool phu, bool (*dl)(), std::string* loi, int nguocMuc) {
  uint8_t b[12] = {};
  std::string l;
  bool ok = false;
  ng.doc(0, b, 12);
  if (b[0] == 0xFF && b[1] == 0xD8) ok = giaiJpeg(ng, W, H, ra, phu, dl, l, nguocMuc);
  else if (!std::memcmp(b, "\x89PNG", 4)) ok = giaiPng(ng, W, H, ra, phu, dl, l);
  else if (laWebp(b)) ok = giaiWebp(ng, W, H, ra, phu, dl, l);
  else l = "Không phải ảnh JPEG, PNG hay WebP";
  if (loi) *loi = l;
  return ok;
}

}  // namespace kg
