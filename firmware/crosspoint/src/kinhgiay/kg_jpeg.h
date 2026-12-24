#pragma once
#include "kg_chung.h"
namespace kg {
struct DauJpeg {
  int w = 0, h = 0;
  uint32_t duLieu = 0;    // chỗ bắt đầu dữ liệu ảnh
  bool thuong = false;    // JPEGDEC giải được
  std::string dau;        // đầu tệp viết lại, chỉ có khi thuong
};
bool dauJpeg(Nguon& ng, DauJpeg& r);
// Trả từng hàng xám, trên xuống dưới. nguoc: 1 thì 255 là không mực, 0 thì 255 là đậm mực, -1 theo dấu Adobe trong tệp.
bool giaiJpeg4(Nguon& ng, int nguoc, void* c, void (*hang)(void*, int y, const uint8_t* xam), bool (*dungLai)());
}
