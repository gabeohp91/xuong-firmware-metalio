#pragma once
// Khung vẽ xám 8 bit khổ 684 x 1216 và mọi hình cơ bản của giao diện.
#include "kg_chu.h"

namespace kg {

struct O { int x = 0, y = 0, w = 0, h = 0; int p() const { return x + w; } int d() const { return y + h; }
  bool co(int a, int b) const { return a >= x && b >= y && a < x + w && b < y + h; }
  O thu(int n) const { return {x + n, y + n, w - 2 * n, h - 2 * n}; } };
constexpr int DEN = 0, TRANG = 255, KHONG = -1;
enum Canh : uint8_t { TRAI, GIUA, PHAI };

bool moVe();                    // cấp bộ nhớ khung
uint8_t* khung();               // RONG*CAO byte
void datHuong(int h);           // 0 dọc, 1 ngang, 2 dọc ngược, 3 ngang ngược; đổi khổ thì khung thành trắng
int huongMan();
O raDoc(const O& o);            // ô trong khung đang vẽ, tính ra toạ độ lúc cầm dọc
void tuDoc(int px, int py, int& x, int& y);  // điểm chạm lúc cầm dọc sang khung đang vẽ
void datCat(const O& o);        // vùng được vẽ
void boCat();
O vungCat();

void to(const O& o, int mau);
void tron(const O& o, int r, int nen, int vien = 0, int mauVien = DEN, int goc = 15);  // goc: bit 1 trên trái, 2 trên phải, 4 dưới phải, 8 dưới trái
void hinhTron(float cx, float cy, float r, int nen, float vien = 0, int mauVien = DEN);
void doan(float x0, float y0, float x1, float y1, float day, int mau);
void gach(int x, int y, int w, int day = 2, int mau = DEN);
void netDut(int x, int y, int w, int day, int dai, int ho, int mau = DEN);
void toCheo(const O& o, int day, int ho);  // kẻ chéo 45 độ
void toCham(const O& o, int buoc, float r);
void moNhat(const O& o, int phan256);      // trộn với trắng
void daoMau(const O& o);

// Biểu tượng nét, tên như trong bản thiết kế.
void hinh(const char* ten, int x, int y, int co, int mau = DEN, float day = 2, int quay = 0);
void duongSvg(const char* d, float x, float y, float tyLe, float day, int mau, int quay = 0);

// Ảnh: cả ảnh hoặc phần (0..1) của ảnh vào ô, phủ kín ô (cắt phần thừa) khi phu = true.
void ganAnh(const Anh& a, const O& o, bool phu = true, int bo = 0, float giuaY = .5f);
void ganPhan(const Anh& a, const O& o, float x0, float y0, float x1, float y1, int bo = 0);
void biaNghieng(const Anh& a, int xT, int xP, int caoT, int caoP, int giuaY);
void boBongDuoi(int x, int y, int w, int h, int cao);  // bóng gương mờ dần

// Chữ. y là mép trên của dòng cao `dong` (0 thì bằng chiều cao phông), chữ nằm giữa dòng như CSS.
int chu(int x, int y, const std::string& s, const KieuNet& k, int mau = DEN, Canh c = TRAI, int rong = 0, int dong = 0);
// Vẽ tại dòng gốc, không ghi vào danh sách chữ trên màn (dùng cho trang sách). x theo 1/64 điểm. Trả về x cuối.
int32_t chuTho(int32_t x64, int yGoc, const char* s, int n, const KieuNet& k, int mau, int32_t them = 0);
void ghiChuMan(int x, int y, int w, int h, const std::string& s);   // cho kịch bản kiểm: chữ đang có trên màn
int chuNhieu(int x, int y, const std::string& s, const KieuNet& k, int rong, int dong, int toiDa, Canh c = TRAI, int mau = DEN);

// Hình nền và kính.
bool datNen(Anh&& a, bool cua = false);  // cỡ nào cũng được, tự phủ kín màn. cua: ảnh của người dùng, chỉnh phần sau giờ và thanh trạng thái cho dễ đọc
int mauNen();                    // màu chữ đặt thẳng lên hình nền
bool coNen();
void veNen(int nhat256 = 0);     // vẽ hình nền kín màn
void kinh(const O& o, int r = 36, bool giay = false);

// Rải sai số Floyd–Steinberg về đúng 16 mức của tấm nền; dùng cho trang truyện và ảnh.
void raiHat(const O& o);
void raiHat(Anh& a);
// Đẩy ra màn. XAM: rải theo ô cố định nên đổi một chỗ không làm nhiễu chỗ khác.
enum Day : uint8_t { NHANH, XAM, SACH };
void dayRa(Day kieu);
void dayO(const O& o, Day kieu);                     // chỉ một vùng vừa đổi trong khung: nút đang bấm
bool manBan();                                       // tấm nền đang quét: đẩy nữa thì phải đứng chờ
bool canHoan(); void hoanThien(); void giuHoan(unsigned long ms);  // lượt làm mịn chữ sau khi ngơi tay
void huyHoan();     // bỏ lượt làm mịn đang hẹn
void dayPhim(const Anh& a);                          // khung phim, hai màu, ra thẳng tấm nền; khung vẽ không đổi
bool dangQuet();   // tấm nền có thể còn đang quét: chưa được hạ xung chip
void sanNguonMan();              // ngón vừa chạm: bật sẵn nguồn tấm nền, hình ra sớm hơn khoảng 85 ms
float bongMan(); void quetSach();   // bóng đọng tính bằng số lần đổi cả màn; quét sạch bằng đúng hình đang có
uint32_t msLuotQuet();           // lượt quét gần nhất mất bao lâu, 0 là chưa biết
void choMan();                   // chờ lượt quét đang chạy
// Khung chờ (0, 1): dựng trước một trang trong lúc rảnh, tới lượt thì đổi chỗ với khung đang hiện.
bool vaoSan(int i);              // từ đây mọi lệnh vẽ đi vào khung chờ; false là không đủ bộ nhớ
void raSan();                    // trở lại khung đang hiện
bool doiSan(int i, int& hang, unsigned long han);  // đổi dần khung chờ sang dạng của tấm nền, tới lúc `han` (millis) thì nghỉ; true là xong
void dungSan_(int i, const O& a, const O& b);  // khung chờ thành khung đang hiện, khung cũ thành khung chờ. a, b: hai mảng sẽ vẽ thêm lên trên
void boSanRa();                  // có thứ vẽ ngoài hai mảng ấy: lượt đẩy tới đổi lại cả khung
bool giongSan(int i, int y0, int y1);  // hai khung giống nhau ở các hàng y0..y1 (để kiểm)
void traSan();                   // trả bộ nhớ
void kinChu(bool k);             // đang vẽ thử hay vẽ lại một mảng: không ghi vào danh sách chữ trên màn
bool chupMan(const char* duong); // ghi PGM ra thẻ
uint32_t soLanDay();

}  // namespace kg
