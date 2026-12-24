#pragma once
// Giải mã tệp nghe: MP3 (lớp III) và WAV PCM 16 bit, đọc dần từ Nguon. Không phụ thuộc Arduino.
#include <cstdint>
#include <memory>
#include <string>

#include "kg_chung.h"

namespace kg {

// Nguồn tiếng đã giải mã. Một khung là một mẫu của mọi kênh, xen kẽ trái phải.
struct NguonPcm {
  virtual ~NguonPcm() = default;
  virtual int tanSo() = 0;
  virtual int kenh() = 0;
  virtual int doc(int16_t* ra, int soKhung) = 0;  // số khung đọc được, 0 = hết
  virtual bool nhay(uint32_t ms) = 0;             // quá cuối thì đứng ở cuối
  virtual uint32_t dai() = 0;                     // ms, 0 = chưa biết
  virtual uint32_t cho() = 0;                     // ms đang ở
};

// Các hàm mở không giữ sở hữu `ng`: nguồn phải sống lâu hơn đối tượng trả về. Hỏng thì trả nullptr và ghi `loi`.
std::unique_ptr<NguonPcm> moMp3(Nguon* ng, std::string& loi);
std::unique_ptr<NguonPcm> moWav(Nguon* ng, std::string& loi);
std::unique_ptr<NguonPcm> moNhac(Nguon* ng, std::string& loi);  // nhìn nội dung mà chọn WAV hay MP3

// Tên bài, tác giả, album từ ID3v2 (2.2, 2.3, 2.4), thiếu thì lấy ID3v1; ra UTF-8. Trả false khi không có gì.
bool docTheMp3(Nguon& ng, std::string& ten, std::string& tacGia, std::string& album);

}  // namespace kg
