#include "kg_giong.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

#include "vtts.h"
#include "vtts_lex.h"
#include "vtts_par.h"
#include "vtts_text.h"

#if defined(ESP_PLATFORM)
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace kg {
namespace {

using Cp = std::vector<uint32_t>;

// ---------- chữ ----------

void giaiChu(const std::string& s, Cp& ra) {
  ra.clear();
  ra.reserve(s.size());
  const auto* p = reinterpret_cast<const uint8_t*>(s.data());
  const size_t n = s.size();
  for (size_t i = 0; i < n;) {
    const uint8_t c = p[i];
    uint32_t v = 0xFFFD;
    size_t d = 1;
    if (c < 0x80) v = c;
    else {
      const size_t can = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
      if (c >= 0xC2 && c < 0xF5 && i + can <= n) {
        uint32_t x = c & (0x7Fu >> can);
        size_t k = 1;
        for (; k < can && (p[i + k] & 0xC0) == 0x80; ++k) x = x << 6 | (p[i + k] & 0x3F);
        if (k == can) { v = x; d = can; }
      }
    }
    i += d;
    // ký tự vô hình: gạch nối mềm, độ rộng không, dấu đổi chiều, BOM
    if (v == 0xAD || (v >= 0x200B && v <= 0x200F) || v == 0x2060 || v == 0xFEFF || v == 0xFFFD || v == 0) continue;
    if (v == 0xA0 || v == 0x3000 || (v >= 0x2000 && v <= 0x200A) || v == 0x202F || v < 0x20) v = ' ';
    if (v == 0x2010 || v == 0x2011 || v == 0x2212) v = '-';
    ra.push_back(v);
  }
}
void ghiChu(uint32_t c, std::string& ra) {
  if (c < 0x80) ra += char(c);
  else if (c < 0x800) { ra += char(0xC0 | c >> 6); ra += char(0x80 | (c & 63)); }
  else if (c < 0x10000) { ra += char(0xE0 | c >> 12); ra += char(0x80 | (c >> 6 & 63)); ra += char(0x80 | (c & 63)); }
  else { ra += char(0xF0 | c >> 18); ra += char(0x80 | (c >> 12 & 63)); ra += char(0x80 | (c >> 6 & 63)); ra += char(0x80 | (c & 63)); }
}
bool laSo(uint32_t c) { return c >= '0' && c <= '9'; }
bool laAscii(uint32_t c) { return (c | 32) >= 'a' && (c | 32) <= 'z'; }
bool laDau(uint32_t c) { return c >= 0x300 && c <= 0x36F; }  // dấu rời của chữ dạng NFD
bool laChu(uint32_t c) {
  return laAscii(c) || laDau(c) || (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7) || (c >= 0x1E00 && c <= 0x1EFF) ||
         (c >= 0x370 && c <= 0x52F);
}
bool laTu(uint32_t c) { return laChu(c) || laSo(c); }
bool laCach(uint32_t c) { return c == ' '; }
bool laHoa(uint32_t c) {
  if (c < 0x80) return c >= 'A' && c <= 'Z';
  if (c >= 0xC0 && c <= 0xDE) return c != 0xD7;
  if (c == 0x1A0 || c == 0x1AF) return true;
  if ((c >= 0x100 && c <= 0x17F) || (c >= 0x1E00 && c <= 0x1EFF)) return !(c & 1);
  return false;
}
uint32_t thuong(uint32_t c) {
  if (c < 0x80) return c >= 'A' && c <= 'Z' ? c + 32 : c;
  if (c >= 0xC0 && c <= 0xDE) return c == 0xD7 ? c : c + 32;
  if (c == 0x1A0 || c == 0x1AF) return c + 1;
  return laHoa(c) ? c + 1 : c;
}
// Chữ cái ASCII gốc của một chữ Latin có dấu; 0 khi không rõ.
char boDau(uint32_t c) {
  c = thuong(c);
  if (c < 0x80) return char(c);
  static const struct { uint16_t a, b; char k; } B[] = {
      {0xE0, 0xE5, 'a'}, {0xE6, 0xE6, 'e'}, {0xE7, 0xE7, 'c'}, {0xE8, 0xEB, 'e'}, {0xEC, 0xEF, 'i'}, {0xF1, 0xF1, 'n'},
      {0xF2, 0xF6, 'o'}, {0xF8, 0xF8, 'o'}, {0xF9, 0xFC, 'u'}, {0xFD, 0xFF, 'y'}, {0xDF, 0xDF, 's'}, {0x100, 0x105, 'a'},
      {0x106, 0x10D, 'c'}, {0x10E, 0x111, 'd'}, {0x112, 0x11B, 'e'}, {0x11C, 0x123, 'g'}, {0x128, 0x131, 'i'}, {0x139, 0x142, 'l'},
      {0x143, 0x148, 'n'}, {0x14C, 0x151, 'o'}, {0x152, 0x153, 'e'}, {0x154, 0x159, 'r'}, {0x15A, 0x161, 's'}, {0x162, 0x167, 't'},
      {0x168, 0x173, 'u'}, {0x174, 0x175, 'w'}, {0x176, 0x178, 'y'}, {0x179, 0x17E, 'z'}, {0x1A0, 0x1A1, 'o'}, {0x1AF, 0x1B0, 'u'},
      {0x1EA0, 0x1EB7, 'a'}, {0x1EB8, 0x1EC7, 'e'}, {0x1EC8, 0x1ECB, 'i'}, {0x1ECC, 0x1EE3, 'o'}, {0x1EE4, 0x1EF1, 'u'}, {0x1EF2, 0x1EF9, 'y'}};
  for (const auto& b : B) if (c >= b.a && c <= b.b) return b.k;
  return 0;
}
bool khop(const Cp& s, size_t i, const char* k, bool phanHoa = true) {  // s[i..] bắt đầu bằng k (UTF-8)
  const auto* p = reinterpret_cast<const uint8_t*>(k);
  for (; *p; ++i) {
    uint32_t v = *p++;
    if (v >= 0xE0) { v = (v & 15) << 12 | (p[0] & 63u) << 6 | (p[1] & 63u); p += 2; }
    else if (v >= 0xC0) { v = (v & 31) << 6 | (p[0] & 63u); ++p; }
    if (i >= s.size() || (phanHoa ? s[i] : thuong(s[i])) != v) return false;
  }
  return true;
}
size_t soChu(const char* k) { size_t n = 0; for (; *k; ++k) n += (uint8_t(*k) & 0xC0) != 0x80; return n; }

// ---------- phiên âm từ nước ngoài ----------

bool docDuoc(const std::string& s) { return vtts_text_loai_tu(s.c_str()) == 0; }

const char* tuQuen(const std::string& w) {
  static const struct { const char *a, *b; } B[] = {
      {"google", "gu gồ"}, {"facebook", "phây búc"}, {"youtube", "diu túp"}, {"windows", "uyn đâu"}, {"microsoft", "mai cờ rô sóp"},
      {"iphone", "ai phôn"}, {"ipad", "ai pát"}, {"apple", "áp pồ"}, {"android", "an đờ roi"}, {"laptop", "láp tóp"},
      {"marketing", "ma két ting"}, {"website", "oép sai"}, {"web", "oép"}, {"file", "phai"}, {"chatgpt", "chát gi pi ti"},
      {"kindle", "kin đồ"}, {"ebook", "i búc"}, {"podcast", "pót cát"}, {"zalo", "da lô"}, {"tiktok", "tíc tóc"}, {"game", "ghêm"},
      {"computer", "com piu tơ"}, {"data", "đa ta"}, {"team", "tim"}, {"style", "sờ tai"}, {"robot", "rô bốt"}, {"radio", "ra đi ô"},
      {"photo", "phô tô"}, {"studio", "xờ tu đi ô"}, {"live", "lai"}, {"stream", "xờ trim"}, {"new", "niu"}, {"york", "oóc"},
      {"london", "luân đôn"}, {"singapore", "xinh ga po"}, {"claude", "cờ lốt"}, {"code", "cốt"}, {"the", "đờ"}, {"of", "ốp"}, {"machine", "mờ sin"}, {"smart", "sờ mát"},
      {"and", "en"}, {"john", "giôn"}, {"one", "oăn"}, {"two", "tu"}, {"you", "diu"}, {"love", "lớp"}, {"music", "miu dích"},
      {"pleiku", "pờ lây cu"}, {"ôtô", "ô tô"}, {"café", "cà phê"}, {"cafe", "cà phê"}, {"blog", "bờ lóc"}, {"server", "sơ vơ"}, {"firmware", "phơm oe"},
      {"software", "sóp oe"}, {"hardware", "hát oe"}, {"bluetooth", "bờ lu tút"}, {"reset", "ri xét"}, {"livestream", "lai xờ trim"}};
  for (const auto& b : B) if (w == b.a) return b.b;
  return nullptr;
}

// Âm tiết: phụ âm đầu + vần + phụ âm cuối; vần khép bằng p, t, c, ch mang thanh sắc.
bool themAmTiet(const std::string& dau, const char* van, const char* sac, const char* cuoi, std::string& ra) {
  std::string c = cuoi, d = dau;
  const bool tac = c == "p" || c == "t" || c == "c" || c == "ch";
  const char v0 = van[0];
  const bool truocE = v0 == 'e' || v0 == 'i' || std::strncmp(van, "ê", 2) == 0;
  if (truocE) { if (d == "c") d = "k"; else if (d == "g") d = "gh"; else if (d == "ng") d = "ngh"; }
  if (d == "gi" && v0 == 'i') d = "g";
  if (c == "c" && (v0 == 'i' || std::strcmp(van, "ê") == 0)) c = "ch";
  std::string s = d + (tac ? sac : van) + c;
  if (!docDuoc(s)) s = d + van;
  if (!docDuoc(s)) return false;
  if (!ra.empty()) ra += ' ';
  ra += s;
  return true;
}

// Phiên từ chữ cái Latin theo lối người Việt quen đọc. Chỉ là gần đúng; muốn đúng âm thì nạp từ điển.
bool phienAm(const std::string& tuGoc, std::string& ra) {
  if (const char* q = tuQuen(tuGoc)) { ra = q; return true; }
  std::string w;
  for (char c : tuGoc) if (c >= 'a' && c <= 'z' && !(w.size() && w.back() == c && !std::strchr("aeiou", c))) w += c;
  auto nguyen = [&](size_t i) { return i < w.size() && (std::strchr("aeiou", w[i]) || (w[i] == 'y' && i > 0 && !(i + 1 < w.size() && std::strchr("aeiou", w[i + 1])))); };
  bool coNguyen = false;
  for (size_t i = 0; i < w.size(); ++i) coNguyen |= nguyen(i);
  if (!coNguyen || w.size() > 40) return false;

  struct Dau { const char *k, *v; };
  static const Dau PHU[] = {{"tch", "ch"}, {"sch", "s"}, {"ph", "ph"}, {"th", "th"}, {"sh", "s"}, {"ch", "ch"}, {"kh", "kh"}, {"gh", "g"},
                            {"wh", "w"}, {"qu", "qu"}, {"ck", "c"}, {"tr", "tr"}, {"kn", "n"}, {"wr", "r"},
                            {"b", "b"}, {"c", "c"}, {"d", "đ"}, {"f", "ph"}, {"g", "g"}, {"h", "h"}, {"j", "gi"}, {"k", "c"}, {"l", "l"}, {"m", "m"},
                            {"n", "n"}, {"p", "p"}, {"q", "c"}, {"r", "r"}, {"s", "x"}, {"t", "t"}, {"v", "v"}, {"w", "w"}, {"x", "x"}, {"y", "d"}, {"z", "d"}};
  struct Van { const char *k, *v, *sac, *mo; };  // mo: khi không có phụ âm cuối
  static const Van VAN[] = {{"tion", "", "", ""}, {"eau", "ô", "ố", "ô"}, {"igh", "ai", "ai", "ai"}, {"oo", "u", "ú", "u"}, {"ee", "i", "í", "i"}, {"ea", "i", "í", "i"},
                            {"ou", "ao", "ao", "ao"}, {"ow", "ao", "ao", "ao"}, {"ai", "ây", "ây", "ây"}, {"ay", "ây", "ây", "ây"}, {"ei", "ây", "ây", "ây"}, {"ey", "i", "í", "i"},
                            {"au", "o", "ó", "o"}, {"aw", "o", "ó", "o"}, {"oa", "ô", "ố", "ô"}, {"oi", "oi", "oi", "oi"}, {"oy", "oi", "oi", "oi"}, {"ew", "iu", "iu", "iu"},
                            {"ue", "u", "ú", "u"}, {"ie", "i", "í", "i"}, {"er", "ơ", "ớ", "ơ"}, {"ir", "ơ", "ớ", "ơ"}, {"ur", "ơ", "ớ", "ơ"},
                            {"a", "a", "á", "a"}, {"e", "e", "é", "e"}, {"i", "i", "í", "i"}, {"o", "o", "ó", "ô"}, {"u", "u", "ú", "u"}, {"y", "i", "í", "i"}};
  ra.clear();
  std::string dau;  // phụ âm đang chờ nguyên âm
  size_t i = 0;
  auto roi = [&](const std::string& d) {  // phụ âm đứng riêng: thêm "ờ"
    if (d.empty() || d == "h" || d == "w") return;
    themAmTiet(d, "ờ", "ớ", "", ra);
  };
  while (i < w.size()) {
    if (!nguyen(i)) {
      if (i > 0 && (w.compare(i, 4, "tion") == 0 || w.compare(i, 4, "sion") == 0)) { roi(dau); dau.clear(); ra += ra.empty() ? "sần" : " sần"; i += 4; continue; }
      const Dau* t = nullptr;
      for (const auto& b : PHU) if (w.compare(i, std::strlen(b.k), b.k) == 0) { t = &b; break; }
      if (!t) { ++i; continue; }
      roi(dau);
      dau = t->v;
      if (w.compare(i, 2, "ch") == 0 && (w[i + 2] == 'r' || w[i + 2] == 'l')) dau = "c";
      if ((w[i] == 'c' && t->k[1] == 0) && i + 1 < w.size() && std::strchr("eiy", w[i + 1])) dau = "x";
      i += std::strlen(t->k);
      continue;
    }
    // e câm cuối từ
    if (w[i] == 'e' && i + 1 == w.size() && !ra.empty()) { roi(dau); dau.clear(); ++i; continue; }
    const Van* v = nullptr;
    for (const auto& b : VAN) if (b.v[0] && w.compare(i, std::strlen(b.k), b.k) == 0) {
      if (b.k[1] == 'r' && nguyen(i + 2)) continue;  // "era": r là phụ âm đầu của âm sau
      v = &b;
      break;
    }
    if (!v) { ++i; continue; }
    i += std::strlen(v->k);
    const char *van = v->v, *sac = v->sac;
    // nguyên âm + phụ âm + e câm: a dài, i dài, o dài, u dài
    if (v->k[1] == 0 && i + 2 == w.size() && !nguyen(i) && w[i + 1] == 'e' && w[i] != 'r') {
      switch (v->k[0]) {
        case 'a': van = "ây"; sac = "ây"; break;
        case 'i': case 'y': van = "ai"; sac = "ai"; break;
        case 'o': van = "ô"; sac = "ố"; break;
        case 'u': van = "iu"; sac = "iu"; break;
        default: break;
      }
    }
    // phụ âm cuối: chỉ nhận khi sau nó không phải nguyên âm (hoặc là e câm cuối từ)
    const char* cuoi = "";
    const size_t con = w.size() - i;
    auto dong = [&](size_t n) { return i + n >= w.size() || !nguyen(i + n) || (w[i + n] == 'e' && i + n + 1 == w.size()); };
    size_t an = 0;
    const bool haiChu = con >= 3 && w[i + 1] == 'h' && std::strchr("pthcs", w[i]) && !dong(2);  // ph, th, ch, sh mở đầu âm sau
    if (haiChu) {}
    else if (con >= 2 && w.compare(i, 2, "ng") == 0 && dong(2)) { cuoi = "ng"; an = 2; }
    else if (con >= 2 && (w.compare(i, 2, "ck") == 0) && dong(2)) { cuoi = "c"; an = 2; }
    else if (con >= 2 && w.compare(i, 2, "ph") == 0 && dong(2)) { cuoi = "p"; an = 2; }
    else if (con >= 2 && (w.compare(i, 2, "th") == 0 || w.compare(i, 2, "ch") == 0 || w.compare(i, 2, "sh") == 0) && dong(2)) { cuoi = "t"; an = 2; }
    else if (con >= 1 && dong(1)) {
      an = 1;
      switch (w[i]) {
        case 'm': cuoi = "m"; break;
        case 'n': case 'l': cuoi = "n"; break;
        case 'p': case 'b': case 'f': case 'v': cuoi = "p"; break;
        case 't': case 'd': cuoi = "t"; break;
        case 'c': case 'k': case 'g': case 'q': case 'x': cuoi = "c"; break;
        case 'r': case 'w': case 'h': break;
        case 's': case 'z': cuoi = i + 1 == w.size() ? "" : "t"; if (i + 1 < w.size() && w[i + 1] != 'e') an = 0, cuoi = ""; break;
        default: an = 0;
      }
    }
    i += an;
    if (dau == "w") {  // w + nguyên âm: oa, oe, ui...
      dau.clear();
      const char c = van[0];
      if (c == 'a') { van = "oa"; sac = "oá"; }
      else if (c == 'e') { van = "oe"; sac = "oé"; }
      else if (c == 'i') { van = *cuoi ? "uy" : "uy"; sac = "uý"; }
    }
    if (!*cuoi) van = van == v->v ? v->mo : van;
    if (dau == "qu" && van[0] == 'u') dau = "c";
    if (!themAmTiet(dau, van, sac, cuoi, ra) && !dau.empty()) { roi(dau); themAmTiet("", van, sac, cuoi, ra); }
    dau.clear();
  }
  if (dau != "x" && dau != "h" && dau != "r") roi(dau);
  return !ra.empty();
}

// ---------- viết lại câu ----------

struct DonVi { const char *k, *v; };
// Khoá dài trước. Đứng ngay sau số, sau nó không phải chữ hay số.
const DonVi DON_VI[] = {
    {"km/h", "ki lô mét trên giờ"}, {"km²", "ki lô mét vuông"}, {"km2", "ki lô mét vuông"}, {"cm²", "xăng ti mét vuông"}, {"cm2", "xăng ti mét vuông"},
    {"mm²", "mi li mét vuông"}, {"cm³", "xăng ti mét khối"}, {"cm3", "xăng ti mét khối"}, {"m²", "mét vuông"}, {"m2", "mét vuông"}, {"m³", "mét khối"},
    {"m3", "mét khối"}, {"m/s", "mét trên giây"}, {"kWh", "ki lô oát giờ"}, {"kW", "ki lô oát"}, {"MW", "mê ga oát"}, {"mAh", "mi li am pe giờ"}, {"GHz", "ghi ga héc"},
    {"MHz", "mê ga héc"}, {"kHz", "ki lô héc"}, {"Hz", "héc"}, {"GB", "ghi ga bai"}, {"MB", "mê ga bai"}, {"KB", "ki lô bai"}, {"TB", "tê ra bai"}, {"dB", "đê xi ben"},
    {"km", "ki lô mét"}, {"cm", "xăng ti mét"}, {"mm", "mi li mét"}, {"dm", "đề xi mét"}, {"kg", "ki lô gam"}, {"mg", "mi li gam"}, {"ml", "mi li lít"}, {"mL", "mi li lít"},
    {"ha", "héc ta"}, {"°F", "độ ép"}, {"VNĐ", "đồng"}, {"VND", "đồng"}, {"vnđ", "đồng"}, {"USD", "đô la Mỹ"}, {"EUR", "ơ rô"}, {"tr", "triệu"}, {"m", "mét"}, {"g", "gam"},
    {"l", "lít"}, {"L", "lít"}, {"k", "nghìn"}, {"K", "nghìn"}, {"đ", "đồng"}, {"₫", "đồng"}, {"$", "đô la"}, {"€", "ơ rô"}, {"W", "oát"}, {"V", "vôn"}, {"s", "giây"}, {"%", "phần trăm"}};
const DonVi VIET_TAT[] = {
    {"PGS.TS.", "phó giáo sư tiến sĩ"}, {"PGS.TS", "phó giáo sư tiến sĩ"}, {"PGS. TS.", "phó giáo sư tiến sĩ"}, {"PGS. TS", "phó giáo sư tiến sĩ"}, {"GS.TS.", "giáo sư tiến sĩ"},
    {"GS.TS", "giáo sư tiến sĩ"}, {"GS. TS.", "giáo sư tiến sĩ"}, {"PGS.", "phó giáo sư"}, {"PGS", "phó giáo sư"}, {"GS.", "giáo sư"}, {"ThS.", "thạc sĩ"}, {"ThS", "thạc sĩ"},
    {"TS.", "tiến sĩ"}, {"TS", "tiến sĩ"}, {"BS.", "bác sĩ"}, {"BS", "bác sĩ"}, {"KS.", "kỹ sư"}, {"LS.", "luật sư"}, {"KTS.", "kiến trúc sư"}, {"KTS", "kiến trúc sư"}, {"NXB", "nhà xuất bản"},
    {"NSND", "nghệ sĩ nhân dân"}, {"NSƯT", "nghệ sĩ ưu tú"}, {"UBND", "uỷ ban nhân dân"}, {"HĐND", "hội đồng nhân dân"}, {"THPT", "trung học phổ thông"}, {"THCS", "trung học cơ sở"},
    {"ĐH", "đại học"}, {"CLB", "câu lạc bộ"}, {"TPHCM", "thành phố Hồ Chí Minh"}, {"TP.HCM", "thành phố Hồ Chí Minh"}, {"TP HCM", "thành phố Hồ Chí Minh"}, {"TP. HCM", "thành phố Hồ Chí Minh"}, {"Tp.HCM", "thành phố Hồ Chí Minh"},
    {"Tp. HCM", "thành phố Hồ Chí Minh"}, {"TP.HN", "thành phố Hà Nội"}, {"TP.", "thành phố"}, {"Tp.", "thành phố"}, {"tp.", "thành phố"}, {"TP", "thành phố"}, {"Mr.", "mít tơ"}, {"Mrs.", "mít xít"}, {"Ms.", "mít"}, {"Dr.", "đốc tơ"},
    {"v.v…", "vân vân."}, {"v.v...", "vân vân."}, {"v.v", "vân vân"}, {"vv.", "vân vân."}, {"tr.CN", "trước công nguyên"}, {"USD", "đô la Mỹ"}, {"VND", "đồng Việt Nam"}, {"VNĐ", "đồng Việt Nam"}, {"TCN", "trước công nguyên"}, {"SCN", "sau công nguyên"}, {"vs.", "với"}, {"vs", "với"}};
const char* const TRUOC_LA_MA[] = {"kỷ", "kỉ", "chương", "phần", "tập", "quyển", "cuốn", "hồi", "khóa", "khoá", "lần", "thứ", "mục", "lục", "cấp", "loại", "quý", "bậc", "chiến", "bài", "tiết", "hạng", "kỳ", "kì", "đời", "hội", "thiên"};
const char* const TRUOC_NGAY[] = {"ngày", "sáng", "trưa", "chiều", "tối", "đêm", "hôm", "mùng", "mồng", "nay", "qua", "lễ", "từ", "đến", "tới", "trước", "sau", "hạn"};

int laMa(const Cp& s, size_t i, size_t n) {
  int tong = 0, truoc = 0, lap = 0;
  for (size_t k = n; k-- > 0;) {
    int v;
    switch (s[i + k]) { case 'I': v = 1; break; case 'V': v = 5; break; case 'X': v = 10; break; case 'L': v = 50; break; case 'C': v = 100; break; default: return 0; }
    lap = v == truoc ? lap + 1 : 1;
    if (lap > 3) return 0;
    if (v < truoc) tong -= v; else { tong += v; truoc = v; }
  }
  // chỉ nhận cách viết chuẩn: viết lại rồi so
  static const struct { int v; const char* k; } R[] = {{100, "C"}, {90, "XC"}, {50, "L"}, {40, "XL"}, {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}};
  std::string x;
  if (tong < 1 || tong > 399) return 0;
  int t = tong;
  for (const auto& r : R) while (t >= r.v) { x += r.k; t -= r.v; }
  if (x.size() != n) return 0;
  for (size_t k = 0; k < n; ++k) if (uint32_t(uint8_t(x[k])) != s[i + k]) return 0;
  return tong;
}

class VietLai {
 public:
  VietLai(const Cp& s, bool tuDien) : s_(s), n_(s.size()), tuDien_(tuDien) {}
  std::string chay() {
    ra_.reserve(n_ * 2);
    while (i_ < n_) {
      const uint32_t c = s_[i_];
      const bool dauTu = i_ == 0 || !laTu(s_[i_ - 1]);
      if (dauTu && (lienKet() || vietTat())) continue;
      if ((c == '$' || c == 0x20AC) && i_ + 1 < n_ && laSo(s_[i_ + 1])) { ++i_; docSo(c == '$' ? "đô la" : "ơ rô"); continue; }
      if (dauTu && khop(s_, i_, "US$") && i_ + 3 < n_ && laSo(s_[i_ + 3])) { i_ += 3; docSo("đô la Mỹ"); continue; }
      if (laSo(c)) { docSo(nullptr); continue; }
      if (laChu(c)) { docTu(); continue; }
      docDau(c);
    }
    // bỏ cách thừa và cách đứng trước dấu câu
    std::string x;
    x.reserve(ra_.size());
    for (size_t k = 0; k < ra_.size(); ++k) {
      if (ra_[k] == ' ' && (x.empty() || x.back() == ' ' || (k + 1 < ra_.size() && std::strchr(",.;:!? ", ra_[k + 1])))) continue;
      x += ra_[k];
    }
    return x;
  }

 private:
  uint32_t o(size_t i) const { return i < n_ ? s_[i] : 0; }
  size_t demSo(size_t i) const { size_t k = i; while (k < n_ && laSo(s_[k])) ++k; return k - i; }
  long giaTri(size_t i, size_t d) const { long v = 0; for (size_t k = 0; k < d && k < 9; ++k) v = v * 10 + long(s_[i + k] - '0'); return v; }
  void chep(size_t a, size_t b) { for (; a < b; ++a) ghiChu(s_[a], ra_); }
  void cach() { if (!ra_.empty() && ra_.back() != ' ') ra_ += ' '; }
  void them(const char* t) { cach(); ra_ += t; ra_ += ' '; }
  void soNguyen(long v) { ra_ += std::to_string(v); }
  template <size_t N> bool tuTruoc(const char* const (&ds)[N]) const {  // từ liền trước là một trong các từ này
    size_t b = i_;
    while (b > 0 && laCach(s_[b - 1])) --b;
    size_t a = b;
    while (a > 0 && laChu(s_[a - 1])) --a;
    if (a == b) return false;
    for (const char* t : ds) if (soChu(t) == b - a && khop(s_, a, t, false)) return true;
    return false;
  }

  bool lienKet() {
    if (!khop(s_, i_, "http://", false) && !khop(s_, i_, "https://", false) && !khop(s_, i_, "www.", false)) return false;
    size_t j = i_;
    while (j < n_ && !laCach(s_[j])) ++j;
    while (j > i_ + 4 && !laTu(s_[j - 1]) && s_[j - 1] != '/') --j;
    them("đường liên kết");
    i_ = j;
    return true;
  }
  bool vietTat() {
    for (const auto& v : VIET_TAT) {
      if (!khop(s_, i_, v.k)) continue;
      const size_t d = soChu(v.k);
      if (laChu(v.k[std::strlen(v.k) - 1] & 0x80 ? 'a' : uint8_t(v.k[std::strlen(v.k) - 1])) && laTu(o(i_ + d))) continue;
      // "TP." cuối câu: dấu chấm vừa là viết tắt vừa hết câu
      ra_ += v.v;
      i_ += d;
      if (v.k[std::strlen(v.k) - 1] == '.') { size_t j = i_; while (laCach(o(j))) ++j; if (j >= n_ && ra_.back() != '.') ra_ += '.'; }
      ra_ += ' ';
      return true;
    }
    return false;
  }

  // Đơn vị sau số, kể cả "đồng/kg", "km/h", "%/năm". true khi đã đọc.
  bool docDonVi() {
    size_t j = i_;
    if (laCach(o(j)) && !laCach(o(j + 1))) ++j;
    const bool sat = j == i_;
    for (const auto& d : DON_VI) {
      if (!khop(s_, j, d.k)) continue;
      const size_t k = soChu(d.k);
      const uint32_t cuoi = o(j + k - 1);
      if ((laTu(cuoi) || cuoi == 0xB2 || cuoi == 0xB3) && laTu(o(j + k))) continue;
      if (k == 1 && ((cuoi == 's' && i_ >= 4 && laSo(s_[i_ - 4])) || (cuoi == 'K' && (i_ < 2 || !laSo(s_[i_ - 2]))))) continue;  // 1990s, màn 4K
      if (!sat && (cuoi == 's' || cuoi == 'k' || cuoi == 'K') && k == 1) continue;
      if (o(j + k) == '-' && laChu(o(j + k + 1))) continue;
      if (cuoi == '%') { ra_ += "% "; }  // bộ đọc gốc đã đọc được số kèm %
      else them(d.v);
      i_ = j + k;
      chiaDonVi();
      return true;
    }
    return false;
  }
  void chiaDonVi() {  // "/kg", "/năm"
    if (o(i_) != '/' || !laChu(o(i_ + 1))) return;
    ++i_;
    them("một");
    for (const auto& d : DON_VI) {
      if (!khop(s_, i_, d.k) || d.k[0] == '%') continue;
      const size_t k = soChu(d.k);
      if (laTu(o(i_ + k))) continue;
      them(d.v);
      i_ += k;
      return;
    }
  }
  bool docTien(const char* tien) {  // "$5 triệu" -> "5 triệu đô la"
    if (!tien) return false;
    static const char* const LON[] = {"nghìn", "ngàn", "triệu", "tỷ", "tỉ"};
    if (laCach(o(i_))) for (const char* t : LON) if (khop(s_, i_ + 1, t) && !laTu(o(i_ + 1 + soChu(t)))) { chep(i_, i_ + 1 + soChu(t)); i_ += 1 + soChu(t); break; }
    them(tien);
    return true;
  }
  // Một số có dấu chấm, phẩy bên trong: 1.250.000 hay 3,5
  size_t hetSo(size_t i) const {
    size_t k = i + demSo(i);
    while ((o(k) == '.' || o(k) == ',') && laSo(o(k + 1))) k += 1 + demSo(k + 1);
    return k;
  }

  bool ngayThang() {
    const size_t a = demSo(i_);
    if (i_ > 0 && (s_[i_ - 1] == '/' || s_[i_ - 1] == '-' || s_[i_ - 1] == '.')) return false;
    const uint32_t g = o(i_ + a);
    if (g != '/' && g != '-' && g != '.') return false;
    const size_t j = i_ + a + 1, b = demSo(j);
    if (!b) return false;
    const long x = giaTri(i_, a), y = giaTri(j, b);
    if (o(j + b) == g) {
      const size_t q = j + b + 1, c = demSo(q);
      if (c && !(o(q + c) == g && laSo(o(q + c + 1)))) {
        const long z = giaTri(q, c);
        long ngay = 0, nam = 0;
        if (a == 4 && b <= 2 && c <= 2 && g != '.') { ngay = z; nam = x; }  // 2026-12-24
        else if (a <= 2 && b <= 2 && c == 4) { ngay = x; nam = z; }         // 24-12-2026
        if (ngay >= 1 && ngay <= 31 && y >= 1 && y <= 12 && nam) {
          soNguyen(ngay); ra_ += '/'; soNguyen(y); ra_ += '/'; soNguyen(nam);
          i_ = q + c;
          return true;
        }
      }
      return false;
    }
    if (g != '/' || laSo(o(j + b)) || (o(j + b) == '/' && laSo(o(j + b + 1)))) return false;
    if (a <= 2 && b == 4 && x >= 1 && x <= 12) {  // 12/2026
      static const char* const THANG[] = {"tháng"};
      if (!tuTruoc(THANG)) ra_ += "tháng ";
      soNguyen(x); ra_ += " năm "; soNguyen(y);
      i_ = j + b;
      return true;
    }
    if (a > 3 || b > 3) return false;
    const bool phan = (x == 1 && y >= 2 && y <= 4) || (x == 2 && y == 3) || (x == 3 && y == 4);
    const bool laNgay = x >= 1 && x <= 31 && y >= 1 && y <= 12;
    if (laNgay && tuTruoc(TRUOC_NGAY)) return false;
    if (x == 24 && y == 7) { ra_ += "24 trên 7"; i_ = j + b; return true; }
    if (phan || !laNgay) {
      soNguyen(x);
      ra_ += phan ? " phần " : " trên ";
      if (phan && y == 4) ra_ += "tư"; else soNguyen(y);
      i_ = j + b;
      return true;
    }
    return false;
  }
  // Số điện thoại, tài khoản: đọc từng chữ số.
  bool dienThoai() {
    if (s_[i_] != '0' && !(i_ > 0 && s_[i_ - 1] == '+')) return false;
    size_t k = i_, so = 0, cuoi = i_;
    while (k < n_) {
      const size_t d = demSo(k);
      if (!d) break;
      so += d; k += d; cuoi = k;
      if ((o(k) == '.' || o(k) == '-' || o(k) == ' ') && demSo(k + 1) >= 2) ++k; else break;
    }
    if (so < 9 || so > 13) return false;
    size_t nhom = 0;
    for (size_t j = i_; j < cuoi; ++j) {
      if (!laSo(s_[j])) { ra_ += ", "; nhom = 0; continue; }
      if (nhom++) ra_ += ' ';
      ra_ += char(s_[j]);
    }
    ra_ += ' ';
    i_ = cuoi;
    return true;
  }

  void docSo(const char* tien) {
    if (!tien && (dienThoai() || ngayThang())) return;
    const size_t a = demSo(i_);
    // 8g30, 8g (giờ)
    if (!tien && a <= 2 && o(i_ + a) == 'g' && giaTri(i_, a) <= 24 && demSo(i_ + a + 1) == 2 && !laTu(o(i_ + a + 3))) {
      chep(i_, i_ + a); ra_ += 'h'; chep(i_ + a + 1, i_ + a + 3);
      i_ += a + 3;
      return;
    }
    // giờ và ngày tháng: bộ đọc gốc đã đọc được, chép nguyên
    if (!tien && a <= 2 && (o(i_ + a) == ':' || o(i_ + a) == 'h' || o(i_ + a) == '/')) {
      size_t k = i_ + a + 1;
      if (o(i_ + a) == 'h' || laSo(o(k))) {
        while (laSo(o(k)) || (o(k) == '/' && laSo(o(k + 1)))) ++k;
        if (!laTu(o(k))) {
          chep(i_, k); i_ = k;
          noiKhoang(true);
          return;
        }
      }
    }
    // 1m75, 2kg5
    const size_t k = hetSo(i_);
    if (!tien && o(k) == 'm' && demSo(k + 1) >= 1 && demSo(k + 1) <= 2 && !laTu(o(k + 1 + demSo(k + 1))) && !(o(k + 1) == '2' || o(k + 1) == '3')) {
      chep(i_, k); ra_ += " mét "; i_ = k + 1; chep(i_, i_ + demSo(i_)); i_ += demSo(i_);
      return;
    }
    if (tien) {  // viết kiểu Mỹ: 1,299.50 thành 1.299,50; giữ 3.000 và 12,5
      const bool my = o(i_ + a) == ',' && demSo(i_ + a + 1) == 3;
      for (; i_ < k; ++i_) ra_ += my && s_[i_] == ',' ? '.' : s_[i_] == '.' && (my || demSo(i_ + 1) != 3) ? ',' : char(s_[i_]);
    }
    chep(i_, k);
    i_ = k;
    if (docTien(tien)) return;
    if (noiKhoang(false)) return;
    if (docDonVi()) return;
    // 3x4, 3 × 4
    size_t j = i_;
    while (laCach(o(j))) ++j;
    if ((o(j) == 'x' || o(j) == 'X' || o(j) == 0xD7) && (laSo(o(j + 1)) || (laCach(o(j + 1)) && laSo(o(j + 2))))) { them("nhân"); i_ = j + 1; return; }
    if (o(i_) == '/' && laTu(o(i_ + 1))) { ++i_; them("trên"); return; }
    if (laChu(o(i_))) ra_ += ' ';
  }
  // "10-15", "8h-9h30": thêm "đến". Tỉ số 2-1 (số sau nhỏ hơn) thì chỉ đọc hai số.
  bool noiKhoang(bool luonTang) {
    size_t j = i_;
    if (laCach(o(j))) ++j;
    if (o(j) != '-' && o(j) != 0x2013) return false;
    const bool cachTruoc = j != i_;
    ++j;
    if (laCach(o(j)) != cachTruoc) return false;
    if (cachTruoc) ++j;
    if (!laSo(o(j))) return false;
    const size_t k = hetSo(j);
    if (o(k) == '-' && laSo(o(k + 1))) return false;
    size_t a = i_;
    while (a > 0 && (laSo(s_[a - 1]) || ((s_[a - 1] == '.' || s_[a - 1] == ',') && a > 1 && laSo(s_[a - 2])))) --a;
    const bool tang = luonTang || k - j > i_ - a || giaTri(j, demSo(j)) > giaTri(a, demSo(a)) || (giaTri(j, demSo(j)) == giaTri(a, demSo(a)));
    them(tang ? "đến" : "");
    i_ = j;
    return true;
  }

  void docTu() {
    size_t j = i_;
    bool hoa = true;
    while (j < n_ && laChu(s_[j])) { hoa = hoa && (laHoa(s_[j]) || laDau(s_[j])); ++j; }
    const size_t d = j - i_;
    if (hoa && laSo(o(j))) {  // mã sản phẩm ESP32, RTX3060: bộ đọc gốc đọc từng chữ
      while (j < n_ && ((s_[j] >= 'A' && s_[j] <= 'Z') || laSo(s_[j]))) ++j;
      if (!laTu(o(j))) { chep(i_, j); i_ = j; return; }
      j = i_ + d;
    }
    if (hoa && d <= 6 && !laTu(o(j))) {
      const int v = laMa(s_, i_, d);
      if (v && (tuTruoc(TRUOC_LA_MA) || (d >= 2 && v < 40 && !(d == 2 && (khop(s_, i_, "VI") || khop(s_, i_, "XI") || khop(s_, i_, "XX"))) && s_[i_] != 'C' && s_[i_] != 'L'))) {
        soNguyen(v);
        i_ = j;
        return;
      }
    }
    std::string goc, nho;
    bool toanAscii = true;
    for (size_t k = i_; k < j; ++k) {
      ghiChu(s_[k], goc);
      if (laDau(s_[k])) { toanAscii = false; continue; }
      toanAscii = toanAscii && s_[k] < 0x80;
      ghiChu(thuong(s_[k]), nho);
    }
    i_ = j;
    const int loai = d <= 60 ? vtts_text_loai_tu(goc.c_str()) : 1;
    if (loai == 0 || (loai == 1 && tuDien_ && d <= 60)) {
      ra_ += goc;
      if (laSo(o(i_)) || (o(i_) == '/' && laChu(o(i_ + 1)))) ra_ += ' ';
      return;
    }
    cach();
    std::string x;
    if (!toanAscii && thuong(s_[j - 1]) == 'k') {  // Đắk Lắk
      x = goc.substr(0, goc.size() - 1) + "c";
      if (docDuoc(x)) { ra_ += x; ra_ += laTu(o(i_)) ? " " : ""; return; }
    }
    if (!tuQuen(nho)) {
      nho.clear();
      for (size_t k = j - d; k < j; ++k) if (const char c = laDau(s_[k]) ? 0 : boDau(s_[k])) nho += c;
    }
    if (phienAm(nho, x)) { ra_ += x; }
    else {  // không có nguyên âm: đánh vần từng nhóm chữ hoa
      size_t dem = 0;
      for (char c : nho) if (c >= 'a' && c <= 'z') { if (dem && dem % 4 == 0) ra_ += ' '; ra_ += char(c - 32); if (++dem >= 32) break; }
    }
    if (laTu(o(i_))) ra_ += ' ';
  }

  void docDau(uint32_t c) {
    ++i_;
    switch (c) {
      case '(': case '[': case '{': {
        size_t k = ra_.size();
        while (k && ra_[k - 1] == ' ') --k;
        if (k && !std::strchr(".,;:!?", ra_[k - 1])) { ra_.resize(k); ra_ += ", "; }
        break;
      }
      case ')': case ']': case '}': {
        size_t k = i_;
        while (laCach(o(k))) ++k;
        if (k < n_ && laTu(o(k))) { while (!ra_.empty() && ra_.back() == ' ') ra_.pop_back(); ra_ += ", "; }
        break;
      }
      case '_': case '*': case '#': case '~': case '|': case '\\': case '^': case '<': case '>': case 0x2022: case 0xB7: cach(); break;
      case '/': {
        static const char* const GIA[] = {"đồng", "la", "triệu", "tỷ", "tỉ", "nghìn", "ngàn", "Mỹ"};
        --i_;
        const bool gia = tuTruoc(GIA);
        ++i_;
        if (demSo(i_) == 4) them("năm"); else if (gia && laChu(o(i_))) them("một"); else cach();
        break;
      }
      case '-':  // gạch nối trong từ ghép: cách; gạch ngang giữa câu: nghỉ
        if (laCach(o(i_)) && i_ >= 2 && laCach(s_[i_ - 2])) { while (!ra_.empty() && ra_.back() == ' ') ra_.pop_back(); ra_ += ra_.empty() ? "" : ","; }
        else if (laSo(o(i_)) && (i_ < 2 || laCach(s_[i_ - 2]))) ra_ += '-';
        else cach();
        break;
      case 0xD7: them("nhân"); break;
      case 0x2264: them("nhỏ hơn hoặc bằng"); break;
      case 0x2265: them("lớn hơn hoặc bằng"); break;
      case 0x20AB: them("đồng"); break;
      case 0xBD: them("một phần hai"); break;
      case 0xBC: them("một phần tư"); break;
      default: ghiChu(c, ra_);
    }
  }

  const Cp& s_;
  size_t n_, i_ = 0;
  bool tuDien_;
  std::string ra_;
};

// ---------- tách câu ----------

constexpr size_t TU_MAX = 40;

size_t demTu(const Cp& s, size_t a, size_t b) {
  size_t t = 0;
  for (size_t i = a; i < b; ++i) t += !laCach(s[i]) && (i == a || laCach(s[i - 1]));
  return t;
}
// Dấu chấm ở s[i] thuộc một chữ viết tắt hay số thứ tự, không phải hết câu.
bool chamVietTat(const Cp& s, size_t dau, size_t i) {
  size_t a = i;
  while (a > dau && !laCach(s[a - 1]) && s[a - 1] != '(' && s[a - 1] != '"' && s[a - 1] != 0x201C) --a;
  const size_t d = i - a;
  if (!d) return false;
  size_t b = i + 1;
  while (b < s.size() && laCach(s[b])) ++b;
  // 1. 2. đầu đoạn
  bool so = true;
  for (size_t k = a; k < i; ++k) so = so && laSo(s[k]);
  if (so) return a == dau && d <= 3;
  if (d == 1 && laHoa(s[a])) return a > dau || b < s.size();  // chữ cái đầu của tên: Nguyễn V. An
  bool chamTrong = false;  // v.d, e.g, U.S: chữ ngắn có chấm ở giữa
  for (size_t k = a, m = a; k <= i; ++k) if (k == i || s[k] == '.') { chamTrong = (chamTrong || k < i) && k - m <= 2; m = k + 1; if (k - a > 0 && !chamTrong && k < i) break; }
  if (chamTrong && !khop(s, a, "v.v") && !laSo(s[a])) return true;
  static const char* const TAT[] = {"TP", "Tp", "tp", "Q", "P", "TX", "TT", "H", "ThS", "TS", "PGS", "GS", "BS", "KS", "LS", "KTS", "CN", "PGS.TS", "GS.TS", "Mr", "Mrs", "Ms", "Dr", "St", "tr", "Tr", "vs", "No", "Đ/c", "đ/c"};
  for (const char* t : TAT) if (soChu(t) == d && khop(s, a, t)) return true;
  if ((d == 3 && khop(s, a, "v.v")) || (d == 2 && khop(s, a, "vv"))) return b < s.size() && !laHoa(s[b]);
  return false;
}
void nap(const Cp& s, size_t a, size_t b, std::vector<std::string>& ra) {
  while (a < b && laCach(s[a])) ++a;
  while (b > a && laCach(s[b - 1])) --b;
  bool co = false;
  for (size_t i = a; i < b && !co; ++i) co = laTu(s[i]) || s[i] >= 0x250;
  if (!co) return;
  std::string x;
  x.reserve((b - a) * 2);
  for (size_t i = a; i < b; ++i) ghiChu(s[i], x);
  ra.push_back(std::move(x));
}
// Câu dài hơn 40 từ: cắt ở dấu nghỉ lớn nhất gần giữa sức đọc, không có thì cắt ở khoảng trắng.
void napCau(const Cp& s, size_t a, size_t b, std::vector<std::string>& ra) {
  while (a < b) {
    while (a < b && laCach(s[a])) ++a;
    const size_t tu = demTu(s, a, b);
    if (tu <= TU_MAX && b - a <= 400) { nap(s, a, b, ra); return; }
    size_t t = 0, cat[3] = {0, 0, 0};
    for (size_t i = a; i < b && i - a < 400; ++i) {
      if (!laCach(s[i]) || i == a) continue;
      if (++t > TU_MAX) break;
      cat[2] = i;
      if (t < 8 || tu - t < 4) continue;
      const uint32_t c = s[i - 1];
      if (c == ';' || c == ':') cat[0] = i;
      else if (c == ',' || c == 0x2013 || c == 0x2014 || c == ')') cat[1] = i;
    }
    size_t k = cat[0] ? cat[0] : cat[1] ? cat[1] : cat[2];
    if (!k || k <= a) k = a + 400 < b ? a + 400 : b;  // chuỗi dài không khoảng trắng
    nap(s, a, k, ra);
    a = k;
  }
}

}  // namespace

std::string chuanHoaDoc(const std::string& cau, bool coTuDien) {
  Cp s;
  giaiChu(cau, s);
  return VietLai(s, coTuDien).chay();
}

void tachCau(const std::string& doan, std::vector<std::string>& ra) {
  ra.clear();
  Cp s;
  s.reserve(doan.size());
  size_t dau = 0;
  // Xuống dòng luôn là hết câu.
  auto doanCon = [&](size_t a, size_t b) {
    giaiChu(doan.substr(a, b - a), s);
    size_t bat = 0;
    while (bat < s.size() && laCach(s[bat])) ++bat;
    for (size_t i = bat; i < s.size(); ++i) {
      const uint32_t c = s[i];
      if (c != '.' && c != '!' && c != '?' && c != 0x2026) continue;
      size_t j = i + 1;
      while (j < s.size() && (s[j] == '.' || s[j] == '!' || s[j] == '?' || s[j] == 0x2026)) ++j;
      const bool motCham = c == '.' && j == i + 1;
      while (j < s.size() && (s[j] == '"' || s[j] == '\'' || s[j] == ')' || s[j] == ']' || s[j] == 0x201D || s[j] == 0x2019 || s[j] == 0xBB)) ++j;
      if (j < s.size() && !laCach(s[j])) continue;  // số thập phân, tên miền, v.v.
      size_t k = j;
      while (k < s.size() && laCach(s[k])) ++k;
      if (motCham && chamVietTat(s, bat, i)) continue;
      if (k < s.size() && laChu(s[k]) && !laHoa(s[k])) { i = j - 1; continue; }  // còn chữ thường phía sau: chưa hết câu
      napCau(s, bat, j, ra);
      bat = k;
      i = k ? k - 1 : 0;
    }
    if (bat < s.size()) napCau(s, bat, s.size(), ra);
  };
  for (size_t i = 0; i <= doan.size(); ++i) {
    if (i < doan.size() && doan[i] != '\n' && doan[i] != '\r') continue;
    if (i > dau) doanCon(dau, i);
    dau = i + 1;
  }
}

// ---------- bộ đọc ----------

namespace {

constexpr float DICH_TO = 0.126f;  // độ to đích, khoảng -18 dBFS. Các giọng gốc lệch nhau tới 7 dB nên phải cân lại từng giọng.
constexpr int KHUC_DAU = 16, KHUC = 64;  // khung 11,6 ms: khúc đầu 0,19 giây tiếng, các khúc sau tới 0,74 giây

// Kiểm tệp giọng trước khi tính: bộ suy luận tin kích thước khai trong tệp.
class KiemGiong {
 public:
  KiemGiong(const vtts_model& m, const uint8_t* tep, size_t n) : m_(m), tep_(tep), n_(n) {}
  bool dat() {
    const int H = m_.d_hidden, A = m_.a_hidden, C = m_.v_dim, M = m_.v_mult;
    auto trong = [](int v, int a, int b) { return v >= a && v <= b; };
    if (m_.decoder != VTTS_DEC_VOCOS || !trong(m_.vocab, 65, 1024) || !trong(m_.latent, 1, 512) || !trong(m_.hop, 64, 512) || (m_.hop & (m_.hop - 1)) ||
        !trong(m_.sample_rate, 8000, 48000) || !trong(m_.max_duration, 1, 200) || !trong(H, 1, 512) || !trong(A, 1, 512) || !trong(m_.d_depth, 0, 12) ||
        !trong(m_.a_token_depth, 0, 12) || !trong(m_.a_frame_depth, 0, 12) || !leNho(m_.d_kernel) || !leNho(m_.a_kernel) || !trong(C, 8, 512) || !trong(m_.v_blocks, 1, 16) ||
        !trong(M, 1, 8) || C * M > 2048 || !trong(m_.prosody, 0, 1) || !trong(m_.p_depth, 0, 8) ||
        6 + m_.a_frame_depth + m_.v_blocks + (m_.prosody ? m_.p_depth + 2 : 0) > 40)
      return false;
    f("duration.emb.weight", m_.vocab, H);
    for (int i = 0; i < m_.d_depth; ++i) khoi("duration.blocks", i, H, m_.d_kernel, true);
    f("duration.out.weight", 1, H);
    f("duration.out.bias", 1);
    f("acoustic.emb.weight", m_.vocab, A);
    for (int i = 0; i < m_.a_token_depth; ++i) khoi("acoustic.token_blocks", i, A, m_.a_kernel, true);
    f("acoustic.pos.weight", A, 2);
    f("acoustic.pos.bias", A);
    if (m_.prosody) {
      for (int i = 0; i < m_.p_depth; ++i) khoi("acoustic.pitch_blocks", i, A, m_.a_kernel, false);
      lop("acoustic.pitch_out", 2, A, 1, false, false);
      lop("acoustic.pitch_emb", A, 2, 3, false, false);
    }
    for (int i = 0; i < m_.a_frame_depth; ++i) khoi("acoustic.frame_blocks", i, A, m_.a_kernel, false);
    lop("acoustic.out", m_.latent, A, 1, false, false);
    lop("decoder.pre", C, m_.latent, 7, false, false);
    chuan("decoder.norm", C);
    char t[64];
    for (int i = 0; i < m_.v_blocks; ++i) {
      std::snprintf(t, sizeof t, "decoder.blocks.%d.dw.weight", i); f(t, C, 1, 7);
      std::snprintf(t, sizeof t, "decoder.blocks.%d.dw.bias", i); f(t, C);
      std::snprintf(t, sizeof t, "decoder.blocks.%d.norm", i); chuan(t, C);
      std::snprintf(t, sizeof t, "decoder.blocks.%d.pw1", i); lop(t, C * M, C, 1, false, true);
      std::snprintf(t, sizeof t, "decoder.blocks.%d.pw2", i); lop(t, C, C * M, 1, false, true);
      std::snprintf(t, sizeof t, "decoder.blocks.%d.gamma", i); f(t, C);
    }
    chuan("decoder.final_norm", C);
    lop("decoder.head", 4 * m_.hop + 2, C, 1, false, false);
    return dat_;
  }

 private:
  static bool leNho(int k) { return k >= 1 && k <= 9 && (k & 1); }
  // Con trỏ nằm trọn trong tệp: phép cộng 32 bit của bộ đọc gốc có thể tràn với tệp hỏng.
  bool trongTep(const void* p, size_t byte) const { return byte <= n_ && uintptr_t(p) - uintptr_t(tep_) <= n_ - byte; }
  bool lanh(const float* p, size_t n) const {
    if (!trongTep(p, n * 4)) return false;
    for (size_t i = 0; i < n; ++i) if (!(p[i] > -1e6f && p[i] < 1e6f)) return false;  // cả NaN
    return true;
  }
  static bool dang(const vtts_tensor* t, int a, int b, int c) { return t->shape[0] == a && t->shape[1] == b && t->shape[2] == c && t->shape[3] == 1; }
  void f(const char* ten, int a, int b = 1, int c = 1) {
    if (!dat_) return;
    const vtts_tensor* t = vtts_find(&m_, ten);
    dat_ = t && t->dtype == 0 && dang(t, a, b, c) && lanh(static_cast<const float*>(t->data), size_t(a) * size_t(b) * size_t(c));
  }
  void lop(const char* ten, int co, int ci, int k, bool chiF, bool chiQ) {
    if (!dat_) return;
    char t[80];
    std::snprintf(t, sizeof t, "%s.bias", ten);
    f(t, co);
    std::snprintf(t, sizeof t, "%s.weight.q8", ten);
    const vtts_tensor* q = vtts_find(&m_, t);
    std::snprintf(t, sizeof t, "%s.weight", ten);
    if (vtts_find(&m_, t)) { f(t, co, ci, k); dat_ = dat_ && !chiQ; }
    else dat_ = dat_ && q && !chiF;
    if (q) dat_ = dat_ && q->dtype == 1 && dang(q, co, k, ci) && trongTep(q->data, size_t(co) * size_t(k) * size_t(ci)) && lanh(q->scale, size_t(co));
  }
  void chuan(const char* ten, int c) {
    char t[80];
    std::snprintf(t, sizeof t, "%s.weight", ten); f(t, c);
    std::snprintf(t, sizeof t, "%s.bias", ten); f(t, c);
  }
  void khoi(const char* dau, int i, int c, int k, bool chiF) {
    char t[64];
    std::snprintf(t, sizeof t, "%s.%d.conv", dau, i); lop(t, c, c, k, chiF, false);
    std::snprintf(t, sizeof t, "%s.%d.norm", dau, i); chuan(t, c);
  }
  const vtts_model& m_;
  const uint8_t* tep_;
  size_t n_;
  bool dat_ = true;
};

// Bộ đọc từ điển gốc không kiểm biên: đi hết các khối một lần khi nạp.
bool kiemTuDien(const vtts_lex& x) {
  const uint8_t* het = x.blob + x.size;
  if (!x.n_blocks || !x.block || x.n_words > 2000000 || (uint64_t(x.n_blocks) - 1) * x.block >= x.n_words || uint64_t(x.n_blocks) * x.block < x.n_words) return false;
  for (uint32_t b = 0; b < x.n_blocks; ++b) {
    const uint8_t* m = x.blob + 32 + 4 * size_t(b);
    const uint32_t o = uint32_t(m[0]) | uint32_t(m[1]) << 8 | uint32_t(m[2]) << 16 | uint32_t(m[3]) << 24;
    if (o >= size_t(het - x.blocks)) return false;
    const uint8_t* p = x.blocks + o;
    uint32_t n = x.n_words - b * x.block, dai = 0;
    if (n > x.block) n = x.block;
    for (uint32_t i = 0; i < n; ++i) {
      if (het - p < 3) return false;
      const uint32_t chung = p[0], rieng = p[1];
      if (chung > dai || (i == 0 && chung) || chung + rieng >= 250 || size_t(het - p) < 3 + size_t(rieng)) return false;
      dai = chung + rieng;
      p += 2 + rieng;
      const uint32_t am = *p++;
      if (size_t(het - p) < am) return false;
      for (uint32_t k = 0; k < am; ++k) if (p[k] >= 160 || p[k] % 40 == 39) return false;
      p += am;
    }
  }
  for (int i = 0; i < x.n_labels; ++i) {
    const uint8_t* e = x.blob + x.lab[i];
    for (int k = 1; k <= e[0]; ++k) if (e[k] < 65 || e[k] > 106) return false;
  }
  return true;
}

bool docTron(Nguon& ng, uint8_t* ra, uint32_t n) {
  for (uint32_t o = 0; o < n;) {
    const uint32_t c = n - o < 32768 ? n - o : 32768, d = ng.doc(o, ra + o, c);
    if (d == 0 || d > c) return false;
    o += d;
  }
  return true;
}
uint8_t* can16(uint8_t* p) { return reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(p) + 15) & ~uintptr_t(15)); }

