#pragma once
// Nội dung thẻ nhanh: hiểu chữ trong mã QR (danh thiếp, nhận tiền VietQR, Wi-Fi, đường dẫn), viết ngược lại, và đọc mã từ ảnh.
#include "kg_chung.h"
namespace kg {
enum LoaiMa : uint8_t { MA_CHU, MA_DANHTHIEP, MA_TIEN, MA_WIFI, MA_WEB };
struct TinThe {
  LoaiMa loai = MA_CHU;
  std::string ten, chuc, noi, may, thu, diaChi, web;  // danh thiếp
  std::string bin, nganHang, tk, soTien, chuTk;       // nhận tiền; chuTk chỉ ghi trong tệp, không nằm trong mã
  std::string mang;                                   // tên Wi-Fi
};
// Tệp thẻ: chữ của mã, rồi có thể thêm dòng "---" và ghi chú chỉ hiện trên máy (vd tên chủ tài khoản).
void tachThe(const std::string& tep, std::string& ma, std::string& ghi);
TinThe hieuThe(const std::string& tep);
bool docThe(const std::string& duong, std::string& nd);     // đọc tệp .txt hoặc .vcf; danh bạ có ảnh thì chỉ giữ phần chữ
bool laThe(const std::string& ten);                        // tệp này là thẻ dạng chữ
std::string vietDanhThiep(const TinThe& t);
std::string vietTien(const TinThe& t);                // "" khi thiếu hoặc sai ngân hàng, số tài khoản
std::string tomTat(const TinThe& t);                  // một hai dòng nói mã này là gì
std::string nhomSo(const std::string& tk);            // "0123456789" thành "0123 456 789"
struct NganHang { const char *bin, *ten; };
extern const NganHang NGANHANG[]; extern const int SO_NGANHANG;
// Mã QR trong ảnh; "" khi không thấy. nhieu: đếm số mã tìm được.
std::string docQr(const Anh& a, int* nhieu = nullptr);
std::string docQrTep(const std::string& duong);
}
