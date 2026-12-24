#include "kg_avi.h"

#include <algorithm>
#include <cstring>

namespace kg {
namespace {
uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
}
bool Avi::mo(Nguon& g, std::string& loi) {
  hinh.clear(); tieng.clear(); const uint32_t co = g.co(); uint8_t b[64];
  if (g.doc(0, b, 12) != 12 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "AVI ", 4)) { loi = "Đây không phải tệp phim AVI"; return false; }
  uint32_t movi = 0; char iH[5] = "00dc", iT[5] = "01wb"; int dong = 0; bool mjpg = false;
  for (uint32_t i = 12; i + 8 <= co;) {
    if (g.doc(i, b, 12) < 8) break;
    const uint32_t n = u32(b + 4);
    if (!memcmp(b, "LIST", 4)) {
      if (!memcmp(b + 8, "movi", 4)) { movi = i + 8; i += 8 + n + (n & 1); continue; }
      if (!memcmp(b + 8, "hdrl", 4) || !memcmp(b + 8, "strl", 4)) { i += 12; continue; }  // đi vào trong
    } else if (!memcmp(b, "avih", 4)) { uint8_t d[40]; if (g.doc(i + 8, d, 40) != 40) break; usKhung = u32(d); w = int(u32(d + 32)); h = int(u32(d + 36)); }
    else if (!memcmp(b, "strh", 4)) { uint8_t d[28]; if (g.doc(i + 8, d, 28) != 28) break; if (!memcmp(d, "vids", 4)) { iH[1] = char('0' + dong); mjpg = !memcmp(d + 4, "MJPG", 4) || !memcmp(d + 4, "mjpg", 4); if (u32(d + 20) && u32(d + 24)) usKhung = uint32_t(uint64_t(u32(d + 20)) * 1000000 / u32(d + 24)); } else if (!memcmp(d, "auds", 4)) iT[1] = char('0' + dong); ++dong; }
    else if (!memcmp(b, "idx1", 4) && movi) {
      const uint32_t so = std::min<uint32_t>(n / 16, 400000); Khoi k(size_t(so) * 16 + 1); if (!k) { loi = "Phim dài quá, không đủ bộ nhớ"; return false; }
      if (g.doc(i + 8, k.p, so * 16) != so * 16) break;
      uint32_t goc = movi; if (so) { uint8_t t[4]; const uint32_t c0 = u32(k.p + 8); if (g.doc(movi + c0, t, 4) != 4 || memcmp(t, k.p, 4)) goc = 0; }  // có phần mềm ghi vị trí tính từ đầu tệp
      for (uint32_t j = 0; j < so; ++j) { const uint8_t* e = k.p + j * 16; const KhucAvi c{goc + u32(e + 8) + 8, u32(e + 12)}; if (uint64_t(c.cho) + c.co > co) continue; if (!memcmp(e, iH, 4)) { if (!c.co && !hinh.empty()) hinh.push_back(hinh.back()); else if (c.co) hinh.push_back(c); } else if (!memcmp(e, iT, 4) && c.co) tieng.push_back(c); }
      break;
    }
    if (n > co) break;
    i += 8 + n + (n & 1);
  }
  if (!mjpg) { loi = "Phim này chưa đổi sang dạng máy đọc được. Dùng DOI_PHIM.cmd trên máy tính."; return false; }
  if (hinh.empty() || usKhung < 10000 || w <= 0 || h <= 0 || w > 4096 || h > 4096) { loi = "Tệp phim bị cụt hoặc hỏng"; return false; }
  return true;
}
uint32_t NguonTieng::doc(uint32_t cho, void* ra, uint32_t c) {
  uint32_t da = 0; if (cho >= n) return 0;
  size_t i = size_t(std::upper_bound(dau.begin(), dau.end(), cho) - dau.begin()) - 1;
  while (da < c && i < m.size()) { const uint32_t le = cho + da - dau[i], k = std::min(c - da, m[i].co - le); if (g.doc(m[i].cho + le, static_cast<uint8_t*>(ra) + da, k) != k) break; da += k; ++i; }
  return da;
}
}  // namespace kg
