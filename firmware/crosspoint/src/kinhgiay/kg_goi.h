#pragma once
// Gói zip (cbz, epub, docx) và giải nén deflate vào bộ nhớ lớn.
#include <HalStorage.h>
#include "kg_chung.h"

namespace kg {

// Tệp trên thẻ, có đệm để các lượt đọc nhỏ không chạm thẻ mỗi lần.
class NguonTep : public Nguon {
 public:
  bool mo(const std::string& duong);
  void dong();
  uint32_t co() override { return n_; }
  uint32_t doc(uint32_t cho, void* ra, uint32_t n) override;
  bool hong() const { return hong_; }

 private:
  HalFile f_;
  uint32_t n_ = 0, demCho_ = 0, demN_ = 0;
  Khoi dem_;
  bool hong_ = false;
};

// Giải deflate thô. usize là cỡ sau giải (biết trước); toiDa chặn tệp phá.
bool giaiNen(Nguon& ng, uint32_t cho, uint32_t csize, uint32_t usize, Khoi& ra, bool zlib = false);

struct MucZip { std::string ten; uint32_t cho, csize, usize; uint16_t kieu; };
class Zip {
 public:
  bool mo(Nguon* ng);
  const std::vector<MucZip>& muc() const { return m_; }
  int tim(const std::string& ten) const;            // -1 khi không có; không phân biệt hoa thường
  bool doc(int i, Khoi& ra, uint32_t toiDa = 24u << 20);
  bool docChu(const std::string& ten, std::string& ra);
  bool chuaNen(int i, uint32_t& cho);               // mục cất nguyên: vị trí byte đầu trong tệp

 private:
  bool dauDuLieu(const MucZip& m, uint32_t& cho);
  Nguon* ng_ = nullptr;
  std::vector<MucZip> m_;
};

}  // namespace kg
