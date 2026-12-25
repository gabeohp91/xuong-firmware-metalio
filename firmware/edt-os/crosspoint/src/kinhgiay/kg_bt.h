#pragma once
// Tai nghe, loa rời qua Bluetooth. Chip âm thanh BH1098G tự lo sóng; máy ra lệnh qua đường AT trong kg_loa.
#include <string>
#include <vector>

namespace kg::bt {
struct May { std::string ma, ten; };             // ma: 12 chữ số hex
enum TT : uint8_t { TAT, SAN, DO, NOI, DA_NOI };  // tắt, bật mà chưa nối, đang dò, đang nối, đã nối
TT trangThai();
bool daNoi();                                    // tiếng đang ra tai nghe
bool ban();                                      // chip đang dò hoặc đang nối, chưa phát được
May dang();                                      // máy đang nối hoặc vừa thử nối
std::vector<May> daLuu();                        // nối gần nhất đứng đầu
std::vector<May> thay();                         // vừa dò thấy, trừ máy đã lưu
bool tim();                                      // dò chừng 10 đến 20 giây
bool noi(const May& m, bool ngam = false);       // ngam: tự nối lại, không được thì thôi, không báo
void ngat();                                     // ngắt và trả chip về loa máy
void quen(const std::string& ma);
void hoanNoi(unsigned long ms);                  // hẹn tự nối lại tai nghe gần nhất, khi Bluetooth đang bật
bool doi();                                      // có gì mới cần vẽ, trả về một lần
void nhip();
}  // namespace kg::bt
