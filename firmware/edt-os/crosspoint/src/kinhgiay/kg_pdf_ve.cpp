// Vẽ trang PDF ra ảnh xám: chữ, nét, tô, ảnh. Phần quét nét dùng bộ quét khử răng cưa của FreeType.
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H
#include FT_OUTLINE_H
#include FT_SYSTEM_H

#include "kg_pdf_noi.h"

#include <algorithm>

namespace kg {
namespace pdf {
namespace {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-const-variable"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "kg_pdf_bang.inc"
#pragma GCC diagnostic pop

const uint8_t* g_thuong = nullptr; size_t g_nThuong = 0;
const uint8_t* g_dam = nullptr; size_t g_nDam = 0;

// ---------------------------------------------------------------- thư viện FreeType riêng, có hạn mức bộ nhớ
constexpr long FT_HAN = 1800000, PHONG_HAN = 2800000, CHUNG_HAN = 3800000;  // riêng FreeType, tệp phông, cả hai cộng lại
struct SoDem { long tong = 0, han = FT_HAN; };
void* ftCap(FT_Memory m, long n) {
  SoDem* d = static_cast<SoDem*>(m->user);
  if (n <= 0 || n > d->han - d->tong) return nullptr;
  uint32_t* p = static_cast<uint32_t*>(capLon(size_t(n) + 8));
  if (!p) return nullptr;
  p[0] = uint32_t(n);
  d->tong += n;
  return p + 2;
}
void ftTra(FT_Memory m, void* q) {
  if (!q) return;
  uint32_t* p = static_cast<uint32_t*>(q) - 2;
  static_cast<SoDem*>(m->user)->tong -= long(p[0]);
  traLon(p);
}
void* ftDoi(FT_Memory m, long cu, long moi, void* q) {
  void* r = ftCap(m, moi);
  if (r && q) { std::memcpy(r, q, size_t(cu < moi ? cu : moi)); ftTra(m, q); }
  return r;
}
struct ThuVien {
  SoDem so;
  FT_MemoryRec_ mem{};
  FT_Library lib = nullptr;
  bool mo() {
    mem.user = &so; mem.alloc = ftCap; mem.free = ftTra; mem.realloc = ftDoi;
    if (FT_New_Library(&mem, &lib)) { lib = nullptr; return false; }
    FT_Add_Default_Modules(lib);
    return true;
  }
  ~ThuVien() { if (lib) FT_Done_Library(lib); }
};
struct BangMa { FT_CharMap uni = nullptr, sym = nullptr, mac = nullptr, rieng = nullptr; };
BangMa layBangMa(FT_Face f) {
  BangMa b;
  for (int i = 0; i < f->num_charmaps; i++) {
    FT_CharMap c = f->charmaps[i];
    if (c->platform_id == 3 && (c->encoding_id == 1 || c->encoding_id == 10)) b.uni = c;
    else if (c->platform_id == 0) { if (!b.uni) b.uni = c; }
    else if (c->platform_id == 3 && c->encoding_id == 0) b.sym = c;
    else if (c->platform_id == 1 && c->encoding_id == 0) b.mac = c;
    else if (c->platform_id == 7 && !b.rieng) b.rieng = c;
  }
  return b;
}
FT_UInt traMa(FT_Face f, FT_CharMap c, uint32_t ma) { return c && !FT_Set_Charmap(f, c) ? FT_Get_Char_Index(f, ma) : 0; }

// ---------------------------------------------------------------- đường nét
struct Diem { float x, y; };
struct Duong {  // lệnh: 0 đóng, 1 tới, 2 thẳng, 3 cong bậc hai (2 điểm), 4 cong bậc ba (3 điểm)
  Mang<Diem> p;
  Mang<uint8_t> l;
  static constexpr uint32_t MAX = 90000;
  void xoa() { p.n = l.n = 0; }
  void them(uint8_t k, const Diem* d, int n) {
    if (p.n + 3 > MAX) return;
    if (k != 1 && k != 0 && !l.n) k = 1, d += n - 1, n = 1;  // thiếu lệnh "tới"
    if (k == 0 && (!l.n || l.cuoi() == 0)) return;
    if (!l.them(k)) return;
    for (int i = 0; i < n; i++) if (!p.them(d[i])) { l.n = 0; p.n = 0; return; }
  }
  void doi(Duong& o) {
    std::swap(p.p, o.p.p); std::swap(p.n, o.p.n); std::swap(p.c, o.p.c);
    std::swap(l.p, o.l.p); std::swap(l.n, o.l.n); std::swap(l.c, o.l.c);
  }
  bool hop(float h[4]) const {
    if (!p.n) return false;
    h[0] = h[1] = 1e30f; h[2] = h[3] = -1e30f;
    for (uint32_t i = 0; i < p.n; i++) {
      if (!std::isfinite(p[i].x) || !std::isfinite(p[i].y)) return false;
      h[0] = std::min(h[0], p[i].x); h[2] = std::max(h[2], p[i].x);
      h[1] = std::min(h[1], p[i].y); h[3] = std::max(h[3], p[i].y);
    }
    return true;
  }
};
struct ButDuong : ButVe {  // nhận nét glyph, đổi toạ độ rồi thêm vào đường
  Duong& d; MaTran m;
  ButDuong(Duong& du, const MaTran& mt) : d(du), m(mt) {}
  Diem c(float x, float y) const { Diem r; m.ap(x, y, r.x, r.y); return r; }
  void toi(float x, float y) override { d.them(0, nullptr, 0); const Diem p = c(x, y); d.them(1, &p, 1); }
  void thang(float x, float y) override { const Diem p = c(x, y); d.them(2, &p, 1); }
  void cong(float a, float b, float e, float f, float g, float h) override { const Diem p[3] = {c(a, b), c(e, f), c(g, h)}; d.them(4, p, 3); }
  void cong2(float a, float b, float e, float f) { const Diem p[2] = {c(a, b), c(e, f)}; d.them(3, p, 2); }
};
int gToi(const FT_Vector* a, void* u) { static_cast<ButDuong*>(u)->toi(float(a->x), float(a->y)); return 0; }
int gThang(const FT_Vector* a, void* u) { static_cast<ButDuong*>(u)->thang(float(a->x), float(a->y)); return 0; }
int gCong2(const FT_Vector* a, const FT_Vector* b, void* u) { static_cast<ButDuong*>(u)->cong2(float(a->x), float(a->y), float(b->x), float(b->y)); return 0; }
int gCong3(const FT_Vector* a, const FT_Vector* b, const FT_Vector* c, void* u) { static_cast<ButDuong*>(u)->cong(float(a->x), float(a->y), float(b->x), float(b->y), float(c->x), float(c->y)); return 0; }

// Duyệt đường đã làm phẳng: f(điểm, 1 mở đầu / 0 nối tiếp / 2 đóng)
template <class F>
void lamPhang(const Duong& d, F f) {
  Diem c{0, 0}, dau{0, 0};
  uint32_t i = 0;
  for (uint32_t k = 0; k < d.l.n; k++) {
    switch (d.l[k]) {
      case 0: f(dau, 2); c = dau; break;
      case 1: c = dau = d.p[i++]; f(c, 1); break;
      case 2: c = d.p[i++]; f(c, 0); break;
      default: {
        const bool ba = d.l[k] == 4;
        const Diem a = d.p[i], b = ba ? d.p[i + 1] : a, e = d.p[i + (ba ? 2 : 1)];
        i += ba ? 3 : 2;
        float dd = std::max(std::fabs(c.x - 2 * a.x + (ba ? b.x : e.x)) + std::fabs(c.y - 2 * a.y + (ba ? b.y : e.y)),
                            ba ? std::fabs(a.x - 2 * b.x + e.x) + std::fabs(a.y - 2 * b.y + e.y) : 0.f);
        int n = dd < 1e8f ? int(std::sqrt(dd * 5.f)) + 1 : 60;
        n = std::min(n, 60);
        for (int q = 1; q <= n; q++) {
          const float t = float(q) / float(n), u = 1 - t;
          Diem r;
          if (ba) {
            const float w0 = u * u * u, w1 = 3 * u * u * t, w2 = 3 * u * t * t, w3 = t * t * t;
            r = {w0 * c.x + w1 * a.x + w2 * b.x + w3 * e.x, w0 * c.y + w1 * a.y + w2 * b.y + w3 * e.y};
          } else {
            const float w0 = u * u, w1 = 2 * u * t, w2 = t * t;
            r = {w0 * c.x + w1 * a.x + w2 * e.x, w0 * c.y + w1 * a.y + w2 * e.y};
          }
          f(r, 0);
        }
        c = e;
      }
    }
  }
}

// ---------------------------------------------------------------- tô chuyển sắc
struct Chuyen {
  int loai = 0;  // 2 dọc trục, 3 toả tròn
  float c[6]; bool mo[2] = {false, false};
  uint8_t lut[256];
  MaTran nghich;
  bool mau(float X, float Y, uint8_t& g) const {
    float x, y, t;
    nghich.ap(X, Y, x, y);
    if (loai == 2) {
      const float dx = c[2] - c[0], dy = c[3] - c[1], d = dx * dx + dy * dy;
      t = d > 0 ? ((x - c[0]) * dx + (y - c[1]) * dy) / d : 0;
    } else {
      const float dx = c[3] - c[0], dy = c[4] - c[1], dr = c[5] - c[2], px = x - c[0], py = y - c[1];
      const float A = dx * dx + dy * dy - dr * dr, B = px * dx + py * dy + c[2] * dr, C = px * px + py * py - c[2] * c[2];
      float t2;
      if (std::fabs(A) < 1e-6f) { if (std::fabs(B) < 1e-9f) return false; t = t2 = C / (2 * B); }
      else { const float D = B * B - A * C; if (D < 0) return false; const float q = std::sqrt(D); t = (B + q) / A; t2 = (B - q) / A; if (t < t2) std::swap(t, t2); }
      auto hop = [&](float v) { return c[2] + v * dr >= 0 && (v >= 0 || mo[0]) && (v <= 1 || mo[1]); };
      if (!hop(t)) { if (!hop(t2)) return false; t = t2; }
    }
    if (!(t >= 0)) { if (!mo[0]) return false; t = 0; }
    if (t > 1) { if (!mo[1]) return false; t = 1; }
    g = lut[int(t * 255 + 0.5f)];
    return true;
  }
};

struct MatNa { Khoi d; int x0 = 0, y0 = 0, x1 = 0, y1 = 0, dem = 0; };

inline void tron(uint8_t& d, int g, int a) {
  const int t = d * (255 - a) + g * a + 128;
  d = uint8_t((t + (t >> 8)) >> 8);
}
inline int nhan255(int a, int b) { const int t = a * b + 128; return (t + (t >> 8)) >> 8; }

// Nơi nhận các đoạn phủ do bộ quét trả về.
struct Dich {
  enum Kieu : uint8_t { TRANG, MAT, NET } k = TRANG;
  uint8_t* p = nullptr; int rong = 0;      // TRANG: cả ảnh; MAT, NET: vùng con bắt đầu ở (x0, y0)
  int x0 = 0, y0 = 0;
  const MatNa *mat = nullptr, *mat2 = nullptr;  // mat2 chỉ có khi có mat
  int g = 0, a = 255; uint8_t nhan = 0;  // hoà trộn: 1 nhân (tối đi), 2 sáng lên
  const Chuyen* ch = nullptr;
  void diem(uint8_t* o, int x, int y, int c) const {
    int gg = g;
    if (ch) { uint8_t m; if (!ch->mau(float(x) + .5f, float(y) + .5f, m)) return; gg = m; }
    if (mat) c = nhan255(c, mat->d.p[(y - mat->y0) * (mat->x1 - mat->x0) + x - mat->x0]);
    if (mat2) c = nhan255(c, mat2->d.p[(y - mat2->y0) * (mat2->x1 - mat2->x0) + x - mat2->x0]);
    if (a != 255) c = nhan255(c, a);
    if (!c) return;
    if (nhan) gg = nhan == 1 ? nhan255(gg, *o) : 255 - nhan255(255 - gg, 255 - *o);
    tron(*o, gg, c);
  }
};
void nhanDoan(int y, int n, const FT_Span* s, void* u) {
  const Dich& d = *static_cast<const Dich*>(u);
  uint8_t* h = d.p + size_t(y - d.y0) * size_t(d.rong) - d.x0;
  for (int i = 0; i < n; i++, s++) {
    uint8_t* o = h + s->x;
    const int c = s->coverage, len = s->len;
    if (d.k != Dich::TRANG) { std::memset(o, c, size_t(len)); continue; }
    if (!d.ch && !d.mat && d.a == 255 && !d.nhan) {
      if (c == 255) std::memset(o, d.g, size_t(len));
      else for (int k = 0; k < len; k++) tron(o[k], d.g, c);
      continue;
    }
    for (int k = 0; k < len; k++) d.diem(o + k, s->x + k, y, c);
  }
}

// ================================================================ hàm số của PDF (loại 0, 2, 3)
struct LenhPS { uint8_t l; float v; uint16_t a, b; };  // l: 0 số, 1 if, 2 ifelse, còn lại là vị trí trong TEN_PS + 3
struct KhoHam { const Gt* k = nullptr; Khoi d; const Gt* kPS = nullptr; Mang<LenhPS> ps; };

const char* const TEN_PS[] = {"abs", "add", "and", "atan", "bitshift", "ceiling", "copy", "cos", "cvi", "cvr", "div", "dup", "eq", "exch", "exp", "false", "floor", "ge", "gt",
                              "idiv", "index", "le", "ln", "log", "lt", "mod", "mul", "ne", "neg", "not", "or", "pop", "roll", "round", "sin", "sqrt", "sub", "true", "truncate", "xor"};
// Dịch một khối { ... } thành mảng lệnh; nhánh của if, ifelse nằm ngay trước lệnh và được nhảy qua khi chạy tuần tự.
bool dichPS(Dem& d, Mang<LenhPS>& r, int sau) {
  uint16_t k1 = 0, k2 = 0;  // đầu hai khối vừa đọc
  int soKhoi = 0;
  for (;;) {
    int c = d.lay();
    if (c < 0 || r.n > 4000) return false;
    if (laTrang(c)) continue;
    if (c == '%') { while ((c = d.lay()) >= 0 && c != 10 && c != 13) {} continue; }
    if (c == '}') return true;
    if (c == '{') {  // lệnh nhảy qua khối: l = 255, a = cuối khối
      if (sau > 12) return false;
      const uint16_t o = uint16_t(r.n);
      if (!r.them({255, 0, 0, 0}) || !dichPS(d, r, sau + 1)) return false;
      r[o].a = uint16_t(r.n);
      k1 = k2; k2 = o; soKhoi++;
      continue;
    }
    char t[24]; int n = 0;
    t[n++] = char(c);
    while ((c = d.xem()) >= 0 && !laTrang(c) && !laTach(c)) { d.lay(); if (n < 23) t[n++] = char(c); }
    t[n] = 0;
    LenhPS x{0, 0, 0, 0};
    if ((t[0] >= '0' && t[0] <= '9') || t[0] == '-' || t[0] == '.' || t[0] == '+') x.v = std::strtof(t, nullptr);
    else if (!std::strcmp(t, "if")) { if (soKhoi < 1) return false; x.l = 1; x.a = k2; }
    else if (!std::strcmp(t, "ifelse")) { if (soKhoi < 2) return false; x.l = 2; x.a = k1; x.b = k2; }
    else {
      int i = 0;
      while (i < 40 && std::strcmp(t, TEN_PS[i])) i++;
      if (i == 40) return false;
      x.l = uint8_t(i + 3);
    }
    if (!std::isfinite(x.v) || !r.them(x)) return false;
  }
}
struct NganPS { float s[64]; int n = 0; int buoc = 0; };
bool chayPS(const Mang<LenhPS>& p, uint32_t tu, uint32_t den, NganPS& g, int sau) {
  auto ng = [](float f) { return f >= 2e9f ? 2000000000 : f <= -2e9f ? -2000000000 : f == f ? int(f) : 0; };
  for (uint32_t i = tu; i < den && i < p.n; i++) {
    const LenhPS& x = p[i];
    if (++g.buoc > 20000) return false;
    float* s = g.s;
    int& n = g.n;
    if (x.l == 0) { if (n >= 60) return false; s[n++] = x.v; continue; }
    if (x.l == 255) { i = uint32_t(x.a) - 1; continue; }
    if (x.l <= 2) {
      if (n < 1 || sau > 12) return false;
      const bool d = s[--n] != 0;
      const uint32_t o = x.l == 1 || d ? x.a : x.b;
      if ((x.l == 2 || d) && !chayPS(p, o + 1, p[o].a, g, sau + 1)) return false;
      continue;
    }
    enum { ABS = 3, ADD, AND, ATAN, SHIFT, CEIL, COPY, COS, CVI, CVR, DIV, DUP, EQ, EXCH, EXP, FALSE_, FLOOR, GE, GT, IDIV, INDEX, LE, LN, LOG, LT, MOD, MUL, NE, NEG, NOT, OR, POP, ROLL, ROUND, SIN, SQRT, SUB, TRUE_, TRUNC, XOR };
    if (x.l == FALSE_ || x.l == TRUE_) { if (n >= 60) return false; s[n++] = x.l == TRUE_; continue; }
    if (n < 1) return false;
    float& a = s[n - 1];
    switch (x.l) {
      case ABS: a = std::fabs(a); continue;
      case CEIL: a = std::ceil(a); continue;
      case FLOOR: a = std::floor(a); continue;
      case ROUND: a = std::floor(a + 0.5f); continue;
      case CVI: case TRUNC: a = std::trunc(a); continue;
      case CVR: continue;
      case COS: a = std::cos(a * 0.017453293f); continue;
      case SIN: a = std::sin(a * 0.017453293f); continue;
      case SQRT: a = a > 0 ? std::sqrt(a) : 0; continue;
      case LN: a = a > 0 ? std::log(a) : 0; continue;
      case LOG: a = a > 0 ? std::log10(a) : 0; continue;
      case NEG: a = -a; continue;
      case NOT: a = a == 0 || a == 1 ? float(a == 0) : float(~ng(a)); continue;
      case DUP: if (n >= 60) return false; s[n] = a; n++; continue;
      case POP: n--; continue;
      case COPY: { const int k = ng(a); n--; if (k < 0 || k > n || n + k > 60) return false; for (int j = 0; j < k; j++) s[n + j] = s[n - k + j]; n += k; continue; }
      case INDEX: { const int k = ng(a); if (k < 0 || k >= n - 1) return false; a = s[n - 2 - k]; continue; }
      default: break;
    }
    if (n < 2) return false;
    const float b = a;
    if (x.l == EXCH) { a = s[n - 2]; s[n - 2] = b; continue; }
    if (x.l == ROLL) {
      const int k = ng(s[n - 2]);
      int j = ng(b);
      n -= 2;
      if (k < 0 || k > n) return false;
      if (!k) continue;
      j %= k; if (j < 0) j += k;
      std::rotate(s + n - k, s + n - j, s + n);
      continue;
    }
    n--;
    float& c = s[n - 1];
    switch (x.l) {
      case ADD: c += b; break;
      case SUB: c -= b; break;
      case MUL: c *= b; break;
      case DIV: c = b != 0 ? c / b : 0; break;
      case IDIV: { const int e = ng(b); c = e ? float(ng(c) / e) : 0; break; }
      case MOD: { const int e = ng(b); c = e ? float(ng(c) % e) : 0; break; }
      case EXP: c = std::pow(c, b); if (!std::isfinite(c)) c = 0; break;
      case ATAN: c = std::atan2(c, b) * 57.29578f; if (c < 0) c += 360; break;
      case EQ: c = c == b; break;
      case NE: c = c != b; break;
      case GT: c = c > b; break;
      case GE: c = c >= b; break;
      case LT: c = c < b; break;
      case LE: c = c <= b; break;
      case AND: c = float(ng(c) & ng(b)); break;
      case OR: c = float(ng(c) | ng(b)); break;
      case XOR: c = float(ng(c) ^ ng(b)); break;
      case SHIFT: { const int k = ng(b); const uint32_t u = uint32_t(ng(c)); c = k > 31 || k < -31 ? 0 : float(int32_t(k >= 0 ? u << k : u >> -k)); break; }
      default: return false;
    }
  }
  return true;
}
// Hàm loại 4 với nhiều đầu vào.
bool hamPS(Tep& t, KhoHam& kho, const Gt& f, const float* x, int nx, float* ra, int nRa, Vung& v) {
  if (f.k != K_DONG) return false;
  if (kho.kPS != f.g) {
    kho.kPS = nullptr; kho.ps.n = 0;
    GiuLuong l(t.moDong(f, v));
    if (!l.p) return false;
    uint8_t bo[128];
    Dem d(l.p, bo, sizeof bo);
    int c;
    while ((c = d.lay()) >= 0 && c != '{') {}
    if (c < 0 || !dichPS(d, kho.ps, 0)) return false;
    kho.kPS = f.g;
  }
  NganPS g;
  const Gt dm = t.lay(f, "Domain", v), r = t.lay(f, "Range", v);
  if (nx > 32) return false;
  for (int i = 0; i < nx; i++) g.s[g.n++] = std::min(std::max(x[i], t.o(dm, uint32_t(2 * i), v).so(0)), t.o(dm, uint32_t(2 * i + 1), v).so(1));
  if (!chayPS(kho.ps, 0, kho.ps.n, g, 0)) return false;
  const int m = int(r.n / 2);
  if (m < 1 || g.n < 1) return false;
  while (g.n < m && g.n < 63) { g.s[g.n] = g.s[g.n - 1]; g.n++; }  // hàm trả thiếu số
  if (g.n < m) return false;
  for (int i = 0; i < nRa; i++) ra[i] = i < m ? std::min(std::max(g.s[g.n - m + i], t.o(r, uint32_t(2 * i), v).so(0)), t.o(r, uint32_t(2 * i + 1), v).so(1)) : 0;
  return true;
}
bool tinhHam(Tep& t, KhoHam& kho, const Gt& f, float x, float* ra, int nRa, Vung& v, int sau) {
  if (!f.td() || sau > 4) return false;
  const int loai = t.lay(f, "FunctionType", v).ng(-1);
  const Gt dm = t.lay(f, "Domain", v);
  const float d0 = t.o(dm, 0, v).so(0), d1 = t.o(dm, 1, v).so(1);
  x = std::min(std::max(x, d0), d1);
  if (loai == 4) return hamPS(t, kho, f, &x, 1, ra, nRa, v);
  if (loai == 2) {
    const Gt c0 = t.lay(f, "C0", v), c1 = t.lay(f, "C1", v);
    const float N = t.lay(f, "N", v).so(1), p = N == 1 ? x : x <= 0 ? (N == 0 ? 1.f : 0.f) : std::pow(x, N);
    for (int i = 0; i < nRa; i++) {
      const float a = c0.k == K_MANG ? t.o(c0, uint32_t(i), v).so() : 0, b = c1.k == K_MANG ? t.o(c1, uint32_t(i), v).so() : 1;
      ra[i] = a + p * (b - a);
    }
    return true;
  }
  if (loai == 3) {
    const Gt fs = t.lay(f, "Functions", v), bo = t.lay(f, "Bounds", v), en = t.lay(f, "Encode", v);
    if (fs.k != K_MANG || !fs.n) return false;
    uint32_t i = 0;
    while (i + 1 < fs.n && i < bo.n && x >= t.o(bo, i, v).so()) i++;
    const float a = i ? t.o(bo, i - 1, v).so() : d0, b = i + 1 < fs.n ? t.o(bo, i, v).so() : d1;
    const float e0 = t.o(en, 2 * i, v).so(0), e1 = t.o(en, 2 * i + 1, v).so(1);
    x = b > a ? e0 + (x - a) * (e1 - e0) / (b - a) : e0;
    return tinhHam(t, kho, t.o(fs, i, v), x, ra, nRa, v, sau + 1);
  }
  if (loai == 0 && f.k == K_DONG) {
    if (dm.n != 2) return false;
    const int sz = t.o(t.lay(f, "Size", v), 0, v).ng(), bit = t.lay(f, "BitsPerSample", v).ng();
    const Gt r = t.lay(f, "Range", v), de = t.lay2(f, "Decode", "Range", v), en = t.lay(f, "Encode", v);
    const int n = int(r.n / 2);
    if (sz < 1 || sz > 65536 || !(bit == 8 || bit == 16) || n < 1 || n > 32) return false;
    if (kho.k != f.g) { kho.k = nullptr; if (!t.docHet(f, v, kho.d, 1u << 20)) return false; kho.k = f.g; }
    const float e0 = t.o(en, 0, v).so(0), e1 = t.o(en, 1, v).so(float(sz - 1));
    float q = d1 > d0 ? e0 + (x - d0) * (e1 - e0) / (d1 - d0) : e0;
    q = std::min(std::max(q, 0.f), float(sz - 1));
    const int i0 = int(q), i1 = std::min(i0 + 1, sz - 1), b = bit / 8;
    for (int i = 0; i < nRa; i++) {
      if (i >= n) { ra[i] = 0; continue; }
      auto mau = [&](int s) { const size_t o = (size_t(s) * size_t(n) + size_t(i)) * size_t(b); return o + size_t(b) <= kho.d.n ? (b == 1 ? kho.d.p[o] / 255.f : float(kho.d.p[o] << 8 | kho.d.p[o + 1]) / 65535.f) : 0.f; };
      const float w = mau(i0) + (mau(i1) - mau(i0)) * (q - float(i0));
      const float a = t.o(de, uint32_t(2 * i), v).so(0), c = t.o(de, uint32_t(2 * i + 1), v).so(1);
      ra[i] = a + w * (c - a);
    }
    return true;
  }
  return false;
}
inline uint8_t kep(float f) { return f >= 1 ? 255 : f > 0 ? uint8_t(f * 255 + 0.5f) : 0; }
inline int xamRgb(int r, int g, int b) { return (r * 77 + g * 150 + b * 29 + 128) >> 8; }
inline int xamCmyk(int c, int m, int y, int k) {
  const int d = ((c * 77 + m * 150 + y * 29) >> 8) + k;
  return d > 255 ? 0 : 255 - d;
}
}  // namespace

uint8_t Mau::xam(const float* c) const {
  switch (loai) {
    case XAM: return kep(c[0]);
    case RGB: return uint8_t(xamRgb(kep(c[0]), kep(c[1]), kep(c[2])));
    case CMYK: return uint8_t(xamCmyk(kep(c[0]), kep(c[1]), kep(c[2]), kep(c[3])));
    case LAB: return kep(c[0] / 100);
    case BANG: { const int i = c[0] > 0 ? c[0] < 255 ? int(c[0]) : 255 : 0; return lut[i < bangMax ? i : bangMax]; }
    case TACH: if (n == 1) return lut[kep(c[0])]; { float s = 0; for (int i = 0; i < n; i++) s += c[i] * float(lut[i]); return kep(1 - s / 255.f); }
    default: return 0;
  }
}

namespace {
struct Gio { float u0 = 0, v0 = 0, u1 = 1, v1 = 1; };  // phần ảnh gốc đã giải
struct AnhVe { Anh a; Gio g; };

// Thu nhỏ theo diện tích, nhận từng hàng xám.
struct ThuNho {
  Anh& ra; int w, h; Khoi b; uint32_t *xx, *t0, *t1; int hang = 0; bool ok;
  ThuNho(Anh& r, int ws, int hs) : ra(r), w(ws), h(hs) {
    ok = b.cap(size_t(w) * 4 + size_t(ra.w + 1) * 8);
    if (!ok) return;
    xx = reinterpret_cast<uint32_t*>(b.p); t0 = xx + w; t1 = t0 + ra.w + 1;
    std::memset(t0, 0, size_t(ra.w + 1) * 8);
    for (int x = 0; x < w; x++) {  // ô đích << 9 | phần (0..256) rơi vào ô đó
      const uint32_t a = uint32_t(uint64_t(x) * uint32_t(ra.w) * 256 / uint32_t(w)), c = uint32_t(uint64_t(x + 1) * uint32_t(ra.w) * 256 / uint32_t(w));
      const uint32_t o = a >> 8, cat = (o + 1) << 8, dai = c - a;
      xx[x] = o << 9 | (c <= cat || !dai ? 256 : (cat - a) * 256 / dai);
    }
    // dồn số để tổng một ô không tràn 32 bit khi thu nhỏ nhiều lần
    const float phu = (float(w) / float(ra.w) + 2) * (float(h) / float(ra.h) + 2) * 255.f * 65536.f;
    while (phu / float(1u << dich) > 4e9f && dich < 24) dich++;
    tl = float(ra.w) / float(w) * float(ra.h) / float(h) * float(1u << dich) / 65536.f;
  }
  float tl; int dich = 0;
  void chot() {
    if (hang < ra.h) { uint8_t* o = ra.d.p + size_t(hang) * size_t(ra.w); for (int x = 0; x < ra.w; x++) { const int v = int(float(t0[x]) * tl + 0.5f); o[x] = uint8_t(v > 255 ? 255 : v); } }
    std::swap(t0, t1);
    std::memset(t1, 0, size_t(ra.w + 1) * 4);
    hang++;
  }
  void nhan(int y, const uint8_t* s) {
    const uint32_t a = uint32_t(uint64_t(y) * uint32_t(ra.h) * 256 / uint32_t(h)), c = uint32_t(uint64_t(y + 1) * uint32_t(ra.h) * 256 / uint32_t(h));
    const int o = int(a >> 8);
    const uint32_t cat = uint32_t(o + 1) << 8, dai = c - a;
    const uint32_t f = c <= cat || !dai ? 256 : (cat - a) * 256 / dai;
    while (hang < o) chot();
    for (int x = 0; x < w; x++) {
      const uint32_t e = xx[x], i = e >> 9, p = e & 511, v = s[x], v0 = v * p, v1 = v * (256 - p);
      t0[i] += (v0 * f) >> dich; if (v1) t0[i + 1] += (v1 * f) >> dich;
      if (f < 256) { t1[i] += (v0 * (256 - f)) >> dich; if (v1) t1[i + 1] += (v1 * (256 - f)) >> dich; }
    }
  }
  void xong() { while (hang < ra.h) chot(); }
};

// Ảnh 1 bit thu nhỏ từ bốn lần: đếm bit theo từ 32 bit, nhanh hơn cộng từng điểm nhiều lần (trang quét 300, 600 dpi).
struct ThuBit {
  Anh& ra; int w, h, sx; Khoi b; uint32_t* tong = nullptr; int hang = 0, soHang = 0;
  uint8_t v0, v1;
  ThuBit(Anh& r, int ws, int hs, int x0, uint8_t a, uint8_t c) : ra(r), w(ws), h(hs), sx(x0), v0(a), v1(c) {
    if (b.cap(size_t(ra.w) * 4)) { tong = reinterpret_cast<uint32_t*>(b.p); std::memset(tong, 0, b.n); }
  }
  int cot(int x) const { return int(int64_t(x) * w / ra.w); }
  static uint32_t dem(uint32_t x) { x -= x >> 1 & 0x55555555u; x = (x & 0x33333333u) + (x >> 2 & 0x33333333u); return ((x + (x >> 4)) & 0x0F0F0F0Fu) * 0x01010101u >> 24; }
  void chot() {
    if (hang < ra.h && soHang) {
      uint8_t* o = ra.d.p + size_t(hang) * size_t(ra.w);
      for (int x = 0; x < ra.w; x++) { const uint32_t n = uint32_t(cot(x + 1) - cot(x)) * uint32_t(soHang); o[x] = uint8_t((uint32_t(v1) * tong[x] + uint32_t(v0) * (n - tong[x]) + n / 2) / n); }
    }
    std::memset(tong, 0, b.n);
    soHang = 0; hang++;
  }
  void nhan(int y, const uint8_t* p) {
    const int o = int(int64_t(y) * ra.h / h);
    while (hang < o) chot();
    soHang++;
    int a = sx;
    for (int x = 0; x < ra.w; x++) {
      const int e = sx + cot(x + 1);
      uint32_t c = 0;
      while (a < e) {  // lấy tối đa 24 bit một lần, không đọc quá byte chứa bit cuối
        const int k = std::min(e - a, 24 - (a & 7)), by = a >> 3, cuoi = (a + k - 1) >> 3;
        uint32_t u = 0;
        for (int i = by; i <= by + 2; i++) u = u << 8 | (i <= cuoi ? p[i] : 0);
        c += dem(u << 8 << (a & 7) >> (32 - k));
        a += k;
      }
      tong[x] += c;
    }
  }
  void xong() { if (soHang) chot(); }
};

// ================================================================ máy vẽ
class MayVe : public May {
 public:
  Anh& ra;
  ThuVien tv;
  MayVe(Tep& te, BoPhong& b, Vung& vu, Anh& a) : May(te, b, vu), ra(a) { xam_.loai = Mau::XAM; rgb_.loai = Mau::RGB; rgb_.n = 3; cmyk_.loai = Mau::CMYK; cmyk_.n = 4; mauTo_.loai = Mau::MAU; mauTo_.n = 0; }
  ~MayVe() override { for (auto& m : mat_) dongPhong(m); }
  bool batDau() {
    s.cx1 = ra.w; s.cy1 = ra.h; s.mTo = s.mNet = &xam_;
    return tv.mo();
  }
  void chuThich(const Gt& trang) {  // chú thích và ô điền có hình vẽ sẵn
    const Gt a = t.lay(trang, "Annots", v);
    if (a.k != K_MANG) return;
    const MaTran goc = ctmGoc;
    for (uint32_t i = 0; i < a.n && i < 2000 && !bo; i++) {
      const Gt d = t.o(a, i, v), st = t.lay(d, "Subtype", v);
      if (!d.td() || st.ten("Popup") || st.ten("Link") || (t.lay(d, "F", v).ng() & (2 | 32))) continue;
      const Gt* oc = d.tim("OC");
      if (oc && lopAn(*oc)) continue;
      Gt n = t.lay(t.lay(d, "AP", v), "N", v);
      if (n.k == K_TUDIEN) { const Gt as = t.lay(d, "AS", v); n = as.k == K_TEN ? t.lay(n, as.s, v) : Gt(); }
      float r[4], b[4];
      if (n.k != K_DONG || !docHop(t, t.lay(d, "Rect", v), v, r) || !docHop(t, t.lay(n, "BBox", v), v, b)) continue;
      MaTran m;
      docMaTran(t, t.lay(n, "Matrix", v), v, m);
      float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
      for (int k = 0; k < 4; k++) { float X, Y; m.ap(b[k & 1 ? 2 : 0], b[k & 2 ? 3 : 1], X, Y); x0 = std::min(x0, X); x1 = std::max(x1, X); y0 = std::min(y0, Y); y1 = std::max(y1, Y); }
      if (!(x1 - x0 > 1e-4f) || !(y1 - y0 > 1e-4f)) continue;
      const float sx = (r[2] - r[0]) / (x1 - x0), sy = (r[3] - r[1]) / (y1 - y0);
      s.ctm = nhan(MaTran{sx, 0, 0, sy, r[0] - x0 * sx, r[1] - y0 * sy}, goc);
      s.mTo = s.mNet = &xam_; s.to = s.net = 0; s.mauTo = s.mauNet = Gt(); s.ca = s.CA = 1; s.tmode = 0;
      form(n, Gt());
    }
  }

