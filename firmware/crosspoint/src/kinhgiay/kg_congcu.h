#pragma once
// Công cụ cài thêm: mỗi công cụ là một tệp .lua trong thư mục CongCu trên thẻ. Cách viết: xem HUONG_DAN_CONG_CU.md.
#include <functional>
#include <string>
#include <vector>
namespace kg {
struct CongCu { std::string tep, ten, phu, hinh; bool tro = false; };  // tro: trò chơi
std::vector<CongCu> dsCongCu();        // đọc dòng khai báo ở đầu mỗi tệp
void moCongCuThem(const CongCu& c);
void moTroChoi();
void themCongCu();                     // chỉ cách thêm, mở Nhận tệp
void boCongCu(const CongCu& c, std::function<void()> xong);
}
