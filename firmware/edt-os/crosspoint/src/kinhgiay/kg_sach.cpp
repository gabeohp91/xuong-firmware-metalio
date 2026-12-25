#include "kg_sach.h"

#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <unordered_map>

#include "kg_chu.h"

namespace kg {
std::string boDauKieu(const std::string& s) { std::string r; r.reserve(s.size()); for (char c : s) if (!dauKieu(c)) r += c; return r; }
// Duyệt từng byte được đọc thành tiếng: f(vị trí trong d.chu), trả false là dừng.
template <typename F> static void duyetDoc(const Doan& d, F f) {
  size_t cap = 0; bool bo = false, trong = false;
  for (size_t i = 0; i < d.chu.size(); ++i) {
    const char c = d.chu[i];
    if (c == 3) { trong = !trong; bo = trong && cap < d.lien.size() && !d.lien[cap].empty(); if (!trong) ++cap; continue; }
    if (bo || dauKieu(c)) continue;
    if (!f(i)) return;
  }
}
std::string chuDoc(const Doan& d) { if (d.lien.empty()) return boDauKieu(d.chu); std::string r; r.reserve(d.chu.size()); duyetDoc(d, [&](size_t i) { r += d.chu[i]; return true; }); return r; }
uint32_t viTriGoc(const Doan& d, uint32_t n) { uint32_t ra = uint32_t(d.chu.size()); duyetDoc(d, [&](size_t i) { if (n--) return true; ra = uint32_t(i); return false; }); return ra; }

static std::string giaiPhanTram(const std::string& s) {
  std::string r;
  const auto h = [](char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; };
  for (size_t i = 0; i < s.size(); ++i)
    if (s[i] == '%' && i + 2 < s.size() && h(s[i + 1]) >= 0 && h(s[i + 2]) >= 0) { r += char(h(s[i + 1]) * 16 + h(s[i + 2])); i += 2; } else r += s[i];
  return r;
}
std::string gopDuong(const std::string& goc, const std::string& d0) {
  std::string d = giaiPhanTram(d0.substr(0, d0.find_first_of("#?")));
  if (!d.empty() && d[0] == '/') d.erase(0, 1); else d = goc + d;
  std::vector<std::string> v;
  for (size_t i = 0; i <= d.size();) {
    size_t e = d.find('/', i); if (e == std::string::npos) e = d.size();
    const std::string t = d.substr(i, e - i);
    if (t == "..") { if (!v.empty()) v.pop_back(); } else if (!t.empty() && t != ".") v.push_back(t);
    i = e + 1;
  }
  std::string r;
  for (const auto& t : v) r += (r.empty() ? "" : "/") + t;
  return r;
}

// ---------------------------------------------------------------- bộ tách thẻ nhỏ cho XML và HTML
namespace {
struct The { const char *ten = nullptr, *het = nullptr, *tt = nullptr, *ttHet = nullptr; int nt = 0; bool dong = false, tu = false; };
// p đứng ở '<'. Trả về con trỏ sau '>'. nt = 0 khi là chú thích hay khai báo.
const char* docThe(const char* p, const char* e, The& t) {
  t = The();
  ++p;
  if (p + 2 < e && !memcmp(p, "!--", 3)) { for (p += 3; p + 2 < e; ++p) if (!memcmp(p, "-->", 3)) return p + 3; return e; }
  if (p + 7 < e && !memcmp(p, "![CDATA[", 8)) { t.nt = -1; t.tt = p + 8; for (p += 8; p + 2 < e; ++p) if (!memcmp(p, "]]>", 3)) { t.ttHet = p; return p + 3; } t.ttHet = e; return e; }
  if (p < e && (*p == '!' || *p == '?')) { while (p < e && *p != '>') ++p; return p < e ? p + 1 : e; }
  if (p < e && *p == '/') { t.dong = true; ++p; }
  t.ten = p;
  while (p < e && *p != '>' && *p != '/' && uint8_t(*p) > 32) ++p;
  t.nt = int(p - t.ten);
  t.tt = p;
  char q = 0;
  while (p < e && (q || *p != '>')) { if (q) { if (*p == q) q = 0; } else if (*p == '"' || *p == '\'') q = *p; ++p; }
  t.ttHet = p;
  if (p > t.tt && p[-1] == '/') { t.tu = true; }
  return p < e ? p + 1 : e;
}
bool la(const The& t, const char* s) {
  const int n = int(strlen(s));
  if (t.nt != n) return false;
  for (int i = 0; i < n; ++i) if ((t.ten[i] | 32) != (s[i] | 32)) return false;
  return true;
}
// so tên bỏ tiền tố không gian tên
bool laDuoi(const The& t, const char* s) {
  const char* c = static_cast<const char*>(memchr(t.ten, ':', std::max(0, t.nt)));
  The k = t; if (c) { k.nt -= int(c + 1 - t.ten); k.ten = c + 1; }
  return la(k, s);
}
uint32_t thucThe(const char*& p, const char* e) {  // p đứng ở '&'
  const char* q = p + 1;
  while (q < e && q - p < 12 && *q != ';') ++q;
  if (q >= e || *q != ';') { ++p; return '&'; }
  const std::string s(p + 1, q);
  uint32_t c = 0;
  if (s.size() > 1 && s[0] == '#') c = (s[1] | 32) == 'x' ? strtoul(s.c_str() + 2, nullptr, 16) : strtoul(s.c_str() + 1, nullptr, 10);
  else {
    static const std::unordered_map<std::string, uint32_t> B = {{"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"nbsp", 0xA0}, {"ndash", 0x2013}, {"mdash", 0x2014}, {"lsquo", 0x2018}, {"rsquo", 0x2019}, {"ldquo", 0x201C}, {"rdquo", 0x201D}, {"hellip", 0x2026}, {"copy", 0xA9}, {"reg", 0xAE}, {"trade", 0x2122}, {"deg", 0xB0}, {"middot", 0xB7}, {"bull", 0x2022}, {"laquo", 0xAB}, {"raquo", 0xBB}, {"times", 0xD7}, {"divide", 0xF7}, {"shy", 0xAD}, {"euro", 0x20AC},
        {"agrave", 0xE0}, {"aacute", 0xE1}, {"acirc", 0xE2}, {"atilde", 0xE3}, {"egrave", 0xE8}, {"eacute", 0xE9}, {"ecirc", 0xEA}, {"igrave", 0xEC}, {"iacute", 0xED}, {"ograve", 0xF2}, {"oacute", 0xF3}, {"ocirc", 0xF4}, {"otilde", 0xF5}, {"ugrave", 0xF9}, {"uacute", 0xFA}, {"yacute", 0xFD}, {"Agrave", 0xC0}, {"Aacute", 0xC1}, {"Acirc", 0xC2}, {"Atilde", 0xC3}, {"Egrave", 0xC8}, {"Eacute", 0xC9}, {"Ecirc", 0xCA}, {"Igrave", 0xCC}, {"Iacute", 0xCD}, {"Ograve", 0xD2}, {"Oacute", 0xD3}, {"Ocirc", 0xD4}, {"Otilde", 0xD5}, {"Ugrave", 0xD9}, {"Uacute", 0xDA}, {"Yacute", 0xDD}, {"auml", 0xE4}, {"ouml", 0xF6}, {"uuml", 0xFC}, {"ccedil", 0xE7}, {"ntilde", 0xF1}};
    const auto i = B.find(s);
    if (i == B.end()) { ++p; return '&'; }
    c = i->second;
  }
  p = q + 1;
  return c;
}
std::string giaiChu(const char* p, const char* e) { std::string r; while (p < e) if (*p == '&') themUtf8(r, thucThe(p, e)); else r += *p++; return r; }
std::string thuocTinh(const The& t, const char* ten) {
  const size_t n = strlen(ten);
  for (const char* p = t.tt; p && p + n < t.ttHet; ++p) {
    if (uint8_t(p[-1]) > 32 && p[-1] != '/') continue;
    size_t i = 0; while (i < n && (p[i] | 32) == (ten[i] | 32)) ++i;
    if (i < n) continue;
    const char* q = p + n; while (q < t.ttHet && uint8_t(*q) <= 32) ++q;
    if (q >= t.ttHet || *q != '=') continue;
    ++q; while (q < t.ttHet && uint8_t(*q) <= 32) ++q;
    if (q >= t.ttHet) return "";
    if (*q == '"' || *q == '\'') { const char k = *q++; const char* z = static_cast<const char*>(memchr(q, k, t.ttHet - q)); return giaiChu(q, z ? z : t.ttHet); }
    const char* z = q; while (z < t.ttHet && uint8_t(*z) > 32 && *z != '/') ++z;
    return giaiChu(q, z);
  }
  return "";
}

// gom chữ thành đoạn, gộp khoảng trắng, giữ cờ đậm nghiêng khép kín trong từng đoạn
struct Gom {
  std::vector<Doan>& ra; std::string s; std::vector<std::string> lien; int nho = 0; bool trang = false, d = false, n = false, coChu = false; Doan::Loai loai = Doan::THUONG;
  explicit Gom(std::vector<Doan>& r) : ra(r) {}
  void ky(uint32_t c) {
    if (c == 0xAD || c == 0x200B || c == 0xFEFF || c == 0x200C || c == 0x200D) return;
    if (c <= 32 || c == 0xA0 || c == 0x2003 || c == 0x2002 || c == 0x3000 || c == 0x2009) { trang = coChu; return; }
    if (trang) { s += ' '; trang = false; }
    coChu = true;
    themUtf8(s, c);
  }
  void dam(bool x) { if (x != d) { if (trang) { s += ' '; trang = false; } d = x; s += '\x01'; } }
  void ngh(bool x) { if (x != n) { if (trang) { s += ' '; trang = false; } n = x; s += '\x02'; } }
  // Chữ nhỏ nâng cao, lồng nhau được: <sup><a>1</a></sup>. l: chỗ chú thích nằm, rỗng là chữ mũ thường.
  void mu(bool x, const std::string& l = "") {
    if (x) { if (!nho++) { if (trang) { s += ' '; trang = false; } s += '\x03'; lien.push_back(l); } else if (!l.empty()) lien.back() = l; }
    else if (nho && !--nho) { trang = false; s += '\x03'; }
  }
  void het() {
    if (nho) { nho = 0; s += '\x03'; }
    if (coChu) {
      if (d) s += '\x01';
      if (n) s += '\x02';
      while (!s.empty() && s.back() == ' ') s.pop_back();
      Doan o; o.loai = loai; o.chu = dungSan(s); for (const auto& l : lien) if (!l.empty()) { o.lien = lien; break; } ra.push_back(std::move(o));
    }
    lien.clear(); s.clear(); if (d) s += '\x01'; if (n) s += '\x02';
    trang = coChu = false;
  }
  void anh(const std::string& m) { het(); if (!m.empty()) { Doan o; o.loai = Doan::ANH; o.chu = m; ra.push_back(std::move(o)); } }
  void chuoiTho(const std::string& t) { const char *p = t.data(), *e = p + t.size(); while (p < e) ky(maTiep(p, e)); }
  void chuoi(const char* p, const char* e) { while (p < e) { if (*p == '&') ky(thucThe(p, e)); else ky(maTiep(p, e)); } }
};
// Chữ trong thẻ <a> vừa mở có phải ký hiệu chú thích không: 1, [1], (a), *, †. p đứng ngay sau thẻ mở.
bool laKyHieu(const char* p, const char* e, bool& ngoac, bool& mu) {
  std::string t; ngoac = mu = false; e = std::min(e, p + 400);
  while (p < e) {
    if (*p != '<') { if (*p == '&') themUtf8(t, thucThe(p, e)); else { if (uint8_t(*p) > 32) t += *p; ++p; } continue; }
    The x; p = docThe(p, e, x);
    if (x.nt > 0 && la(x, "a")) break;
    if (x.nt > 0 && la(x, "sup")) mu = true;
  }
  if (t.empty() || t.size() > 8) return false;
  if (t.size() > 2 && ((t[0] == '[' && t.back() == ']') || (t[0] == '(' && t.back() == ')'))) { ngoac = true; t = t.substr(1, t.size() - 2); }
  bool so = true; for (char c : t) so = so && c >= '0' && c <= '9';
  if (so) return t.size() <= 4;
  if (t.size() == 1 && ((t[0] | 32) >= 'a' && (t[0] | 32) <= 'z')) return ngoac || mu;
  std::string con = t; for (const char* k : {"*", "†", "‡", "§"}) for (size_t i; (i = con.find(k)) != std::string::npos;) con.erase(i, strlen(k));
  if (con.empty()) { ngoac = true; return true; }
  return false;
}
}  // namespace

void docHtml(const char* p, size_t n, const std::string& tm, std::vector<Doan>& ra, std::map<std::string, int>* neo) {
  const char* e = p + n;
  Gom g(ra);
  int boQua = 0, dam = 0, ngh = 0, trich = 0, pre = 0, giua = 0; std::vector<int> ds; Doan::Loai td = Doan::THUONG; bool li = false, aMu = false;
  const auto kieu = [&] { g.loai = td != Doan::THUONG ? td : li ? Doan::GACH_DAU : trich ? Doan::TRICH : giua ? Doan::GIUA : Doan::THUONG; };
  while (p < e) {
    if (*p != '<') {
      if (boQua) { while (p < e && *p != '<') ++p; continue; }
      if (*p == '&') g.ky(thucThe(p, e));
      else if (pre && *p == '\n') { ++p; g.het(); }
      else g.ky(maTiep(p, e));
      continue;
    }
    The t; p = docThe(p, e, t);
    if (t.nt < 0) { if (!boQua) g.chuoi(t.tt, t.ttHet); continue; }
    if (!t.nt) continue;
    if (la(t, "head") || la(t, "script") || la(t, "style") || la(t, "rt") || la(t, "rp")) { if (!t.tu) boQua += t.dong ? (boQua ? -1 : 0) : 1; continue; }
    if (boQua) continue;
    if (neo && !t.dong) { std::string id = thuocTinh(t, "id"); if (id.empty() && la(t, "a")) id = thuocTinh(t, "name"); if (!id.empty()) neo->emplace(id, int(ra.size())); }
    const bool h = t.nt == 2 && (t.ten[0] | 32) == 'h' && t.ten[1] >= '1' && t.ten[1] <= '6';
    if (h) { g.het(); td = t.dong ? Doan::THUONG : t.ten[1] <= '1' ? Doan::TIEU_DE1 : t.ten[1] == '2' ? Doan::TIEU_DE2 : Doan::TIEU_DE3; kieu(); }
    else if (la(t, "b") || la(t, "strong") || la(t, "th")) { if (!t.tu) dam = std::max(0, dam + (t.dong ? -1 : 1)); g.dam(dam > 0 && td == Doan::THUONG); if (la(t, "th") && t.dong) { g.ky(' '); } }
    else if (la(t, "i") || la(t, "em") || la(t, "cite") || la(t, "dfn")) { if (!t.tu) ngh = std::max(0, ngh + (t.dong ? -1 : 1)); g.ngh(ngh > 0); }
    else if (la(t, "sup")) { if (!t.tu) g.mu(!t.dong); }
    else if (la(t, "a")) {
      if (t.tu) continue;
      if (t.dong) { if (aMu) g.mu(false); aMu = false; continue; }
      const std::string l = thuocTinh(t, "href"); const size_t q = l.find('#');
      if (q == std::string::npos || q + 1 >= l.size() || l.find("://") != std::string::npos) continue;
      bool ngoac, mu; const bool kh = laKyHieu(p, e, ngoac, mu), ro = (thuocTinh(t, "epub:type") + thuocTinh(t, "role")).find("noteref") != std::string::npos;
      // Số trần dính liền chữ trước nó mới là chú thích; "xem trang 12" thì không.
      if (ro || (kh && g.coChu && (g.nho || mu || ngoac || !g.trang))) { aMu = true; g.mu(true, (q ? gopDuong(tm, l) : "") + "#" + giaiPhanTram(l.substr(q + 1))); }
    }
    else if (la(t, "p") || la(t, "div") || la(t, "section") || la(t, "article") || la(t, "tr") || la(t, "dt") || la(t, "dd") || la(t, "figure") || la(t, "figcaption") || la(t, "table") || la(t, "body") || la(t, "header") || la(t, "footer") || la(t, "aside")) {
      g.het();
      if (!t.dong && la(t, "p")) { const std::string c = thuocTinh(t, "style"), l = thuocTinh(t, "align"); giua = l == "center" || c.find("text-align:center") != std::string::npos || c.find("text-align: center") != std::string::npos; }
      else if (la(t, "p")) giua = 0;
      kieu();
    }
    else if (la(t, "center")) { g.het(); giua = !t.dong; kieu(); }
    else if (la(t, "br")) g.het();
    else if (la(t, "hr")) { g.het(); Doan o; o.loai = Doan::GIUA; o.chu = "* * *"; ra.push_back(o); }
    else if (la(t, "blockquote")) { g.het(); trich = std::max(0, trich + (t.dong ? -1 : 1)); kieu(); }
    else if (la(t, "pre")) { g.het(); pre = !t.dong; }
    else if (la(t, "ul") || la(t, "ol")) { g.het(); if (t.dong) { if (!ds.empty()) ds.pop_back(); } else ds.push_back(la(t, "ol") ? 1 : 0); li = false; kieu(); }
    else if (la(t, "li")) {
      g.het(); li = !t.dong; kieu();
      if (!t.dong) { if (!ds.empty() && ds.back()) { const std::string s = std::to_string(ds.back()++) + ". "; for (char c : s) g.ky(uint8_t(c)); g.coChu = false; g.s += ' '; g.trang = false; } else { g.s += "• "; } }
    }
    else if (la(t, "td")) { if (t.dong) { g.ky(' '); if (g.coChu) g.ky('|'); g.ky(' '); } }
    else if (la(t, "img") || laDuoi(t, "image")) {
      std::string s = thuocTinh(t, "src"); if (s.empty()) s = thuocTinh(t, "xlink:href"); if (s.empty()) s = thuocTinh(t, "href");
      if (!s.empty() && s.compare(0, 5, "data:")) g.anh(gopDuong(tm, s));
    }
  }
  g.het();
}

void docDocx(const char* p, size_t n, const std::map<std::string, std::string>& qh, std::vector<Doan>& ra) {
  const char* e = p + n;
  Gom g(ra);
  bool trongT = false, trongPPr = false, trongRPr = false, d = false, i = false, xoa = false; int o = 0;
  while (p < e) {
    if (*p != '<') { const char* q = static_cast<const char*>(memchr(p, '<', e - p)); if (!q) q = e; if (trongT && !xoa) { g.dam(d && g.loai == Doan::THUONG); g.ngh(i); g.chuoi(p, q); } p = q; continue; }
    The t; p = docThe(p, e, t);
    if (t.nt <= 0) continue;
    if (la(t, "w:p")) { if (t.dong) { if (o && g.coChu) { /* ô bảng: nối các ô trên một dòng */ g.ky(' '); g.ky('|'); g.ky(' '); } else g.het(); } else if (!o) g.loai = Doan::THUONG; }
    else if (la(t, "w:tr")) { if (t.dong) { while (!g.s.empty() && (g.s.back() == ' ' || g.s.back() == '|')) g.s.pop_back(); g.het(); o = 0; } else { g.het(); g.loai = Doan::THUONG; o = 1; } }
    else if (la(t, "w:pPr")) trongPPr = !t.dong && !t.tu;
    else if (la(t, "w:rPr")) { trongRPr = !t.dong && !t.tu; if (trongRPr && !trongPPr) d = i = false; }
    else if (la(t, "w:r")) { if (t.dong || !t.tu) d = i = false; }
    else if (la(t, "w:t")) { trongT = !t.dong && !t.tu; }
    else if (trongPPr && la(t, "w:pStyle")) {
      std::string s = chuThuong(thuocTinh(t, "w:val"));
      if (s == "title" || s == "heading1" || s == "1" || s == "tiu1") g.loai = Doan::TIEU_DE1; else if (s == "heading2" || s == "2") g.loai = Doan::TIEU_DE2; else if (!s.compare(0, 7, "heading") || s == "3" || s == "subtitle") g.loai = Doan::TIEU_DE3; else if (s.find("quote") != std::string::npos) g.loai = Doan::TRICH; else if (s.find("list") == 0 && g.loai == Doan::THUONG) g.loai = Doan::GACH_DAU;
    }
    else if (trongPPr && la(t, "w:numPr") && !t.dong) { if (g.loai == Doan::THUONG || g.loai == Doan::GACH_DAU) { g.loai = Doan::GACH_DAU; g.s += "• "; } }
    else if (trongPPr && la(t, "w:jc") && thuocTinh(t, "w:val") == "center" && g.loai == Doan::THUONG && !o) g.loai = Doan::GIUA;
    else if (trongPPr && la(t, "w:outlineLvl") && (g.loai == Doan::THUONG || g.loai == Doan::GIUA)) { const std::string v = thuocTinh(t, "w:val"); if (v == "0") g.loai = Doan::TIEU_DE1; else if (v == "1") g.loai = Doan::TIEU_DE2; else if (v == "2") g.loai = Doan::TIEU_DE3; }
    else if (trongRPr && !trongPPr && la(t, "w:b")) { const std::string v = thuocTinh(t, "w:val"); d = v != "0" && v != "false"; }
    else if (trongRPr && !trongPPr && la(t, "w:i")) { const std::string v = thuocTinh(t, "w:val"); i = v != "0" && v != "false"; }
    else if (la(t, "w:tab") && !trongPPr) g.ky(' ');
    else if (la(t, "w:br") || la(t, "w:cr")) { if (!o) { const auto l = g.loai; g.het(); g.loai = l; } else g.ky(' '); }
    else if (la(t, "w:instrText") || la(t, "w:delText")) xoa = !t.dong && !t.tu;
    else if (la(t, "a:blip") && !t.dong) { const auto k = qh.find(thuocTinh(t, "r:embed")); if (k != qh.end() && !o) { const auto l = g.loai; g.anh(k->second); g.loai = l; } }
  }
  g.het();
}

// ---------------------------------------------------------------- mở tài liệu
bool Sach::mo(const std::string& d, std::string& loi) {
  loai = loaiTep(d); ten = tenHien(tenDep(d));
  if (!tep_.mo(d)) { loi = "Không mở được tệp. Có thể tệp đã bị chuyển hoặc xoá."; return false; }
  switch (loai) {
    case L_EPUB: return moEpub(loi);
    case L_DOCX: return moDocx(loi);
    case L_PDF: return moPdf(loi);
    default: return moTxt(loi);
  }
}
namespace {
struct Opf { std::map<std::string, std::pair<std::string, std::string>> mf; std::vector<std::string> sp; std::string ten, tg, bia, toc, goc; };
bool docOpf(Zip& z, Opf& o) {
  std::string s, d;
  if (z.docChu("META-INF/container.xml", s)) {
    const char *p = s.data(), *e = p + s.size();
    while (p < e) { if (*p != '<') { ++p; continue; } The t; p = docThe(p, e, t); if (t.nt > 0 && laDuoi(t, "rootfile")) { d = thuocTinh(t, "full-path"); break; } }
  }
  if (d.empty()) for (const auto& m : z.muc()) if (m.ten.size() > 4 && m.ten.substr(m.ten.size() - 4) == ".opf") { d = m.ten; break; }
  if (d.empty() || !z.docChu(d, s)) return false;
  const size_t k = d.rfind('/'); o.goc = k == std::string::npos ? "" : d.substr(0, k + 1);
  const char *p = s.data(), *e = p + s.size();
  std::string biaId, tocId;
  while (p < e) {
    if (*p != '<') { ++p; continue; }
    The t; p = docThe(p, e, t);
    if (t.nt <= 0 || t.dong) continue;
    const auto nd = [&] { const char* q = static_cast<const char*>(memchr(p, '<', e - p)); return dungSan(giaiChu(p, q ? q : e)); };
    if (laDuoi(t, "title") && o.ten.empty()) o.ten = nd();
    else if (laDuoi(t, "creator") && o.tg.empty()) o.tg = nd();
    else if (laDuoi(t, "meta") && thuocTinh(t, "name") == "cover") biaId = thuocTinh(t, "content");
    else if (laDuoi(t, "item")) {
      const std::string id = thuocTinh(t, "id"), h = gopDuong(o.goc, thuocTinh(t, "href")), mt = thuocTinh(t, "media-type"), pr = thuocTinh(t, "properties");
      o.mf[id] = {h, mt};
      if (pr.find("cover-image") != std::string::npos) o.bia = h;
      if (pr.find("nav") != std::string::npos) o.toc = h;
      else if (mt == "application/x-dtbncx+xml" && o.toc.empty()) o.toc = h;
    }
    else if (laDuoi(t, "itemref")) { const auto i = o.mf.find(thuocTinh(t, "idref")); if (i != o.mf.end()) o.sp.push_back(i->second.first); }
  }
  if (o.bia.empty() && !biaId.empty()) { const auto i = o.mf.find(biaId); if (i != o.mf.end()) o.bia = i->second.first; }
  if (o.bia.empty()) for (const auto& m : o.mf) if (m.second.second.compare(0, 6, "image/") == 0 && chuThuong(m.first + m.second.first).find("cover") != std::string::npos) { o.bia = m.second.first; break; }
  return !o.sp.empty();
}
}  // namespace
bool Sach::moEpub(std::string& loi) {
  Opf o;
  if (!zip_.mo(&tep_)) { loi = "Sách EPUB bị hỏng hoặc chép chưa xong."; return false; }
  if (zip_.tim("META-INF/encryption.xml") >= 0) { std::string s; zip_.docChu("META-INF/encryption.xml", s); if (s.find("adept") != std::string::npos || zip_.tim("META-INF/rights.xml") >= 0) { loi = "Sách có khoá bản quyền (DRM) nên máy không mở được."; return false; } }
  if (!docOpf(zip_, o)) { loi = "Sách EPUB thiếu mục lục bên trong, không đọc được."; return false; }
  if (!o.ten.empty()) ten = o.ten;
  tacGia = o.tg; goc_ = o.goc; toc_ = o.toc;
  for (const auto& s : o.sp) { const int i = zip_.tim(s); if (i >= 0) { muc_.push_back(s); nang_.push_back(std::max<uint32_t>(1, zip_.muc()[i].usize)); } }
  if (muc_.empty()) { loi = "Sách EPUB không có chương nào."; return false; }
  return true;
}
bool biaEpub(const std::string& d, int w, int h, Anh& ra) {
  NguonTep t; Zip z; Opf o;
  if (!t.mo(d) || !z.mo(&t) || !docOpf(z, o)) return false;
  int i = o.bia.empty() ? -1 : z.tim(o.bia);
  if (i < 0) {  // ảnh đầu tiên trong chương đầu
    std::string s; std::vector<Doan> v;
    if (z.docChu(o.sp[0], s)) { const size_t k = o.sp[0].rfind('/'); docHtml(s.data(), s.size(), k == std::string::npos ? "" : o.sp[0].substr(0, k + 1), v); }
    for (const auto& x : v) if (x.loai == Doan::ANH) { i = z.tim(x.chu); break; }
  }
  Khoi k;
  if (i < 0 || !z.doc(i, k)) return false;
  NguonNho g(k.p, uint32_t(k.n));
  return giaiAnh(g, w, h, ra, true);
}
bool Sach::moDocx(std::string& loi) {
  std::string s;
  if (!zip_.mo(&tep_) || !zip_.docChu("word/document.xml", s)) { loi = "Tệp Word bị hỏng, hoặc là kiểu .doc đời cũ. Hãy lưu lại thành .docx."; return false; }
  std::map<std::string, std::string> qh; std::string r;
  if (zip_.docChu("word/_rels/document.xml.rels", r)) {
    const char *p = r.data(), *e = p + r.size();
    while (p < e) { if (*p != '<') { ++p; continue; } The t; p = docThe(p, e, t); if (t.nt > 0 && laDuoi(t, "relationship") && thuocTinh(t, "Type").find("/image") != std::string::npos) qh[thuocTinh(t, "Id")] = gopDuong("word/", thuocTinh(t, "Target")); }
  }
  docDocx(s.data(), s.size(), qh, het_);
  if (het_.empty()) { loi = "Tệp Word này không có chữ."; return false; }
  uint32_t n = 0;
  for (size_t i = 0; i < het_.size(); ++i) {
    if (dau_.empty() || (n > 4000 && het_[i].loai == Doan::TIEU_DE1) || n > 40000) { dau_.push_back(int(i)); nang_.push_back(1); n = 0; }
    n += uint32_t(het_[i].chu.size()) + 40; nang_.back() = n;
  }
  return true;
}
bool Sach::moPdf(std::string& loi) {
  if (!pdf.mo(&tep_, loi)) return false;
  const std::string t = pdf.tieuDe();
  (void)t;  // tiêu đề trong PDF hay sai (tên tệp Word gốc), nên giữ tên tệp
  for (int i = 0; i < pdf.soTrang(); i += PDF_GOP) nang_.push_back(1800u * std::min(PDF_GOP, pdf.soTrang() - i));
  return !nang_.empty();
}
bool Sach::moTxt(std::string& loi) {
  const uint32_t n = tep_.co();
  if (!n) { loi = "Tệp trống."; return false; }
  uint8_t b[4096]; const uint32_t m = tep_.doc(0, b, sizeof(b));
  maChu_ = m >= 2 && b[0] == 0xFF && b[1] == 0xFE ? 1 : m >= 2 && b[0] == 0xFE && b[1] == 0xFF ? 2 : 0;
  // tệp ngắt dòng cứng (khoảng 70 chữ một dòng, đoạn cách nhau dòng trống) thì nối lại
  int dong = 0, trong = 0, dai = 0, x = 0; bool uni = true;
  for (uint32_t i = 0; i < m; ++i) { if (b[i] == '\n') { ++dong; if (x <= 1) ++trong; else if (x > 45 && x < 130) ++dai; x = 0; } else ++x; }
  noiDong_ = maChu_ == 0 && dong > 8 && trong > 0 && dai * 2 > dong - trong;
  if (!maChu_) { const char *p = reinterpret_cast<char*>(b), *e = p + m; int sai = 0; while (p + 4 < e) if (maTiep(p, e) == 0xFFFD) ++sai; if (sai > 8) uni = false; }
  if (!uni) maChu_ = 3;  // bảng mã một byte: đọc như Windows-1258
  cat_.push_back(maChu_ == 1 || maChu_ == 2 ? 2 : m >= 3 && b[0] == 0xEF && b[1] == 0xBB ? 3 : 0);
  const uint32_t K = 40000;
  while (cat_.back() + K + 2000 < n) {
    uint32_t c = cat_.back() + K; if (maChu_ == 1 || maChu_ == 2) c &= ~1u;
    const uint32_t k = tep_.doc(c, b, sizeof(b)); uint32_t i = 0;
    if (maChu_ == 1) { while (i + 1 < k && !(b[i] == 10 && !b[i + 1])) i += 2; i += 2; }
    else if (maChu_ == 2) { while (i + 1 < k && !(b[i + 1] == 10 && !b[i])) i += 2; i += 2; }
    else {
      uint32_t j = 0; if (noiDong_) { while (j + 1 < k && !(b[j] == '\n' && (b[j + 1] == '\n' || b[j + 1] == '\r'))) ++j; if (j + 1 >= k) j = 0; }
      i = j; while (i < k && b[i] != '\n') ++i; ++i;
      if (i >= k) { i = 0; while (i < k && b[i] != ' ') ++i; }
    }
    cat_.push_back(std::min(n, c + i));
  }
  for (size_t i = 0; i < cat_.size(); ++i) nang_.push_back(std::max<uint32_t>(1, (i + 1 < cat_.size() ? cat_[i + 1] : n) - cat_[i]));
  return true;
}

static uint32_t cp1258(uint8_t c) {
  static const uint16_t T[32] = {0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x8A, 0x2039, 0x152, 0x8D, 0x8E, 0x8F, 0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x9A, 0x203A, 0x153, 0x9D, 0x9E, 0x178};
  if (c >= 0x80 && c < 0xA0) return T[c - 0x80];
  switch (c) { case 0xC3: return 0x102; case 0xCC: return 0x300; case 0xD0: return 0x110; case 0xD2: return 0x309; case 0xD5: return 0x1A0; case 0xDD: return 0x1AF; case 0xDE: return 0x303; case 0xE3: return 0x103; case 0xEC: return 0x301; case 0xF0: return 0x111; case 0xF2: return 0x323; case 0xF5: return 0x1A1; case 0xFD: return 0x1B0; case 0xFE: return 0x20AB; default: return c; }
}
static bool dauChuong(const std::string& s) {
  if (s.size() > 120) return false;
  const std::string t = boDau(s);
  for (const char* k : {"chuong ", "hoi ", "phan ", "quyen ", "chapter ", "part ", "loi noi dau", "loi mo dau", "mo dau", "ket luan", "phu luc"}) if (!t.compare(0, strlen(k), k)) return true;
  return false;
}

bool Sach::phan(int i, std::vector<Doan>& ra) {
  ra.clear();
  if (i < 0 || i >= soPhan()) return false;
  if (loai == L_EPUB) {
    const int k = zip_.tim(muc_[i]); Khoi b;
    if (k < 0 || !zip_.doc(k, b)) return false;
    const size_t c = muc_[i].rfind('/');
    neo_.clear(); neoPhan_ = i;
    docHtml(reinterpret_cast<char*>(b.p), b.n, c == std::string::npos ? "" : muc_[i].substr(0, c + 1), ra, &neo_);
    return true;
  }
  if (loai == L_DOCX) { const int e = i + 1 < int(dau_.size()) ? dau_[i + 1] : int(het_.size()); ra.assign(het_.begin() + dau_[i], het_.begin() + e); return true; }
  if (loai == L_PDF) {
    bool ok = false;
    for (int t = i * PDF_GOP; t < std::min(pdf.soTrang(), (i + 1) * PDF_GOP); ++t) {
      std::vector<Doan> v;
      if (!pdf.rutChu(t, v)) { v.clear(); Doan d; d.loai = Doan::ANH; d.chu = "trang:" + std::to_string(t); v.push_back(d); }
      size_t a = 0;
      // câu bị cắt ngang trang: nối vào đoạn cuối trang trước
      if (!v.empty() && !ra.empty() && v[0].loai == Doan::THUONG && ra.back().loai == Doan::THUONG && !v[0].chu.empty()) {
        const std::string &x = ra.back().chu; const char* q = v[0].chu.c_str(); const char* qe = q + v[0].chu.size();
        while (*q == 1 || *q == 2) ++q;
        const char* q2 = q; const uint32_t m = maTiep(q2, qe); std::string mm; themUtf8(mm, m);
        const char c = x.empty() ? '.' : x.back() == 1 || x.back() == 2 ? '.' : x.back();
        if (!strchr(".!?:;\"", c) && !(uint8_t(c) >= 0x80 && x.size() > 2 && (!x.compare(x.size() - 3, 3, "\xE2\x80\x9D") || !x.compare(x.size() - 3, 3, "\xE2\x80\xA6"))) && chuThuong(mm) == mm && ((m >= 'a' && m <= 'z') || m > 0xBF)) { ra.back().chu += " " + v[0].chu; a = 1; }
      }
      for (; a < v.size(); ++a) { v[a].trangGoc = uint32_t(t); ra.push_back(std::move(v[a])); }
      ok = true;
    }
    return ok;
  }
  // TXT
  const uint32_t a = cat_[i], n = nang_[i];
  Khoi b; if (!b.cap(n)) return false;
  const uint32_t m = tep_.doc(a, b.p, n);
  std::string u; const char *p, *e;
  if (maChu_ == 1 || maChu_ == 2) {
    u.reserve(m);
    for (uint32_t k = 0; k + 1 < m; k += 2) { uint32_t c = maChu_ == 1 ? b.p[k] | b.p[k + 1] << 8 : b.p[k + 1] | b.p[k] << 8; if (c >= 0xD800 && c < 0xDC00 && k + 3 < m) { const uint32_t d = maChu_ == 1 ? b.p[k + 2] | b.p[k + 3] << 8 : b.p[k + 3] | b.p[k + 2] << 8; c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00); k += 2; } themUtf8(u, c); }
    p = u.data(); e = p + u.size();
  } else if (maChu_ == 3) { u.reserve(m * 2); for (uint32_t k = 0; k < m; ++k) themUtf8(u, cp1258(b.p[k])); p = u.data(); e = p + u.size(); }
  else { p = reinterpret_cast<char*>(b.p); e = p + m; }
  Gom g(ra);
  while (p < e) {
    const char* q = static_cast<const char*>(memchr(p, '\n', e - p)); if (!q) q = e;
    const char* z = q; while (z > p && uint8_t(z[-1]) <= 32) --z;
    const char* s = p; while (s < z && uint8_t(*s) <= 32) ++s;
    if (s == z) g.het();
    else {
      const std::string l(s, z);
      const bool td = dauChuong(l);
      if (!noiDong_ || td || !g.coChu) g.het(); else g.trang = true;
      g.loai = td ? Doan::TIEU_DE2 : Doan::THUONG;
      g.chuoiTho(l);
      if (td) { g.het(); g.loai = Doan::THUONG; }
    }
    p = q + 1;
  }
  g.het();
  return true;
}

bool Sach::anh(const std::string& ma, int w, int h, Anh& ra) {
  if (loai == L_PDF) { const int t = atoi(ma.c_str() + 6); float a, b; if (!pdf.khoTrang(t, a, b) || a <= 0) return false; int r = w; if (r * b / a > h) r = int(h * a / b); return pdf.veTrang(t, ra, r, 0, 0, 1, 1); }
  const int i = zip_.tim(ma); Khoi k;
  if (i < 0 || !zip_.doc(i, k)) return false;
  NguonNho g(k.p, uint32_t(k.n)); return giaiAnh(g, w, h, ra);
}
bool Sach::coAnhCua(const std::string& ma, int& w, int& h) {
  if (loai == L_PDF) { float a, b; if (!pdf.khoTrang(atoi(ma.c_str() + 6), a, b) || a <= 0) return false; w = int(a * 4); h = int(b * 4); return true; }
  const int i = zip_.tim(ma); uint32_t cho; Khoi k;
  if (i < 0) return false;
  if (zip_.muc()[i].kieu == 0 && zip_.chuaNen(i, cho)) { NguonKhuc g(tep_, cho, zip_.muc()[i].usize); return kg::coAnh(g, w, h); }
  if (!zip_.doc(i, k)) return false;
  NguonNho g(k.p, uint32_t(k.n)); return kg::coAnh(g, w, h);
}

// ---------------------------------------------------------------- mục lục
void Sach::mlEpub() {
  std::string s;
  if (toc_.empty() || !zip_.docChu(toc_, s)) return;
  const size_t k = toc_.rfind('/'); const std::string tm = k == std::string::npos ? "" : toc_.substr(0, k + 1);
  std::map<std::string, int> vt; for (size_t i = 0; i < muc_.size(); ++i) vt.emplace(muc_[i], int(i));
  const char *p = s.data(), *e = p + s.size();
  int sau = 0; bool trongA = false, ncx = s.find("<navMap") != std::string::npos || s.find(":navMap") != std::string::npos, nav = false, nhan = false; std::string chu, link;
  const auto day = [&](int cap) {
    const auto i = vt.find(gopDuong(tm, link)); std::string t;
    std::vector<Doan> d; docHtml(chu.data(), chu.size(), "", d); for (const auto& x : d) t += (t.empty() ? "" : " ") + boDauKieu(x.chu);
    if (i != vt.end() && !t.empty()) { MucSach m; m.ten = t; m.cap = std::max(0, cap); m.phan = i->second; const size_t q = link.find('#'); if (q != std::string::npos) m.neo = giaiPhanTram(link.substr(q + 1)); ml_.push_back(m); }
  };
  while (p < e) {
    if (*p != '<') { const char* q = static_cast<const char*>(memchr(p, '<', e - p)); if (!q) q = e; if (trongA || nhan) chu.append(p, q); p = q; continue; }
    const char* p0 = p; The t; p = docThe(p, e, t);
    if (t.nt <= 0) continue;
    if (ncx) {
      if (laDuoi(t, "navPoint")) sau += t.dong ? -1 : 1;
      else if (sau && laDuoi(t, "text")) { nhan = !t.dong; if (nhan) chu.clear(); }
      else if (sau && laDuoi(t, "content") && !t.dong) { link = thuocTinh(t, "src"); day(sau - 1); }
    } else {
      if (la(t, "nav")) { if (!t.dong) { const std::string k2 = thuocTinh(t, "epub:type"); nav = k2.empty() || k2.find("toc") != std::string::npos; sau = 0; } else nav = false; }
      else if (!nav) continue;
      else if (la(t, "ol")) sau += t.dong ? -1 : 1;
      else if (la(t, "a")) { if (!t.dong) { trongA = true; chu.clear(); link = thuocTinh(t, "href"); } else if (trongA) { trongA = false; day(sau - 1); } }
      else if (trongA) chu.append(p0, p);
    }
  }
}
void Sach::mlTxt() {
  std::vector<Doan> v;
  for (int i = 0; i < soPhan() && ml_.size() < 2000; ++i) { phan(i, v); for (size_t j = 0; j < v.size(); ++j) if (v[j].loai == Doan::TIEU_DE2) { MucSach m; m.ten = boDauKieu(v[j].chu); m.phan = i; m.doan = int(j); ml_.push_back(m); } }
}
const std::vector<MucSach>& Sach::mucLuc() {
  if (daMl_) return ml_;
  daMl_ = true;
  if (loai == L_EPUB) mlEpub();
  else if (loai == L_TXT) mlTxt();
  else if (loai == L_DOCX) { for (int i = 0; i < soPhan(); ++i) for (int j = dau_[i]; j < (i + 1 < soPhan() ? dau_[i + 1] : int(het_.size())); ++j) if (het_[j].loai >= Doan::TIEU_DE1 && het_[j].loai <= Doan::TIEU_DE3) { MucSach m; m.ten = boDauKieu(het_[j].chu); m.cap = het_[j].loai - Doan::TIEU_DE1; m.phan = i; m.doan = j - dau_[i]; ml_.push_back(m); } }
  else if (loai == L_PDF) { std::vector<MucLuc> v; pdf.mucLuc(v); for (const auto& x : v) { MucSach m; m.ten = x.ten; m.cap = x.cap; m.phan = int(x.cho) / PDF_GOP; m.neo = "trang:" + std::to_string(x.cho); ml_.push_back(m); } }
  return ml_;
}
bool Sach::chuThich(int nay, const std::string& l, std::string& ra) {
  ra.clear(); if (loai != L_EPUB) return false;
  const size_t q = l.find('#'); if (q == std::string::npos) return false;
  int i = nay; if (q) { i = -1; for (size_t j = 0; j < muc_.size() && i < 0; ++j) if (muc_[j] == l.substr(0, q)) i = int(j); }
  std::vector<Doan> v; if (i < 0 || !phan(i, v)) return false;
  const auto k = neo_.find(l.substr(q + 1)); if (k == neo_.end()) return false;
  // Lấy tới chỗ có neo khác (chú thích kế) hoặc tiêu đề, không quá sáu đoạn.
  for (int j = k->second, n = 0; j < int(v.size()) && n < 6 && ra.size() < 6000; ++j) {
    if (v[j].loai == Doan::ANH) continue;
    if (n) { if (v[j].loai >= Doan::TIEU_DE1 && v[j].loai <= Doan::TIEU_DE3) break; if (v[j].loai == Doan::NGAT_TRANG || v[j].chu == "* * *") break; bool khac = false; for (const auto& x : neo_) khac |= x.second == j; if (khac) break; }
    std::string t = boDauKieu(v[j].chu); for (const char* x : {"↩\xEF\xB8\x8E", "↩", "↑"}) for (size_t z; (z = t.find(x)) != std::string::npos;) t.erase(z, strlen(x));
    while (!t.empty() && t.back() == ' ') t.pop_back();
    if (t.empty()) continue;
    ra += (n++ ? "\n" : "") + t;
  }
  return !ra.empty();
}
void Sach::giaiNeo(MucSach& m) {
  if (m.neo.empty()) return;
  std::vector<Doan> v;
  if (loai == L_PDF) {
    const uint32_t t = uint32_t(atoi(m.neo.c_str() + 6));
    if (phan(m.phan, v)) {
      // ưu tiên đúng dòng tiêu đề trên trang ấy
      const std::string k = boDau(m.ten); int dau = -1;
      for (size_t i = 0; i < v.size(); ++i) if (v[i].trangGoc >= t) { if (dau < 0) dau = int(i); if (v[i].trangGoc > t) break; if (!k.empty() && boDau(boDauKieu(v[i].chu)).find(k) != std::string::npos) { dau = int(i); break; } }
      m.doan = std::max(0, dau);
    }
  } else if (loai == L_EPUB) { if (neoPhan_ != m.phan) phan(m.phan, v); const auto i = neo_.find(m.neo); if (i != neo_.end()) m.doan = i->second; }
  m.neo.clear();
}
}  // namespace kg