 protected:
  // ---------------------------------------------------------------- quét nét
  Duong d_;                       // đường đang dựng, toạ độ điểm ảnh
  Mang<FT_Vector> op_; Mang<uint8_t> ot_; Mang<uint16_t> oc_;
  MatNa matNa_[20]; size_t tongMat_ = 0;

  Dich dichTrang(bool net) const {
    Dich d;
    d.p = ra.d.p; d.rong = ra.w;
    d.mat = s.mat >= 0 ? &matNa_[s.mat] : nullptr;
    if (s.mem >= 0) (d.mat ? d.mat2 : d.mat) = &matNa_[s.mem];
    d.g = net ? s.net : s.to;
    d.a = kep(net ? s.CA : s.ca);
    d.nhan = s.nhan;
    return d;
  }
  void moVien() { op_.n = ot_.n = oc_.n = 0; }
  void diemVien(float x, float y, uint8_t the) { if (op_.them(FT_Vector{FT_Pos(std::lround(x * 64)), FT_Pos(std::lround(y * 64))})) { if (!ot_.them(the)) op_.n--; } }
  void dongVien() {  // chốt vòng đang dựng
    const uint32_t dau = oc_.n ? uint32_t(oc_.cuoi()) + 1 : 0;
    if (op_.n < dau + 3) { op_.n = ot_.n = dau; return; }
    if (!oc_.them(uint16_t(op_.n - 1))) op_.n = ot_.n = dau;
  }
  void quet(const Dich& d, bool chanLe, int cx0, int cy0, int cx1, int cy1) {
    if (oc_.n && cx0 < cx1 && cy0 < cy1) {
      FT_Outline o{};
      o.n_contours = static_cast<decltype(o.n_contours)>(oc_.n); o.n_points = static_cast<decltype(o.n_points)>(op_.n);
      o.points = op_.p; o.tags = reinterpret_cast<decltype(o.tags)>(ot_.p); o.contours = reinterpret_cast<decltype(o.contours)>(oc_.p);
      o.flags = chanLe ? FT_OUTLINE_EVEN_ODD_FILL : 0;
      FT_Raster_Params p{};
      p.flags = FT_RASTER_FLAG_AA | FT_RASTER_FLAG_DIRECT | FT_RASTER_FLAG_CLIP;
      p.gray_spans = nhanDoan;
      p.user = const_cast<Dich*>(&d);
      p.clip_box.xMin = cx0; p.clip_box.yMin = cy0; p.clip_box.xMax = cx1; p.clip_box.yMax = cy1;
      FT_Outline_Render(tv.lib, &o, &p);
    }
    moVien();
  }
  // Cắt đa giác theo hộp (Sutherland-Hodgman) để toạ độ xa không làm chậm hay tràn bộ quét.
  void catDaGiac(Mang<Diem>& a, Mang<Diem>& b, const float h[4]) {
    for (int c = 0; c < 4; c++) {
      b.n = 0;
      for (uint32_t i = 0; i < a.n; i++) {
        const Diem p = a[i], q = a[i + 1 < a.n ? i + 1 : 0];
        auto trong = [&](const Diem& z) { return c == 0 ? z.x - h[0] : c == 1 ? h[2] - z.x : c == 2 ? z.y - h[1] : h[3] - z.y; };
        const float u = trong(p), w = trong(q);
        if (u >= 0) b.them(p);
        if ((u < 0) != (w < 0)) {
          const float k = u / (u - w);
          Diem r{p.x + (q.x - p.x) * k, p.y + (q.y - p.y) * k};
          if (c < 2) r.x = h[c == 0 ? 0 : 2]; else r.y = h[c == 2 ? 1 : 3];
          b.them(r);
        }
      }
      std::swap(a.p, b.p); std::swap(a.n, b.n); std::swap(a.c, b.c);
    }
  }
  void toDuong(const Duong& d, bool chanLe, const Dich& di, int cx0, int cy0, int cx1, int cy1) {
    float h[4];
    if (!d.hop(h) || h[2] < float(cx0) || h[0] > float(cx1) || h[3] < float(cy0) || h[1] > float(cy1)) return;
    moVien();
    const bool gan = h[0] > -4000 && h[1] > -4000 && h[2] < 8000 && h[3] < 8000;
    if (gan && d.p.n < 60000) {
      uint32_t i = 0;
      for (uint32_t k = 0; k < d.l.n; k++) {
        const uint8_t l = d.l[k];
        if (l == 1) dongVien();
        if (l == 0) continue;
        if (l == 3) { diemVien(d.p[i].x, d.p[i].y, FT_CURVE_TAG_CONIC); i++; }
        if (l == 4) { diemVien(d.p[i].x, d.p[i].y, FT_CURVE_TAG_CUBIC); diemVien(d.p[i + 1].x, d.p[i + 1].y, FT_CURVE_TAG_CUBIC); i += 2; }
        diemVien(d.p[i].x, d.p[i].y, FT_CURVE_TAG_ON);
        i++;
      }
      dongVien();
      quet(di, chanLe, cx0, cy0, cx1, cy1);
      return;
    }
    // đường rất dài hoặc vượt xa trang: làm phẳng, cắt từng vòng
    const float ho[4] = {float(cx0) - 8, float(cy0) - 8, float(cx1) + 8, float(cy1) + 8};
    Mang<Diem> a, b;
    auto xa = [&] {
      if (a.n >= 3) {
        catDaGiac(a, b, ho);
        if (a.n >= 3 && a.n < 60000) {
          if (op_.n + a.n > 60000) quet(di, chanLe, cx0, cy0, cx1, cy1);
          for (uint32_t i = 0; i < a.n; i++) diemVien(a[i].x, a[i].y, FT_CURVE_TAG_ON);
          dongVien();
        }
      }
      a.n = 0;
    };
    lamPhang(d, [&](const Diem& p, int k) { if (k == 1) xa(); if (k != 2 && a.n < 200000) a.them(p); });
    xa();
    quet(di, chanLe, cx0, cy0, cx1, cy1);
  }

