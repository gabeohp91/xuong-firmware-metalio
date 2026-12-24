#include "kg_tinthe.h"

#include <quirc.h>

#include <algorithm>
#include <cstring>

#include "kg_goi.h"
#include "kg_the.h"

namespace kg {
// Mã ngân hàng Napas (BIN) theo danh sách công khai của VietQR ngày 24/12/2026.
const NganHang NGANHANG[] = {
    {"970436", "Vietcombank"},
    {"970407", "Techcombank"},
    {"970422", "MB Bank"},
    {"970418", "BIDV"},
    {"970415", "VietinBank"},
    {"970405", "Agribank"},
    {"970432", "VPBank"},
    {"970416", "ACB"},
    {"970423", "TPBank"},
    {"970403", "Sacombank"},
    {"970441", "VIB"},
    {"970437", "HDBank"},
    {"970443", "SHB"},
    {"970426", "MSB"},
    {"970448", "OCB"},
    {"970449", "LPBank"},
    {"970440", "SeABank"},
    {"970431", "Eximbank"},
    {"970425", "ABBANK"},
    {"970409", "Bac A Bank"},
    {"970438", "BaoViet Bank"},
    {"546034", "Cake"},
    {"970444", "CBBank"},
    {"422589", "CIMB"},
    {"970446", "Co-opBank"},
    {"970434", "Indovina Bank"},
    {"668888", "KBank"},
    {"970452", "KienlongBank"},
    {"970463", "Kookmin TP.HCM"},
    {"970462", "Kookmin Hà Nội"},
    {"970414", "MBV"},
    {"971025", "MoMo"},
    {"970428", "Nam A Bank"},
    {"970419", "NCB"},
    {"970430", "PGBank"},
    {"970412", "PVcomBank"},
    {"971133", "PVcomBank Pay"},
    {"970400", "Saigonbank"},
    {"970429", "SCB"},
    {"970424", "Shinhan Bank"},
    {"963388", "Timo"},
    {"546035", "Ubank"},
    {"970427", "VietABank"},
    {"970433", "Vietbank"},
    {"970454", "BVBank (Bản Việt)"},
    {"970457", "Woori"}
};
const int SO_NGANHANG = int(sizeof(NGANHANG) / sizeof(NGANHANG[0]));

namespace {
void got(std::string& s) { while (!s.empty() && uint8_t(s.back()) <= 32) s.pop_back(); size_t i = 0; while (i < s.size() && uint8_t(s[i]) <= 32) ++i; s.erase(0, i); }
std::string hoa(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32; return s; }
// Bỏ dấu gạch chéo của vCard; dấu chấm phẩy trần thành ranh giới `tach`.
std::string mo_(const std::string& s, const char* tach) {
  std::string r;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\\' && i + 1 < s.size()) { const char c = s[++i]; r += c == 'n' || c == 'N' ? ' ' : c; }
    else if (s[i] == ';') { while (!r.empty() && r.back() == ' ') r.pop_back(); if (!r.empty() && r.back() != ',') r += tach; }
    else r += s[i];
  }
  got(r); while (!r.empty() && (r.back() == ',' || r.back() == ' ')) r.pop_back();
  return r;
}
int so16(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 55 : c >= 'a' && c <= 'f' ? c - 87 : -1; }
std::string giaiQp(const std::string& s) { std::string r; for (size_t i = 0; i < s.size(); ++i) { if (s[i] == '=' && i + 2 < s.size() && so16(s[i + 1]) >= 0 && so16(s[i + 2]) >= 0) { r += char(so16(s[i + 1]) * 16 + so16(s[i + 2])); i += 2; } else if (s[i] != '=') r += s[i]; } return r; }
void docVcard(const std::string& s, TinThe& t) {
  std::string n;
  for (size_t i = 0; i < s.size();) {
    std::string d; bool qp = false;
    for (;;) {  // dòng gập: dòng sau bắt đầu bằng khoảng trắng, hoặc dòng này kết bằng "=" khi là quoted-printable
      size_t e = s.find('\n', i); if (e == std::string::npos) e = s.size();
      std::string p = s.substr(i, e - i); if (!p.empty() && p.back() == '\r') p.pop_back(); i = e + 1; d += p;
      if (d.find(':') != std::string::npos && hoa(d.substr(0, d.find(':'))).find("QUOTED-PRINTABLE") != std::string::npos) qp = true;
      if (qp && !d.empty() && d.back() == '=') { d.pop_back(); if (i < s.size()) continue; }
      if (i < s.size() && (s[i] == ' ' || s[i] == '\t')) { ++i; continue; }
      break;
    }
    const size_t h = d.find(':'); if (h == std::string::npos) continue;
    std::string k = hoa(d.substr(0, h)), v = d.substr(h + 1); if (qp) v = giaiQp(v);
    const size_t c = k.find(';'); if (c != std::string::npos) k.resize(c);
    if (k.size() > 5 && !k.compare(0, 4, "ITEM")) { const size_t q = k.find('.'); if (q != std::string::npos) k.erase(0, q + 1); }
    const auto dat = [&](std::string& o, const char* tach) { if (o.empty()) o = mo_(v, tach); };
    if (k == "FN") dat(t.ten, " "); else if (k == "N") n = v; else if (k == "TITLE") dat(t.chuc, ", "); else if (k == "ORG") dat(t.noi, ", ");
    else if (k == "TEL") { if (!v.compare(0, 4, "tel:")) v.erase(0, 4); dat(t.may, " "); } else if (k == "EMAIL") dat(t.thu, " "); else if (k == "ADR") dat(t.diaChi, ", "); else if (k == "URL") dat(t.web, " ");
  }
  if (t.ten.empty() && !n.empty()) {  // N: họ;tên;đệm
    std::string p[3]; size_t a = 0; for (int i = 0; i < 3 && a <= n.size(); ++i) { size_t e = n.find(';', a); if (e == std::string::npos) e = n.size(); p[i] = mo_(n.substr(a, e - a), " "); a = e + 1; }
    for (int i : {0, 2, 1}) if (!p[i].empty()) t.ten += (t.ten.empty() ? "" : " ") + p[i];
  }
}
// MECARD và WIFI: các mục K:V; có dấu gạch chéo che ký tự đặc biệt.
std::vector<std::pair<std::string, std::string>> cacMuc(const std::string& s, size_t i) {
  std::vector<std::pair<std::string, std::string>> r; std::string k, v; bool sau = false;
  for (; i < s.size(); ++i) {
    const char c = s[i];
    if (c == '\\' && i + 1 < s.size()) { (sau ? v : k) += s[++i]; continue; }
    if (c == ':' && !sau) { sau = true; continue; }
    if (c == ';') { if (sau) r.push_back({hoa(k), v}); k.clear(); v.clear(); sau = false; continue; }
    (sau ? v : k) += c;
  }
  if (sau) r.push_back({hoa(k), v});
  return r;
}
uint16_t crc(const char* p, size_t n) { uint16_t c = 0xFFFF; while (n--) { c ^= uint16_t(uint8_t(*p++)) << 8; for (int i = 0; i < 8; ++i) c = c & 0x8000 ? uint16_t(c << 1 ^ 0x1021) : uint16_t(c << 1); } return c; }
std::string crcChu(const std::string& s) { char b[5]; snprintf(b, sizeof(b), "%04X", crc(s.data(), s.size())); return b; }
std::string tlv(const char* ma, const std::string& v) { char b[8]; snprintf(b, sizeof(b), "%s%02u", ma, unsigned(v.size())); return b + v; }
bool tach(const std::string& s, std::vector<std::pair<std::string, std::string>>& r) {
  for (size_t i = 0; i < s.size();) { if (i + 4 > s.size() || !isdigit(uint8_t(s[i + 2])) || !isdigit(uint8_t(s[i + 3]))) return false; const size_t n = size_t(s[i + 2] - '0') * 10 + size_t(s[i + 3] - '0'); if (i + 4 + n > s.size()) return false; r.push_back({s.substr(i, 2), s.substr(i + 4, n)}); i += 4 + n; }
  return true;
}
bool docTien(const std::string& s, TinThe& t) {
  if (s.size() < 30 || s.compare(0, 6, "000201") || s.compare(s.size() - 8, 4, "6304") || hoa(s.substr(s.size() - 4)) != crcChu(s.substr(0, s.size() - 4))) return false;
  std::vector<std::pair<std::string, std::string>> m, a, b; if (!tach(s, m)) return false;
  for (const auto& x : m) { if (x.first == "38" && a.empty()) { if (!tach(x.second, a)) return false; } else if (x.first == "54") t.soTien = x.second; else if (x.first == "59") t.chuTk = x.second; }
  bool napas = false;
  for (const auto& x : a) { if (x.first == "00") napas = x.second == "A000000727"; else if (x.first == "01" && !tach(x.second, b)) return false; }
  for (const auto& x : b) { if (x.first == "00") t.bin = x.second; else if (x.first == "01") t.tk = x.second; }
  if (!napas || t.bin.empty() || t.tk.empty()) return false;
  t.nganHang = "Ngân hàng " + t.bin; for (int i = 0; i < SO_NGANHANG; ++i) if (t.bin == NGANHANG[i].bin) t.nganHang = NGANHANG[i].ten;
  return true;
}
std::string che(const std::string& s) { std::string r; for (char c : s) { if (c == '\\' || c == ';' || c == ',') r += '\\'; if (c == '\r') continue; if (c == '\n') r += "\\n"; else r += c; } return r; }
}  // namespace

