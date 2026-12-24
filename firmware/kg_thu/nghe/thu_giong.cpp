// Thử kg_giong trên máy tính.
// noi <giọng> <từ điển|-> <tệp câu, mỗi dòng "tên|tốc độ|câu"> <thư mục ra> | chuan <tệp câu> <0|1> | tach <tệp chữ>
// phaGiong <giọng> <số> <hạt> | phaTuDien <giọng> <từ điển> <số> <hạt> | phaChu <giọng> <số> <hạt>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include "kg_giong.h"
using namespace kg;
extern "C" size_t chanDinh, chanDangCap;

static std::vector<uint8_t> docTep(const char* t) {
  std::ifstream f(t, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static std::vector<std::string> dong(const char* t) {
  std::ifstream f(t, std::ios::binary);
  std::vector<std::string> v;
  for (std::string s; std::getline(f, s);) { while (!s.empty() && s.back() == '\r') s.pop_back(); if (!s.empty()) v.push_back(s); }
  return v;
}
struct Hung { std::vector<int16_t> p; int khuc = 0, dungSau = -1; double dau = 0; std::chrono::steady_clock::time_point t; };
static bool hung(void* u, const int16_t* p, int n) {
  auto& h = *static_cast<Hung*>(u);
  if (!h.khuc++) h.dau = std::chrono::duration<double>(std::chrono::steady_clock::now() - h.t).count();
  h.p.insert(h.p.end(), p, p + n);
  return h.dungSau < 0 || h.khuc < h.dungSau;
}
static void wav(const std::string& t, const std::vector<int16_t>& p, int tan) {
  FILE* f = fopen(t.c_str(), "wb");
  if (!f) return;
  const uint32_t d = uint32_t(p.size() * 2), r = 36 + d, f16 = 16, ts = uint32_t(tan), br = ts * 2;
  const uint16_t mot = 1, hai = 2, bit = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&r, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&f16, 4, 1, f); fwrite(&mot, 2, 1, f); fwrite(&mot, 2, 1, f);
  fwrite(&ts, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&hai, 2, 1, f); fwrite(&bit, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&d, 4, 1, f);
  fwrite(p.data(), 2, p.size(), f); fclose(f);
}
int main(int c, char** v) {
  if (c < 3) return 2;
  const std::string l = v[1];
  std::string loi;
  if (l == "chuan") { for (auto& s : dong(v[2])) printf("%s\n", chuanHoaDoc(s, atoi(v[3])).c_str()); return 0; }
  if (l == "tach") {
    const auto b = docTep(v[2]);
    std::vector<std::string> r;
    tachCau(std::string(b.begin(), b.end()), r);
    for (auto& s : r) printf("%s\n", s.c_str());
    return 0;
  }
  const auto tep = docTep(v[2]);
  GiongDoc g;
  if (l == "noi") {
    NguonNho n(tep.data(), uint32_t(tep.size()));
    const size_t truoc = chanDangCap;
    if (!g.mo(&n, loi)) { printf("LOI %s\n", loi.c_str()); return 1; }
    const size_t nenRam = chanDangCap - truoc;
    std::vector<uint8_t> td;
    if (v[3][0] != '-') {
      td = docTep(v[3]);
      NguonNho m(td.data(), uint32_t(td.size()));
      if (!g.moTuDien(&m, loi)) { printf("LOI %s\n", loi.c_str()); return 1; }
    }
    for (auto& s : dong(v[4])) {
      const size_t a = s.find('|'), b = s.find('|', a + 1);
      Hung h;
      h.t = std::chrono::steady_clock::now();
      const bool ok = g.noi(s.substr(b + 1), float(atof(s.c_str() + a + 1)), hung, &h);
      const double giay = std::chrono::duration<double>(std::chrono::steady_clock::now() - h.t).count();
      wav(std::string(v[5]) + "/" + s.substr(0, a) + ".wav", h.p, g.tanSo());
      printf("%s\t%d\t%zu\t%d\t%.4f\t%.4f\t%zu\n", s.substr(0, a).c_str(), ok, h.p.size(), g.tanSo(), giay, h.dau, nenRam);
    }
    // dừng giữa chừng: trao trả false ở khúc thứ hai thì không được gọi nữa
    Hung h; h.dungSau = 2;
    const bool ok = g.noi("Câu này đủ dài để có nhiều khúc, dùng để thử dừng ngay giữa chừng khi người nghe bấm nút.", 1, hung, &h);
    printf("dung\t%d\t%d\n", ok, h.khuc);
    printf("rong\t%d\n", g.noi(" ... ", 1, hung, &h));
    GiongDoc g2;
    const bool hai = g2.mo(&n, loi);
    printf("hai\t%d\t%s\n", hai, loi.c_str());
    std::vector<int16_t>().swap(h.p); std::vector<uint8_t>().swap(td);
    g.dong();
    printf("dong\t%zu\t%d\n", chanDangCap - truoc, g.noi("a", 1, hung, &h));
    return 0;
  }
  uint32_t h = 0;
  auto r = [&](uint32_t m) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return m ? h % m : 0; };
  auto hat = [&](const char* s) { h = uint32_t(atoi(s)) * 2654435761u + 1; };
  int mo = 0, noi = 0;
  double lau = 0;
  if (l == "phaGiong" || l == "phaTuDien") {
    const bool td = l == "phaTuDien";
    NguonNho n0(tep.data(), uint32_t(tep.size()));
    if (td && !g.mo(&n0, loi)) return 1;
    const auto goc = td ? docTep(v[3]) : tep;
    const int so = atoi(v[td ? 4 : 3]);
    hat(v[td ? 5 : 4]);
    const uint32_t dau = td ? 32 + 4 * 2000 : 20 + 33 * 36 + 122 * 80;
    for (int i = 0; i < so; ++i) {
      auto b = goc;
      const uint32_t n = uint32_t(b.size());
      switch (i % 6) {
        case 0: b.resize(i % 12 ? r(n) : n - r(64)); break;
        case 1: for (int k = 0; k < 3; ++k) b[r(dau)] = uint8_t(r(256)); break;
        case 2: { const uint32_t o = r(dau) & ~3u; const uint32_t x = r(3) ? r(5000) : 0xFFFFFFFFu - r(4); memcpy(&b[o], &x, 4); break; }
        case 3: for (int k = 0; k < 2000; ++k) b[r(n)] = uint8_t(r(256)); break;
        case 4: { const uint32_t o = r(n), d = r(60000); for (uint32_t k = o; k < n && k < o + d; ++k) b[k] = uint8_t(r(256)); break; }
        default: for (int k = 0; k < 40; ++k) b[r(n)] ^= uint8_t(1u << r(8));
      }
      NguonNho m(b.data(), uint32_t(b.size()));
      const auto t = std::chrono::steady_clock::now();
      Hung u;
      if (td ? g.moTuDien(&m, loi) : g.mo(&m, loi)) { ++mo; noi += g.noi(td ? "The quick brown foxes jumped over MacBook, zyzzyva internationalization." : "Xin chào 12 bạn.", 1, hung, &u); }
      const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
      if (s > lau) lau = s;
    }
    printf("{\"bienThe\":%d,\"moDuoc\":%d,\"noiDuoc\":%d,\"lauNhat\":%.3f}\n", so, mo, noi, lau);
    return 0;
  }
  if (l == "phaChu") {  // chữ lạ: byte bừa, ký hiệu, số dài, chuỗi dài không cách
    const int so = atoi(v[3]);
    hat(v[4]);
    static const char* M[] = {"1", "0", "9", "/", "-", ".", ",", " ", "$", "€", "km/h", "%", "TP.", "v.v.", "III", "Đắk", "Lắk", "a", "ệ", "(", ")", "…", "\xF0\x9F\x98\x80", "\xE1\xBB", "\xFF", "24/12/2026", "x", "th", "strengths", "://", "https://", "\n", "q", "w", "é", "ß", "中", "h30", "g30", "°C", "'", "_", "\xCC\x81"};
    NguonNho n(tep.data(), uint32_t(tep.size()));
    if (!g.mo(&n, loi)) return 1;
    size_t tong = 0;
    for (int i = 0; i < so; ++i) {
      std::string s;
      const uint32_t d = i % 50 == 0 ? 3000 : r(40);
      for (uint32_t k = 0; k < d; ++k) if (i % 3) s += M[r(sizeof M / sizeof *M)]; else s += char(r(256));
      std::vector<std::string> t;
      tachCau(s, t);
      for (auto& x : t) { tong += chuanHoaDoc(x, false).size() + chuanHoaDoc(x, true).size(); }
      if (i % 40 == 1) { Hung u; u.dungSau = 6; g.noi(s, 1, hung, &u); }
    }
    printf("{\"chuoi\":%d,\"ra\":%zu}\n", so, tong);
    return 0;
  }
  return 2;
}
