#pragma once
// Trình phát: tệp MP3, WAV và đọc tài liệu bằng giọng. Giải mã và đẩy loa ở tác vụ riêng.
#include <functional>
#include <string>

#include "kg_the.h"

namespace kg::nghe {
bool phatTep(const Bo& b, int tap, int32_t choMs = -1);   // -1: nghe tiếp chỗ cũ
// Đọc tài liệu: hàm `lay` trả đoạn thứ i ("" khi hết). Gọi từ tác vụ nền nên phải tự an toàn.
bool docSach(const std::string& ten, const std::string& duong, std::vector<std::string> doan, std::vector<uint32_t> cho);
void dungTiep();
void dung();                       // dừng, giữ chỗ
void tat();                        // tắt hẳn, trả bộ nhớ
void nhaDuong();                   // đóng đường tiếng mà vẫn giữ bài và chỗ nghe, để đổi giữa tai nghe và loa máy
void layDuong();                   // đổi xong: đang phát thì phát tiếp ra đường mới, đang dừng thì vẫn dừng
bool co();                         // có thứ đang nạp
bool dangPhat();
bool laGiong();
void chuyen(int d);                // chương trước, sau
void nhayToi(uint32_t ms);
uint32_t cho(); uint32_t dai();    // ms; giọng đọc: số thứ tự đoạn, tổng số đoạn
std::string ten(); std::string tenBo(); std::string duong();
int tap(); int soTap(); const Bo* bo();
uint32_t choTaiLieu();             // giọng đọc: chỗ trong tài liệu đang đọc tới (chạy trước loa tới 3 giây)
struct Cau { uint32_t cho = 0, a = 0, b = 0; };  // đoạn trong tài liệu, và khoảng byte của câu trong chữ đã đưa cho docSach
bool cauDang(Cau& c);              // câu đang ra loa; false khi chưa biết
void datLoa(int nac);
void henTat(int phut);             // 0 bỏ hẹn
int conHen();                      // phút còn lại, 0 khi không hẹn
std::vector<std::string> dsGiong();  // tên tệp giọng trong .may/giong
std::string giongDang();             // tên tệp sẽ dùng, rỗng khi chưa có giọng nào
void doiGiong(const std::string& tep);  // đổi giọng; đang đọc thì đọc lại đoạn này bằng giọng mới
int tocDo(); void datTocDo(int phanTram);  // giọng đọc: 70..160
std::string loi();                 // lỗi gần nhất, đọc xong thì xoá
void nhip();                       // vòng lặp chính: lưu chỗ, hẹn tắt, sang chương
uint32_t choDaLuu(const Tep& t);
extern bool (*sachHet)(const std::string& duong, uint32_t choCuoi);  // giọng đọc hết phần đã đưa: nơi khác nạp phần kế
}  // namespace kg::nghe
