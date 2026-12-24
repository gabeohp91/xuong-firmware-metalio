// Rút chữ: gom ký tự thành dòng, nhận cột và bảng, nối dòng thành đoạn văn để xếp lại.
#include "kg_pdf_noi.h"

#include <algorithm>

namespace kg {
namespace pdf {
namespace {
struct Ghep { uint16_t goc, dau, ra; };
const Ghep GHEP[] = {
#include "bang_dau.inc"
};
uint32_t ghep1(uint32_t a, uint32_t d) {
  for (const Ghep& g : GHEP) if (g.goc == a && g.dau == d) return g.ra;
  return 0;
}
const Ghep* tach1(uint32_t c) {
  for (const Ghep& g : GHEP) if (g.ra == c) return &g;
  return nullptr;
}
// Dấu đứng riêng (có bề rộng) mà TeX và vài phần mềm đặt đè lên chữ.
uint32_t dauRoi(uint32_t c) {
  switch (c) {
    case 0x60: return 0x300; case 0xB4: return 0x301; case 0x5E: case 0x2C6: return 0x302; case 0x7E: case 0x2DC: return 0x303;
    case 0xAF: return 0x304; case 0x2D8: return 0x306; case 0x2D9: return 0x307; case 0xA8: return 0x308; case 0x2DA: return 0x30A;
    case 0x2DD: return 0x30B; case 0x2C7: return 0x30C; case 0xB8: return 0x327;
    default: return 0;
  }
}
inline bool laSo(uint32_t c) { return c >= '0' && c <= '9'; }
inline bool laThuong(uint32_t c) {
  return (c >= 'a' && c <= 'z') || (c >= 0xDF && c <= 0xFF && c != 0xF7) || (((c >= 0x100 && c < 0x138) || (c >= 0x1EA0 && c < 0x1EFA)) && (c & 1)) || c == 0x1A1 || c == 0x1B0;
}
inline bool laChu(uint32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c < 0x250 && c != 0xD7 && c != 0xF7) || (c >= 0x370 && c < 0x590) || (c >= 0x1E00 && c < 0x2000); }
inline bool laHan(uint32_t c) { return (c >= 0x2E80 && c < 0xA000) || (c >= 0xF900 && c < 0xFB00) || (c >= 0xFF00 && c < 0xFFF0) || c >= 0x20000; }
inline bool laDauMuc(uint32_t c) {
  return c == 0x2022 || c == 0x25CF || c == 0x25CB || c == 0x25A0 || c == 0x25AA || c == 0x25AB || c == 0x25E6 || c == 0x2023 || c == 0x25C6 || c == 0x25C7 ||
         c == 0x25BA || c == 0x27A2 || c == 0x2713 || c == 0x2714 || c == 0x25A1 || c == 0x2756 || c == 0x27A4;
}
}  // namespace

uint32_t ghepDau(uint32_t a, uint32_t d) {
  if (a == 0x131) a = 'i';  // i không chấm của TeX
  if (d == 0x340) d = 0x300;
  if (d == 0x341) d = 0x301;
  if (const uint32_t r = ghep1(a, d)) return r;
  // dấu thanh tới trước dấu mũ: tách ra rồi ghép theo thứ tự kia
  if (const Ghep* t = tach1(a)) {
    const uint32_t b = ghep1(t->goc, d);
    if (b) return ghep1(b, t->dau);
  }
  return 0;
}
void themUtf8(std::string& s, uint32_t c) {
  if (c < 0x80) s += char(c);
  else if (c < 0x800) { s += char(0xC0 | c >> 6); s += char(0x80 | (c & 63)); }
  else if (c < 0x10000) { s += char(0xE0 | c >> 12); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); }
  else { s += char(0xF0 | (c >> 18 & 7)); s += char(0x80 | (c >> 12 & 63)); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); }
}
void chuoiPdf(const Gt& g, std::string& ra) {
  ra.clear();
  if (g.k != K_CHUOI) return;
  const uint8_t* p = reinterpret_cast<const uint8_t*>(g.s);
  const uint32_t n = g.n < 2000 ? g.n : 2000;
  uint32_t cho = 0;  // ký tự chờ ghép dấu
  auto them = [&](uint32_t c) {
    if (c >= 0x300 && c < 0x370 && cho) { if (const uint32_t r = ghepDau(cho, c)) { cho = r; return; } }
    if (c < 32 || c == 0xA0 || (c >= 0x7F && c < 0xA0)) c = ' ';
    if (c == 0xFEFF || c == 0x200B) return;
    if (cho) themUtf8(ra, cho);
    cho = c == ' ' && (cho == ' ' || (!cho && ra.empty())) ? (cho ? ' ' : 0) : c;
    if (cho == ' ' && !ra.empty() && ra.back() == ' ') ra.pop_back();
  };
  if (n >= 2 && ((p[0] == 0xFE && p[1] == 0xFF) || (p[0] == 0xFF && p[1] == 0xFE))) {
    const int h = p[0] == 0xFE ? 0 : 1;
    for (uint32_t i = 2; i + 1 < n; i += 2) {
      uint32_t u = uint32_t(p[i + uint32_t(h)]) << 8 | p[i + 1 - uint32_t(h)];
      if (u == 0x1B) { do i += 2; while (i + 1 < n && !(p[i] == 0 && p[i + 1] == 0x1B)); continue; }  // mã ngôn ngữ
      if (u >= 0xD800 && u < 0xDC00 && i + 3 < n) { const uint32_t l = uint32_t(p[i + 2 + uint32_t(h)]) << 8 | p[i + 3 - uint32_t(h)]; if (l >= 0xDC00 && l < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (l - 0xDC00); i += 2; } }
      if (u >= 0xD800 && u < 0xE000) u = 0xFFFD;
      them(u);
    }
  } else {
    // UTF-8 nếu hợp lệ và có byte cao, không thì PDFDocEncoding
    uint32_t i = n >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF ? 3 : 0;
    bool u8 = true;
    for (uint32_t j = i; j < n && u8;) {
      const uint8_t c = p[j];
      const uint32_t k = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
      if (!k || (j + k > n && g.n <= n)) { u8 = false; break; }
      for (uint32_t q = 1; q < k && j + q < n; q++) if ((p[j + q] & 0xC0) != 0x80) u8 = false;
      j += k;
    }
    static const uint16_t PD[] = {0x2022, 0x2020, 0x2021, 0x2026, 0x2014, 0x2013, 0x192, 0x2044, 0x2039, 0x203A, 0x2212, 0x2030, 0x201E, 0x201C, 0x201D, 0x2018,
                                  0x2019, 0x201A, 0x2122, 0xFB01, 0xFB02, 0x141, 0x152, 0x160, 0x178, 0x17D, 0x131, 0x142, 0x153, 0x161, 0x17E, 0x20, 0x20AC};
    while (i < n) {
      uint32_t c = p[i++];
      if (u8 && c >= 0x80) {
        const int k = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
        if (i + uint32_t(k) > n) break;
        c &= uint32_t(0x3F >> k);
        for (int q = 0; q < k; q++) c = c << 6 | (p[i++] & 63);
      } else if (!u8 && c >= 0x80 && c <= 0xA0) c = PD[c - 0x80];
      them(c);
    }
  }
  if (cho && cho != ' ') themUtf8(ra, cho);
  while (!ra.empty() && ra.back() == ' ') ra.pop_back();
}