  // ---------------------------------------------------------------- viền
  void daGiac(const Diem* p, int n, const Dich& di) {
    float dt = 0;
    for (int i = 0; i < n; i++) { const Diem &a = p[i], &b = p[(i + 1) % n]; dt += a.x * b.y - b.x * a.y; }
    if (std::fabs(dt) < 1e-6f) return;
    // Bộ quét duyệt lại mọi điểm cho từng dải nhỏ, nên quét theo mẻ ngắn nhanh hơn hẳn; nét mờ thì mẻ dài
    // hơn để chỗ nối không bị tô hai lần.
    if (op_.n + uint32_t(n) > (di.a == 255 ? 48u : 480u)) quet(di, false, s.cx0, s.cy0, s.cx1, s.cy1);
    for (int i = 0; i < n; i++) { const Diem& a = p[dt > 0 ? i : n - 1 - i]; diemVien(a.x, a.y, FT_CURVE_TAG_ON); }
    dongVien();
  }
  void hinhTron(const Diem& c, float r, const Dich& di) {
    Diem p[24];
    const int n = r < 1.5f ? 8 : r < 6 ? 12 : 24;
    for (int i = 0; i < n; i++) { const float g = 6.2831853f * float(i) / float(n); p[i] = {c.x + r * std::cos(g), c.y + r * std::sin(g)}; }
    daGiac(p, n, di);
  }
  // Một đường gấp khúc liền.
  void vienGapKhuc(const Diem* p, uint32_t n, bool kin, float r, const Dich& di) {
    if (!n) return;
    const float hX0 = float(s.cx0) - r * 3 - 4, hY0 = float(s.cy0) - r * 3 - 4, hX1 = float(s.cx1) + r * 3 + 4, hY1 = float(s.cy1) + r * 3 + 4;
    if (n == 1) {
      if (s.cap && p[0].x > hX0 && p[0].x < hX1 && p[0].y > hY0 && p[0].y < hY1) hinhTron(p[0], r, di);
      return;
    }
    const uint32_t m = kin ? n : n - 1;
    float nx = 0, ny = 0; bool coTruoc = false;
    auto noi = [&](const Diem& c, float ax, float ay, float bx, float by) {  // chỗ gập tại c, pháp tuyến trước và sau
      if (r < 0.7f || c.x < hX0 || c.x > hX1 || c.y < hY0 || c.y > hY1) return;
      const float cos = ax * bx + ay * by, sin = ax * by - ay * bx;
      if (cos > 0.995f) return;
      if (s.join == 1) { hinhTron(c, r, di); return; }
      const float d = sin > 0 ? -r : r;
      Diem q[4] = {c, {c.x + ax * d, c.y + ay * d}, {}, {}};
      int k = 2;
      const float c2 = (1 + cos) / 2;  // cos² nửa góc
      if (s.join == 0 && c2 > 1e-4f && 1 / c2 <= s.miter * s.miter) { const float f = d / (2 * c2); q[k++] = {c.x + (ax + bx) * f, c.y + (ay + by) * f}; }
      q[k++] = {c.x + bx * d, c.y + by * d};
      daGiac(q, k, di);
    };
    float nx0 = 0, ny0 = 0;
    for (uint32_t i = 0; i < m; i++) {
      Diem a = p[i], b = p[i + 1 < n ? i + 1 : 0];
      float dx = b.x - a.x, dy = b.y - a.y;
      const float L = std::sqrt(dx * dx + dy * dy);
      if (!(L > 1e-4f)) continue;
      dx /= L; dy /= L;
      const float px = -dy, py = dx;
      if (coTruoc) noi(a, nx, ny, px, py); else { nx0 = px; ny0 = py; }
      nx = px; ny = py; coTruoc = true;
      if (!kin && s.cap) {
        if (i == 0) { if (s.cap == 1) { if (a.x > hX0 && a.x < hX1 && a.y > hY0 && a.y < hY1) hinhTron(a, r, di); } else { a.x -= dx * r; a.y -= dy * r; } }
        if (i == m - 1) { if (s.cap == 1) { if (b.x > hX0 && b.x < hX1 && b.y > hY0 && b.y < hY1) hinhTron(b, r, di); } else { b.x += dx * r; b.y += dy * r; } }
      }
      // cắt đoạn theo hộp quanh khung nhìn
      float t0 = 0, t1 = 1;
      const float ex = b.x - a.x, ey = b.y - a.y;
      const float P[4] = {-ex, ex, -ey, ey}, Q[4] = {a.x - hX0, hX1 - a.x, a.y - hY0, hY1 - a.y};
      bool mat = false;
      for (int k = 0; k < 4 && !mat; k++) {
        if (P[k] == 0) { if (Q[k] < 0) mat = true; }
        else { const float t = Q[k] / P[k]; if (P[k] < 0) t0 = std::max(t0, t); else t1 = std::min(t1, t); }
      }
      if (mat || t0 >= t1) continue;
      const Diem A{a.x + ex * t0, a.y + ey * t0}, B{a.x + ex * t1, a.y + ey * t1};
      const Diem q[4] = {{A.x + px * r, A.y + py * r}, {B.x + px * r, B.y + py * r}, {B.x - px * r, B.y - py * r}, {A.x - px * r, A.y - py * r}};
      daGiac(q, 4, di);
    }
    if (kin && coTruoc) noi(p[0], nx, ny, nx0, ny0);
  }
  void vien(const Duong& d, Dich di) {
    float h[4];
    const float tl = std::sqrt(std::fabs(s.ctm.dinh()));
    float r = s.lw * tl / 2;
    if (!(r >= 0.45f)) {  // nét mảnh: giữ bề rộng gần một điểm, nhạt dần nhưng vẫn phải thấy trên màn giấy
      di.a = nhan255(di.a, int(255 * std::max(r > 0 ? r / 0.45f : 0.f, 0.4f)));
      r = 0.45f;
    }
    if (!d.hop(h) || r > 20000 || h[2] + 4 * r < float(s.cx0) || h[0] - 4 * r > float(s.cx1) || h[3] + 4 * r < float(s.cy0) || h[1] - 4 * r > float(s.cy1)) return;
    moVien();
    Mang<Diem> a;
    float dash[8], tongDash = 0;
    for (int i = 0; i < s.nDash; i++) { dash[i] = s.dash[i] * tl; tongDash += dash[i]; }
    const bool dut = s.nDash > 0 && tongDash > 0.5f && h[2] - h[0] + h[3] - h[1] < 40000;
    uint32_t soNet = 0;
    auto xa = [&](bool kin) {
      if (a.n > 1 && kin && std::fabs(a[0].x - a.cuoi().x) + std::fabs(a[0].y - a.cuoi().y) < 1e-3f) a.n--;
      if (!dut) { vienGapKhuc(a.p, a.n, kin && a.n > 2, r, di); a.n = 0; return; }
      if (kin && a.n) a.them(a[0]);
      // cắt thành từng nét đứt
      Mang<Diem> c;
      int k = 0; float con, pha = std::fmod(std::fabs(s.dashPha * tl), tongDash * 2);
      bool bat = true;
      while (pha >= dash[k]) { pha -= dash[k]; k = (k + 1) % s.nDash; bat = !bat; if (pha <= 0 && dash[k] <= 0) break; }
      con = dash[k] - pha;
      if (a.n && bat) c.them(a[0]);
      for (uint32_t i = 0; i + 1 < a.n && soNet < 20000; i++) {
        const float dx = a[i + 1].x - a[i].x, dy = a[i + 1].y - a[i].y, L = std::sqrt(dx * dx + dy * dy);
        float di2 = 0;
        while (L - di2 > con && soNet < 20000) {
          di2 += con;
          const Diem q{a[i].x + dx * di2 / L, a[i].y + dy * di2 / L};
          if (bat) { c.them(q); vienGapKhuc(c.p, c.n, false, r, di); c.n = 0; } else c.them(q);
          bat = !bat; k = (k + 1) % s.nDash; con = dash[k]; soNet++;
        }
        con -= L - di2;
        if (bat) c.them(a[i + 1]);
      }
      if (bat && c.n > 1) vienGapKhuc(c.p, c.n, false, r, di);
      a.n = 0;
    };
    lamPhang(d, [&](const Diem& p, int k) {
      if (k == 1) { xa(false); a.them(p); }
      else if (k == 2) { const Diem q = a.n ? a[0] : p; xa(true); a.them(q); }
      else if (a.n < 200000 && (!a.n || std::fabs(p.x - a.cuoi().x) + std::fabs(p.y - a.cuoi().y) > 1e-3f)) a.them(p);
    });
    if (a.n > 1 || (a.n == 1 && d.l.n && d.l[d.l.n - 1] != 0)) xa(false);
    quet(di, false, s.cx0, s.cy0, s.cx1, s.cy1);
  }