int soBoMo = 0;  // bảng tra của bộ suy luận là biến chung: chỉ một GiongDoc mở mỗi lúc

}  // namespace

struct GiongDoc::Ruot {
  Khoi tep, chung, vung, tuDien;
  vtts_model* m = nullptr;
  vtts_text_ws* ws = nullptr;
  vtts_lex* lex = nullptr;
  uint8_t* nen = nullptr;  // vùng tính của bộ suy luận
  size_t nenN = 0;
  int16_t* pcm = nullptr;
  bool coTuDien = false;

  // trạng thái của lần noi() đang chạy
  float dai = 1;
  bool (*trao)(void*, const int16_t*, int) = nullptr;
  void* ng = nullptr;
  bool dung = false, daCoTieng = false;
  // cân độ to: năng lượng trung bình của phần có tiếng, hệ số đang dùng
  float nl = 0.004f, dem = 6, to = 2;

  Ruot() { ++soBoMo; }
  ~Ruot() { vtts_par_dong(); vtts_dat_bang(nullptr); --soBoMo; }

  bool gui(int n) {
    if (!trao(ng, pcm, n)) dung = true;
    return !dung;
  }
  bool im(int ms) {
    int con = m->sample_rate * ms / 1000;
    const int khoi = KHUC * m->hop;
    std::memset(pcm, 0, size_t(con < khoi ? con : khoi) * 2);
    for (; con > 0; con -= khoi) if (!gui(con < khoi ? con : khoi)) return false;
    return true;
  }
  static int nhanPcm(const float* x, long n, void* u) {
    Ruot& r = *static_cast<Ruot*>(u);
    float e = 0, dinh = 0;
    for (long i = 0; i < n; ++i) { const float a = fabsf(x[i]); if (a < 8.0f) { e += a * a; if (a > dinh) dinh = a; } }
    if (n > 0 && (e /= float(n)) > 1e-4f) { r.nl += (e - r.nl) / (r.dem + 1); if (r.dem < 300) ++r.dem; }
    float moi = DICH_TO / sqrtf(r.nl); moi = moi < 0.4f ? 0.4f : moi > 3.0f ? 3.0f : moi;
    if (dinh * moi > 0.97f) moi = 0.97f / dinh;
    const float cu = dinh * r.to > 1.0f ? moi : r.to; const long doc = n < 256 ? n : 256;  // đổi hệ số dần trong 256 mẫu cho khỏi lụp bụp
    r.to = moi;
    for (long i = 0; i < n; ++i) {
      const float v = x[i] * (i < doc ? cu + (moi - cu) * float(i) / float(doc) : moi) * 32767.0f;
      r.pcm[i] = v >= 32767.0f ? 32767 : v > -32767.0f ? int16_t(lrintf(v)) : v <= -32767.0f ? -32767 : 0;  // NaN thành 0
    }
#if defined(ESP_PLATFORM)
    vTaskDelay(1);  // cho tác vụ nghỉ của nhân này chạy, khỏi chạm chó canh
#endif
    return r.gui(int(n)) ? 0 : 1;
  }
  static int nhanMa(const int32_t* ids, int n, void* u) {
    Ruot& r = *static_cast<Ruot*>(u);
    if (r.daCoTieng && !r.im(VTTS_CHUNK_GAP_MS)) return 1;
    r.daCoTieng = true;
    if (vtts_synthesize_stream_ex(r.m, ids, n, r.dai, KHUC_DAU, KHUC, nhanPcm, &r, r.nen, r.nenN) < 0) r.dung = true;
    return r.dung ? 1 : 0;
  }
};