namespace {
// ================================================================ máy rút chữ
class MayChu : public May {
 public:
  TrangChu& tc;
  int soVe = 0;
  MayChu(Tep& te, BoPhong& b, Vung& vu, TrangChu& c) : May(te, b, vu), tc(c) {}

 protected:
  void kyTu(Phong& p, uint32_t ma, uint32_t cid, const MaTran& m, float rong, const Gt&) override {
    if (dauTrang > 0 || tc.ky.n >= KY_MAX) return;
    uint32_t u[8];
    int k = p.unicode(ma, cid, u, 8);
    if (!k && !p.daSuy && p.tep != TP_KHONG) { suyUnicode(t, p, bp.v, v); k = p.unicode(ma, cid, u, 8); }
    if (!k) {
      tc.khongRo++;
      if (p.cid || ma < 33 || ma > 126) return;
      u[0] = ma; k = 1;  // phông thiếu bảng mã: đoán là ASCII
    }
    Ky y;
    float co = std::sqrt(m.c * m.c + m.d * m.d);
    if (p.t3) { co *= std::fabs(p.fm.d) * 1000.f; if (!(co > 2 && co < 300)) co = 10; }
    if (!(co > 0.5f) || !(co < 2000)) return;
    const float ax = m.a, ay = m.b, fa = std::fabs(ax), fb = std::fabs(ay);
    const int h = fb <= 0.18f * fa ? (ax >= 0 ? 0 : 2) : fa <= 0.18f * fb ? (ay > 0 ? 1 : 3) : 4;
    const float X = m.e, Y = m.f;
    if (!(X > -10 && X < tc.w + 10 && Y > -10 && Y < tc.h + 10)) return;
    float x = X, yy = Y;
    if (h == 1) { x = Y; yy = -X; } else if (h == 2) { x = -X; yy = -Y; } else if (h == 3) { x = -Y; yy = X; }
    float w = rong * std::sqrt(ax * ax + ay * ay);
    if (!(w >= 0 && w < 5000)) w = 0;
    y.y = yy; y.co = co; y.huong = uint32_t(h);
    y.dam = p.dam || s.tmode == 2; y.nghieng = p.nghieng;
    for (int i = 0; i < k; i++) {
      const float a = x + w * float(i) / float(k);
      them(u[i], a, x + w * float(i + 1) / float(k), y);
    }
  }
  void them(uint32_t c, float x0, float x1, Ky& y) {
    static const char* const LIG[] = {"ff", "fi", "fl", "ffi", "ffl", "st", "st"};
    if (c >= 0xFB00 && c <= 0xFB06) {
      const char* l = LIG[c - 0xFB00];
      const float n = float(std::strlen(l));
      for (int i = 0; l[i]; i++) them(uint8_t(l[i]), x0 + (x1 - x0) * float(i) / n, x0 + (x1 - x0) * float(i + 1) / n, y);
      return;
    }
    if (c == 0xA0 || c == 9 || (c >= 0x2000 && c <= 0x200A) || c == 0x202F || c == 0x3000) c = ' ';
    if (c >= 0xF020 && c <= 0xF0FF) {  // vùng riêng của phông Symbol, Wingdings
      switch (c) {
        case 0xF0B7: case 0xF06C: case 0xF09F: c = 0x2022; break;
        case 0xF0A7: case 0xF06E: c = 0x25AA; break;
        case 0xF0D8: case 0xF0E8: c = 0x27A2; break;
        case 0xF0FC: c = 0x2713; break;
        case 0xF076: c = 0x2756; break;
        case 0xF0E0: c = 0x2192; break;
        case 0xF02D: c = '-'; break;
        default: c = 0x2022;
      }
    }
    if (c < 32 || (c >= 0x7F && c < 0xA0) || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || c == 0xFEFF || c == 0xFFFD || c >= 0x110000 || (c >= 0xE000 && c < 0xF900)) { if (c != 10 && c != 13) tc.khongRo++; return; }
    Ky* tr = tc.ky.n ? &tc.ky.cuoi() : nullptr;
    if (tr && tr->huong == y.huong && std::fabs(tr->y - y.y) < y.co) {
      if (c >= 0x300 && c < 0x370) {
        const uint32_t r = std::fabs(x0 - tr->x1) < 1.5f * y.co ? ghepDau(tr->cp, c) : 0;
        if (r) { tr->cp = r; return; }
      } else if (const uint32_t d = dauRoi(c)) {
        const float g = (x0 + x1) / 2;
        if (laChu(tr->cp) && g > tr->x0 && g < tr->x1) if (const uint32_t r = ghepDau(tr->cp, d)) { tr->cp = r; return; }
      } else if (laChu(c)) {
        if (const uint32_t d2 = dauRoi(tr->cp)) {
          const float g = (tr->x0 + tr->x1) / 2;
          if (g > x0 && g < x1) if (const uint32_t r = ghepDau(c, d2)) { tr->cp = r; tr->x0 = x0; tr->x1 = x1; tr->y = y.y; tr->co = y.co; return; }
        }
      }
    }
    y.cp = c; y.x0 = x0; y.x1 = x1;
    tc.ky.them(y);
  }
  void anh(const Gt&, Luong*, const Gt&) override {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i = 0; i < 4; i++) {
      float X, Y;
      s.ctm.ap(float(i & 1), float(i >> 1), X, Y);
      x0 = std::min(x0, X); x1 = std::max(x1, X); y0 = std::min(y0, Y); y1 = std::max(y1, Y);
    }
    x0 = std::max(x0, 0.f); y0 = std::max(y0, 0.f); x1 = std::min(x1, tc.w); y1 = std::min(y1, tc.h);
    if (x1 > x0 && y1 > y0) tc.dtAnh += (x1 - x0) * (y1 - y0) / (tc.w * tc.h);
    if (tc.dtAnh > 0.005f) tc.coHinh = true;
  }
  void veDuong(bool, bool, bool) override { if (++soVe >= 3) tc.coHinh = true; }
};

