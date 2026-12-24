#pragma once
// Loa và micro của Metalio E-Ink 4 Plus: chip BH1098G nối UART (lệnh AT) và I2S.
// Trình tự theo mã nguồn công khai của hãng (CloudZao, giấy phép MIT); thư viện FreeInk chưa có phần này cho bản Plus.
#include <cstdint>
#include <string>

namespace kg::loa {
constexpr int TAN_SO = 16000;
bool mo(std::string* loi = nullptr);        // mất khoảng 1 giây ở lần đầu; gọi trong tác vụ nền
void tat();                                 // tắt công suất loa và trả I2S
int ghi(const int16_t* haiKenh, int khung, int cuong256);  // chặn tới khi chép xong; trả số khung
void congSuat(bool mo);
bool thuMo(std::string* loi = nullptr);
int thu(int16_t* ra, int toiDa);            // một kênh 16 kHz
void thuTat();
bool sanSang();
}  // namespace kg::loa
