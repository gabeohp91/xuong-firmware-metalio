#include "kg_telex.h"

#include <cstdint>
#include <cstring>
#include <vector>

#include "kg_chu.h"

namespace kg {
namespace {
struct Ky { char g; int mu = 0; bool hoa = false; };   // mu: 1 mũ (âêô), 2 móc (ơư), 3 trăng (ă), 4 gạch (đ)
bool nguyen(char c) { return strchr("aeiouy", c) && c; }
std::string goc(const Ky& k, int thanh) {
  static const char* T[] = {"", "\xCC\x81", "\xCC\x80", "\xCC\x89", "\xCC\x83", "\xCC\xA3"};
  std::string s;
  switch (k.mu) {
    case 1: s = k.g == 'a' ? "â" : k.g == 'e' ? "ê" : "ô"; if (k.hoa) s = k.g == 'a' ? "Â" : k.g == 'e' ? "Ê" : "Ô"; break;
    case 2: s = k.g == 'o' ? (k.hoa ? "Ơ" : "ơ") : (k.hoa ? "Ư" : "ư"); break;
    case 3: s = k.hoa ? "Ă" : "ă"; break;
    case 4: s = k.hoa ? "Đ" : "đ"; break;
    default: s = std::string(1, k.hoa ? char(k.g - 32) : k.g);
  }
  return s + T[thanh];
}
int choThanh(const std::vector<Ky>& v) {
  int a = 0, n = int(v.size());
  while (a < n && !nguyen(v[a].g)) ++a;
  if (a < n && a > 0 && ((v[a].g == 'u' && v[a - 1].g == 'q') || (v[a].g == 'i' && v[a - 1].g == 'g')) && a + 1 < n && nguyen(v[a + 1].g) && !v[a].mu) ++a;
  int b = a; while (b < n && nguyen(v[b].g)) ++b;
  if (a >= n) return -1;
  for (int i = b - 1; i >= a; --i) if (v[i].mu) return i;
  const int d = b - a;
  if (d == 1) return a;
  if (d == 2) return b < n ? a + 1 : a;
  return a + 1;
}
}  // namespace
std::string telex(const std::string& p) {
  std::vector<Ky> v; int thanh = 0; bool huy = false;
  for (char c0 : p) {
    const bool hoa = c0 >= 'A' && c0 <= 'Z', chuCai = hoa || (c0 >= 'a' && c0 <= 'z'); const char c = hoa ? char(c0 + 32) : c0;
    const auto them = [&] { v.push_back({c, 0, hoa}); };
    if (!chuCai) { v.push_back({c0, 0, false}); huy = true; continue; }
    if (huy) { them(); continue; }
    const char* q = strchr("sfrxj", c);
    if (q && choThanh(v) >= 0) { const int t = int(q - "sfrxj") + 1; if (thanh == t) { thanh = 0; huy = true; them(); } else thanh = t; continue; }
    if (c == 'z' && thanh) { thanh = 0; continue; }
    int i = int(v.size()) - 1;
    if (c == 'a' || c == 'e' || c == 'o') {
      while (i >= 0 && v[i].g != c) --i;
      // chỉ bỏ mũ khi giữa hai phím không có nguyên âm lạ (vd "hoạ sĩ" gõ liền không dính)
      bool ok = i >= 0; for (int k = i + 1; ok && k < int(v.size()); ++k) if (nguyen(v[k].g) && !(v[k].g == 'i' || v[k].g == 'u' || v[k].g == 'y')) ok = false;
      if (ok) { if (v[i].mu == 1) { v[i].mu = 0; huy = true; them(); } else v[i].mu = 1; } else them();
      continue;
    }
    if (c == 'w') {
      while (i >= 0 && !(v[i].g == 'a' || v[i].g == 'o' || v[i].g == 'u')) --i;
      if (i < 0) { if (v.empty()) them(); else v.push_back({'u', 2, hoa}); continue; }
      if (v[i].g == 'a' && i > 0 && v[i - 1].g == 'u' && !(i > 1 && v[i - 2].g == 'q')) --i;    // ưa
      if (v[i].g == 'u' && i > 0 && v[i - 1].g == 'o') --i;                                    // ơu
      if (v[i].g == 'u' && i > 0 && v[i - 1].g == 'u') --i;                                    // ưu
      if (v[i].g == 'o' && i > 0 && v[i - 1].g == 'u' && !(i > 1 && v[i - 2].g == 'q')) { if (v[i].mu == 2 && v[i - 1].mu == 2) { v[i].mu = v[i - 1].mu = 0; huy = true; them(); } else v[i].mu = v[i - 1].mu = 2; continue; }
      const int m = v[i].g == 'a' ? 3 : 2;
      if (v[i].mu == m) { v[i].mu = 0; huy = true; them(); } else v[i].mu = m;
      continue;
    }
    if (c == 'd') {
      if (!v.empty() && v[0].g == 'd' && (v.size() == 1 || choThanh(v) > 0)) { if (v[0].mu == 4) { v[0].mu = 0; huy = true; them(); } else v[0].mu = 4; } else them();
      continue;
    }
    them();
  }
  const int t = thanh ? choThanh(v) : -1; std::string r;
  for (int i = 0; i < int(v.size()); ++i) r += goc(v[i], i == t ? thanh : 0);
  return dungSan(r);
}
bool amTiet(const std::string& tu) {
  const std::string b = boDau(chuThuong(tu)); size_t i = 0; const auto co = [](const char* ds, const std::string& x) { return std::string(ds).find(" " + x + " ") != std::string::npos; };
  while (i < b.size() && !nguyen(b[i])) ++i;
  if (i == b.size()) return true;
  std::string dau = b.substr(0, i);
  if (i + 1 < b.size() && nguyen(b[i + 1]) && ((dau == "q" && b[i] == 'u') || (dau == "g" && b[i] == 'i'))) dau += b[i++];
  size_t j = i; while (j < b.size() && nguyen(b[j])) ++j;
  const std::string giua = b.substr(i, j - i), cuoi = b.substr(j);
  if (!dau.empty() && !co(" b c ch d g gh gi h k kh l m n ng ngh nh p ph qu r s t th tr v x ", dau)) return false;
  if (!co(" a e i o u y ai ao au ay eo eu ia ie iu oa oe oi oo ua ue ui uo uu uy ye ieu yeu oai oao oay oeo uay uoi uou uya uye uyu uao ueo ", giua)) return false;
  return cuoi.empty() || co(" c ch m n ng nh p t ", cuoi);
}
std::string phimCua(const std::string& tu) {
  std::string r; char thanh = 0; const char *p = tu.c_str(), *e = p + tu.size();
  while (p < e) {
    const char* p0 = p; maTiep(p, e); const std::string k(p0, p);
    if (k.size() == 1) { r += k; continue; }
    const std::string b = boDau(k), th = chuThuong(k); const bool hoa = th != k; std::string g = b;
    if (th == "đ") g = "dd";
    else {
      // thử từng dấu và từng thanh tới khi ra đúng chữ
      bool xong = false;
      for (const char* m : {"", "2", "w"}) { for (const char* t : {"", "s", "f", "r", "x", "j"}) { std::string f = b + (*m == '2' ? b : m); if (telex(f + t) == th) { g = f; if (*t) thanh = *t; xong = true; break; } } if (xong) break; }
    }
    if (hoa && !g.empty()) g[0] = char(g[0] & ~32);
    r += g;
  }
  if (thanh) r += thanh;
  return r;
}
}  // namespace kg
