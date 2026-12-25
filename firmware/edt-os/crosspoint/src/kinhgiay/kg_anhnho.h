#pragma once
// Ảnh nhỏ trong màn Tệp và chỗ chọn ảnh: giải ở tác vụ nền, cất vào /.may/anhnho để lần sau hiện ngay.
#include <string>
#include <vector>

#include "kg_app.h"

namespace kg {
constexpr int NHO_CO = 188;                            // cạnh ô ảnh, bằng ô bìa ở Kho truyện
struct OAnh { std::string duong, ten; const char* hinh = nullptr; bool chon = false, dau = false; };  // hinh: ô không phải ảnh thì vẽ hình này. dau: ảnh đang dùng
// Lưới 3 x 3 của một trang danh sách. Màn chứa nó gọi ve() khi vẽ, nhip() mỗi vòng, thoi() khi rời màn.
struct LuoiAnh {
  static constexpr int N = 9, CAO_LUOI = 804;
  void ve(int y, const std::vector<OAnh>& ds, int trang, const std::function<void(int)>& cham, const std::function<void(int)>& giu);
  bool nhip();                                         // có ảnh vừa xong: vẽ lại
  void thoi();
 private:
  std::vector<std::string> dangCho; size_t con = 0; unsigned long lucVe = 0;
};
void nhoThoi(bool cho = false);                        // bỏ việc đang chờ; cho: đứng tới khi tác vụ nền dừng hẳn
bool nhoBan();                                         // tác vụ nền đang giải ảnh
void dsAnh(const std::string& thuMuc, std::vector<std::string>& ra, int sau = 3);  // mọi ảnh trong thư mục và thư mục con, bỏ phần đã khoá
}  // namespace kg