bool chayChu(Than& t, int i, TrangChu& tc) {
  tc.trang = -1;
  Vung v(1536 << 10);
  Trang tr;
  if (!t.moTrang(i, tr, v)) return false;
  MaTran m;
  t.khung(tr, tc.w, tc.h, m);
  t.bp.donNeuDay();
  GiuLon<MayChu> may;
  if (!may.dung(t.tep, t.bp, v, tc)) return false;
  may->ocTat = &t.ocTat;
  may->chayTrang(tr.d, tr.res, m);
  tc.ky.gon();
  tc.trang = i;
  return true;
}

// ================================================================ dòng
struct Manh {              // khúc chữ liền nhau trên một dòng
  float x0, x1, y, co;
  uint32_t a, b;           // khoảng trong TrangChu::ky
  int32_t tiep;            // khúc nối sau, -1 là hết
  uint32_t n;              // số ký tự khác khoảng trắng của cả chuỗi khúc
  bool dau;                // đứng đầu chuỗi
  bool dam;                // vẽ hai lần đè nhau để giả đậm
};
using MM = Mang<Manh>;
using MI = Mang<uint32_t>;

void gomManh(const TrangChu& tc, uint32_t huong, MM& m) {
  bool mo = false;
  for (uint32_t i = 0; i < tc.ky.n; i++) {
    const Ky& k = tc.ky[i];
    if (k.huong != huong) { mo = false; continue; }
    const bool trang = k.cp == ' ';
    if (mo) {
      Manh& f = m.cuoi();
      const float co = std::max(f.co, k.co), dy = std::fabs(k.y - f.y), g = k.x0 - f.x1;
      const float tl = k.co / f.co;
      const bool cungDong = dy <= 0.25f * co || (dy < 0.6f * co && ((tl < 0.85f && tl > 0.4f) || (tl > 1.18f && tl < 2.5f)));
      // sau khoảng trắng, chỗ hở tính từ mép khoảng trắng
      const Ky& tr = tc.ky[i - 1];
      const float gt = k.x0 - tr.x1;
      if (cungDong && std::min(g, gt) < co && g > -0.6f * co) {
        if (!trang) {
          f.x1 = std::max(f.x1, k.x1); f.x0 = std::min(f.x0, k.x0); f.b = i + 1; f.n++;
          if (k.co > f.co * 1.15f) { f.co = k.co; f.y = k.y; }
        }
        continue;
      }
      mo = false;
    }
    if (trang || m.n >= 20000) continue;
    if (!m.them(Manh{k.x0, k.x1, k.y, k.co, i, i + 1, -1, 1, true, false})) return;
    mo = true;
  }
}
// Xếp theo dòng, nối các khúc gần nhau cùng dòng; trả danh sách khúc đầu chuỗi xếp từ trên xuống.
void gopManh(const TrangChu& tc, MM& m, MI& dau) {
  MI o;
  for (uint32_t i = 0; i < m.n; i++) if (!o.them(i)) return;
  std::sort(o.p, o.p + o.n, [&](uint32_t a, uint32_t b) { return m[a].y != m[b].y ? m[a].y < m[b].y : m[a].x0 < m[b].x0; });
  for (uint32_t i = 0; i < o.n;) {
    uint32_t j = i + 1;
    while (j < o.n && m[o[j]].y - m[o[i]].y < 0.3f * std::min(m[o[i]].co, m[o[j]].co)) j++;
    std::sort(o.p + i, o.p + j, [&](uint32_t a, uint32_t b) { return m[a].x0 != m[b].x0 ? m[a].x0 < m[b].x0 : a < b; });
    uint32_t cu = o[i], goc = o[i];  // khúc cuối chuỗi, khúc đầu chuỗi
    for (uint32_t k = i + 1; k < j; k++) {
      const uint32_t x = o[k];
      Manh &g = m[goc], &e = m[x];
      const float co = std::max(g.co, e.co);
      const Manh& c = m[cu];
      if (e.x0 - c.x0 < 0.3f * co && std::fabs(e.y - c.y) < 0.2f * co && std::fabs(e.x1 - c.x1) < 0.3f * co && e.n == c.n && tc.ky[e.a].cp == tc.ky[c.a].cp) {
        g.dam = true; e.dau = false;  // cùng chữ in đè: giả đậm
        continue;
      }
      if (e.x0 - g.x1 < co && e.x0 - g.x1 > -0.6f * co && std::min(g.co, e.co) > 0.55f * co) {
        m[cu].tiep = int32_t(x); e.dau = false;
        g.x1 = std::max(g.x1, e.x1); g.n += e.n;
        if (e.co > g.co) { g.co = e.co; g.y = e.y; }
        cu = x;
      } else cu = goc = x;
    }
    i = j;
  }
  for (uint32_t i = 0; i < o.n; i++) if (m[o[i]].dau) dau.them(o[i]);
  std::sort(dau.p, dau.p + dau.n, [&](uint32_t a, uint32_t b) { return m[a].y != m[b].y ? m[a].y < m[b].y : m[a].x0 < m[b].x0; });
}

