#include "kg_chu.h"
#include "kg_pdf.h"

#include <FtFont.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace kg {
namespace {
using freeink::font::FtFont;

struct MatChu { FtFont ft; bool ok = false; int dam = 0; bool ngh = false; };
MatChu* mat[SO_PHONG] = {};

struct O { uint32_t khoa; uint32_t cho; int16_t w, h, x, y; int32_t tien; };
constexpr uint32_t SO_O = 8192, KHO_NET = 2u << 20;
Khoi bangO, khoNet;
uint32_t dung = 0, demO = 0;

void xoaDem() {
  if (bangO) std::memset(bangO.p, 0xFF, bangO.n);
  dung = demO = 0;
}

void* cap(void*, size_t n) { return capLon(n); }
void bo(void*, void* p) { traLon(p); }
void* noi(void*, void* p, size_t cu, size_t moi) {
  void* q = capLon(moi);
  if (q && p) { std::memcpy(q, p, std::min(cu, moi)); traLon(p); }
  return q;
}

bool nap(Phong f, const uint8_t* p, uint32_t n) {
  if (!mat[f]) mat[f] = new MatChu();
  mat[f]->ok = mat[f]->ft.init(p, n, 34);
  if (mat[f]->ok) {
    FtFont::RenderOptions o;
    o.hinting = FtFont::HintingMode::Light;
    mat[f]->ft.setRenderOptions(o);
    mat[f]->dam = 0; mat[f]->ngh = false;
  }
  return mat[f]->ok;
}

// Dấu rời tiếng Việt và Latin: chữ gốc, dấu, chữ dựng sẵn.
struct Ghep { uint16_t goc, dau, ra; };
const Ghep GHEP[] = {
#include "bang_dau.inc"
};
constexpr int SO_GHEP = sizeof(GHEP) / sizeof(GHEP[0]);
uint32_t ghep(uint32_t a, uint32_t d) {
  for (const Ghep& g : GHEP) if (g.goc == a && g.dau == d) return g.ra;
  return 0;
}
bool tach(uint32_t c, uint32_t& a) {
  for (const Ghep& g : GHEP) if (g.ra == c) { a = g.goc; return true; }
  return false;
}
}  // namespace

bool moChu() {
  static bool xong = false;
  if (xong) return true;
  FtFont::MemoryCallbacks cb{nullptr, cap, bo, noi};
  FtFont::configureMemory(&cb);
  if (!bangO.cap(SO_O * sizeof(O)) || !khoNet.cap(KHO_NET)) return false;
  xoaDem();
  for (int i = 0; i < NGOAI; ++i)
    if (!nap(static_cast<Phong>(i), PHONG_NHUNG[i].p, PHONG_NHUNG[i].n)) return false;
  Pdf::phongThay(PHONG_NHUNG[SS5].p, PHONG_NHUNG[SS5].n, PHONG_NHUNG[SS7].p, PHONG_NHUNG[SS7].n);
  return xong = true;
}

bool phongNgoai(const uint8_t* p, uint32_t n) {
  xoaDem();
  if (mat[NGOAI]) { delete mat[NGOAI]; mat[NGOAI] = nullptr; }
  return p && nap(NGOAI, p, n);
}

bool coChu(Phong f, uint32_t ma) { return mat[f] && mat[f]->ok && mat[f]->ft.hasGlyph(ma); }

