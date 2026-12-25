#pragma once
// Loa và micro của Metalio E-Ink 4 Plus: chip BH1098G nối UART (lệnh AT) và I2S.
// Trình tự theo mã nguồn công khai của hãng (CloudZao, giấy phép MIT); thư viện FreeInk chưa có phần này cho bản Plus.
#include <cstdint>
#include <functional>
#include <string>

namespace kg::loa {
constexpr int TAN_SO = 16000;
bool giuCho();                              // xin sẵn bộ đệm phát; gọi một lần lúc mở máy, trước khi mở sách và Wi-Fi
bool mo(std::string* loi = nullptr);        // mất khoảng 1 giây ở lần đầu; gọi trong tác vụ nền
void tat();                                 // tắt công suất loa, dừng đường tiếng; bộ đệm phát vẫn giữ
int ghi(const int16_t* haiKenh, int khung, int cuong256);  // chặn tới khi chép xong; trả số khung
void congSuat(bool mo);
void quenCheDo();                           // lần mở sau đặt lại chế độ chip từ đầu
bool thuMo(std::string* loi = nullptr);
int thu(int16_t* ra, int toiDa);            // một kênh 16 kHz
void thuTat();
bool sanSang();
// Đường lệnh AT tới chip âm thanh, dùng chung với phần Bluetooth (kg_bt). Chạy trong tác vụ nền: chặn tới khi xong.
bool cheDoChip(int m, std::string* loi);    // 1 loa và micro của máy, 2 phát ra tai nghe
int lenhChip(const char* lenh, uint32_t ms, const std::function<int(const std::string&)>& dong);  // đưa từng dòng chip trả lời cho `dong` tới khi nó trả về khác 0; hết giờ thì 0
int ngheChip(const std::function<int(const std::string&)>& dong);   // chỉ đọc những gì chip vừa tự báo, không chờ
}  // namespace kg::loa