  // ---------------------------------------------------------------- lệnh đường
  void moDuong(float x, float y) override { Diem p; s.ctm.ap(x, y, p.x, p.y); d_.them(1, &p, 1); }
  void keDuong(float x, float y) override { Diem p; s.ctm.ap(x, y, p.x, p.y); d_.them(2, &p, 1); }
  void congDuong(float a, float b, float c, float d, float e, float f) override { Diem p[3]; s.ctm.ap(a, b, p[0].x, p[0].y); s.ctm.ap(c, d, p[1].x, p[1].y); s.ctm.ap(e, f, p[2].x, p[2].y); d_.them(4, p, 3); }
  void dongDuong() override { d_.them(0, nullptr, 0); }
  void hetDuong() override { d_.xoa(); }
  void veDuong(bool to, bool net, bool chanLe) override {
    if (to) toMau(d_, chanLe);
    if (net) {
      if (s.mauNet.td()) { Chuyen c; Dich di = dichTrang(true); if (loaiMau(s.mauNet) == 2 && napMauChuyen(s.mauNet, c)) di.ch = &c; else di.g = 96; vien(d_, di); }
      else vien(d_, dichTrang(true));
    }
  }
  int loaiMau(const Gt& p) { return t.lay(p, "PatternType", v).ng(); }
  void toMau(Duong& d, bool chanLe) {
    Dich di = dichTrang(false);
    if (s.mauTo.td()) {
      if (loaiMau(s.mauTo) == 2) {
        Chuyen c;
        if (napMauChuyen(s.mauTo, c)) { di.ch = &c; toDuong(d, chanLe, di, s.cx0, s.cy0, s.cx1, s.cy1); return; }
        di.g = 160;
      } else { if (toLat(d, chanLe)) return; di.g = 160; }
    }
    toDuong(d, chanLe, di, s.cx0, s.cy0, s.cx1, s.cy1);
  }
  bool toLat(Duong& d, bool chanLe) {  // mẫu lát: cắt theo đường rồi chạy lại nội dung mẫu ở từng ô
    const Gt m = s.mauTo;
    float b[4];
    if (sauForm >= SAU_FORM || m.k != K_DONG || !docHop(t, t.lay(m, "BBox", v), v, b)) return false;
    const float xs = std::fabs(t.lay(m, "XStep", v).so(b[2] - b[0])), ys = std::fabs(t.lay(m, "YStep", v).so(b[3] - b[1]));
    MaTran pm, ng;
    docMaTran(t, t.lay(m, "Matrix", v), v, pm);
    pm = nhan(pm, ctmGoc);
    if (!(xs > 0) || !(ys > 0) || !pm.nghich(ng)) return false;
    Duong giu;
    giu.doi(d);
    const uint32_t moc = nganS.n;
    luu();
    bool ok = nganS.n > moc;
    if (ok) {
      cat(giu, chanLe);
      float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
      for (int k = 0; k < 4; k++) { float X, Y; ng.ap(float(k & 1 ? s.cx1 : s.cx0), float(k & 2 ? s.cy1 : s.cy0), X, Y); x0 = std::min(x0, X); x1 = std::max(x1, X); y0 = std::min(y0, Y); y1 = std::max(y1, Y); }
      const float i0 = std::floor((x0 - b[2]) / xs), i1 = std::ceil((x1 - b[0]) / xs), j0 = std::floor((y0 - b[3]) / ys), j1 = std::ceil((y1 - b[1]) / ys);
      if (s.cx0 >= s.cx1 || s.cy0 >= s.cy1) {}
      else if (!((i1 - i0 + 1) * (j1 - j0 + 1) < 2500)) ok = false;
      else {
        const Gt r = t.lay(m, "Resources", v);
        const bool kmC = khongMau;
        const MaTran tmC = tm, tlmC = tlm, gocC = ctmGoc;
        khongMau = t.lay(m, "PaintType", v).ng() == 2;
        s.mauTo = s.mauNet = Gt();
        if (!khongMau) { s.to = s.net = 0; s.mTo = s.mNet = &xam_; } else s.net = s.to;
        s.lw = 1; s.nDash = 0;
        sauForm++;
        for (int j = int(j0); j <= int(j1) && !bo; j++)
          for (int i = int(i0); i <= int(i1) && !bo; i++) {
            const uint32_t mc = nganS.n;
            luu();
            if (nganS.n == mc) break;
            s.ctm = ctmGoc = nhan(MaTran{1, 0, 0, 1, float(i) * xs, float(j) * ys}, pm);
            Diem q[4];
            for (int k = 0; k < 4; k++) s.ctm.ap(b[k == 1 || k == 2 ? 2 : 0], b[k >= 2 ? 3 : 1], q[k].x, q[k].y);
            d_.xoa(); d_.them(1, q, 1); d_.them(2, q + 1, 1); d_.them(2, q + 2, 1); d_.them(2, q + 3, 1); d_.them(0, nullptr, 0);
            cat(d_, false);
            d_.xoa();
            if (s.cx0 < s.cx1 && s.cy0 < s.cy1) chayDong(m, r);
            d_.xoa();
            tra(mc);
          }
        sauForm--;
        khongMau = kmC; tm = tmC; tlm = tlmC; ctmGoc = gocC;
      }
      tra(moc);
    }
    giu.doi(d);
    return ok;
  }

  // ---------------------------------------------------------------- cắt
  void giuMat(int m) override { if (m >= 0) matNa_[m].dem++; }
  void boMat(int m) override { if (m >= 0 && --matNa_[m].dem <= 0) { tongMat_ -= matNa_[m].d.n; matNa_[m].d.tra(); matNa_[m].dem = 0; } }
  void catDuong(bool chanLe) override { cat(d_, chanLe); }
  void cat(const Duong& d, bool chanLe) {
    float h[4];
    if (!d.hop(h)) { s.cx1 = s.cx0; return; }
    auto ng = [](float f, float bu) { f = std::floor(f + bu); return f < -30000 ? -30000 : f > 30000 ? 30000 : int(f); };
    s.cx0 = std::max(s.cx0, ng(h[0], 0.25f)); s.cy0 = std::max(s.cy0, ng(h[1], 0.25f));
    s.cx1 = std::min(s.cx1, ng(h[2], 0.75f)); s.cy1 = std::min(s.cy1, ng(h[3], 0.75f));
    if (s.cx1 <= s.cx0 || s.cy1 <= s.cy0) { s.cx1 = s.cx0; return; }
    // chữ nhật thẳng thì chỉ cần khung
    if (d.p.n >= 4 && d.p.n <= 5) {
      bool cn = true;
      for (uint32_t i = 0; i < d.l.n; i++) if (d.l[i] > 2 || (d.l[i] == 1 && i)) cn = false;
      if (d.p.n == 5 && (std::fabs(d.p[4].x - d.p[0].x) > 0.1f || std::fabs(d.p[4].y - d.p[0].y) > 0.1f)) cn = false;
      for (int i = 0; i < 4 && cn; i++) { const Diem &a = d.p[uint32_t(i)], &b = d.p[uint32_t((i + 1) & 3)]; if (std::fabs(a.x - b.x) > 0.1f && std::fabs(a.y - b.y) > 0.1f) cn = false; }
      if (cn) return;
    }
    const size_t n = size_t(s.cx1 - s.cx0) * size_t(s.cy1 - s.cy0);
    int o = -1;
    for (int i = 0; i < 20; i++) if (!matNa_[i].dem) { o = i; break; }
    if (o < 0 || tongMat_ + n > 1700000 || !matNa_[o].d.cap(n)) return;  // thiếu chỗ thì chỉ cắt theo khung
    MatNa& m = matNa_[o];
    m.x0 = s.cx0; m.y0 = s.cy0; m.x1 = s.cx1; m.y1 = s.cy1; m.dem = 1;
    tongMat_ += n;
    std::memset(m.d.p, 0, n);
    Dich di;
    di.k = Dich::MAT; di.p = m.d.p; di.rong = m.x1 - m.x0; di.x0 = m.x0; di.y0 = m.y0;
    toDuong(d, chanLe, di, m.x0, m.y0, m.x1, m.y1);
    if (s.mat >= 0) {
      const MatNa& c = matNa_[s.mat];
      for (int y = m.y0; y < m.y1; y++) {
        uint8_t* p = m.d.p + size_t(y - m.y0) * size_t(m.x1 - m.x0);
        const uint8_t* q = c.d.p + size_t(y - c.y0) * size_t(c.x1 - c.x0) + (m.x0 - c.x0);
        for (int x = 0; x < m.x1 - m.x0; x++) p[x] = uint8_t(nhan255(p[x], q[x]));
      }
      boMat(s.mat);
    }
    s.mat = o;
  }

