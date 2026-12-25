#pragma once
// Tài liệu chữ: EPUB, DOCX, TXT, PDF đọc thành các phần, mỗi phần là danh sách đoạn văn.
#include <map>
#include <memory>

#include "kg_goi.h"
#include "kg_pdf.h"
#include "kg_the.h"

namespace kg {
constexpr int PDF_GOP = 6;   // số trang PDF gộp thành một phần
inline uint32_t maCho(int phan, int doan) { return uint32_t(phan) << 20 | uint32_t(doan & 0xFFFFF); }

struct MucSach { std::string ten, neo; int cap = 0, phan = 0, doan = 0; };
class Sach {
 public:
  bool mo(const std::string& duong, std::string& loi);
  int soPhan() const { return int(nang_.size()); }
  uint32_t nang(int i) const { return nang_[i]; }          // độ dài ước lượng, để chia trang chưa đếm
  bool phan(int i, std::vector<Doan>& ra);
  bool anh(const std::string& ma, int w, int hMax, Anh& ra);
  bool coAnhCua(const std::string& ma, int& w, int& h);
  const std::vector<MucSach>& mucLuc();                    // dựng ở lần gọi đầu
  void giaiNeo(MucSach& m);                                // tìm đoạn mang neo (nạp phần nếu cần)
  bool chuThich(int phanNay, const std::string& lien, std::string& ra);  // chữ của chú thích mà liên kết trỏ tới
  std::string ten, tacGia;
  Loai loai = L_KHAC;
  Pdf pdf;

 private:
  bool moEpub(std::string&); bool moDocx(std::string&); bool moTxt(std::string&); bool moPdf(std::string&);
  void mlEpub(); void mlTxt();
  NguonTep tep_; Zip zip_;
  std::vector<uint32_t> nang_;
  std::vector<std::string> muc_;                           // epub: tệp của từng phần
  std::vector<uint32_t> cat_;                              // txt: chỗ bắt đầu từng phần
  std::vector<Doan> het_;                                  // docx: cả tài liệu
  std::vector<int> dau_;
  std::map<std::string, int> neo_; int neoPhan_ = -1;
  std::string goc_, toc_; int maChu_ = 0; bool noiDong_ = false, daMl_ = false;
  std::vector<MucSach> ml_;
};
// Đổi XHTML thành đoạn văn. thuMuc: để tính đường dẫn ảnh. neo: id -> số thứ tự đoạn.
void docHtml(const char* p, size_t n, const std::string& thuMuc, std::vector<Doan>& ra, std::map<std::string, int>* neo = nullptr);
void docDocx(const char* p, size_t n, const std::map<std::string, std::string>& qh, std::vector<Doan>& ra);
bool biaEpub(const std::string& duong, int w, int h, Anh& ra);
// Dấu kiểu nằm trong chữ: \x01 đậm, \x02 nghiêng, \x03 chữ nhỏ nâng cao; mỗi dấu gặp lần sau là tắt.
inline uint8_t dauKieu(char c) { return c == 1 ? 1 : c == 2 ? 2 : c == 3 ? 4 : 0; }
std::string boDauKieu(const std::string& s);
std::string chuDoc(const Doan& d);                         // chữ để đọc thành tiếng: bỏ dấu kiểu và số chú thích
uint32_t viTriGoc(const Doan& d, uint32_t i);              // byte thứ i của chuDoc nằm ở đâu trong d.chu
std::string gopDuong(const std::string& goc, const std::string& d);
}  // namespace kg