GiongDoc::GiongDoc() = default;
GiongDoc::~GiongDoc() = default;

bool GiongDoc::mo(Nguon* tep, std::string& loi) {
  dong();
  if (soBoMo) { loi = "Giọng đọc đang được dùng ở chỗ khác"; return false; }
  const uint32_t n = tep ? tep->co() : 0;
  if (n < 1024 || n > 6u << 20) { loi = "Chưa có giọng đọc"; return false; }
  std::unique_ptr<Ruot> r(new (std::nothrow) Ruot);
  const size_t cM = (sizeof(vtts_model) + 15) & ~size_t(15), cW = (sizeof(vtts_text_ws) + 15) & ~size_t(15), cB = (vtts_bang_bytes() + 15) & ~size_t(15);
  if (!r || !r->chung.cap(cM + cW + cB + sizeof(vtts_lex) + 32) || !r->tep.cap(size_t(n) + 48)) { loi = "Thiếu bộ nhớ cho giọng đọc"; return false; }
  // Phép tính vector PIE chỉ chạy khi trọng số căn 16 byte (tệp đã căn sẵn so với đầu tệp) và nạp trước 16 byte kế tiếp.
  uint8_t* const giong = can16(r->tep.p);
  if (!docTron(*tep, giong, n)) { loi = "Không đọc được tệp giọng"; return false; }
  uint8_t* p = can16(r->chung.p);
  std::memset(p, 0, cM + cW + cB);
  r->m = reinterpret_cast<vtts_model*>(p);
  r->ws = reinterpret_cast<vtts_text_ws*>(p + cM);
  r->lex = reinterpret_cast<vtts_lex*>(p + cM + cW + cB);
  if (vtts_init(r->m, giong, n) != VTTS_OK || !KiemGiong(*r->m, giong, n).dat()) { loi = "Tệp giọng hỏng hoặc sai phiên bản"; return false; }
  vtts_lang che;
  const int bo = vtts_token_set(r->m);
  if ((bo != VTTS_TOKSET_VI_EN && bo != VTTS_TOKSET_V1) || vtts_text_model_lang(bo, r->m->text_mode, &che) != 0 || che == VTTS_LANG_EN) {
    loi = "Tệp giọng này không đọc được tiếng Việt";
    return false;
  }
  if (!(r->m->expressiveness > 0.0f && r->m->expressiveness < 4.0f)) r->m->expressiveness = 1.0f;
  vtts_dat_bang(p + cM + cW);
  r->nenN = vtts_stream_arena_bytes(r->m, VTTS_TEXT_MAX_IDS, KHUC);
  const size_t cP = size_t(KHUC) * size_t(r->m->hop) * 2;
  if (!r->nenN || r->nenN > 6u << 20 || !r->vung.cap(r->nenN + cP + 32)) { loi = "Thiếu bộ nhớ cho giọng đọc"; return false; }
  r->pcm = reinterpret_cast<int16_t*>(can16(r->vung.p));
  r->nen = can16(r->vung.p) + ((cP + 15) & ~size_t(15));
  ruot_ = std::move(r);
  return true;
}