// Chữ nhỏ trên tấm nền nhìn mảnh và nhạt hơn trên màn máy tính, nên thêm bề dày theo cỡ và làm đậm viền.
static int damThem(const KieuNet& k) { const int t = k.co <= 32 ? 16 : k.co <= 40 ? 12 : k.co <= 48 ? 6 : 0; return k.f == SS7 ? t / 2 : t; }
static const uint8_t* bangDam() {
  static uint8_t b[256]; static bool co = false;
  if (!co) { for (int i = 0; i < 256; ++i) b[i] = uint8_t(std::min(255.f, 255 * std::pow(i / 255.f, .8f) * 1.06f)); co = true; }
  return b;
}
const Net* layNet(const KieuNet& k0, uint32_t ma) {
  static Net ra;
  KieuNet k = k0;
  if (ma == 0xA0 || ma == 0x2009 || ma == 0x202F) ma = ' ';
  if (ma == 0x2011) ma = '-';
  if (!coChu(k.f, ma)) {
    if (coChu(SS5, ma)) k.f = k.f == SS7 || k.f == LTD || k.f == PD ? SS7 : SS5;
    else { k.f = SS5; ma = 0x25A0; }
  }
  if (ma > 0xFFFF) ma = 0x25A0;
  const uint32_t khoa = ma | uint32_t(k.co) << 16 | uint32_t(k.f) << 24 | uint32_t(k.ngh) << 28 | uint32_t((k.dam + 20) / 10 & 7) << 29;
  O* bang = reinterpret_cast<O*>(bangO.p);
  uint32_t i = (khoa * 2654435761u) >> 19;
  for (; bang[i].khoa != 0xFFFFFFFFu; i = (i + 1) & (SO_O - 1))
    if (bang[i].khoa == khoa) {
      const O& o = bang[i];
      ra = {khoNet.p + o.cho, o.w, o.h, o.x, o.y, o.tien};
      return &ra;
    }
  MatChu& m = *mat[k.f];
  const int dam = (k.dam + damThem(k)) * k.co * 64 / 1000;
  if (m.dam != dam || m.ngh != k.ngh) {
    FtFont::RenderOptions o;
    o.hinting = FtFont::HintingMode::Light;
    o.embolden26_6 = dam;
    o.slant16_16 = k.ngh ? 0x3400 : 0;
    m.ft.setRenderOptions(o);
    m.dam = dam; m.ngh = k.ngh;
  }
  const auto* g = m.ft.rasterize26_6(ma, uint32_t(k.co) * 64);
  if (!g) { ra = {nullptr, 0, 0, 0, 0, k.co * 16}; return &ra; }
  FtFont::GlyphMetrics mt;
  const int32_t tien = g->advance * 64;
  const uint32_t can = uint32_t(g->width) * g->height;
  const Net cu{g->pixels, int16_t(g->width), int16_t(g->height), g->xoff, g->yoff, tien};
  if (can > KHO_NET) { ra = cu; ra.px = nullptr; return &ra; }
  if (dung + can > KHO_NET || demO > SO_O * 3 / 4) {
    xoaDem();
    i = (khoa * 2654435761u) >> 19;
  }
  if (can && k.co <= 48) { const uint8_t* b = bangDam(); for (uint32_t n = 0; n < can; ++n) khoNet.p[dung + n] = b[cu.px[n]]; }
  else if (can) std::memcpy(khoNet.p + dung, cu.px, can);
  bang[i] = {khoa, dung, cu.w, cu.h, cu.x, cu.y, cu.tien};
  ra = cu; ra.px = khoNet.p + dung;
  dung += can; ++demO;
  return &ra;
}

void thuocDong(Phong f, int co, int& len, int& xuong) {
  FtFont::LineMetrics m;
  if (mat[f] && mat[f]->ok && mat[f]->ft.lineMetrics26_6(uint32_t(co) * 64, m)) {
    len = (m.ascender26_6 + 32) / 64; xuong = (-m.descender26_6 + 32) / 64;
  } else { len = co; xuong = co / 3; }
}

uint32_t maTiep(const char*& p, const char* het) {
  const uint8_t c = static_cast<uint8_t>(*p++);
  if (c < 0x80) return c;
  int n = c >= 0xF0 && c < 0xF8 ? 3 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xC2 && c < 0xE0 ? 1 : 0;
  if (!n) return 0xFFFD;
  uint32_t m = c & (0x3F >> n);
  while (n--) {
    if (p >= het || (static_cast<uint8_t>(*p) & 0xC0) != 0x80) return 0xFFFD;
    m = m << 6 | (static_cast<uint8_t>(*p++) & 0x3F);
  }
  return m;
}
void themUtf8(std::string& s, uint32_t m) {
  if (m < 0x80) s += char(m);
  else if (m < 0x800) { s += char(0xC0 | m >> 6); s += char(0x80 | (m & 63)); }
  else if (m < 0x10000) { s += char(0xE0 | m >> 12); s += char(0x80 | (m >> 6 & 63)); s += char(0x80 | (m & 63)); }
  else { s += char(0xF0 | m >> 18); s += char(0x80 | (m >> 12 & 63)); s += char(0x80 | (m >> 6 & 63)); s += char(0x80 | (m & 63)); }
}