  // ---------------------------------------------------------------- màu
  Mau xam_, rgb_, cmyk_, mauTo_;
  struct NhoMau { const Gt* k; const Mau* m; };
  Mang<NhoMau> nhoMau_;
  KhoHam khoHam_;

  const Mau* napMau(const Gt& g, const Gt& res, int sau, bool nho) {
    if (sau > 6) return nullptr;
    if (g.k == K_TEN) {
      if (g.ten("DeviceGray") || g.ten("G") || g.ten("CalGray")) return &xam_;
      if (g.ten("DeviceRGB") || g.ten("RGB") || g.ten("CalRGB")) return &rgb_;
      if (g.ten("DeviceCMYK") || g.ten("CMYK")) return &cmyk_;
      if (g.ten("Pattern")) return &mauTo_;
      const Gt x = taiNguyen(res, "ColorSpace", g);
      return x.k == K_RONG || (x.k == K_TEN && !std::strcmp(x.s, g.s)) ? nullptr : napMau(x, res, sau + 1, true);
    }
    if (g.k != K_MANG || !g.n) return nullptr;
    const Gt l = t.o(g, 0, v);
    if (g.n == 1) return napMau(l, res, sau + 1, nho);
    if (nho) for (uint32_t i = 0; i < nhoMau_.n; i++) if (nhoMau_[i].k == g.g) return nhoMau_[i].m;
    const Mau* kq = nullptr;
    if (l.ten("ICCBased")) {
      const Gt d = t.o(g, 1, v);
      const int n = t.lay(d, "N", v).ng();
      kq = n == 1 ? &xam_ : n == 3 ? &rgb_ : n == 4 ? &cmyk_ : nullptr;
    } else if (l.ten("CalGray")) kq = &xam_;
    else if (l.ten("CalRGB")) kq = &rgb_;
    else if (l.ten("Lab") || l.ten("Indexed") || l.ten("I") || l.ten("Separation") || l.ten("DeviceN") || l.ten("Pattern")) {
      Mau* m = static_cast<Mau*>(v.xin(sizeof(Mau)));
      if (!m) return nullptr;
      new (m) Mau();
      if (l.ten("Lab")) { m->loai = Mau::LAB; m->n = 3; }
      else if (l.ten("Pattern")) { m->loai = Mau::MAU; m->n = 0; m->nen = napMau(t.o(g, 1, v), res, sau + 1, true); }
      else if (l.ten("Indexed") || l.ten("I")) {
        const Mau* nen = napMau(t.o(g, 1, v), res, sau + 1, true);
        if (!nen || nen->n < 1 || nen->n > 8) return nullptr;
        m->loai = Mau::BANG;
        m->bangMax = std::min(std::max(t.o(g, 2, v).ng(), 0), 255);
        const Gt b = t.o(g, 3, v);
        Khoi kb;
        const uint8_t* p = nullptr; size_t n = 0;
        if (b.k == K_CHUOI) { p = reinterpret_cast<const uint8_t*>(b.s); n = b.n; }
        else if (b.k == K_DONG && t.docHet(b, v, kb, 8192)) { p = kb.p; n = kb.n; }
        for (int i = 0; i < 256; i++) {
          float c[8] = {};
          for (int k = 0; k < nen->n; k++) { const size_t o = size_t(i) * size_t(nen->n) + size_t(k); c[k] = i <= m->bangMax && o < n ? float(p[o]) / 255.f * (nen->loai == Mau::LAB ? 100.f : 1.f) : 0; }
          m->lut[i] = nen->xam(c);
        }
      } else {
        m->loai = Mau::TACH;
        const Gt ten = t.o(g, 1, v), f = t.o(g, 3, v);
        m->n = l.ten("DeviceN") && ten.k == K_MANG ? std::min(std::max(int(ten.n), 1), 32) : 1;
        const Mau* nen = napMau(t.o(g, 2, v), res, sau + 1, true);
        if (m->n > 1) {  // nhiều mực: cộng sức đậm từng mực, đủ gần cho ảnh xám
          const Gt lo = t.lay(f, "FunctionType", v);
          for (int k = 0; k < m->n; k++) {
            const Gt tk = t.o(ten, uint32_t(k), v);
            float x[32] = {}, c[8] = {};
            x[k] = 1;
            if (tk.ten("None")) m->lut[k] = 0;
            else if (tk.ten("Black")) m->lut[k] = 255;
            else if (tk.ten("Cyan")) m->lut[k] = 77;
            else if (tk.ten("Magenta")) m->lut[k] = 150;
            else if (tk.ten("Yellow")) m->lut[k] = 29;
            else if (lo.ng() == 4 && nen && nen->n >= 1 && nen->n <= 4 && hamPS(t, khoHam_, f, x, m->n, c, nen->n, v)) m->lut[k] = uint8_t(255 - nen->xam(c));
            else m->lut[k] = 170;
          }
        } else {
          const Gt t1 = ten.k == K_MANG ? t.o(ten, 0, v) : ten;
          const bool den = t1.ten("Black") || t1.ten("All");
          for (int i = 0; i < 256; i++) {
            float c[8] = {};
            if (!den && nen && nen->n >= 1 && nen->n <= 4 && tinhHam(t, khoHam_, f, float(i) / 255.f, c, nen->n, v, 0)) m->lut[i] = nen->xam(c);
            else m->lut[i] = uint8_t(den ? 255 - i : 255 - i * 4 / 5);  // hàm hỏng: ước chừng theo lượng mực
          }
        }
      }
      kq = m;
    }
    if (nho && kq) nhoMau_.them({g.g, kq});
    return kq;
  }
  void lenhMau(const char* l, const Gt* a, int n, const Gt& res) override {
    const bool net = l[0] >= 'A' && l[0] <= 'Z';
    const char c0 = char(l[0] | 32), c1 = l[1] ? char(l[1] | 32) : 0;
    const Mau*& m = net ? s.mNet : s.mTo;
    uint8_t& g = net ? s.net : s.to;
    Gt& mau = net ? s.mauNet : s.mauTo;
    float c[32] = {};
    int k = 0;
    for (int i = 0; i < n && k < 32; i++) if (a[i].laSo()) c[k++] = a[i].so();
    if (c0 == 'c') {  // chọn không gian màu
      const Mau* x = n ? napMau(a[0], res, 0, true) : nullptr;
      m = x ? x : &xam_;
      mau = Gt();
      float d[32] = {};
      if (m->loai == Mau::CMYK) d[3] = 1;
      if (m->loai == Mau::TACH) for (float& f : d) f = 1;
      g = m->xam(d);
      return;
    }
    if (c0 == 's') {
      if (n && a[n - 1].k == K_TEN) {
        mau = taiNguyen(res, "Pattern", a[n - 1]);
        if (m->loai == Mau::MAU && m->nen && k) g = m->nen->xam(c);
        return;
      }
      mau = Gt();
      if (k) g = m->xam(c);
      return;
    }
    m = c0 == 'g' ? &xam_ : c0 == 'r' && c1 == 'g' ? &rgb_ : &cmyk_;
    mau = Gt();
    g = m->xam(c);
  }
  // Mặt nạ mềm: vẽ nhóm vào một trang tạm rồi lấy độ sáng (hoặc độ phủ) làm mặt nạ cho các lệnh sau.
  int sauMem_ = 0, soMem_ = 0;
  void matNaMem(const Gt& g, const Gt& res) {
    boMat(s.mem);
    s.mem = -1;
    if (!g.td() || s.cx0 >= s.cx1 || s.cy0 >= s.cy1) return;
    const Gt G = t.lay(g, "G", v);
    if (G.k != K_DONG || sauMem_ >= 2 || ++soMem_ > 200) return;
    const bool doPhu = t.lay(g, "S", v).ten("Alpha");
    int nen = 0;
    if (!doPhu) {
      const Gt bc = t.lay(g, "BC", v), nhom = t.lay(G, "Group", v);
      if (bc.k == K_MANG && bc.n) {
        const Mau* cs = napMau(t.lay(nhom, "CS", v), res, 0, true);
        float c[32] = {};
        for (uint32_t i = 0; i < bc.n && i < 32; i++) c[i] = t.o(bc, i, v).so();
        nen = (cs ? cs : bc.n == 3 ? &rgb_ : bc.n == 4 ? &cmyk_ : &xam_)->xam(c);
      }
    }
    int o = -1;
    for (int i = 0; i < 20; i++) if (!matNa_[i].dem) { o = i; break; }
    const size_t n = size_t(s.cx1 - s.cx0) * size_t(s.cy1 - s.cy0);
    if (o < 0 || tongMat_ + n > 1700000) return;
    MatNa& m = matNa_[o];
    Anh tam;
    if (!m.d.cap(n) || !tam.cap(ra.w, ra.h)) { m.d.tra(); return; }
    tongMat_ += n;
    m.x0 = s.cx0; m.y0 = s.cy0; m.x1 = s.cx1; m.y1 = s.cy1; m.dem = 1;
    std::memset(tam.d.p, nen, tam.d.n);
    auto doi = [&] { std::swap(tam.d.p, ra.d.p); std::swap(tam.d.n, ra.d.n); };
    const uint32_t moc = nganS.n;
    luu();
    if (nganS.n > moc) {
      boMat(s.mat);
      s.mat = -1;
      s.ca = s.CA = 1; s.nhan = 0; s.tmode = 0;
      s.to = s.net = doPhu ? 255 : 0; s.mTo = s.mNet = &xam_; s.mauTo = s.mauNet = Gt();
      const bool kmC = khongMau;
      khongMau = doPhu;
      Duong giu;
      giu.doi(d_);
      sauMem_++;
      doi();
      form(G, res);
      doi();
      sauMem_--;
      giu.doi(d_);
      khongMau = kmC;
      tra(moc);
    }
    uint8_t lut[256];
    const Gt tr = t.lay(g, "TR", v);
    for (int i = 0; i < 256; i++) { float y; lut[i] = tr.td() && tinhHam(t, khoHam_, tr, float(i) / 255.f, &y, 1, v, 0) ? kep(y) : uint8_t(i); }
    for (int y = m.y0; y < m.y1; y++) {
      const uint8_t* p = tam.d.p + size_t(y) * size_t(tam.w) + m.x0;
      uint8_t* q = m.d.p + size_t(y - m.y0) * size_t(m.x1 - m.x0);
      for (int x = 0; x < m.x1 - m.x0; x++) q[x] = lut[p[x]];
    }
    s.mem = o;
  }
  void lenhGs(const Gt& x) override {
    for (uint32_t i = 0; i < x.n; i++) {
      const Gt& k = x.g[2 * i];
      const Gt g = t.giai(x.g[2 * i + 1], v);
      if (k.ten("ca")) s.ca = std::min(std::max(g.so(1), 0.f), 1.f);
      else if (k.ten("CA")) s.CA = std::min(std::max(g.so(1), 0.f), 1.f);
      else if (k.ten("LW")) s.lw = std::fabs(g.so(1));
      else if (k.ten("LC")) s.cap = uint8_t(g.ng());
      else if (k.ten("LJ")) s.join = uint8_t(g.ng());
      else if (k.ten("ML")) s.miter = g.so(10);
      else if (k.ten("BM")) { const Gt b = g.k == K_MANG ? t.o(g, 0, v) : g; s.nhan = b.ten("Multiply") || b.ten("Darken") || b.ten("ColorBurn") ? 1 : b.ten("Screen") || b.ten("Lighten") || b.ten("ColorDodge") ? 2 : 0; }
      else if (k.ten("SMask")) matNaMem(g, Gt());
      else if (k.ten("Font") && g.k == K_MANG && g.n >= 2) { s.ph = bp.lay(t, g.g[0], v); s.tfs = t.o(g, 1, v).so(); }
    }
  }
  bool napChuyen(const Gt& sh, const MaTran& m, Chuyen& c) {
    c.loai = t.lay(sh, "ShadingType", v).ng();
    if (c.loai != 2 && c.loai != 3) { t.baoThieu("Có mảng chuyển sắc máy chưa vẽ được"); return false; }
    const Gt co = t.lay(sh, "Coords", v), dm = t.lay(sh, "Domain", v), ex = t.lay(sh, "Extend", v), f = t.lay(sh, "Function", v);
    const uint32_t can = c.loai == 2 ? 4 : 6;
    if (co.k != K_MANG || co.n < can || !m.nghich(c.nghich)) return false;
    for (uint32_t i = 0; i < can; i++) c.c[i] = t.o(co, i, v).so();
    c.mo[0] = t.o(ex, 0, v).dung(); c.mo[1] = t.o(ex, 1, v).dung();
    const Mau* cs = napMau(t.lay(sh, "ColorSpace", v), Gt(), 0, true);
    if (!cs || cs->n < 1 || cs->n > 8) return false;
    const float d0 = t.o(dm, 0, v).so(0), d1 = t.o(dm, 1, v).so(1);
    // Tính ít mốc rồi nội suy, vì hàm đọc từ tệp; hàm ghép nhiều đoạn thì cần dày hơn.
    const int M = f.k != K_MANG && t.lay(f, "FunctionType", v).ng() == 3 ? 255 : 32;
    uint8_t moc[256];
    for (int i = 0; i <= M; i++) {
      float r[8] = {};
      const float x = d0 + (d1 - d0) * float(i) / float(M);
      if (f.k == K_MANG) { for (uint32_t k = 0; k < f.n && k < 8; k++) if (!tinhHam(t, khoHam_, t.o(f, k, v), x, r + k, 1, v, 0)) return false; }
      else if (!tinhHam(t, khoHam_, f, x, r, cs->n, v, 0)) return false;
      moc[i] = cs->xam(r);
    }
    for (int i = 0; i < 256; i++) { const int k = std::min(i * M / 255, M - 1), d = i * M - k * 255; c.lut[i] = uint8_t(moc[k] + (moc[k + 1] - moc[k]) * d / 255); }
    return true;
  }
  bool napMauChuyen(const Gt& p, Chuyen& c) {
    MaTran m;
    docMaTran(t, t.lay(p, "Matrix", v), v, m);
    return napChuyen(t.lay(p, "Shading", v), nhan(m, ctmGoc), c);
  }
  void lenhSh(const Gt& sh) override {
    Chuyen c;
    if (s.cx0 >= s.cx1 || !napChuyen(sh, s.ctm, c)) return;
    Dich d = dichTrang(false);
    d.ch = &c;
    for (int y = s.cy0; y < s.cy1; y++) for (int x = s.cx0; x < s.cx1; x++) d.diem(ra.d.p + size_t(y) * size_t(ra.w) + x, x, y, 255);
  }

