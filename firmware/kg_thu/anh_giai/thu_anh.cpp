// Phá ngẫu nhiên tệp ảnh rồi giải, chạy dưới ASan và UBSan. thu_anh <hạt> <số lần> <tệp...>
#include <cstdio>
#include <chrono>
#include <fstream>
#include <iterator>
#include <random>
#include "kg_chung.h"
int main(int c, char** v) {
  std::mt19937 r(unsigned(atoi(v[1])));
  const int lan = atoi(v[2]);
  for (int i = 3; i < c; ++i) {
    std::ifstream f(v[i], std::ios::binary);
    const std::string g((std::istreambuf_iterator<char>(f)), {});
    int dat = 0; double lau = 0;
    for (int k = 0; k < lan; ++k) {
      std::string s = g;
      if (k) {
        const int so = 1 + int(r() % 12), kieu = int(r() % 5);
        const size_t vung = kieu < 2 ? std::min<size_t>(s.size(), 700) : s.size();
        for (int j = 0; j < so; ++j) s[r() % vung] = char(kieu & 1 ? 0xFF : r());
        if (kieu == 4) s.resize(r() % s.size() + 1);
        if (kieu == 3) { const size_t a = r() % s.size(), n = std::min<size_t>(r() % 4000, s.size() - a); s.erase(a, n); if (s.empty()) s = "x"; }
      }
      std::string d(s); d.shrink_to_fit();
      kg::NguonNho n(d.data(), uint32_t(d.size())); kg::Anh a; std::string l; int w = 0, h = 0;
      const auto t0 = std::chrono::steady_clock::now();
      kg::coAnh(n, w, h);
      const bool ok = kg::giaiAnh(n, 684, 1216, a, k & 1, nullptr, &l, int(k % 3) - 1);
      lau = std::max(lau, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
      if (ok && !a) { printf("HỎNG %s lần %d: báo được mà không có ảnh\n", v[i], k); return 1; }
      if (!k && !ok) { printf("HỎNG %s: tệp lành không mở được: %s\n", v[i], l.c_str()); return 1; }
      dat += ok;
    }
    printf("%s: %d lần, còn xem được %d, lâu nhất %.2f giây\n", v[i], lan, dat, lau); fflush(stdout);
  }
}
