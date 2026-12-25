// Từ điển StarDict trên thẻ: .ifo, .idx, .dict hoặc .dict.dz (dictzip đọc nhảy cóc theo khúc).
#include "kg_tudien.h"

#include <ArduinoJson.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <memory>

#include "kg_chu.h"
#include "kg_the.h"

namespace kg {
namespace {
struct BoTu { std::string ten, dict; Khoi idx; std::vector<uint32_t> moc; bool dz = false; uint32_t khuc = 0, dau = 0; std::vector<uint32_t> cho; char kieu = 'm'; };
std::vector<std::unique_ptr<BoTu>> bo; bool daMo = false;
uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
int soSanh(const char* a, const char* b) {
  for (;; ++a, ++b) { const int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : uint8_t(*a), y = *b >= 'A' && *b <= 'Z' ? *b + 32 : uint8_t(*b); if (x != y) return x - y; if (!x) return 0; }
}
bool nap(const std::string& goc) {
  std::string ifo; if (!docTep(goc + ".ifo", ifo, 65536)) return false;
  std::unique_ptr<BoTu> b(new BoTu); const size_t t = ifo.find("bookname="); b->ten = t == std::string::npos ? tenCuoi(goc) : ifo.substr(t + 9, ifo.find_first_of("\r\n", t) - t - 9);
  const size_t k = ifo.find("sametypesequence="); b->kieu = k == std::string::npos ? 0 : ifo[k + 17];
  NguonTep g; if (!g.mo(goc + ".idx") || g.co() > (6u << 20) || !b->idx.cap(g.co()) || g.doc(0, b->idx.p, g.co()) != g.co()) return false;
  for (size_t i = 0, n = 0; i < b->idx.n; ++n) { if (n % 64 == 0) b->moc.push_back(uint32_t(i)); const void* z = memchr(b->idx.p + i, 0, b->idx.n - i); if (!z) break; i = static_cast<const uint8_t*>(z) - b->idx.p + 9; }
  NguonTep d; b->dict = goc + ".dict";
  if (!d.mo(b->dict)) {
    b->dict += ".dz"; if (!d.mo(b->dict)) return false;
    uint8_t h[12]; if (d.doc(0, h, 12) != 12 || h[0] != 0x1F || h[1] != 0x8B || !(h[3] & 4)) return false;
    const uint32_t xl = h[10] | h[11] << 8; std::vector<uint8_t> x(xl); d.doc(12, x.data(), xl); uint32_t p = 12 + xl;
    for (uint32_t i = 0; i + 4 <= xl;) { const uint32_t l = x[i + 2] | x[i + 3] << 8; if (x[i] == 'R' && x[i + 1] == 'A') { b->khuc = x[i + 6] | x[i + 7] << 8; const int n = x[i + 8] | x[i + 9] << 8; for (int q = 0; q < n && i + 10 + q * 2 + 1 < xl; ++q) b->cho.push_back(x[i + 10 + q * 2] | x[i + 11 + q * 2] << 8); } i += 4 + l; }
    if (!b->khuc) return false;
    const auto boChuoi = [&] { uint8_t c; do { if (d.doc(p++, &c, 1) != 1) break; } while (c); };
    if (h[3] & 8) boChuoi();
    if (h[3] & 16) boChuoi();
    if (h[3] & 2) p += 2;
    for (auto& c : b->cho) { const uint32_t n = c; c = p; p += n; } b->cho.push_back(p); b->dz = true;
  }
  LOG_INF("TUDIEN", "%s, %u moc", b->ten.c_str(), unsigned(b->moc.size())); bo.push_back(std::move(b)); return true;
}
void moHet() {
  if (daMo) return; daMo = true;
  for (const char* g : {TUDIEN, "/TuDien", "/dict"}) {
    std::vector<MucTM> v; if (!lietKe(g, v)) continue;
    const auto xem = [&](const std::string& tm) { std::vector<MucTM> w; if (lietKe(tm, w)) for (const auto& m : w) if (!m.thuMuc && m.ten.size() > 4 && m.ten.substr(m.ten.size() - 4) == ".ifo" && bo.size() < 6) nap(tm + "/" + m.ten.substr(0, m.ten.size() - 4)); };
    xem(g); for (const auto& m : v) if (m.thuMuc) xem(std::string(g) + "/" + m.ten);
  }
}
std::string docNghia(BoTu& b, uint32_t cho, uint32_t n) {
  n = std::min<uint32_t>(n, 24000); NguonTep d; std::string r; if (!d.mo(b.dict)) return r;
  if (!b.dz) { r.resize(n); r.resize(d.doc(cho, &r[0], n)); }
  else for (uint32_t k = cho / b.khuc; k * b.khuc < cho + n && k + 1 < b.cho.size(); ++k) {
    Khoi q; if (!giaiNen(d, b.cho[k], b.cho[k + 1] - b.cho[k], b.khuc, q)) break;
    const uint32_t a = k * b.khuc < cho ? cho - k * b.khuc : 0, e = std::min<uint32_t>(uint32_t(q.n), cho + n - k * b.khuc); if (e > a) r.append(reinterpret_cast<char*>(q.p) + a, e - a);
  }
  if (!b.kieu && !r.empty()) { r.erase(0, 1); const size_t z = r.find('\0'); if (z != std::string::npos) r.resize(z); }
  // bỏ thẻ HTML, XDXF
  std::string s; bool the = false; for (size_t i = 0; i < r.size(); ++i) { if (r[i] == '<') { the = true; if (!r.compare(i, 3, "<br") || !r.compare(i, 4, "</li") || !r.compare(i, 4, "</di") || !r.compare(i, 3, "</p")) s += '\n'; } else if (r[i] == '>' && the) the = false; else if (!the && r[i]) s += r[i]; }
  for (const auto& x : {std::pair<const char*, const char*>{"&lt;", "<"}, {"&gt;", ">"}, {"&nbsp;", " "}, {"&quot;", "\""}, {"&#39;", "'"}, {"&apos;", "'"}, {"&amp;", "&"}}) for (size_t p; (p = s.find(x.first)) != std::string::npos;) s.replace(p, strlen(x.first), x.second);
  while (!s.empty() && uint8_t(s.back()) <= 32) s.pop_back(); return dungSan(s);
}
bool tim(BoTu& b, const std::string& tu, std::string& nghia) {
  int a = 0, z = int(b.moc.size()) - 1;
  while (a < z) { const int m = (a + z + 1) / 2; if (soSanh(reinterpret_cast<char*>(b.idx.p + b.moc[m]), tu.c_str()) <= 0) a = m; else z = m - 1; }
  // các mục trùng chữ hoa thường nằm sát nhau, lùi một mốc cho chắc
  for (size_t i = b.moc.empty() ? b.idx.n : b.moc[std::max(0, a - 1)], n = 0; i < b.idx.n && n < 200; ++n) {
    const char* w = reinterpret_cast<char*>(b.idx.p + i); const size_t l = strnlen(w, b.idx.n - i); if (i + l + 9 > b.idx.n) break;
    if (!soSanh(w, tu.c_str())) { nghia = docNghia(b, be32(b.idx.p + i + l + 1), be32(b.idx.p + i + l + 5)); return !nghia.empty(); }
    i += l + 9;
  }
  return false;
}
}  // namespace
int soTuDien() { moHet(); return int(bo.size()); }
void dongTuDien() { bo.clear(); daMo = false; }
bool traTuDien(const std::string& tu0, std::vector<TuTra>& ra) {
  moHet(); const std::string t = chuThuong(tu0); std::vector<std::string> th{tu0, t}; const size_t n = t.size();
  // dạng gốc tiếng Anh thường gặp
  const auto duoi = [&](const char* d, const char* them) { const size_t l = strlen(d); if (n > l + 2 && !t.compare(n - l, l, d)) th.push_back(t.substr(0, n - l) + them); };
  duoi("ies", "y"); duoi("es", ""); duoi("s", ""); duoi("ied", "y"); duoi("ed", ""); duoi("ed", "e"); duoi("ing", ""); duoi("ing", "e"); duoi("er", ""); duoi("est", ""); duoi("ly", ""); duoi("'s", "");
  if (n > 5 && !t.compare(n - 3, 3, "ing") && t[n - 4] == t[n - 5]) th.push_back(t.substr(0, n - 4));
  if (n > 4 && !t.compare(n - 2, 2, "ed") && t[n - 3] == t[n - 4]) th.push_back(t.substr(0, n - 3));
  for (auto& b : bo) for (const auto& w : th) { std::string g; if (tim(*b, w, g)) { ra.push_back({w, g, b->ten}); break; } }
  return !ra.empty();
}

static std::string TEP_DT = "/.may/datra.json";
std::vector<DaTra> dsDaTra() { std::vector<DaTra> r; std::string s; JsonDocument j; if (docTep(TEP_DT, s) && !deserializeJson(j, s)) for (JsonObject o : j.as<JsonArray>()) r.push_back({o["t"] | "", o["n"] | "", o["o"] | ""}); return r; }
static void ghiDT(const std::vector<DaTra>& v) { JsonDocument j; JsonArray a = j.to<JsonArray>(); for (const auto& t : v) { JsonObject o = a.add<JsonObject>(); o["t"] = t.tu; o["n"] = t.nghia; o["o"] = t.noi; } std::string s; serializeJson(j, s); ghiTep(TEP_DT, s); }
void luuDaTra(const DaTra& t) { auto v = dsDaTra(); v.erase(std::remove_if(v.begin(), v.end(), [&](const DaTra& x) { return x.tu == t.tu; }), v.end()); v.insert(v.begin(), t); if (v.size() > 500) v.resize(500); ghiDT(v); }
void boDaTra(int i) { auto v = dsDaTra(); if (i >= 0 && i < int(v.size())) { v.erase(v.begin() + i); ghiDT(v); } }
}  // namespace kg