  // ---------------------------------------------------------------- chữ
  struct MatChu {  // phông đã mở
    Phong* p = nullptr; int thay = 0;  // thay: 1 phông thay thường, 2 đậm
    FT_Face f = nullptr; Type1* t1 = nullptr; Khoi d;
    BangMa bm; uint32_t lan = 0;
    uint16_t gid[256]; uint8_t co[32];
  } mat_[14];
  uint32_t lan_ = 0;
  struct ONet { uint32_t k1, k2; const uint8_t* p; int16_t l, t; uint16_t w, h; };
  static constexpr uint32_t SO_ONET = 2048;
  Khoi oNet_; Vung vNet_{400 << 10, 32768}; uint32_t soONet_ = 0;
  float khoaMT_[16][4]; int soMT_ = 0;
  Duong dChu_;
  struct NhoGt { const Gt* k; Gt g; };
  Mang<NhoGt> nhoT3_;

  void dongPhong(MatChu& m) {
    if (m.f) FT_Done_Face(m.f);
    delete m.t1;
    m.f = nullptr; m.t1 = nullptr; m.p = nullptr; m.thay = 0; m.d.tra();
  }
  void xoaNet() { vNet_.xoa(); soONet_ = 0; soMT_ = 0; if (oNet_) std::memset(oNet_.p, 0, oNet_.n); }
  MatChu* moPhong(Phong& p) {
    MatChu* cu = nullptr;
    size_t tong = 0;
    for (auto& m : mat_) {
      if (m.p == &p) { m.lan = ++lan_; return &m; }
      tong += m.d.n;
      if (!cu || (cu->p && (!m.p || m.lan < cu->lan))) cu = &m;
    }
    if (cu->p) { tong -= cu->d.n; dongPhong(*cu); xoaNet(); }
    MatChu& m = *cu;
    if (p.tep != TP_KHONG && p.dongTep.k == K_DONG) {  // bỏ bớt phông lâu chưa dùng để phông mới vừa ngân sách
      const size_t nen = uint32_t(p.dongTep.g[2 * p.dongTep.n + 1].i), dai = uint32_t(std::max(t.lay(p.dongTep, "Length1", v).ng(), 0));
      const size_t can = std::min<size_t>(std::max(nen, dai < 20000000 ? dai : 0), PHONG_HAN);
      while (tong && tong + can > size_t(PHONG_HAN)) {
        MatChu* x = nullptr;
        for (auto& k : mat_) if (k.d.n && (!x || k.lan < x->lan)) x = &k;
        if (!x) break;
        tong -= x->d.n;
        dongPhong(*x);
        xoaNet();
      }
    }
    m.p = &p; m.lan = ++lan_;
    std::memset(m.co, 0, sizeof m.co);
    if (p.tep != TP_KHONG) {
      if (t.docHet(p.dongTep, v, m.d, PHONG_HAN)) {
        tv.so.han = std::min(FT_HAN, CHUNG_HAN - long(tong + m.d.n));
        const uint8_t* q = m.d.p;
        const bool t1 = m.d.n > 2 && ((q[0] == '%' && q[1] == '!') || q[0] == 0x80);  // xem ruột chứ không tin tên khoá
        if (t1) { m.t1 = new (std::nothrow) Type1(); if (m.t1 && !m.t1->mo(q, uint32_t(m.d.n))) { delete m.t1; m.t1 = nullptr; } m.d.tra(); }
        else if (FT_New_Memory_Face(tv.lib, q, FT_Long(m.d.n), 0, &m.f)) m.f = nullptr;
        else if (!FT_IS_SCALABLE(m.f)) { FT_Done_Face(m.f); m.f = nullptr; }
      }
      if (m.f) m.bm = layBangMa(m.f);
      if (m.f || m.t1) return &m;
      m.d.tra();
    }
    const bool dam = p.dam && g_dam;
    if (g_thuong || dam) {
      if (FT_New_Memory_Face(tv.lib, dam ? g_dam : g_thuong, FT_Long(dam ? g_nDam : g_nThuong), 0, &m.f)) m.f = nullptr;
      else { m.thay = dam ? 2 : 1; m.bm = layBangMa(m.f); }
    } else t.baoThieu("Tệp không kèm phông chữ");
    return &m;
  }
  uint32_t gidDon(MatChu& m, const Phong& p, uint32_t ma) {
    ma &= 255;
    if (m.co[ma >> 3] >> (ma & 7) & 1) return m.gid[ma];
    FT_Face f = m.f;
    uint32_t g = 0, u = 0, us[2];
    const char* ten = p.ten ? p.ten[ma] : nullptr;
    if (ten && uniCuaTen(ten, us, 2) >= 1) u = us[0]; else if (p.uni) u = p.uni[ma];
    const bool ttf = FT_IS_SFNT(f) && p.tep == TP_TRUETYPE;
    if (!ttf) {  // CFF: theo tên glyph trước
      if (ten && FT_HAS_GLYPH_NAMES(f)) g = FT_Get_Name_Index(f, ten);
      if (!g && !ten) g = traMa(f, m.bm.rieng, ma);
      if (!g && u) g = traMa(f, m.bm.uni, u);
      if (!g) g = traMa(f, m.bm.rieng, ma);
      if (!g && !FT_HAS_GLYPH_NAMES(f) && !f->num_charmaps) g = ma;
    } else {
      auto theoMa = [&] {
        uint32_t x = traMa(f, m.bm.sym, ma);
        if (!x) x = traMa(f, m.bm.sym, 0xF000 + ma);
        if (!x) x = traMa(f, m.bm.mac, ma);
        return x;
      };
      if (p.kyHieu && !(ten && !m.bm.sym && !m.bm.mac)) g = theoMa();
      if (!g && u && m.bm.uni) {
        g = traMa(f, m.bm.uni, u);
        if (!g) g = traMa(f, m.bm.uni, u == 0xA0 ? 0x20 : u == 0xAD ? 0x2D : u == 0x2D ? 0xAD : u == 0xB5 ? 0x3BC : u == 0x3BC ? 0xB5 : u == 0x2126 ? 0x3A9 : u == 0x2219 ? 0xB7 : u);
      }
      if (!g && u && m.bm.mac) for (uint32_t c = 0; c < 256; c++) if (MA_MAC[c] == u) { g = traMa(f, m.bm.mac, c); break; }
      if (!g && ten && FT_HAS_GLYPH_NAMES(f)) g = FT_Get_Name_Index(f, ten);
      if (!g) g = theoMa();
      if (!g) g = traMa(f, m.bm.uni, ma);
      if (!g && !f->num_charmaps) g = ma;
    }
    m.gid[ma] = uint16_t(g);
    m.co[ma >> 3] = uint8_t(m.co[ma >> 3] | 1u << (ma & 7));
    return g;
  }
  uint32_t gidCid(MatChu& m, const Phong& p, uint32_t ma, uint32_t cid) {
    if (p.utf16) return traMa(m.f, m.bm.uni, ma);
    return p.gidCua(cid);
  }
  // Dựng nét glyph vào dChu_; mt đưa từ em (1 = cỡ chữ) ra điểm ảnh.
  bool dungNet(MatChu& m, uint32_t gid, const char* ten, const MaTran& mt) {
    dChu_.xoa();
    if (m.t1) {
      ButDuong b(dChu_, nhan(m.t1->fm, mt));
      return m.t1->ve(ten, b);
    }
    // Phông CFF kiểu CID có phông con khác cỡ em thì FreeType vẫn co giãn dù bảo đừng, nên đặt hẳn cỡ 1024 điểm.
    const bool theoCid = FT_IS_CID_KEYED(m.f);
    if (theoCid && !(m.f->size->metrics.y_ppem == 1024) && FT_Set_Pixel_Sizes(m.f, 0, 1024)) return false;
    if (FT_Load_Glyph(m.f, gid, (theoCid ? 0 : FT_LOAD_NO_SCALE) | FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP | FT_LOAD_IGNORE_TRANSFORM) || m.f->glyph->format != FT_GLYPH_FORMAT_OUTLINE) return false;
    const float k = theoCid ? 1.f / 65536.f : 1.f / float(m.f->units_per_EM ? m.f->units_per_EM : 1000);
    ButDuong b(dChu_, nhan(MaTran{k, 0, 0, k, 0, 0}, mt));
    const FT_Outline_Funcs fn = {gToi, gThang, gCong2, gCong3, 0, 0};
    return !FT_Outline_Decompose(&m.f->glyph->outline, &fn, &b);
  }