void tachThe(const std::string& tep, std::string& ma, std::string& ghi) {
  ma = tep; ghi.clear(); if (!ma.compare(0, 3, "\xEF\xBB\xBF")) ma.erase(0, 3);
  size_t p = ma.find("\n---");
  if (p != std::string::npos) { size_t e = ma.find('\n', p + 1); if (e != std::string::npos) ghi = ma.substr(e + 1); ma.resize(p); }
  got(ma); got(ghi);
}
TinThe hieuThe(const std::string& tep) {
  TinThe t; std::string ma, ghi; tachThe(tep, ma, ghi); const std::string d = hoa(ma.substr(0, 12));
  if (!d.compare(0, 11, "BEGIN:VCARD")) { t.loai = MA_DANHTHIEP; docVcard(ma, t); }
  else if (!d.compare(0, 7, "MECARD:")) { t.loai = MA_DANHTHIEP; for (const auto& m : cacMuc(ma, 7)) { const std::string& v = m.second; if (m.first == "N") { t.ten = v; const size_t p = v.find(','); if (p != std::string::npos) { std::string s = v.substr(p + 1); got(s); t.ten = v.substr(0, p) + " " + s; } } else if (m.first == "TEL" && t.may.empty()) t.may = v; else if (m.first == "EMAIL" && t.thu.empty()) t.thu = v; else if (m.first == "ADR") t.diaChi = v; else if (m.first == "URL") t.web = v; else if (m.first == "ORG") t.noi = v; else if (m.first == "TITLE") t.chuc = v; } }
  else if (!d.compare(0, 5, "WIFI:")) { t.loai = MA_WIFI; for (const auto& m : cacMuc(ma, 5)) if (m.first == "S") t.mang = m.second; }
  else if (docTien(ma, t)) { t.loai = MA_TIEN; if (!ghi.empty()) { t.chuTk = ghi.substr(0, ghi.find('\n')); got(t.chuTk); } }
  else { t = TinThe(); if (!d.compare(0, 7, "HTTP://") || !d.compare(0, 8, "HTTPS://")) { t.loai = MA_WEB; t.web = ma; } }
  return t;
}
static bool vcf(const std::string& d) { return d.size() > 4 && hoa(d.substr(d.size() - 4)) == ".VCF"; }
bool laThe(const std::string& ten) { return vcf(ten) || loaiTep(ten) == L_TXT; }
bool docThe(const std::string& d, std::string& nd) {
  if (!vcf(d)) return docTep(d, nd, 4000);
  if (!docTep(d, nd, 2 << 20)) return false;
  nd = vietDanhThiep(hieuThe(nd)); return true;
}
std::string vietDanhThiep(const TinThe& t) {
  std::string r = "BEGIN:VCARD\r\nVERSION:3.0\r\nN:" + che(t.ten) + "\r\nFN:" + che(t.ten) + "\r\n";
  const auto th = [&](const char* k, const std::string& v) { if (!v.empty()) r += k + che(v) + "\r\n"; };
  th("TITLE:", t.chuc); th("ORG:", t.noi); th("TEL:", t.may); th("EMAIL:", t.thu); if (!t.diaChi.empty()) r += "ADR:;;" + che(t.diaChi) + ";;;;\r\n"; th("URL:", t.web);
  return r + "END:VCARD";
}
std::string vietTien(const TinThe& t) {
  std::string tk; for (char c : t.tk) { if (c == ' ' || c == '.' || c == '-') continue; if (!isalnum(uint8_t(c))) return ""; tk += c; }
  if (t.bin.size() != 6 || tk.empty() || tk.size() > 19) return "";
  const std::string s = "000201" "010211" + tlv("38", tlv("00", "A000000727") + tlv("01", tlv("00", t.bin) + tlv("01", tk)) + tlv("02", "QRIBFTTA")) + "5303704" "5802VN" "6304";
  return s + crcChu(s) + (t.chuTk.empty() ? "" : "\n---\n" + t.chuTk);
}
std::string nhomSo(const std::string& s) {
  if (s.size() < 7 || !std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; })) return s;
  std::string r; const size_t d = s.size() % 3 == 0 ? 3 : 4; size_t i = 0;
  // bốn số đầu rồi từng nhóm ba hoặc bốn, không để nhóm cuối lẻ
  const size_t nh = (s.size() - d) % 3 == 0 ? 3 : 4;
  for (; i < s.size(); ++i) { if (i >= d && (i - d) % nh == 0) r += ' '; r += s[i]; }
  return r;
}
std::string tomTat(const TinThe& t) {
  switch (t.loai) {
    case MA_DANHTHIEP: { std::string s = t.ten; for (const std::string* p : {&t.may, &t.thu}) if (!p->empty()) s += (s.empty() ? "" : "\n") + *p; return s; }
    case MA_TIEN: return t.nganHang + " " + nhomSo(t.tk) + (t.chuTk.empty() ? "" : "\n" + t.chuTk) + (t.soTien.empty() ? "" : "\nSố tiền ghi sẵn: " + t.soTien);
    case MA_WIFI: return "Quét để vào mạng " + t.mang;
    default: return "";
  }
}
std::string docQr(const Anh& a, int* nhieu) {
  if (nhieu) *nhieu = 0;
  std::string r; quirc* q = a ? quirc_new() : nullptr; if (!q) return r;
  if (quirc_resize(q, a.w, a.h) == 0) {
    uint8_t* b = quirc_begin(q, nullptr, nullptr); std::memcpy(b, a.d.p, size_t(a.w) * a.h); quirc_end(q);
    const int n = quirc_count(q); auto* c = static_cast<quirc_code*>(capLon(sizeof(quirc_code))); auto* d = static_cast<quirc_data*>(capLon(sizeof(quirc_data)));
    int lon = 0;
    for (int i = 0; c && d && i < n; ++i) {  // nhiều mã thì lấy mã to nhất
      quirc_extract(q, i, c); quirc_decode_error_t e = quirc_decode(c, d); if (e) { quirc_flip(c); e = quirc_decode(c, d); } if (e) continue;
      if (nhieu) ++*nhieu;
      const int co = std::abs(c->corners[2].x - c->corners[0].x) + std::abs(c->corners[2].y - c->corners[0].y);
      if (co > lon) { lon = co; r.assign(reinterpret_cast<const char*>(d->payload), size_t(d->payload_len)); }
    }
    traLon(c); traLon(d);
  }
  quirc_destroy(q);
  if (r.find('\0') != std::string::npos) r.clear();
  return r;
}
std::string docQrTep(const std::string& duong) {
  // ảnh chụp màn hình điện thoại vừa khung thứ nhất; ảnh máy ảnh nhiễu hạt đôi khi chỉ đọc được khi thu nhỏ
  for (int k : {1100, 700}) { NguonTep g; Anh a; if (!g.mo(duong) || !giaiAnh(g, k, k * 2, a)) return ""; const std::string s = docQr(a); if (!s.empty()) return s; }
  return "";
}
}  // namespace kg
