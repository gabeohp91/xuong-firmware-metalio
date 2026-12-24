#pragma once
// Giọng đọc tiếng Việt chạy trong máy: bộ suy luận vTTS v0.13.0 (lib/Vtts, Apache-2.0) và tệp giọng .vtts trên thẻ.
// Mọi khối lớn ở PSRAM; RAM trong chỉ thêm stack 4 KB của tác vụ phụ khi đang đọc.
#include <memory>

#include "kg_chung.h"

namespace kg {

class GiongDoc {
 public:
  GiongDoc();
  ~GiongDoc();
  GiongDoc(const GiongDoc&) = delete;
  GiongDoc& operator=(const GiongDoc&) = delete;

  // Nạp trọn tệp giọng vào PSRAM; gọi xong đóng tệp được. Cả máy chỉ mở một GiongDoc mỗi lúc.
  bool mo(Nguon* tepGiong, std::string& loi);
  // Tuỳ chọn, gọi sau mo(): từ điển tiếng Anh VLEX (1,86 MB) để đọc từ tiếng Anh đúng âm. Không có thì phiên âm.
  bool moTuDien(Nguon* tepTuDien, std::string& loi);
  void dong();
  bool dangMo() const { return ruot_ != nullptr; }
  int tanSo();

  // Tạo tiếng cho một câu (UTF-8), gọi trao(ng, pcm, n) theo từng khúc (mono, tới 16.384 mẫu); trao trả false thì
  // dừng ngay. tocDo 0,5 đến 2, 1 là thường. Trả false khi bị dừng hoặc lỗi; câu không có gì để đọc vẫn trả true.
  // ESP32-S31: gọi từ tác vụ ghim ở nhân 1, chỗ có phép tính vector PIE.
  bool noi(const std::string& cau, float tocDo, bool (*trao)(void*, const int16_t*, int), void* ng);

 private:
  struct Ruot;
  std::unique_ptr<Ruot> ruot_;
};

// Tách đoạn văn tiếng Việt thành câu vừa sức đọc (tối đa 40 từ). Không cắt ở "TP.", "v.v.", số thập phân.
void tachCau(const std::string& doan, std::vector<std::string>& ra);
inline std::vector<std::string> tachCau(const std::string& doan) { std::vector<std::string> ra; tachCau(doan, ra); return ra; }

// Viết lại chữ cho bộ đọc: đơn vị, tiền, khoảng số, số La Mã, học hàm... (mở ra để thử). coTuDien: để nguyên từ tiếng Anh.
std::string chuanHoaDoc(const std::string& cau, bool coTuDien);

}  // namespace kg
