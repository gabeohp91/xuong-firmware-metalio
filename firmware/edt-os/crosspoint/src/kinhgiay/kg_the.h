#pragma once
// Thẻ nhớ: cài đặt, mục lục truyện và tài liệu, chỗ đang đọc, thống kê, Thùng rác.
#include <map>

#include "kg_goi.h"

namespace kg {

struct CaiDat {
  // giao diện
  bool giay = false, trai = false;
  int hinhNen = 0;               // 0 núi, 1 sông, 2 tre, 3 ảnh của người dùng
  std::string anhNen;
  int kieuCho = 0;               // 0 bìa, 1 ảnh, 2 ghép, 3 tờ lịch (kèm mã QR nếu có qrCho); 4 của bản 0.3.0 đọc thành 3
  std::string anhCho, qrCho, qrCho2, loiNhan = "Nhặt được máy, xin gọi chủ máy";
  int choTin = 15;               // chữ kèm mã: 1 tên, 2 chức danh, 4 số máy, 8 email, 16 địa chỉ, 32 tài khoản
  bool choNgay = true, choDoc = true, choNhan = false;
  // chữ
  int phong = 0, co = 38, net = 2, dong = 15, le = 3;
  bool deu = true;               // căn đều hai bên, thụt đầu dòng
  bool luoiAnh = true;           // thư mục nhiều ảnh thì hiện lưới ảnh nhỏ
  std::string phongThe;          // tệp trên thẻ khi phong == 5
  // truyện
  int kieuTranh = 0, damTranh = 5; bool catLe = false, phaiTrai = false, tranhNhanh = false;
  // đèn, loa
  int sang = 4, am = 6, loa = 5; bool denToi = true, denKhuya = true, denSang = true;
  // phím Menu: sáu ô, và việc làm khi giữ phím (mã trong kg_man_menu.cpp)
  std::string menuO = "doctiep,thecc,tinh,lich,den,sachman", menuGiu = "nghe";
  std::string oNhanh = "wifi,bt,nhantep,xoay,den,sachman";  // sáu ô ở Cài đặt nhanh, mã trong kg_man_nhanh.cpp
  int xoay = 0;                  // hướng màn: 0 dọc, 1 ngang, 2 dọc ngược, 3 ngang ngược
  bool bt = false;               // Bluetooth: tự nối lại tai nghe dùng gần nhất
  bool homeLui = true;           // bấm phím Home: lùi một bước, giữ mới về màn chính; tắt thì bấm là về thẳng màn chính
  std::string doiDv = "0,6,1";   // Đổi đơn vị: nhóm, từ, sang
  std::string ghimCho;           // công cụ ghim lên màn chờ: "lua:" cùng tên tệp, hoặc "lich", "troi"; rỗng là không ghim
  // nguồn, mạng
  int ngu = 5, tatSau = 15, mucTieu = 45;  // phút không chạm thì ra màn chờ; phút ở màn chờ thì tắt hẳn
  int mucPin = 1;                // 0 nhanh, 1 cân bằng, 2 bền: xem MUC_PIN trong kg_chinh.cpp
  int moCho = 0;                 // mở máy từ màn chờ: 0 phím Nguồn, 1 phím Nguồn rồi mã PIN, 2 chạm hay phím nào cũng được
  std::string moLai;             // cuốn đang mở lúc máy tắt, bật lên thì mở tiếp
  // màn hình và phản hồi khi bấm
  int sachMoi = 6;               // tự quét sạch sau chừng ấy lần đổi màn, 0 là không tự làm
  int tocDo = 0;                 // 0 nét: đổi lớn dùng sóng 16 mức; 1 nhanh: hiện trước bằng sóng ngắn rồi làm mịn sau
  int tuSach = 20;               // giây ngơi tay ở màn chọn thì tự xoá bóng, 0 là không
  int rung = 2;                  // 0 tắt, 1 nhẹ, 2 vừa, 3 mạnh
  bool ngheHang = false;         // thẻ Phát: bánh xe, hay một hàng nút với bìa lớn
  bool nhay = true;              // nút đổi màu khi ngón đang đặt
  std::string oNha = "doctiep,viec,sapden,homnay";  // bốn ô thông tin ở màn chính, mã trong kg_man_nha.cpp
  bool wifi = false;
  std::string thanhPho = "Hà Nội"; float viDo = 21.03f, kinhDo = 105.85f;
  std::string giong;             // tệp giọng đọc trong .may/giong, rỗng là giọng mặc định
  int docTab = 0;                // mục mở lần trước ở màn Đọc: 0 tranh, 1 chữ, 2 tất cả
  int ai = 0;                    // 0 Gemini, 1 Groq
  std::string opds, syncMay = "https://sync.koreader.rocks", syncTen;
  bool sync = false;
};
extern CaiDat cd;
bool docCaiDat();
bool luuCaiDat();
void hoanCaiDat();               // ghi trễ, gọi luuCaiDatNeuCan() trong vòng lặp
void luuCaiDatNeuCan(bool ngay = false);
void saoLuuCaiDat();             // mỗi ngày một bản

// Thứ bí mật: mật khẩu Wi-Fi, khoá AI, mã PIN. Nằm trong máy, không ra thẻ.
std::string biMat(const char* ten);
void datBiMat(const char* ten, const std::string& gt);

enum Loai : uint8_t { L_KHAC, L_CBZ, L_EPUB, L_PDF, L_DOCX, L_TXT, L_MP3, L_WAV, L_ANH, L_PHONG, L_PHIM, SO_LOAI };
Loai loaiTep(const std::string& ten);
const char* tenLoai(Loai l);

struct Tep { std::string duong; uint32_t co = 0, ma = 0; Loai loai = L_KHAC; };
struct Bo { std::string ten, duong; std::vector<Tep> tap; bool truyen = false; };  // một bộ truyện, một cuốn nghe, hay một tài liệu lẻ

struct ThuVien { std::vector<Bo> truyen, taiLieu, nghe; };
extern ThuVien tv;
bool docMucLuc();                                  // từ .may/mucluc
bool quetThe(void (*bao)(int) = nullptr);          // liệt kê lại; trả về có gì đổi
bool mucLucSan();

std::string tenDep(const std::string& duong);      // tên tệp bỏ đuôi
std::string tenHien(const std::string& ten);       // bỏ số thứ tự ở đầu
bool xepTuNhien(const std::string& a, const std::string& b);
bool xepBo(const Bo& a, const Bo& b);

struct Mui { std::string chu, ghi; uint32_t cho = 0, luc = 0; uint8_t kieu = 0; uint32_t le = 0; };  // 0 dấu trang, 1 tô, 2 ghi chú
struct ChoDoc {
  uint32_t ma = 0, cho = 0, giay = 0, batDau = 0, gan = 0, trang = 0, tong = 0;     // cho: truyện là trang; tài liệu là chương<<20|đoạn<<... xem kg_sach
  uint32_t le = 0; bool xong = false, thich = false; std::vector<Mui> mui;
};
bool docCho(uint32_t ma, ChoDoc& c);
bool luuCho(const ChoDoc& c);

struct Gan { uint32_t ma = 0; std::string duong, ten; Loai loai = L_KHAC; uint32_t trang = 0, tong = 0; std::string trich; bool mat = false; };  // mat: lúc mở máy không thấy tệp trên thẻ
extern std::vector<Gan> gan;                       // mới đọc nhất đứng đầu
void ghiGan(const Gan& g);
void boGan(const std::string& duong);
void docGan();
bool conTep(const Gan& g);                         // tệp còn trên thẻ không; mất rồi thì gỡ khỏi danh sách và báo

// Dọn dữ liệu máy tự tạo trong .may. Không hàm nào đụng tới sách, thẻ nhanh, thẻ riêng tư, giọng đọc hay Thùng rác.
struct Thua { int tep = 0, giu = 0; uint64_t co = 0; };  // giu: chỗ đọc có ghi chú, dấu trang của tệp đã mất, để lại
Thua donThua(bool xoa);                            // bìa và chỗ đọc của tệp không còn trên thẻ
void dungLaiMucLuc(void (*bao)(int) = nullptr);    // xoá bìa đã lưu và mục lục rồi đọc lại cả thẻ
void xoaGan();                                     // chỉ danh sách gần đây, chỗ đọc giữ nguyên
void xoaChoDoc();                                  // chỗ đọc, dấu trang, ghi chú, thống kê
void nhuMayMoi();                                  // mọi thứ trên cộng cài đặt, dữ liệu công cụ

// Khoá truyện: thư mục hay tệp giấu sau mã PIN. Lọc ngay ở tv và gan nên màn nào cũng không thấy.
bool trongKhoa(const std::string& d);              // nằm trong phần khoá
bool biKhoa(const std::string& d);                 // nằm trong phần khoá và đang giấu
bool chuaKhoa(const std::string& d);               // thư mục này có chứa thứ đang giấu
bool coKhoa(); bool dangMoKhoa();
std::vector<std::string> dsKhoaTruyen();
bool themKhoa(const std::string& d); bool boKhoa(const std::string& d);
void moKhoaTam(bool mo);

const Gan* ganNhat(bool truyen);

uint32_t bayGio();                                 // giây Unix giờ địa phương; 0 khi đồng hồ chưa đặt
struct Ngay { int d, m, y, thu, gio, phut; bool co; };  // thu: 0 chủ nhật
Ngay homNay();
int soNgay(int d, int m, int y);                   // số ngày Julius
void tuSoNgay(int j, int& d, int& m, int& y);
void amLich(int d, int m, int y, int& ad, int& am);

void ghiDoc(uint32_t giay);                        // cộng vào thống kê hôm nay
int phutDoc(int ngayTruoc);                        // 0 là hôm nay

bool vaoThung(const std::string& duong);           // chuyển vào Thùng rác
struct Rac { std::string tep, goc; int ngay; uint32_t co; };
std::vector<Rac> dsRac();
bool traRac(const Rac& r);
void donRac(bool het);                             // quá 30 ngày, hoặc hết
bool doiTen(const std::string& tu, const std::string& den);
bool chepTep(const std::string& tu, const std::string& den, bool (*tiep)(int) = nullptr);

struct MucTM { std::string ten; uint32_t co; bool thuMuc; };
bool lietKe(const std::string& duong, std::vector<MucTM>& ra, int toiDa = 3000);
std::string thuMucCha(const std::string& d);
std::string tenCuoi(const std::string& d);
std::string soVN(uint64_t n);                      // 15.000.000
std::string coVN(uint64_t byte);                   // 9,2 GB
bool ghiTep(const std::string& duong, const std::string& nd);
bool docTep(const std::string& duong, std::string& nd, size_t toiDa = 2 << 20);
uint32_t maTep(Nguon& ng);
void taoThuMuc();
void nhatKy(const std::string& s);

extern const char* TRUYEN; extern const char* TAILIEU; extern const char* NGHE; extern const char* THENHANH; extern const char* ANH_; extern const char* CAITHEM;
// Nơi để tệp trên thẻ. Màn Tệp, trang gửi tệp qua Wi-Fi và Xưởng firmware cùng theo một bảng này.
struct NoiDe { const char *ma, *duong, *ten, *phu, *duoi; bool bo; };   // duoi: đuôi nhận được; bo: có thể thêm một tầng thư mục (bộ, cuốn, nhóm)
extern const NoiDe NOI_DE[]; extern const int SO_NOI_DE;
const NoiDe* noiDe(const std::string& ma);
const NoiDe* noiChoTep(const std::string& ten, bool coBo);              // tự xếp theo đuôi tệp; rỗng là máy không dùng được
bool nhanDuoi(const NoiDe& n, const std::string& ten);
std::string tenNoi(const std::string& duong);                            // "/Nghe/Nhac" thành "Nghe / Nhạc", phần của người dùng giữ nguyên
bool laKhoLe(const std::string& tm);                                     // thư mục mà mỗi tệp nằm thẳng trong đó là một mục riêng
extern const char* PHONG_; extern const char* TUDIEN; extern const char* MAY_;

}  // namespace kg
