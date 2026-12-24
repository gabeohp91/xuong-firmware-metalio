// In kết quả băm, dẫn khoá, mã hoá để thu.py so với bộ số chuẩn.
#include <cstdio>
#include <cstdlib>
#include "kg_ma.h"
using namespace kg;
int main() {
  for (int n : {0, 1, 3, 55, 56, 63, 64, 65, 119, 120, 1000, 100000}) {
    std::string s; for (int i = 0; i < n; ++i) s += char(i * 7 + (i >> 8));
    Md5 m; for (size_t i = 0; i < s.size(); i += 37) m.them(s.data() + i, std::min<size_t>(37, s.size() - i));
    uint8_t r[32]; Sha256 h; for (size_t i = 0; i < s.size(); i += 41) h.them(s.data() + i, std::min<size_t>(41, s.size() - i)); h.xong(r);
    printf("%d %s %s ", n, m.xong().c_str(), hex(r, 32).c_str());
    hmacSha256(s.data(), s.size(), s.data(), s.size(), r); printf("%s %s\n", hex(r, 32).c_str(), base64(reinterpret_cast<const uint8_t*>(s.data()), std::min(n, 200)).c_str());
  }
  uint8_t r[32]; danKhoa("123456", reinterpret_cast<const uint8_t*>("muoimuoi"), 8, 5000, r); printf("dan %s\n", hex(r, 32).c_str());
  uint8_t k[32], so[12] = {0, 0, 0, 0, 0, 0, 0, 0x4a, 0, 0, 0, 0}; for (int i = 0; i < 32; ++i) k[i] = uint8_t(i);
  std::string t(1000, 'x'); for (int i = 0; i < 1000; ++i) t[i] = char(i);
  std::string a = t, b = t; auto* pa = reinterpret_cast<uint8_t*>(&a[0]); auto* pb = reinterpret_cast<uint8_t*>(&b[0]);
  ChaCha20 c(k, so); c.xor_(0, pa, 1000);
  ChaCha20 d(k, so); for (int i : {900, 0, 130, 61}) { const int n = i == 900 ? 100 : i == 0 ? 61 : i == 61 ? 69 : 770; d.xor_(i, pb + i, n); }  // đọc nhảy chỗ
  printf("chacha %s %d\n", hex(pa, 1000).c_str(), a == b);
}
