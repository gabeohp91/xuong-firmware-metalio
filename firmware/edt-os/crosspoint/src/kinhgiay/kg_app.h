#pragma once
// Khung ứng dụng: ngăn xếp màn hình, vùng bấm, phím, khối dựng giao diện dùng chung.
#include <functional>
#include <memory>

#include "kg_the.h"
#include "kg_ve.h"

namespace kg {

constexpr bool CO_AI = false;                          // tạm cất Hỏi AI: máy không có đường mạng riêng (người dùng chốt 24/12/2026)
enum class Phim : uint8_t { HOME, TRUOC, SAU, MENU, TANG, GIAM, NGUON };
using Viec = std::function<void()>;

// Menu ngữ cảnh: mỗi màn tự khai những việc làm được ngay ở đó, phím Menu mở ra.
struct MucMenu { const char* hinh; std::string ten; Viec lam; };
struct MenuMan { std::string ten, phu; std::vector<MucMenu> muc; void them(const char* h, const std::string& t, Viec v) { muc.push_back({h, t, std::move(v)}); } };

struct ManHinh {
  virtual ~ManHinh() = default;
  virtual void vao() {}                              // mở lần đầu, hoặc quay lại từ màn khác
  virtual void roi() {}                              // sắp bị che hoặc đóng
  virtual void ve() = 0;                             // vẽ vào khung và đăng ký vùng bấm
  virtual Day kieu() { return NHANH; }
  virtual bool phim(Phim, bool /*giu*/) { return false; }
  virtual bool vuot(int /*huong*/) { return false; }  // 0 sang trái, 1 sang phải, 2 lên, 3 xuống
  // Lùi, tiến một đơn vị của màn (trang, ảnh, tháng, tập…). Phím Trước, Sau và vuốt đều đổ về đây; giữ phím thì đi 5 đơn vị.
  virtual bool sang(int /*d*/) { return false; }
  virtual bool chum(float) { return false; }
  virtual bool cham(int, int) { return false; }      // chạm ngoài mọi nút
  virtual bool giu(int, int) { return false; }
  virtual void nhip() {}                             // mỗi vòng lặp
  virtual void menu(MenuMan&) {}                     // việc của riêng màn này, tối đa chín việc
  virtual bool luiMot() { return false; }            // màn có nhiều tầng thì tự lùi một tầng; false là đóng màn
  virtual bool dangDoc() { return false; }           // đang đọc trang: đừng tự chớp màn
  virtual std::string dangMo() { return ""; }        // tệp đang đọc, để tắt máy rồi bật lên thì mở tiếp
  virtual bool thucLau() { return false; }           // đang làm việc, đừng ngủ
  virtual bool ngang() { return false; }             // dựng được ở khổ ngang; màn khác vẫn đứng dọc khi chọn xoay ngang
  virtual bool trenNen() { return false; }           // chỉ vẽ một tấm trên màn bên dưới
  virtual const char* ten() { return ""; }
};

void mo(ManHinh* m);                                 // chồng lên
void thay(ManHinh* m);                               // thay màn trên cùng
void lui();                                          // đóng màn trên cùng
void luiMotBuoc();                                   // như bấm nút lùi: lên một tầng, hoặc đóng màn
void veNha();
ManHinh* tren();
ManHinh* manThu(int i);                              // màn thứ i từ dưới lên, ngoài khoảng thì rỗng
void doPhanHoi(int& cham, int& dung, int& quet);     // mili giây của lần bấm gần nhất
int soMan();
void veLai(Day d = NHANH);                           // hẹn vẽ lại ở cuối vòng
void veLaiKieuMan();
void veNgay(Day d = NHANH);                          // vẽ và đẩy ngay

void nut(const O& o, Viec cham, Viec giu = nullptr);
void nutNhanh(const O& o, Viec cham, Viec giu = nullptr);  // làm ngay lúc ngón vừa đặt xuống: phím chữ, phím số
void xoaNut();

// Lời báo ngắn, tự tắt sau 1,8 giây.
void bao(const std::string& s);
void dangLam(const std::string& s);                  // hiện ngay, đứng tới lượt vẽ sau
void hoiLai(const std::string& tieuDe, const std::string& noiDung, const std::string& co, Viec lam, const std::string& khong = "Thôi");
struct MucChon { std::string ten, phu, gt; const char* hinh = nullptr; };
void chonMot(const std::string& tieuDe, std::vector<MucChon> ds, int dangChon, std::function<void(int)> lam, const std::string& rong = "Chưa có gì");
void docChu(const std::string& tieuDe, const std::string& nd);
enum KieuGo : uint8_t { GO_CHU, GO_MATKHAU, GO_DIACHI };
void goChu(const std::string& tieuDe, const std::string& dau, std::function<void(const std::string&)> xong, KieuGo k = GO_CHU);
void hoiPin(const std::string& tieuDe, std::function<void(const std::string&)> xong);

void chinhSang(int d); void chinhAm(int d); void chinhLoa(int d);
void apDen();
void rung(bool dai = false);                         // rung theo mức đã chọn
void demNoi(const char* hinh, const char* ten, int so);  // ô số nổi
bool coNoi();                                        // còn lời báo hay số vừa chỉnh nằm trên màn

// ---- khối dựng
extern const KieuNet K34, K34B, K34N, K30, K30N, K30B, K44, K64;  // 34 thường, đậm, nửa đậm...
int tt(const char* giua = nullptr, bool gioTrai = true, int mau = DEN);            // thanh trạng thái, bấm để mở cài đặt nhanh
void duoi(int x);                                    // thanh dưới, mục đang chọn 0..3
void nutTron(int x, int y, const char* hinhTen, Viec v, int co = 52, int quay = 0);
void dau(const std::string& t, const char* hinhTen = nullptr, Viec v = nullptr);
void dauNho(const std::string& t, const char* hinhTen = nullptr, Viec v = nullptr, Viec ve = nullptr);
void nutTo(const O& o, const std::string& t, bool den, Viec v, const char* hinhTen = nullptr, int coChu = 34, bool hinhSau = false);
void chon(const O& o, const std::vector<std::string>& ds, int x, std::function<void(int)> v, const std::vector<const char*>& hinhTen = {});
void ap(int cx, int y, int co, const char* hinhTen, const std::string& t, Viec v, bool bong = false, int coHinh = 60, int rongBam = 0);
void bat(const O& o, const std::string& t, bool co, Viec v);
void hang(int y, int cao, const char* hinhTen, const std::string& t, const std::string& phu, const std::string& gt, Viec v, Viec giu = nullptr, const char* cuoi = "toi");
void vach(const O& o, int phan1000);
struct KBuoc { const char* hinhTen = nullptr; std::string ten, so, sau, tru = "−", cong = "+"; int coSo = 72; Phong fSo = SS7; bool den = false, hetTru = false, hetCong = false; int rongNut = 118; int coTru = 72, coCong = 72; Viec giua; };
void buoc(const O& o, const KBuoc& k, std::function<void(int)> v);
O lop(int cao);                                      // tấm trồi ở đáy, trả về phần trong
void nutTrang(int y, int trang, int tong, std::function<void(int)> v);  // hàng Trước / số / Sau cho danh sách dài
void nutTrang(const O& o, int trang, int tong, std::function<void(int)> v, const char* gi = "trang", Viec giua = nullptr);
bool sangTrang(int& trang, int tong, int d, const char* gi = "trang");  // sang trang và vẽ lại; hết thì báo, trả về false
void trong_(int y, const char* hinhTen, const std::string& t, const std::string& phu);  // màn chưa có gì
const char* thuTen(int thu);
std::string gioChu();
int pinPt();                                         // phần trăm pin, -1 khi không đọc được
bool pinSac();

// Nơi khác gọi vào.
void veONha(); void layONha(); void moONha(); void moCaiDatPin(); void moManHinh(); void moNha(); void moCho(bool tatHan); void moNhanh(); void moDoc(int tab = -1); void moCongCu(); void moCaiDat(); void moNgheMan(); void moKhoaTruyen(); void bamOKhoa();
void khoaLai();                                      // giấu lại phần đã khoá, về màn chính
void quaKhoa(Viec lam);                              // hỏi mã PIN, đúng thì hiện phần đã khoá rồi làm tiếp
void khoaMuc(const std::string& duong, Viec xong);   // khoá một thư mục hay tệp
void moBangPin(const std::string& tieuDe, Viec lam);
void moThoiTiet(); void moLich(); void moThenhanh(); void moHoi(const std::string& veGi, const std::string& doanVan);
bool moXem(const Bo& b, int i);                       // phim
void moMenuPhim(); void moMenuMan(); void moMenu(MenuMan m); void moRac(); void quetLaiThe(); void xoaTep(const std::string& ten, std::vector<std::string> ds, Viec xong); void moSuaMenu(); void moDonDep(); bool chuGhim(std::string& ten, std::vector<std::string>& dong, int toiDa); void ghim(const std::string& ma); MucMenu mucGhim(const std::string& ma); void chayMuc(const std::string& ma); std::string tenMuc(const std::string& ma); void batTatDen();
void moGiong();                                       // chọn giọng đọc, tốc độ
void moKieuCho(); void moBluetooth(); void moSuaNhanh(); void moUsb(); void datXoay(int h); const char* tenXoay(int h);
void moThongTinCho();                                 // mã và chữ ở màn chờ
struct DongTin { std::string s; KieuNet k; int h; };
struct TinThe;
std::vector<DongTin> dongTin(const std::vector<TinThe>& v, int bit, int rong);  // các dòng tên, số máy, tài khoản… theo bit của cd.choTin
int veDongTin(const std::vector<DongTin>& d, int y);  // vẽ giữa màn, trả về mép dưới
void moMayTinh(); void moThongKe(); void moTep(const std::string& duong); void moNhanTep(); void moTuDien();
void moTapTruyen(const std::string& duong, int trang = -1); void moVe(int bo); void moTaiLieu(const std::string& duong, uint32_t cho = ~0u);
void moNgheTaiLieu(const std::string& duong);         // mở rồi đọc thành tiếng ngay từ chỗ đang đọc
void moKho();
void xemMayKhac(const std::string& duong, int pn, std::function<void(int)> toi);  // hỏi nhảy tới chỗ đọc ở máy khác
bool theDung(uint64_t& tong, uint64_t& dung); std::string theTrong();  // dung lượng thẻ
void khoiDongLai(const std::string& loi);                                  // lưu hết rồi khởi động lại
void napPhongThe();                                                       // nạp phông của người dùng khi đang chọn
void moTra(const std::string& tu, const std::string& cau, const std::string& noi);  // tra từ, dịch
void moCaiDatChu(); void moNgayGio(); void moCaiDatMang(); void moTaoMa(std::function<void(const std::string&)> lam, bool tuAnh);  // tạo thẻ mới, trả về đường dẫn thẻ (hoặc ảnh)
void moChonAnh(const std::string& tieuDe, const std::string& thuMuc, std::function<void(const std::string&)> lam);
bool moTepBatKy(const std::string& duong);
bool ngu();                                          // đang ở màn chờ, máy còn thức
bool khoaCho();                                      // màn chờ đang khoá: chạm và phím cảm ứng không có tác dụng
bool hoiMoCho();                                     // đang hỏi mã PIN để mở màn chờ
void moKhoaCho();                                    // mở màn chờ, hỏi mã PIN nếu đã đặt
void xemCho();                                       // xem thử màn chờ, chạm là đóng
void ngatMay(bool pinCan);
void raNgoai(const std::string& s);                  // in nhật ký cho kịch bản kiểm

}  // namespace kg