// ---------------------------------------------------------------- đầu trang, chân trang
uint32_t bamKhuc(const TrangChu& tc, const MM& m, uint32_t d, uint32_t h, bool& chiSo, uint32_t& so) {
  bool trongSo = false;
  for (int32_t k = int32_t(d); k >= 0; k = m[uint32_t(k)].tiep)
    for (uint32_t i = m[uint32_t(k)].a; i < m[uint32_t(k)].b; i++) {
      uint32_t c = tc.ky[i].cp;
      if (c == ' ') continue;
      if (laSo(c)) { so = so < 100000 ? so * 10 + c - '0' : so; if (trongSo) continue; trongSo = true; c = '#'; }
      else { trongSo = false; if (c != '-' && c != 0x2013 && c != 0x2014 && c != '|' && c != '/') chiSo = false; }
      h = (h ^ c) * 16777619u;
    }
  return h;
}
struct HangBien { uint32_t bam; float y; uint32_t a, b; bool chiSo; uint32_t so; };  // một hàng ở mép: khoảng trong danh sách đầu chuỗi
int hangBien(const TrangChu& tc, const MM& m, const MI& d, HangBien r[4]) {
  // hai hàng đầu và hai hàng cuối
  int n = 0;
  auto lay = [&](uint32_t a, uint32_t b) {
    HangBien h{2166136261u, m[d[a]].y, a, b, true, 0};
    for (uint32_t i = a; i < b; i++) h.bam = bamKhuc(tc, m, d[i], h.bam, h.chiSo, h.so);
    r[n++] = h;
  };
  uint32_t i = 0, j = d.n;
  for (int k = 0; k < 2 && i < d.n; k++) {
    uint32_t e = i + 1;
    while (e < d.n && m[d[e]].y - m[d[i]].y < 0.3f * m[d[i]].co) e++;
    lay(i, e);
    i = e;
  }
  while (n < 2) r[n++] = HangBien{0, 0, 0, 0, false, 0};
  for (int k = 0; k < 2 && j > i; k++) {
    uint32_t e = j - 1;
    while (e > i && m[d[j - 1]].y - m[d[e - 1]].y < 0.3f * m[d[j - 1]].co) e--;
    lay(e, j);
    j = e;
  }
  while (n < 4) r[n++] = HangBien{0, 0, 0, 0, false, 0};
  return n;
}
uint32_t huongChinh(const TrangChu& tc, uint32_t dem[5]) {
  for (int i = 0; i < 5; i++) dem[i] = 0;
  for (uint32_t i = 0; i < tc.ky.n; i++) if (tc.ky[i].cp != ' ') dem[tc.ky[i].huong < 5 ? tc.ky[i].huong : 4]++;
  uint32_t h = 0;
  for (uint32_t i = 1; i < 5; i++) if (dem[i] > dem[h]) h = i;
  return h;
}
void dauCua(const TrangChu& tc, DauTrang& d) {
  d = DauTrang();
  uint32_t dem[5];
  MM m; MI dau;
  gomManh(tc, huongChinh(tc, dem), m);
  gopManh(tc, m, dau);
  d.trang = tc.trang;
  if (!dau.n) return;
  HangBien r[4];
  hangBien(tc, m, dau, r);
  for (int i = 0; i < 4; i++) { d.dau[i] = r[i].bam; d.y[i] = r[i].y; }
}

// ---------------------------------------------------------------- cột
struct Muc { uint32_t m; uint32_t cot; };
class ChiaCot {
 public:
  const MM& m;
  Mang<Muc> ra;
  uint32_t cot = 0;
  explicit ChiaCot(const MM& mm) : m(mm) {}
  void chia(uint32_t* o, uint32_t n, int sau) {
    if (!n) return;
    float X0 = 1e9f, X1 = -1e9f;
    for (uint32_t i = 0; i < n; i++) { X0 = std::min(X0, m[o[i]].x0); X1 = std::max(X1, m[o[i]].x1); }
    const float o1 = std::max((X1 - X0) / 256.f, 0.5f);
    uint32_t i = 0;
    cot++;
    while (i < n) {
      if (sau >= 4 || m[o[i]].x1 - m[o[i]].x0 > 0.6f * (X1 - X0)) { ra.them({o[i++], cot}); continue; }
      uint32_t bit[8] = {}, j = i, cuoi = i;
      float khe = 0;   // giữa khe tốt nhất của đoạn đang xét
      for (; j < n; j++) {
        const Manh& f = m[o[j]];
        uint32_t moi[8];
        std::memcpy(moi, bit, sizeof moi);
        int a = int((f.x0 - X0) / o1), b = int((f.x1 - X0) / o1);
        a = std::min(std::max(a, 0), 255); b = std::min(std::max(b, a), 255);
        for (int k = a; k <= b; k++) moi[k >> 5] |= 1u << (k & 31);
        // khe rộng nhất nằm giữa hai phần có chữ
        const int can = std::max(2, int(0.9f * f.co / o1) - 1);
        int tot = 0, vt = 0, dai = 0; bool co = false;
        for (int k = 0; k < 256; k++) {
          if (moi[k >> 5] >> (k & 31) & 1) { if (co && dai > tot) { tot = dai; vt = k - dai / 2; } co = true; dai = 0; }
          else dai++;
        }
        if (tot >= can) { khe = X0 + float(vt) * o1; cuoi = j + 1; }
        else if (khe > 0 || j - i > 12) break;
        std::memcpy(bit, moi, sizeof bit);
      }
      if (khe > 0 && laCot(o + i, cuoi - i, khe)) {
        Mang<uint32_t> t;
        const uint32_t nz = cuoi - i;
        if (t.danh(nz)) {
          for (uint32_t k = 0; k < nz; k++) if (giua(o[i + k]) < khe) t.them(o[i + k]);
          const uint32_t nT = t.n;
          for (uint32_t k = 0; k < nz; k++) if (giua(o[i + k]) >= khe) t.them(o[i + k]);
          chia(t.p, nT, sau + 1);
          chia(t.p + nT, nz - nT, sau + 1);
          cot++;
          i = cuoi;
          continue;
        }
      }
      // đoạn ngắn có thể chỉ là dòng giữa trang chen vào đầu hai cột: nhích một khúc rồi xét lại
      if (khe > 0 && cuoi - i > 24) while (i < cuoi) ra.them({o[i++], cot});
      else ra.them({o[i++], cot});
    }
  }
 private:
  float giua(uint32_t k) const { return (m[k].x0 + m[k].x1) / 2; }
  // Hai bên khe là hai cột văn xuôi, hay chỉ là các ô của một bảng?
  bool laCot(const uint32_t* o, uint32_t n, float khe) const {
    float a[2] = {1e9f, 1e9f}, b[2] = {-1e9f, -1e9f};
    uint32_t sl[2] = {}, ky[2] = {}, day[2] = {}, thang = 0;
    for (uint32_t i = 0; i < n; i++) {
      const Manh& f = m[o[i]];
      const int c = giua(o[i]) >= khe;
      a[c] = std::min(a[c], f.x0); b[c] = std::max(b[c], f.x1); sl[c]++; ky[c] += f.n;
    }
    if (sl[0] < 3 || sl[1] < 3) return false;
    for (uint32_t i = 0; i < n; i++) {
      const Manh& f = m[o[i]];
      const int c = giua(o[i]) >= khe;
      if (f.x1 - f.x0 > 0.7f * (b[c] - a[c])) day[c]++;
      if (c) continue;
      for (uint32_t k = i > 6 ? i - 6 : 0; k < n && k < i + 7; k++)  // có khúc bên kia nằm cùng dòng gốc?
        if (giua(o[k]) >= khe && std::fabs(m[o[k]].y - f.y) < 0.15f * f.co) { thang++; break; }
    }
    const uint32_t it = std::min(sl[0], sl[1]);
    if (thang * 2 < it) return true;
    const bool dai0 = ky[0] >= 15 * sl[0], dai1 = ky[1] >= 15 * sl[1];
    for (int c = 0; c < 2; c++) if (sl[c] >= 5 && ky[c] >= 30 * sl[c] && day[c] * 10 >= sl[c] * 7) return true;  // một bên đặc văn xuôi, bên kia là mã hay hình
    return dai0 && dai1 && day[0] * 10 >= sl[0] * 4 && day[1] * 10 >= sl[1] * 4;
  }
};