bool GiongDoc::moTuDien(Nguon* tep, std::string& loi) {
  if (!ruot_) { loi = "Chưa mở giọng đọc"; return false; }
  Ruot& r = *ruot_;
  r.coTuDien = false;
  r.tuDien.tra();
  if (vtts_token_set(r.m) != VTTS_TOKSET_VI_EN) { loi = "Giọng này không đọc được tiếng Anh"; return false; }
  const uint32_t n = tep ? tep->co() : 0;
  if (n < 64 || n > 4u << 20) { loi = "Chưa có từ điển đọc"; return false; }
  if (!r.tuDien.cap(n)) { loi = "Thiếu bộ nhớ cho từ điển"; return false; }
  if (!docTron(*tep, r.tuDien.p, n)) { loi = "Không đọc được từ điển"; r.tuDien.tra(); return false; }
  if (vtts_lex_init(r.lex, r.tuDien.p, n) != 0 || !kiemTuDien(*r.lex)) { r.tuDien.tra(); loi = "Từ điển đọc hỏng"; return false; }
  return r.coTuDien = true;
}

void GiongDoc::dong() { ruot_.reset(); }
int GiongDoc::tanSo() { return ruot_ ? ruot_->m->sample_rate : 0; }

bool GiongDoc::noi(const std::string& cau, float tocDo, bool (*trao)(void*, const int16_t*, int), void* ng) {
  if (!ruot_ || !trao) return false;
  Ruot& r = *ruot_;
  if (!(tocDo >= 0.5f)) tocDo = tocDo < 0.5f ? 0.5f : 1.0f;
  if (tocDo > 2.0f) tocDo = 2.0f;
  r.dai = 1.0f / tocDo;
  r.trao = trao; r.ng = ng;
  r.dung = r.daCoTieng = false;
  vtts_par_mo(0);
  vtts_text_opts tc = {};
  tc.lang = vtts_token_set(r.m) == VTTS_TOKSET_V1 ? VTTS_LANG_V1 : VTTS_LANG_VI;
  tc.lex = r.coTuDien ? r.lex : nullptr;
  std::vector<std::string> khuc;
  tachCau(cau, khuc);
  for (const std::string& k : khuc) {
    const std::string chu = chuanHoaDoc(k, r.coTuDien);
    if (vtts_text_to_ids_ex(chu.c_str(), r.ws, &tc, Ruot::nhanMa, &r) < 0 || r.dung) return false;
  }
  return !r.daCoTieng || r.im(VTTS_CHUNK_GAP_MS);
}

}  // namespace kg
