#pragma once
// Đọc PDF cho firmware Kính giấy: rút chữ thành đoạn văn để xếp lại, hoặc vẽ nguyên trang ra ảnh xám.
// Không phụ thuộc Arduino. Khối lớn cấp qua capLon (PSRAM); tệp hỏng chỉ làm hàm trả false hoặc thiếu nội dung.
// Một đối tượng Pdf chỉ dùng trong một tác vụ tại một thời điểm.
#include "kg_chung.h"

namespace kg {
namespace pdf { struct Than; }

class Pdf {
 public:
  Pdf() = default;
  ~Pdf();
  Pdf(const Pdf&) = delete;
  Pdf& operator=(const Pdf&) = delete;

  // Không giữ sở hữu ng; ng phải sống tới khi dong(). Hỏng thì loi là câu tiếng Việt đưa thẳng cho người dùng đọc.
  bool mo(Nguon* ng, std::string& loi);
  int soTrang();
  // Cỡ trang tính bằng điểm (1/72 inch), đã tính /Rotate và CropBox.
  bool khoTrang(int i, float& w, float& h);
  // Rút chữ một trang thành các đoạn (thêm vào cuối ra). Trang quét hoặc chữ không giải mã được:
  // trả một Doan ANH với chu = "trang:<i>" để nơi gọi dùng veTrang. Trang trống: trả true, không thêm gì.
  bool rutChu(int i, std::vector<Doan>& ra);
  // Vẽ ô (x0,y0)-(x1,y1) của trang (tỉ lệ 0..1) ra ảnh xám rộng `rong` điểm, cao theo tỉ lệ.
  // dungLai trả true thì bỏ dở và hàm trả false.
  bool veTrang(int i, Anh& ra, int rong, float x0, float y0, float x1, float y1, bool (*dungLai)() = nullptr);
  void mucLuc(std::vector<MucLuc>& ra);
  std::string tieuDe();
  void dong();

  // Điều chưa đọc được ở lần rutChu/veTrang gần nhất (vd "Ảnh JBIG2 chưa đọc được"); rỗng nếu đủ.
  std::string canhBao();
  // Phông TTF thay cho phông không nhúng. Vùng nhớ phải sống suốt chương trình. dam có thể nullptr.
  static void phongThay(const uint8_t* thuong, size_t n1, const uint8_t* dam, size_t n2);

 private:
  pdf::Than* t_ = nullptr;
};
}  // namespace kg