  void kyTu(Phong& p, uint32_t ma, uint32_t cid, const MaTran& trm, float rong, const Gt& res) override {
    const int kieu = s.tmode & 3;
    const bool cat = (s.tmode & 4) && !p.t3;
    if ((kieu == 3 && !cat) || s.cx0 >= s.cx1) return;
    if (p.t3) { veT3(p, ma, trm, res); return; }
    const float co = std::sqrt(std::max(trm.a * trm.a + trm.b * trm.b, trm.c * trm.c + trm.d * trm.d));
    if (!(co > 0.3f) || co > 20000) return;
    // ngoài khung cắt thì thôi, chừa một em rưỡi mỗi phía
    if (trm.e < float(s.cx0) - 2.5f * co || trm.e > float(s.cx1) + 1.5f * co || trm.f < float(s.cy0) - 1.5f * co || trm.f > float(s.cy1) + 2.f * co) return;
    MatChu* mp = moPhong(p);
    if (!mp || (!mp->f && !mp->t1)) return;
    MatChu& m = *mp;
    MaTran mt = trm;
    uint32_t gid = 0;
    const char* ten = nullptr;
    if (m.thay) {
      uint32_t u[4];
      const int k = p.unicode(ma, cid, u, 4);
      if (k <= 0 || u[0] <= 32 || u[0] == 0xA0) return;
      gid = traMa(m.f, m.bm.uni, u[0]);
      if (!gid) return;
      if (!FT_Load_Glyph(m.f, gid, FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP) && m.f->glyph->metrics.horiAdvance > 0) {
        // ép bề ngang cho vừa độ rộng ghi trong tệp
        float sx = rong * float(m.f->units_per_EM) / float(m.f->glyph->metrics.horiAdvance);
        if (rong > 0.05f && sx < 1) sx = std::max(sx, 0.6f); else sx = 1;
        mt.a *= sx; mt.b *= sx;
      }
      if (p.nghieng) { mt.c += trm.a * 0.2f; mt.d += trm.b * 0.2f; }
    } else if (m.t1) {
      ten = p.ten && p.ten[ma & 255] ? p.ten[ma & 255] : m.t1->maHoa(int(ma));
      if (!ten) return;
      gid = uint32_t(ma & 255);
    } else {
      gid = p.cid ? gidCid(m, p, ma, cid) : gidDon(m, p, ma);
      if (!gid && !p.cid) return;  // .notdef của phông đơn thường là ô vuông vô nghĩa
    }
    if (kieu == 0 && !cat && co <= 60 && !s.mauTo.td() && veNhanh(m, gid, ten, mt)) return;
    if (!dungNet(m, gid, ten, mt)) return;
    if (cat && dCat_.p.n < 40000) {  // gom nét chữ, tới ET mới cắt
      dCat_.them(0, nullptr, 0);
      for (uint32_t i = 0, k = 0; k < dChu_.l.n; k++) { const uint8_t l = dChu_.l[k]; const int n = l == 3 ? 2 : l == 4 ? 3 : l ? 1 : 0; dCat_.them(l, dChu_.p.p + i, n); i += uint32_t(n); }
    }
    if (kieu == 0 || kieu == 2) toMau(dChu_, false);
    if (kieu == 1 || kieu == 2) vien(dChu_, dichTrang(true));
  }
  Duong dCat_;
  void moChu() override { dCat_.xoa(); }
  void hetChu() override { if (dCat_.p.n) cat(dCat_, false); dCat_.xoa(); }
  // Vẽ qua kho glyph đã quét, chia vị trí theo phần tư điểm ảnh.
  bool veNhanh(MatChu& m, uint32_t gid, const char* ten, const MaTran& mt) {
    if (!oNet_ && !(oNet_.cap(SO_ONET * sizeof(ONet)) && (std::memset(oNet_.p, 0, oNet_.n), true))) return false;
    int im = 0;
    while (im < soMT_ && !(khoaMT_[im][0] == mt.a && khoaMT_[im][1] == mt.b && khoaMT_[im][2] == mt.c && khoaMT_[im][3] == mt.d)) im++;
    if (im == soMT_) {
      if (soMT_ == 16) { xoaNet(); im = 0; }
      khoaMT_[im][0] = mt.a; khoaMT_[im][1] = mt.b; khoaMT_[im][2] = mt.c; khoaMT_[im][3] = mt.d;
      soMT_ = im + 1;
    }
    const float X = std::floor(mt.e), Y = std::floor(mt.f);
    const uint32_t qx = uint32_t((mt.e - X) * 4) & 3, qy = uint32_t((mt.f - Y) * 4) & 3;
    const uint32_t k1 = uint32_t(&m - mat_) << 16 | (gid & 0xffff), k2 = 0x80000000u | uint32_t(im) << 4 | qy << 2 | qx;
    ONet* o = reinterpret_cast<ONet*>(oNet_.p);
    uint32_t i = (k1 * 2654435761u ^ k2 * 40503u) >> 7 & (SO_ONET - 1);
    while (o[i].k2 && !(o[i].k1 == k1 && o[i].k2 == k2)) i = (i + 1) & (SO_ONET - 1);
    if (!o[i].k2) {
      if (soONet_ > SO_ONET * 3 / 4) { xoaNet(); return false; }
      MaTran q = mt;
      q.e = float(qx) / 4 + 0.125f; q.f = float(qy) / 4 + 0.125f;
      if (!dungNet(m, gid, ten, q)) return true;  // glyph hỏng: bỏ qua
      float h[4];
      ONet n{k1, k2, nullptr, 0, 0, 0, 0};
      if (dChu_.hop(h) && h[2] - h[0] < 300 && h[3] - h[1] < 300 && std::fabs(h[0]) < 2000 && std::fabs(h[1]) < 2000) {
        const int x0 = int(std::floor(h[0])), y0 = int(std::floor(h[1])), x1 = int(std::floor(h[2])) + 1, y1 = int(std::floor(h[3])) + 1;
        uint8_t* p = static_cast<uint8_t*>(vNet_.xin(size_t(x1 - x0) * size_t(y1 - y0)));
        if (!p) { xoaNet(); return false; }
        std::memset(p, 0, size_t(x1 - x0) * size_t(y1 - y0));
        Dich d;
        d.k = Dich::NET; d.p = p; d.rong = x1 - x0; d.x0 = x0; d.y0 = y0;
        toDuong(dChu_, false, d, x0, y0, x1, y1);
        n.p = p; n.l = int16_t(x0); n.t = int16_t(y0); n.w = uint16_t(x1 - x0); n.h = uint16_t(y1 - y0);
      } else if (dChu_.p.n) return false;
      o[i] = n;
      soONet_++;
    }
    const ONet& n = o[i];
    if (!n.p) return true;
    const int gx = int(X) + n.l, gy = int(Y) + n.t;
    const int x0 = std::max(gx, s.cx0), x1 = std::min(gx + n.w, s.cx1), y0 = std::max(gy, s.cy0), y1 = std::min(gy + n.h, s.cy1);
    const Dich d = dichTrang(false);
    const bool nhanh = !d.mat && d.a == 255 && !d.nhan;
    for (int y = y0; y < y1; y++) {
      const uint8_t* q = n.p + size_t(y - gy) * n.w - gx;
      uint8_t* r = ra.d.p + size_t(y) * size_t(ra.w);
      for (int x = x0; x < x1; x++) if (q[x]) { if (nhanh) tron(r[x], d.g, q[x]); else d.diem(r + x, x, y, q[x]); }
    }
    return true;
  }
  void veT3(Phong& p, uint32_t ma, const MaTran& trm, const Gt& res) {
    const char* ten = p.ten ? p.ten[ma & 255] : nullptr;
    const Gt* r = ten ? p.charProcs.tim(ten) : nullptr;
    if (!r || sauForm >= SAU_FORM) return;
    Gt g;
    for (uint32_t i = 0; i < nhoT3_.n; i++) if (nhoT3_[i].k == r) { g = nhoT3_[i].g; break; }
    if (g.k == K_RONG) { g = t.giai(*r, v); nhoT3_.them({r, g}); }
    if (g.k != K_DONG) return;
    const MaTran tmC = tm, tlmC = tlm;
    const bool kmC = khongMau;
    const uint32_t moc = nganS.n;
    luu();
    if (nganS.n > moc) {
      s.ctm = nhan(p.fm, trm);
      s.mNet = s.mTo; s.net = s.to; s.mauNet = s.mauTo;
      s.tc = s.tw = s.tr = 0; s.th = 1; s.tmode = 0; s.lw = 1; s.nDash = 0;
      sauForm++;
      if (s.ctm.tot()) chayDong(g, p.taiNguyen.td() ? p.taiNguyen : res);
      sauForm--;
      tra(moc);
    }
    khongMau = kmC; tm = tmC; tlm = tlmC;
  }

