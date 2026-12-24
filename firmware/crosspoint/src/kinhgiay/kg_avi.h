#pragma once
// Phim đã đổi trên máy tính: AVI, hình là dãy ảnh JPEG, tiếng MP3. Chip không giải được MP4 (H.264) nên phải đổi trước.
#include "kg_chung.h"
namespace kg {
struct KhucAvi { uint32_t cho, co; };
struct Avi {
  int w = 0, h = 0; uint32_t usKhung = 200000;   // bề ngang, cao, thời gian một khung (µs)
  std::vector<KhucAvi> hinh, tieng;
  bool mo(Nguon& g, std::string& loi);
  uint32_t dai() const { return uint32_t(uint64_t(hinh.size()) * usKhung / 1000); }  // ms
};
// Các khúc tiếng nằm rải trong tệp, đọc như một tệp MP3 liền.
struct NguonTieng : Nguon {
  Nguon& g; std::vector<KhucAvi> m; std::vector<uint32_t> dau; uint32_t n = 0;
  NguonTieng(Nguon& nguon, std::vector<KhucAvi> khuc) : g(nguon), m(std::move(khuc)) { dau.reserve(m.size()); for (const auto& k : m) { dau.push_back(n); n += k.co; } }
  uint32_t co() override { return n; }
  uint32_t doc(uint32_t cho, void* ra, uint32_t c) override;
};
}