// ---------------------------------------------------------------- hàng và đoạn
struct Hang { float x0, x1, y, co, tu1; uint32_t a, b, n, dam; int o; };  // a..b: khoảng trong ChiaCot::ra; tu1: rộng của từ đầu

class DungDoan {
 public:
  const TrangChu& tc;
  const MM& m;
  const Mang<Muc>& mu;
  std::vector<Doan>& ra;
  float than;  // cỡ chữ thân bài
  DungDoan(const TrangChu& t, const MM& mm, const Mang<Muc>& u, std::vector<Doan>& r, float th) : tc(t), m(mm), mu(u), ra(r), than(th) {}

  void cot(uint32_t* o, uint32_t a, uint32_t b) {  // o: thứ tự các mục của cột, sẽ xếp lại theo hàng
    Mang<Hang> h;
    for (uint32_t i = a; i < b;) {
      uint32_t j = i + 1;
      float co = kh(o[i]).co, y = kh(o[i]).y;
      while (j < b) {
        const Manh& f = kh(o[j]);
        const float d = f.y - y;
        // chỉ số trên, dưới nhỏ hơn hẳn thì cho lệch nhiều hơn
        if (d < 0.35f * std::min(co, f.co) || (d < 0.55f * std::max(co, f.co) && std::min(co, f.co) < 0.8f * std::max(co, f.co))) { if (f.co > co) { co = f.co; y = f.y; } j++; }
        else break;
      }
      std::sort(o + i, o + j, [&](uint32_t p, uint32_t q) { return kh(p).x0 < kh(q).x0; });
      Hang r{1e9f, -1e9f, y, co, 0, i, j, 0, 0, 1};
      float x1 = -1e9f;
      for (uint32_t k = i; k < j; k++) {
        const Manh& f = kh(o[k]);
        if (x1 > -1e8f && f.x0 - x1 > 1.8f * co) r.o++;
        x1 = std::max(x1, f.x1);
        r.x0 = std::min(r.x0, f.x0); r.x1 = std::max(r.x1, f.x1); r.n += f.n;
        for (int32_t q = int32_t(mu[o[k]].m); q >= 0; q = m[uint32_t(q)].tiep)
          for (uint32_t c = m[uint32_t(q)].a; c < m[uint32_t(q)].b; c++) if (tc.ky[c].cp != ' ' && (tc.ky[c].dam || f.dam)) r.dam++;
      }
      r.tu1 = tuDau(kh(o[i]));
      if (!h.them(r)) break;
      i = j;
    }
    if (!h.n) return;
    o_ = o;
    float L = 1e9f, R = -1e9f;
    for (uint32_t i = 0; i < h.n; i++) { L = std::min(L, h[i].x0); R = std::max(R, h[i].x1); }
    // khoảng cách dòng quen thuộc, tính theo cỡ chữ
    float gian = 1.25f;
    {
      Mang<float> g;
      for (uint32_t i = 1; i < h.n; i++) { const float d = (h[i].y - h[i - 1].y) / std::max(h[i].co, h[i - 1].co); if (d > 0.7f && d < 2.6f) g.them(d); }
      if (g.n) { std::sort(g.p, g.p + g.n); gian = g[g.n > 4 ? g.n * 2 / 5 : 0]; }
    }
    uint32_t i = 0;
    while (i < h.n) {
      // bảng: từ hai hàng nhiều ô liền nhau
      if (h[i].o >= 2 && ((i + 1 < h.n && h[i + 1].o >= 2) || (i && h[i - 1].o >= 2 && bang_))) { bang_ = true; doan(h, i, i + 1, L, R, true); i++; continue; }
      bang_ = false;
      uint32_t j = i + 1;
      while (j < h.n && !(h[j].o >= 2 && j + 1 < h.n && h[j + 1].o >= 2) && noi(h, i, j, L, R, gian)) j++;
      doan(h, i, j, L, R, false);
      i = j;
    }
  }