  // ---------------------------------------------------------------- ảnh
  // Giải ảnh ra xám 8 bit cỡ gần bằng cỡ vẽ; g: phần ảnh cần thấy, tw x th: cỡ cả ảnh khi vẽ.
  // mat: đọc như mặt nạ (255 là phủ kín).
  bool giai(const Gt& d, Luong* trong, const Gt& res, bool mat, float tw, float th, AnhVe& o) {
    const int W = t.lay2(d, "Width", "W", v).ng(), H = t.lay2(d, "Height", "H", v).ng();
    if (W <= 0 || H <= 0 || W > 60000 || H > 60000) return false;
    const bool im = t.lay(d, "ImageMask", v).dung();
    int bit = im ? 1 : t.lay(d, "BitsPerComponent", v).ng(8);
    const Gt gcs = t.lay(d, "ColorSpace", v), dec = t.lay(d, "Decode", v);
    const Mau* cs = im ? &xam_ : napMau(gcs, res, 0, !trong);
    LoaiAnh loai = A_THUONG;
    bool tho = false;
    GiuLuong l;
    if (!trong) { l.dat(t.moDong(d, v, &loai, &tho)); if (!l.p) return false; trong = l.p; }
    else if (jpegTrong) loai = A_JPEG;
    if (loai == A_JPX || loai == A_JBIG2) { t.baoThieu(loai == A_JPX ? "Ảnh JPEG 2000 chưa đọc được" : "Ảnh JBIG2 chưa đọc được"); return false; }
    const float d0 = t.o(dec, 0, v).so(0), d1 = t.o(dec, 1, v).so(1);
    if (loai == A_JPEG) {
      float k = std::max(tw / float(W), th / float(H));
      if (k > 1) k = 1;
      const float dt = float(W) * float(H) * k * k;
      if (dt > 1600000) k *= std::sqrt(1600000 / dt);
      const int wm = std::max(1, int(float(W) * k + 0.999f)), hm = std::max(1, int(float(H) * k + 0.999f));
      std::string loi;
      bool ok;
      if (tho) { const Gt& c = d.g[2 * d.n]; NguonKhuc n(*t.ng, uint32_t(c.i), uint32_t(d.g[2 * d.n + 1].i)); ok = giaiAnh(n, wm, hm, o.a, false, dungLai, &loi, d0 > d1 ? 1 : 0); }
      else if (jpegTrong) { NguonNho n(jpegTrong, nJpegTrong); ok = giaiAnh(n, wm, hm, o.a, false, dungLai, &loi, d0 > d1 ? 1 : 0); }
      else {
        Mang<uint8_t> b;
        if (!b.danh(65536)) return false;
        for (;;) {
          if (b.n == b.c && (b.c > 2500000 || !b.danh(b.c + b.c / 2))) return false;
          const int r = trong->doc(b.p + b.n, int(b.c - b.n));
          if (r <= 0) break;
          b.n += uint32_t(r);
        }
        NguonNho n(b.p, b.n);
        ok = giaiAnh(n, wm, hm, o.a, false, dungLai, &loi, d0 > d1 ? 1 : 0);
      }
      if (dungLai && dungLai()) { bo = true; return false; }
      if (!ok || !o.a) { t.baoThieu("Có ảnh JPEG máy chưa giải được"); return false; }
      const size_t n = size_t(o.a.w) * size_t(o.a.h);
      if (cs && cs->n == 1 && cs->loai != Mau::XAM) { for (size_t i = 0; i < n; i++) o.a.d.p[i] = cs->lut[o.a.d.p[i]]; }
      else if (d0 > d1 && !(cs && cs->n == 4)) for (size_t i = 0; i < n; i++) o.a.d.p[i] = uint8_t(255 - o.a.d.p[i]);
      return true;
    }
    if (!(bit == 1 || bit == 2 || bit == 4 || bit == 8 || bit == 16)) return false;
    // ảnh Fax luôn 1 bit
    if (!cs) cs = &xam_;
    const int nc = std::max(cs->n, 1);
    if (cs->loai == Mau::MAU) return false;
    const size_t rb = (size_t(W) * size_t(nc) * size_t(bit) + 7) / 8;
    if (rb > (2u << 20)) return false;
    // phần ảnh cần dùng
    int sx0 = std::max(0, int(o.g.u0 * float(W)) - 1), sx1 = std::min(W, int(o.g.u1 * float(W)) + 2), sy0 = std::max(0, int(o.g.v0 * float(H)) - 1), sy1 = std::min(H, int(o.g.v1 * float(H)) + 2);
    if (sx1 <= sx0 || sy1 <= sy0) return false;
    const int sw = sx1 - sx0, sh = sy1 - sy0;
    int ow = std::min(sw, std::max(1, int(std::ceil(float(sw) * tw / float(W))))), oh = std::min(sh, std::max(1, int(std::ceil(float(sh) * th / float(H)))));
    while (size_t(ow) * size_t(oh) > 1800000) { ow = std::max(1, ow * 3 / 4); oh = std::max(1, oh * 3 / 4); }
    o.g = {float(sx0) / float(W), float(sy0) / float(H), float(sx1) / float(W), float(sy1) / float(H)};
    if (!o.a.cap(ow, oh)) { t.baoThieu("Thiếu bộ nhớ để mở ảnh"); return false; }
    std::memset(o.a.d.p, mat ? 0 : 255, o.a.d.n);
    // bảng tra cho ảnh một kênh
    uint8_t lut[256];
    const int vmax = bit >= 8 ? 255 : (1 << bit) - 1;
    const Gt ck = im || mat ? Gt() : t.lay(d, "Mask", v);  // khoá màu: coi như trắng
    for (int i = 0; i < 256; i++) {
      const float x = float(std::min(i, vmax)) / float(vmax);
      if (im) lut[i] = (d0 <= d1) == (i == 0) ? 255 : 0;
      else if (cs->loai == Mau::BANG) { const float a = dec.k == K_MANG ? d0 + x * (d1 - d0) : float(i); lut[i] = cs->xam(&a); }
      else if (nc == 1) { const float a = d0 + x * (d1 - d0); lut[i] = cs->xam(&a); }
      if (ck.k == K_MANG && ck.n == 2 && i >= t.o(ck, 0, v).ng() && i <= t.o(ck, 1, v).ng()) lut[i] = 255;
    }
    const bool dao = nc > 1 && dec.k == K_MANG && d0 > d1;
    Khoi hang(rb), xam{size_t(sw)};
    ThuNho tn(o.a, sw, sh);
    if (!hang || !xam || !tn.ok) return false;
    GiuLon<ThuBit> tb;
    if (nc == 1 && bit == 1 && sw >= ow * 4 && sh >= oh && (!tb.dung(o.a, sw, sh, sx0, lut[0], lut[1]) || !tb->tong)) return false;
    for (int y = 0; y < sy1; y++) {
      const int doc = docDu(*trong, hang.p, int(rb));
      if (doc < int(rb)) {
        if (doc <= 0) break;
        std::memset(hang.p + doc, 0, rb - size_t(doc));
      }
      if ((y & 31) == 0 && dungLai && dungLai()) { bo = true; return false; }
      if (y < sy0) continue;
      const uint8_t* p = hang.p;
      if (tb.p) { tb->nhan(y - sy0, p); continue; }
      uint8_t* q = xam.p;
      if (nc == 1) {
        if (bit == 8) for (int x = 0; x < sw; x++) q[x] = lut[p[sx0 + x]];
        else if (bit == 16) for (int x = 0; x < sw; x++) q[x] = lut[p[2 * (sx0 + x)]];
        else for (int x = 0, b = sx0 * bit; x < sw; x++, b += bit) q[x] = lut[p[b >> 3] >> (8 - bit - (b & 7)) & vmax];
      } else {
        int c[32];
        for (int x = 0; x < sw; x++) {
          if (bit == 8) { const uint8_t* e = p + size_t(sx0 + x) * size_t(nc); for (int k = 0; k < nc; k++) c[k] = e[k]; }
          else if (bit == 16) { const uint8_t* e = p + size_t(sx0 + x) * size_t(nc) * 2; for (int k = 0; k < nc; k++) c[k] = e[2 * k]; }
          else for (int k = 0; k < nc; k++) { const size_t b = (size_t(sx0 + x) * size_t(nc) + size_t(k)) * size_t(bit); c[k] = (p[b >> 3] >> (8 - bit - int(b & 7)) & vmax) * 255 / vmax; }
          if (dao) for (int k = 0; k < nc; k++) c[k] = 255 - c[k];
          if (cs->loai == Mau::RGB) q[x] = uint8_t(xamRgb(c[0], c[1], c[2]));
          else if (cs->loai == Mau::CMYK) q[x] = uint8_t(xamCmyk(c[0], c[1], c[2], c[3]));
          else if (cs->loai == Mau::LAB) q[x] = uint8_t(c[0]);
          else { int tg = 0; for (int k = 0; k < nc; k++) tg += c[k] * cs->lut[k]; tg /= 255; q[x] = uint8_t(tg > 255 ? 0 : 255 - tg); }
        }
      }
      tn.nhan(y - sy0, q);
    }
    if (tb.p) tb->xong(); else tn.xong();
    return true;
  }
  void anh(const Gt& d, Luong* trong, const Gt& res) override {
    if (s.cx0 >= s.cx1 || s.cy0 >= s.cy1) return;
    MaTran c = s.ctm;
    float tw = std::sqrt(c.a * c.a + c.b * c.b), th = std::sqrt(c.c * c.c + c.d * c.d);
    if (!(tw > 1e-6f) || !(th > 1e-6f) || tw > 1e6f || th > 1e6f) return;
    if (tw < 1) { c.a /= tw; c.b /= tw; tw = 1; }  // ảnh mảnh dùng làm đường kẻ
    if (th < 1) { c.c /= th; c.d /= th; th = 1; }
    const MaTran m{c.a, c.b, -c.c, -c.d, c.e + c.c, c.f + c.d};  // (u, v) với v từ trên xuống
    MaTran ng;
    if (!m.nghich(ng)) return;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int k = 0; k < 4; k++) { float X, Y; m.ap(float(k & 1), float(k >> 1), X, Y); x0 = std::min(x0, X); x1 = std::max(x1, X); y0 = std::min(y0, Y); y1 = std::max(y1, Y); }
    x0 = std::max(x0, float(s.cx0)); y0 = std::max(y0, float(s.cy0)); x1 = std::min(x1, float(s.cx1)); y1 = std::min(y1, float(s.cy1));
    if (!(x1 > x0) || !(y1 > y0)) return;
    AnhVe a, b;
    Gio g{1, 1, 0, 0};
    for (int k = 0; k < 4; k++) { float U, V; ng.ap(k & 1 ? x1 : x0, k & 2 ? y1 : y0, U, V); g.u0 = std::min(g.u0, U); g.u1 = std::max(g.u1, U); g.v0 = std::min(g.v0, V); g.v1 = std::max(g.v1, V); }
    g.u0 = std::max(g.u0, 0.f); g.v0 = std::max(g.v0, 0.f); g.u1 = std::min(g.u1, 1.f); g.v1 = std::min(g.v1, 1.f);
    a.g = b.g = g;
    const bool im = t.lay(d, "ImageMask", v).dung();
    Dich di = dichTrang(false);
    // cỡ đích tính theo cả ảnh; JPEG luôn giải cả ảnh nên trả khung về 0..1
    AnhVe tam;
    tam.g = g;
    if (!giaiNho(d, trong, res, im, tw, th, tam, 0)) {
      if (!bo) khungThieu(m, di);
      return;
    }
    a.a = static_cast<Anh&&>(tam.a);
    a.g = laJpeg(d) ? Gio{} : tam.g;
    bool coMat = false;
    if (!im && !trong) {
      Gt sm = t.lay(d, "SMask", v);
      if (sm.k != K_DONG) sm = t.lay(d, "Mask", v);
      if (sm.k == K_DONG) {
        coMat = giaiNho(sm, nullptr, res, true, tw, th, b, 1);
        if (coMat && laJpeg(sm)) b.g = Gio{};
        if (bo) return;
      }
    }
    Chuyen ch;
    if (im && s.mauTo.td()) { if (loaiMau(s.mauTo) == 2 && napMauChuyen(s.mauTo, ch)) di.ch = &ch; else di.g = 128; }
    struct Lay {  // lấy mẫu một ảnh đã giải: gần nhất khi đã thu, nội suy khi phóng to
      const Anh& a; float kx, ky, bx, by; bool ns;
      Lay(const AnhVe& o, float tw, float th) : a(o.a) {
        kx = float(a.w) / (o.g.u1 - o.g.u0); ky = float(a.h) / (o.g.v1 - o.g.v0);
        bx = -o.g.u0 * kx; by = -o.g.v0 * ky;
        ns = (kx < tw * 0.8f || ky < th * 0.8f) && !(kx * 4 < tw && ky * 4 < th);  // phóng rất to (mã QR, ảnh điểm) thì giữ cạnh sắc
      }
      int o(float u, float v) const {
        float x = u * kx + bx, y = v * ky + by;
        if (!ns) { const int X = std::min(std::max(int(x), 0), a.w - 1), Y = std::min(std::max(int(y), 0), a.h - 1); return a.d.p[size_t(Y) * size_t(a.w) + size_t(X)]; }
        x = std::min(std::max(x - 0.5f, 0.f), float(a.w - 1)); y = std::min(std::max(y - 0.5f, 0.f), float(a.h - 1));
        const int X = int(x), Y = int(y), X1 = std::min(X + 1, a.w - 1), Y1 = std::min(Y + 1, a.h - 1), fx = int((x - float(X)) * 256), fy = int((y - float(Y)) * 256);
        const uint8_t *p = a.d.p + size_t(Y) * size_t(a.w), *q = a.d.p + size_t(Y1) * size_t(a.w);
        return ((p[X] * (256 - fx) + p[X1] * fx) * (256 - fy) + (q[X] * (256 - fx) + q[X1] * fx) * fy + 32768) >> 16;
      }
    };
    const Lay la(a, tw, th);
    const Lay lb(coMat ? b : a, tw, th);
    const int X0 = std::max(s.cx0, int(std::floor(x0))), X1 = std::min(s.cx1, int(std::ceil(x1))), Y0 = std::max(s.cy0, int(std::floor(y0))), Y1 = std::min(s.cy1, int(std::ceil(y1)));
    const bool nhanh = !di.mat && di.a == 255 && !di.nhan && !coMat && !im;
    const float dau = 0.5f / tw, dav = 0.5f / th;  // mép ảnh lệch dưới nửa điểm vẫn vẽ
    for (int y = Y0; y < Y1; y++) {
      if ((y & 31) == 0 && dungLai && dungLai()) { bo = true; return; }
      uint8_t* r = ra.d.p + size_t(y) * size_t(ra.w);
      for (int x = X0; x < X1; x++) {
        float u, w;
        ng.ap(float(x) + 0.5f, float(y) + 0.5f, u, w);
        if (u < -dau || u >= 1 + dau || w < -dav || w >= 1 + dav) continue;
        const int gg = la.o(u, w);
        if (nhanh) { r[x] = uint8_t(gg); continue; }
        int c = 255;
        if (im) c = gg; else di.g = gg;
        if (coMat) c = lb.o(u, w);
        if (c) di.diem(r + x, x, y, c);
      }
    }
    catLai(a.a, 0);
    if (coMat) catLai(b.a, 1);
  }
  // Nhớ ảnh vừa giải (và mặt nạ của nó): có tệp vẽ lại một ảnh hàng chục lần trong trang.
  struct NhoAnh { uint32_t cho = 0; float tw = 0, th = 0; Gio g0, g; bool mat = false; Anh a; } nhoAnh_[2];
  uint32_t dangAnh_[2] = {0, 0};
  bool giaiNho(const Gt& d, Luong* trong, const Gt& res, bool mat, float tw, float th, AnhVe& o, int k) {
    const uint32_t cho = trong || d.k != K_DONG ? 0 : uint32_t(d.g[2 * d.n].i);
    NhoAnh& n = nhoAnh_[k];
    if (cho && tw * th < 500000) o.g = Gio{};  // ảnh nhỏ thì giải trọn để lần sau dùng lại được dù bị cắt khác
    const Gio g0 = o.g;
    if (cho && n.a && n.cho == cho && n.mat == mat && std::fabs(n.tw - tw) < 0.01f && std::fabs(n.th - th) < 0.01f && std::fabs(n.g0.u0 - g0.u0) + std::fabs(n.g0.v0 - g0.v0) + std::fabs(n.g0.u1 - g0.u1) + std::fabs(n.g0.v1 - g0.v1) < 1e-4f) {
      o.a = static_cast<Anh&&>(n.a);
      o.g = n.g;
      dangAnh_[k] = cho;
      return true;
    }
    for (int i = k; i < 2; i++) { nhoAnh_[i].a = Anh(); nhoAnh_[i].cho = 0; }
    dangAnh_[k] = 0;
    if (!giai(d, trong, res, mat, tw, th, o)) return false;
    n.tw = tw; n.th = th; n.g0 = g0; n.g = o.g; n.mat = mat; n.cho = cho;
    dangAnh_[k] = cho;
    return true;
  }
  void catLai(Anh& a, int k) { if (dangAnh_[k]) nhoAnh_[k].a = static_cast<Anh&&>(a); dangAnh_[k] = 0; }
  bool laJpeg(const Gt& d) {
    if (jpegTrong) return true;
    Gt f = t.lay(d, "Filter", v);
    if (f.k == K_MANG && f.n) f = t.o(f, f.n - 1, v);
    return f.ten("DCTDecode") || f.ten("DCT");
  }
  void khungThieu(const MaTran& m, Dich di) {  // ô xám nhạt có viền thay cho ảnh không đọc được
    Duong d;
    Diem q[4];
    m.ap(0, 0, q[0].x, q[0].y); m.ap(1, 0, q[1].x, q[1].y); m.ap(1, 1, q[2].x, q[2].y); m.ap(0, 1, q[3].x, q[3].y);
    d.them(1, q, 1); d.them(2, q + 1, 1); d.them(2, q + 2, 1); d.them(2, q + 3, 1); d.them(0, nullptr, 0);
    di.g = 232; di.a = 255; di.nhan = false;
    toDuong(d, false, di, s.cx0, s.cy0, s.cx1, s.cy1);
    di.g = 150;
    const float lw = s.lw; const uint8_t nd = s.nDash;
    s.lw = 0; s.nDash = 0;
    d.them(1, q, 1); d.them(2, q + 2, 1); d.them(1, q + 1, 1); d.them(2, q + 3, 1);
    vien(d, di);
    s.lw = lw; s.nDash = nd;
  }
};
}  // namespace

void datPhongThay(const uint8_t* a, size_t n1, const uint8_t* b, size_t n2) { g_thuong = n1 ? a : nullptr; g_nThuong = n1; g_dam = n2 ? b : nullptr; g_nDam = n2; }

void suyUnicode(Tep& t, Phong& p, Vung& v, Vung& vTam) {
  if (p.daSuy) return;
  p.daSuy = true;
  if (p.tep == TP_KHONG) return;
  Khoi d;
  if (!t.docHet(p.dongTep, vTam, d, 3000000)) return;
  auto datTen = [&](int c, const char* ten) {
    const size_t n = std::strlen(ten) + 1;
    char* s = static_cast<char*>(v.xin(n));
    if (!s) return;
    std::memcpy(s, ten, n);
    p.ten[c] = s;
    uint32_t u[2];
    if (uniCuaTen(s, u, 2) == 1 && u[0] < 65536) p.uni[c] = uint16_t(u[0]);
  };
  if (d.n > 2 && ((d.p[0] == '%' && d.p[1] == '!') || d.p[0] == 0x80)) {
    if (p.cid || !p.ten) return;
    GiuLon<Type1> f;
    if (!f.dung()) return;
    f->mo(d.p, uint32_t(d.n));
    for (int c = 0; c < 256; c++) if (!p.ten[c] && f->maHoa(c)) datTen(c, f->maHoa(c));
    return;
  }
  ThuVien tv;
  FT_Face f;
  if (!tv.mo() || FT_New_Memory_Face(tv.lib, d.p, FT_Long(d.n), 0, &f)) return;
  const BangMa bm = layBangMa(f);
  char ten[80];
  if (p.cid) {
    const uint32_t n = uint32_t(std::min<long>(f->num_glyphs, 65535));
    uint32_t* u = n && (bm.uni || (FT_HAS_GLYPH_NAMES(f) && !FT_IS_CID_KEYED(f))) ? v.xinMang<uint32_t>(n) : nullptr;
    if (u) {
      std::memset(u, 0, n * 4);
      if (bm.uni && !FT_Set_Charmap(f, bm.uni)) {
        FT_UInt g;
        FT_ULong c = FT_Get_First_Char(f, &g);
        for (uint32_t i = 0; g && i < 200000; i++) { if (g < n && !u[g] && c < 0x110000) u[g] = uint32_t(c); c = FT_Get_Next_Char(f, c, &g); }
      } else for (uint32_t g = 1; g < n; g++) { uint32_t x[2]; if (!FT_Get_Glyph_Name(f, g, ten, sizeof ten) && uniCuaTen(ten, x, 2) == 1) u[g] = x[0]; }
      p.uniGid = u; p.nUniGid = n;
    }
  } else if (p.ten) {
    for (uint32_t c = 0; c < 256; c++) {
      if (p.ten[c] || p.uni[c]) continue;
      FT_UInt g = traMa(f, bm.rieng, c);
      if (!g) g = traMa(f, bm.sym, c);
      if (!g) g = traMa(f, bm.sym, 0xF000 + c);
      if (!g) g = traMa(f, bm.mac, c);
      if (!g) continue;
      if (FT_HAS_GLYPH_NAMES(f) && !FT_Get_Glyph_Name(f, g, ten, sizeof ten)) {
        uint32_t x[2];
        if (uniCuaTen(ten, x, 2)) { datTen(int(c), ten); continue; }
      }
      if (bm.mac && traMa(f, bm.mac, c)) p.uni[c] = MA_MAC[c];
    }
  }
  FT_Done_Face(f);
}

bool veTrangPdf(Than& t, int i, Anh& ra, int rong, float x0, float y0, float x1, float y1, bool (*dungLai)()) {
  t.tep.canhBao.clear();
  auto kep01 = [](float f) { return f >= 0 ? f <= 1 ? f : 1.f : 0.f; };
  x0 = kep01(x0); y0 = kep01(y0); x1 = kep01(x1); y1 = kep01(y1);
  if (rong < 1 || rong > 4096 || !(x1 > x0) || !(y1 > y0)) return false;
  delete t.sau;  // trang chữ chạy sẵn không cần nữa, nhường bộ nhớ
  t.sau = nullptr;
  Vung v(1536 << 10);
  Trang tr;
  if (!t.moTrang(i, tr, v)) return false;
  float w, h;
  MaTran m;
  t.khung(tr, w, h, m);
  const float tl = float(rong) / ((x1 - x0) * w);
  const float caoF = (y1 - y0) * h * tl + 0.5f;
  int cao = caoF > 8192 ? 8192 : std::max(1, int(caoF));
  if (int64_t(rong) * cao > 3000000) cao = std::max(1, 3000000 / rong);
  if (!ra.cap(rong, cao)) return false;
  std::memset(ra.d.p, 255, ra.d.n);
  m = nhan(m, MaTran{tl, 0, 0, tl, -x0 * w * tl, -y0 * h * tl});
  t.bp.donNeuDay();
  GiuLon<MayVe> may;
  if (!may.dung(t.tep, t.bp, v, ra) || !may->batDau()) return false;
  may->dungLai = dungLai;
  may->ocTat = &t.ocTat;
  may->chayTrang(tr.d, tr.res, m);
  if (!may->bo) may->chuThich(tr.d);
  return !may->bo;
}

}  // namespace pdf
}  // namespace kg