std::string dungSan(const std::string& s) {
  bool can = false;
  for (size_t i = 0; i + 1 < s.size(); ++i)
    if (uint8_t(s[i]) == 0xCC || (uint8_t(s[i]) == 0xCD && uint8_t(s[i + 1]) < 0xB0)) { can = true; break; }
  if (!can) return s;
  std::string ra; ra.reserve(s.size());
  std::vector<uint32_t> cho;  // chữ gốc đứng đầu, dấu chưa ghép theo sau
  const auto xa = [&] { for (uint32_t c : cho) themUtf8(ra, c); cho.clear(); };
  const char *p = s.data(), *het = p + s.size();
  while (p < het) {
    const uint32_t c = maTiep(p, het);
    if (c >= 0x300 && c < 0x370 && !cho.empty()) {
      if (const uint32_t g = ghep(cho[0], c)) { cho[0] = g; continue; }
      // dấu thanh gõ trước dấu mũ: tách chữ đã ghép rồi ghép lại theo thứ tự kia
      uint32_t a = 0;
      if (tach(cho[0], a)) {
        uint32_t d2 = 0;
        for (const Ghep& g : GHEP) if (g.ra == cho[0]) d2 = g.dau;
        const uint32_t b = ghep(a, c), z = b ? ghep(b, d2) : 0;
        if (z) { cho[0] = z; continue; }
      }
      cho.push_back(c);
      continue;
    }
    xa();
    cho.push_back(c);
  }
  xa();
  return ra;
}

static uint32_t thuong(uint32_t c) {
  if (c >= 'A' && c <= 'Z') return c + 32;
  if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
  if ((c >= 0x100 && c < 0x138) || (c >= 0x14A && c < 0x178) || (c >= 0x1EA0 && c < 0x1EFA)) return c | 1;
  if (c >= 0x139 && c < 0x149) return (c & 1) ? c + 1 : c;
  if (c == 0x1A0 || c == 0x1AF) return c + 1;
  return c;
}
std::string chuThuong(const std::string& s) {
  std::string ra; ra.reserve(s.size());
  const char *p = s.data(), *het = p + s.size();
  while (p < het) themUtf8(ra, thuong(maTiep(p, het)));
  return ra;
}
std::string boDau(const std::string& s0) {
  const std::string s = dungSan(s0);
  std::string ra; ra.reserve(s.size());
  const char *p = s.data(), *het = p + s.size();
  while (p < het) {
    uint32_t c = thuong(maTiep(p, het)), a;
    if (c == 0x111) c = 'd';
    for (int i = 0; i < 3 && c > 0x7F && tach(c, a); ++i) c = a;
    themUtf8(ra, c);
  }
  return ra;
}

int doRong(const char* s, const KieuNet& k, int n) {
  const char *p = s, *het = s + (n < 0 ? std::strlen(s) : n);
  int32_t x = 0;
  while (p < het) {
    const uint32_t c = maTiep(p, het);
    if (c >= 32) x += layNet(k, c)->tien;
  }
  return (x + 32) >> 6;
}

std::string catVua(const std::string& s, const KieuNet& k, int rong) {
  if (doRong(s, k) <= rong) return s;
  const int cham = doRong("…", k);
  const char *p = s.data(), *het = p + s.size(), *giu = p;
  int32_t x = 0;
  while (p < het) {
    x += layNet(k, maTiep(p, het))->tien;
    if ((x >> 6) + cham > rong) break;
    giu = p;
  }
  std::string ra(s.data(), giu);
  while (!ra.empty() && (ra.back() == ' ' || ra.back() == ',' || ra.back() == '.')) ra.pop_back();
  return ra + "…";
}

void nganDong(const std::string& s, const KieuNet& k, int rong, int toiDa, std::vector<std::string>& ra) {
  size_t i = 0;
  std::string dong;
  int wDong = 0;
  const int wCach = doRong(" ", k);
  while (i < s.size()) {
    size_t j = s.find_first_of(" \n", i);
    if (j == std::string::npos) j = s.size();
    std::string tu = s.substr(i, j - i);
    int w = doRong(tu, k);
    if (w > rong) { tu = catVua(tu, k, rong); w = doRong(tu, k); }
    if (!dong.empty() && wDong + wCach + w > rong) {
      if (int(ra.size()) + 1 >= toiDa) {
        dong = catVua(dong + " " + s.substr(i), k, rong);
        ra.push_back(dong);
        return;
      }
      ra.push_back(dong); dong.clear(); wDong = 0;
    }
    if (!tu.empty()) { if (!dong.empty()) { dong += ' '; wDong += wCach; } dong += tu; wDong += w; }
    if (j < s.size() && s[j] == '\n') {
      ra.push_back(dong); dong.clear(); wDong = 0;
      if (int(ra.size()) >= toiDa) return;
    }
    i = j + 1;
  }
  if (!dong.empty() && int(ra.size()) < toiDa) ra.push_back(dong);
}

}  // namespace kg