 private:
  uint32_t* o_ = nullptr;
  bool bang_ = false;
  const Manh& kh(uint32_t i) const { return m[mu[i].m]; }
  float tuDau(const Manh& f) const {
    for (uint32_t c = f.a + 1; c < f.b; c++) if (tc.ky[c].cp == ' ' || tc.ky[c].x0 - tc.ky[c - 1].x1 > 0.2f * f.co) return tc.ky[c - 1].x1 - f.x0;
    return tc.ky[f.b - 1].x1 - f.x0;
  }
  uint32_t kyDau(const Hang& h, uint32_t i) const {  // ký tự thứ i của hàng, 0 nếu hết khúc đầu
    const Manh& f = kh(o_[h.a]);
    return f.a + i < f.b ? tc.ky[f.a + i].cp : 0;
  }
  uint32_t kyCuoi(const Hang& h) const {
    int32_t q = int32_t(mu[o_[h.b - 1]].m);
    while (m[uint32_t(q)].tiep >= 0) q = m[uint32_t(q)].tiep;
    return tc.ky[m[uint32_t(q)].b - 1].cp;
  }
  bool danhSo(const Hang& h) const {  // "1." "12)" "a)" "(b)" "IV." "1.2"
    uint32_t i = kyDau(h, 0) == '(' ? 1 : 0, k = 0;
    const uint32_t c0 = kyDau(h, i);
    if (laSo(c0)) while (laSo(kyDau(h, i))) { i++; k++; }
    else if (c0 == 'I' || c0 == 'V' || c0 == 'X') while (kyDau(h, i) == 'I' || kyDau(h, i) == 'V' || kyDau(h, i) == 'X') { i++; k++; }
    else if (laThuong(c0)) { i++; k++; }
    if (!k || k > 4) return false;
    const uint32_t c = kyDau(h, i);
    return c == ')' || (c == '.' && kyDau(h, i + 1) != 0 && !(laThuong(kyDau(h, i + 1)) && laThuong(c0)));
  }
  bool gach(const Hang& h) const {  // "- chữ", "+ chữ"
    const uint32_t c = kyDau(h, 0);
    if (c != '-' && c != 0x2013 && c != 0x2014 && c != '+' && c != '*') return false;
    const uint32_t d = kyDau(h, 1);
    if (d == ' ') return true;
    const Manh& f = kh(o_[h.a]);
    return f.a + 1 < f.b ? tc.ky[f.a + 1].x0 - tc.ky[f.a].x1 > 0.15f * h.co : h.b > h.a + 1;
  }
  bool noi(const Mang<Hang>& h, uint32_t a, uint32_t j, float L, float R, float gian) const {
    const Hang &p = h[j - 1], &c = h[j], &d = h[a];
    const float co = std::max(p.co, c.co), dy = c.y - p.y;
    if (dy > std::max(gian * 1.3f, gian + 0.22f) * co || std::fabs(c.co - p.co) > 0.12f * co) return false;
    const uint32_t k0 = kyDau(c, 0);
    if (laDauMuc(k0)) return false;
    const bool to = c.co > than * 1.12f, giuaP = std::fabs((p.x0 + p.x1) - (L + R)) < 0.05f * (R - L), giuaC = std::fabs((c.x0 + c.x1) - (L + R)) < 0.05f * (R - L);
    const bool damP = p.dam * 10 >= p.n * 9, damC = c.dam * 10 >= c.n * 9;
    const uint32_t kc = kyCuoi(p);
    const bool noiGach = kc == '-' || kc == 0xAD || kc == 0x2010;
    if (to || (damP && damC && p.n < 90 && (p.x1 - p.x0) > 0.5f * (R - L) && !danhSo(c))) {  // tiêu đề nhiều dòng
      if (damP != damC || danhSo(c)) return false;
      return (p.x1 - p.x0) > 0.5f * (R - L) && (std::fabs(p.x0 - c.x0) < 3 * co || (giuaP && giuaC));
    }
    if (damP != damC && (damP || p.dam == 0) && (p.x1 < R - 2 * co)) return false;
    // dòng trước còn chỗ cho từ đầu của dòng này: đã xuống dòng có chủ ý
    if (!noiGach && p.x1 + 0.25f * co + c.tu1 < R - 0.8f * co) return false;
    if (gach(c) && (kc == '.' || kc == ';' || kc == ':' || kc == ',' || kc == '!' || kc == '?' || kc == 0x201D || kc == 0x2026)) return false;
    const float tho = 0.7f * co;
    if (j - a >= 2) {
      const float x = h[a + 1].x0;
      if (c.x0 > x + tho || c.x0 < x - tho) return false;
    } else if (c.x0 > d.x0 + tho) {
      // thụt vào so với dòng đầu: treo sau dấu mục, hay đoạn mới thụt đầu dòng?
      if (!laDauMuc(kyDau(d, 0)) && !gach(d) && !danhSo(d) && (j + 1 >= h.n || h[j + 1].x0 < c.x0 - tho)) return false;
    }
    if (danhSo(c) && danhSo(d) && std::fabs(c.x0 - d.x0) < tho) return false;
    return true;
  }

  // Chép chữ của một chuỗi khúc vào s, thêm khoảng trắng ở chỗ hở.
  void chep(uint32_t dau, std::string& s, bool coKieu, bool& dam, bool& ngh, uint32_t& truoc) const {
    const bool damC = m[dau].dam;
    const Ky* t = nullptr;
    for (int32_t q = int32_t(dau); q >= 0; q = m[uint32_t(q)].tiep) {
      const Manh& f = m[uint32_t(q)];
      // chỗ hở thường gặp giữa hai chữ, để không tách chữ giãn cách
      uint32_t vach[16] = {}, tong = 0; bool coTrang = false;
      for (uint32_t i = f.a + 1; i < f.b; i++) {
        if (tc.ky[i].cp == ' ' || tc.ky[i - 1].cp == ' ') { coTrang = true; continue; }
        const int g = int((tc.ky[i].x0 - tc.ky[i - 1].x1) / f.co * 20);
        vach[g < 0 ? 0 : g > 15 ? 15 : g]++; tong++;
      }
      float giua = 0;
      if (tong >= 3) { uint32_t c = 0; for (int i = 0; i < 16; i++) { c += vach[i]; if (c * 2 >= tong) { giua = float(i) / 20; break; } } }
      const float nguong = std::max(coTrang ? 0.19f : 0.17f, giua + 0.16f);
      for (uint32_t i = f.a; i < f.b; i++) {
        const Ky& k = tc.ky[i];
        if (k.cp == ' ') { if (truoc != ' ' && truoc) { s += ' '; truoc = ' '; } t = &k; continue; }
        if (t && truoc && truoc != ' ') {
          if (k.cp == t->cp && std::fabs(k.x0 - t->x0) < 0.12f * k.co) continue;  // in đè
          if (k.x0 - t->x1 > nguong * std::max(f.co, k.co) && !(k.cp >= 0x300 && k.cp < 0x370)) { s += ' '; truoc = ' '; }
        }
        if (coKieu) {
          const bool d = k.dam || damC;
          if (d != dam) { chenKieu(s, '\x01', truoc); dam = d; }
          if (bool(k.nghieng) != ngh) { chenKieu(s, '\x02', truoc); ngh = k.nghieng; }
        }
        themUtf8(s, k.cp);
        truoc = k.cp;
        t = &k;
      }
    }
  }
  static void chenKieu(std::string& s, char c, uint32_t) { s += c; }

  void day(std::string& s, Doan::Loai l, bool dam, bool ngh) {
    if (dam) s += '\x01';
    if (ngh) s += '\x02';
    while (!s.empty() && (s.back() == ' ')) s.pop_back();
    // bỏ khoảng trắng nằm ngay trong cặp dấu kiểu rỗng, sửa Ð (Eth) thành Đ khi đoạn là tiếng Việt
    bool viet = false;
    for (size_t i = 0; i + 1 < s.size() && !viet; i++) {
      const uint8_t a = uint8_t(s[i]), b = uint8_t(s[i + 1]);
      if ((a == 0xE1 && (b == 0xBA || b == 0xBB)) || (a == 0xC6 && (b == 0xA0 || b == 0xA1 || b == 0xAF || b == 0xB0)) || (a == 0xC4 && (b == 0x90 || b == 0x91 || b == 0x82 || b == 0x83))) viet = true;
    }
    if (viet) for (size_t i = 0; i + 1 < s.size(); i++) if (uint8_t(s[i]) == 0xC3 && uint8_t(s[i + 1]) == 0x90) { s[i] = char(0xC4); s[i + 1] = char(0x90); }
    bool coChuNao = false;
    for (char c : s) if (uint8_t(c) > 32) { coChuNao = true; break; }
    if (coChuNao) {
      Doan d;
      d.loai = l; d.trangGoc = uint32_t(tc.trang);
      d.chu = static_cast<std::string&&>(s);
      ra.push_back(static_cast<Doan&&>(d));
    }
    s.clear();
  }

