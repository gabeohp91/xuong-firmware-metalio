#pragma once
// Chữ: phông nhúng và phông trên thẻ, bộ nhớ đệm nét, đo và vẽ một dòng.
#include "kg_chung.h"

namespace kg {

enum Phong : uint8_t { SS3, SS5, SS7, LT, LTD, LTI, BT, S4, BV, PD, NGOAI, SO_PHONG };
struct PhongNhung { const uint8_t* p; uint32_t n; };
extern const PhongNhung PHONG_NHUNG[];

struct Net { const uint8_t* px; int16_t w, h, x, y; int32_t tien; };  // tien: bước chữ, 1/64 điểm; y: từ dòng gốc lên mép trên (âm)

bool moChu();
// Phông của người dùng trên thẻ; p phải sống suốt lúc dùng. nullptr để bỏ.
bool phongNgoai(const uint8_t* p, uint32_t n);
bool coChu(Phong f, uint32_t ma);
// Kiểu nét: dam 0 thường, >0 dày thêm (1/1000 cỡ chữ), <0 mảnh bớt; ngh: nghiêng giả.
struct KieuNet { Phong f = SS5; uint8_t co = 34; int8_t dam = 0; bool ngh = false; };
const Net* layNet(const KieuNet& k, uint32_t ma);
void thuocDong(Phong f, int co, int& len, int& xuong);  // phần trên và dưới dòng gốc

uint32_t maTiep(const char*& p, const char* het);  // đọc một ký tự UTF-8, sai thì trả U+FFFD
void themUtf8(std::string& s, uint32_t ma);
std::string dungSan(const std::string& s);          // ghép dấu rời thành chữ dựng sẵn (NFC tiếng Việt và Latin)
std::string boDau(const std::string& s);            // bỏ dấu, chữ thường: để tìm và xếp
std::string chuThuong(const std::string& s);
int doRong(const char* s, const KieuNet& k, int n = -1);
inline int doRong(const std::string& s, const KieuNet& k) { return doRong(s.c_str(), k, static_cast<int>(s.size())); }
std::string catVua(const std::string& s, const KieuNet& k, int rong);  // thêm … khi quá dài
void nganDong(const std::string& s, const KieuNet& k, int rong, int toiDa, std::vector<std::string>& ra);

}  // namespace kg
