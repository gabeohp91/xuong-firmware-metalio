#pragma once
// Bìa và trang truyện tranh.
#include "kg_goi.h"
#include "kg_the.h"
namespace kg {
constexpr int BIA_W = 300, BIA_H = 430;
// Bìa 300x430 của một tệp, có cất sẵn trên thẻ. nullptr khi tệp không có bìa. Con trỏ sống tới vài lần gọi sau.
const Anh* bia(uint32_t ma, const std::string& duong, Loai l);
const Anh* biaBo(const Bo& b);
void xoaDemBia();
// Ảnh to dùng cho màn chờ: bìa hoặc trang đầu phủ kín khổ màn.
bool anhTo(const std::string& duong, Loai l, Anh& ra, int w = RONG, int h = CAO);
bool laAnh(const std::string& ten);
// Các trang trong gói CBZ, xếp tự nhiên.
struct GoiTranh {
  NguonTep tep; Zip zip; std::vector<int> trang;
  bool mo(const std::string& duong, std::string& loi);
  int so() const { return int(trang.size()); }
  // Giải trang i vừa bề ngang w (giữ tỉ lệ, cao tối đa hMax). Chạy được trên tác vụ nền.
  bool giai(int i, int w, int hMax, Anh& ra, bool phu = false, bool (*dungLai)() = nullptr);
};
}  // namespace kg