  void doan(const Mang<Hang>& h, uint32_t a, uint32_t b, float L, float R, bool bang) {
    float co = 0; uint32_t n = 0, dam = 0;
    bool giua = R > L;
    for (uint32_t i = a; i < b; i++) {
      co = std::max(co, h[i].co); n += h[i].n; dam += h[i].dam;
      if (std::fabs((h[i].x0 + h[i].x1) - (L + R)) > 0.04f * (R - L) + 4 || h[i].x0 - L < 0.08f * (R - L)) giua = false;
    }
    const Hang& d = h[a];
    const uint32_t c0 = kyDau(d, 0), kc = kyCuoi(h[b - 1]);
    Doan::Loai l = Doan::THUONG;
    bool boDau = false;
    const float tl = co / than;
    if (bang) l = Doan::THUONG;
    else if (laDauMuc(c0)) { l = Doan::GACH_DAU; boDau = true; }
    else if (gach(d) && b - a >= 2 && h[a + 1].x0 > d.x0 + 0.5f * co) { l = Doan::GACH_DAU; boDau = true; }
    else if (tl >= 1.12f && n < 200 && b - a <= 5 && n >= 2) l = tl >= 1.6f ? Doan::TIEU_DE1 : tl >= 1.3f ? Doan::TIEU_DE2 : Doan::TIEU_DE3;
    else if (dam * 10 >= n * 9 && n >= 3 && n < 120 && b - a <= 2 && tl > 0.93f && kc != '.' && kc != ',' && kc != ';' && kc != ':' && d.o == 1) l = Doan::TIEU_DE3;
    else if (giua) l = Doan::GIUA;
    const bool coKieu = !(l == Doan::TIEU_DE1 || l == Doan::TIEU_DE2 || l == Doan::TIEU_DE3);

    std::string s;
    bool dDam = false, dNgh = false;
    uint32_t truoc = 0;
    for (uint32_t i = a; i < b; i++) {
      if (i > a) {  // nối với dòng trên
        const uint32_t sau = kyDau(h[i], 0);
        if (truoc == 0xAD || ((truoc == '-' || truoc == 0x2010) && laThuong(sau))) {
          // gạch nối cuối dòng: chỉ bỏ khi ngay trước nó là chữ cái
          size_t k = s.size();
          while (k && (s[k - 1] == '\x01' || s[k - 1] == '\x02')) k--;
          const size_t g = truoc == '-' ? 1 : truoc == 0xAD ? 2 : 3;
          if (k > g) {
            const uint8_t tr = uint8_t(s[k - g - 1]);
            if ((tr | 32) >= 'a' && (tr | 32) <= 'z' ? true : tr >= 0x80) s.erase(k - g, g);
            else if (tr == ' ') s += ' ';
          }
          truoc = 'a';
        } else if (truoc == '-' && s.size() > 1 && s[s.size() - 2] != ' ') truoc = 'a';
        else if (truoc && truoc != ' ' && !(laHan(truoc) && laHan(sau))) { s += ' '; truoc = ' '; }
      }
      float x1 = -1e9f;
      for (uint32_t k = h[i].a; k < h[i].b; k++) {
        const Manh& f = kh(o_[k]);
        if (x1 > -1e8f) {
          while (!s.empty() && s.back() == ' ') s.pop_back();
          s += bang && f.x0 - x1 > 1.8f * h[i].co ? " | " : " ";
          truoc = ' ';
        }
        chep(mu[o_[k]].m, s, coKieu, dDam, dNgh, truoc);
        x1 = std::max(x1, f.x1);
      }
      if (s.size() > 6000 && i + 1 < b) { while (!s.empty() && s.back() == ' ') s.pop_back(); ketThuc(s, l, boDau, dDam, dNgh); dDam = dNgh = false; truoc = 0; boDau = false; }
    }
    ketThuc(s, l, boDau, dDam, dNgh);
  }
  void ketThuc(std::string& s, Doan::Loai l, bool boDau, bool dam, bool ngh) {
    if (boDau) {  // bỏ dấu mục, giữ dấu bật tắt kiểu
      size_t i = 0;
      while (i < s.size() && (s[i] == '\x01' || s[i] == '\x02')) i++;
      size_t k = i;
      if (k < s.size()) { const uint8_t c = uint8_t(s[k]); k += c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; }
      if (k > s.size()) k = s.size();
      s.erase(i, k - i);
      // dấu mục đậm rồi chữ thường: "\1\1" thừa
      size_t q = 0;
      while (q < s.size() && (s[q] == ' ' || s[q] == '\x01' || s[q] == '\x02')) q++;
      int nd = 0, nn = 0;
      for (size_t z = 0; z < q; z++) { nd += s[z] == '\x01'; nn += s[z] == '\x02'; }
      s.erase(0, q);
      if (nn & 1) s.insert(s.begin(), '\x02');
      if (nd & 1) s.insert(s.begin(), '\x01');
    }
    chamDan(s);
    day(s, l, dam, ngh);
  }
  static void chamDan(std::string& s) {  // "Chương 1 .......... 5" -> "Chương 1 … 5"
    size_t i = 0;
    while (i < s.size()) {
      if (s[i] != '.') { i++; continue; }
      size_t j = i; int n = 0;
      while (j < s.size() && (s[j] == '.' || (s[j] == ' ' && j + 1 < s.size() && s[j + 1] == '.'))) { n += s[j] == '.'; j++; }
      if (n >= 5) {
        size_t a = i;
        while (a && s[a - 1] == ' ') a--;
        s.replace(a, j - a, " …");
        i = a + 4;
      } else i = j;
    }
  }
};

