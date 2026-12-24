#pragma once
#include <string>
namespace kg {
std::string telex(const std::string& phim);          // chuỗi phím của một từ -> chữ có dấu
bool amTiet(const std::string& tu);                  // có thể là một tiếng Việt không (chưa có nguyên âm cũng nhận)
std::string phimCua(const std::string& tu);          // chữ có dấu -> chuỗi phím telex
}