// Cỡ chữ gặp nhiều nhất.
float coHayGap(const TrangChu& tc, uint32_t* nhieu) {
  uint32_t dem[128] = {};
  for (uint32_t i = 0; i < tc.ky.n; i++) if (tc.ky[i].cp != ' ') { const int b = int(tc.ky[i].co * 2 + 0.5f); dem[b < 0 ? 0 : b > 127 ? 127 : b]++; }
  int t = 0;
  uint32_t tot = 0;
  for (int i = 1; i < 127; i++) { const uint32_t x = dem[i - 1] + dem[i] * 2 + dem[i + 1]; if (x > tot) { tot = x; t = i; } }
  if (nhieu) *nhieu = t ? dem[t - 1] + dem[t] + dem[t + 1] : 0;
  return float(t) / 2;
}
}  // namespace

bool rutTrang(Than& t, int i, std::vector<Doan>& ra) {
  t.tep.canhBao.clear();
  TrangChu* tc = nullptr;
  if (t.sau && t.sau->trang == i) { tc = t.sau; t.sau = nullptr; }
  else { delete t.sau; t.sau = nullptr; tc = new (std::nothrow) TrangChu(); if (tc && !chayChu(t, i, *tc)) { delete tc; return false; } }
  if (!tc) return false;
  struct Giu { TrangChu* p; ~Giu() { delete p; } } giu{tc};

  uint32_t dem[5];
  const uint32_t hc = huongChinh(*tc, dem);
  const uint32_t tong = dem[0] + dem[1] + dem[2] + dem[3] + dem[4];
  auto traAnh = [&] {
    Doan d;
    d.loai = Doan::ANH; d.trangGoc = uint32_t(i);
    char b[24];
    std::snprintf(b, sizeof b, "trang:%d", i);
    d.chu = b;
    ra.push_back(static_cast<Doan&&>(d));
  };
  if (!tong || tc->khongRo > tong || (tong < 60 && tc->dtAnh > 0.6f)) {
    if (tc->khongRo > tong) t.tep.baoThieu("Phông của tệp thiếu bảng mã chữ nên hiện nguyên trang");
    if (tong || tc->khongRo || tc->coHinh) traAnh();
    return true;
  }

  const int soTrang = int(t.trang.n);
  if (t.coThan <= 0) {  // cỡ thân bài của tài liệu: xem trang này và hai trang giữa sách
    float tot = 0; uint32_t nhieu = 0;
    for (int k = 0; k < 3; k++) {
      const int q = k == 0 ? i : k == 1 ? soTrang / 2 : soTrang / 3;
      if (k && (q == i || (k == 2 && q == soTrang / 2))) continue;
      GiuLon<TrangChu> x;
      if (k && (!x.dung() || !chayChu(t, q, *x))) continue;
      uint32_t n;
      const float c = coHayGap(k ? *x : *tc, &n);
      if (n > nhieu) { nhieu = n; tot = c; }
    }
    t.coThan = tot > 0 ? tot : 10;
  }
  uint32_t nRieng;
  const float rieng = coHayGap(*tc, &nRieng);
  const float than = nRieng >= 600 && rieng > 0 ? rieng : t.coThan;

  // dấu nhận dạng của các trang bên cạnh
  auto coDau = [&](int q) -> const DauTrang* { for (const auto& d : t.nhoDau) if (d.trang == q) return &d; return nullptr; };
  auto ghiDau = [&](const TrangChu& x) { if (coDau(x.trang)) return; dauCua(x, t.nhoDau[t.iDau]); t.iDau = (t.iDau + 1) % 6; };
  if (soTrang > 1) {
    ghiDau(*tc);
    const int k = i + 1 < soTrang ? i + 1 : i - 1;
    if (!coDau(k)) {
      TrangChu* x = new (std::nothrow) TrangChu();
      if (x && chayChu(t, k, *x)) { ghiDau(*x); if (k > i) t.sau = x; else delete x; }
      else delete x;
    }
  }

  const size_t truocDo = ra.size();
  for (uint32_t luot = 0; luot < 5; luot++) {
    // hướng chính trước, rồi các hướng còn lại; chữ chéo (đóng dấu mờ) chỉ lấy khi trang không có gì khác
    const uint32_t h = luot == 0 ? hc : luot - 1 < hc ? luot - 1 : luot;
    if (!dem[h] || (h == 4 && luot)) continue;
    MM m; MI dau;
    gomManh(*tc, h, m);
    gopManh(*tc, m, dau);
    if (!dau.n) continue;
    if (luot == 0 && soTrang > 1) {  // bỏ đầu trang, chân trang lặp
      HangBien r[4];
      hangBien(*tc, m, dau, r);
      const float cao = h == 1 || h == 3 ? tc->w : tc->h, goc = h == 1 ? -tc->w : h == 2 ? -tc->h : 0;
      uint32_t bo0 = 0, bo1 = dau.n;
      bool boH[4] = {};
      for (int k = 0; k < 4; k++) {
        if (!r[k].bam || r[k].b <= r[k].a) continue;
        const float vt = (r[k].y - goc) / cao;
        if (k < 2 ? vt > 0.15f : vt < 0.85f) continue;
        if (m[dau[r[k].a]].co > than * 1.15f) continue;
        for (int q = -2; q <= 2 && !boH[k]; q++) {
          const DauTrang* d = q ? coDau(i + q) : nullptr;
          if (!d) continue;
          for (int z = k < 2 ? 0 : 2; z < (k < 2 ? 2 : 4); z++) if (d->dau[z] == r[k].bam && std::fabs(d->y[z] - r[k].y) < 5) boH[k] = true;
        }
        if (r[k].chiSo && r[k].so == uint32_t(i + 1)) boH[k] = true;
      }
      if (boH[0]) { bo0 = r[0].b; if (boH[1]) bo0 = r[1].b; }
      if (boH[2]) { bo1 = r[2].a; if (boH[3]) bo1 = r[3].a; }
      if (bo0 >= bo1) { if (r[0].chiSo || dau.n > 2) continue; bo0 = 0; bo1 = dau.n; }
      if (bo0) std::memmove(dau.p, dau.p + bo0, (bo1 - bo0) * sizeof(uint32_t));
      dau.n = bo1 - bo0;
    }
    ChiaCot cc(m);
    cc.chia(dau.p, dau.n, 0);
    MI o;
    for (uint32_t k = 0; k < cc.ra.n; k++) if (!o.them(k)) break;
    DungDoan dd(*tc, m, cc.ra, ra, than);
    for (uint32_t a = 0; a < o.n;) {
      uint32_t b = a + 1;
      while (b < o.n && cc.ra[b].cot == cc.ra[a].cot) b++;
      dd.cot(o.p, a, b);
      a = b;
    }
  }
  if (ra.size() == truocDo && tc->coHinh) traAnh();
  return true;
}

}  // namespace pdf
}  // namespace kg
