#pragma once
// Mạng: Wi-Fi bật khi cần, giờ, thời tiết, Hỏi AI, nhận tệp, đồng bộ chỗ đọc, kho sách OPDS, ổ USB.
#include <functional>
#include <string>
#include <vector>

#include "kg_the.h"

namespace kg::mang {
struct Song { std::string ten; int manh = 0; bool khoa = false; };
bool quet(std::vector<Song>& ra);
bool noi(const std::string& ten, const std::string& mk, std::string& loi);   // nối và lưu khi được
bool noiSan(std::string* loi = nullptr);          // nối mạng đã lưu nếu chưa nối
bool dangNoi();
std::string tenNoi();                             // mạng đang nối
std::vector<std::string> daLuu();
void quen(const std::string& ten);
void tatWifi();
void banDung();                                   // hoãn tự tắt
void hoanNoi(unsigned long ms);                   // hẹn lúc tự nối lại; gọi khi vừa thức dậy hay vừa bật Wi-Fi
void nhip();                                      // tự tắt sau 2 phút không dùng; phục vụ trang nhận tệp

bool layGio();
int goi(const std::string& cach, const std::string& url, const std::string& than, std::string& ra, const std::vector<std::pair<std::string, std::string>>& dau = {}, size_t toiDa = 1 << 20);
bool taiVe(const std::string& url, const std::string& duong, bool (*tiep)(int phan), std::string& loi, const std::string& ten = "", const std::string& mk = "");
std::string maUrl(const std::string& s);
std::string sha256Hex(const std::string& s); std::string md5Hex(const std::string& s);

struct NgayTroi { int j = 0, ma = 0; int thap = 0, cao = 0, mua = 0; };
struct Troi { bool co = false; std::string noi; uint32_t luc = 0; int nhiet = 0, ma = 0, am = 0, gio = 0; std::vector<NgayTroi> ngay; };
extern Troi troi;
bool docTroi(); bool layTroi(std::string& loi);
bool coTroiMoi();                                 // vừa có thời tiết hay giờ mới lấy ngầm, trả về một lần
const char* chuTroi(int ma); const char* hinhTroi(int ma);
struct Noi { std::string ten; float vd, kd; };
bool timNoi(const std::string& ten, std::vector<Noi>& ra, std::string& loi);

struct Luot { bool toi; std::string chu; };
bool hoiAi(const std::vector<Luot>& ds, const std::string& boiCanh, std::string& dap, std::string& loi);
bool ngheAi(const std::string& tepWav, std::string& chu, std::string& loi);
bool traTu(const std::string& tu, const std::string& cau, std::string& nghia, std::string& loi);

// nhận tệp qua trình duyệt
struct Nhan { std::string ten, den; uint32_t da = 0, tong = 0; bool xong = false, hong = false; };
bool moNhan(std::string& loi); void dongNhan(); bool dangNhan();
extern std::vector<Nhan> dsNhan; extern bool nhanDoi;   // có gì mới cần vẽ
std::string diaChi();

// đồng bộ chỗ đọc theo KOReader; chỉ tự chạy khi Wi-Fi đang nối
bool dongBoDuoc(Loai l);
bool guiCho(const std::string& duong, Loai l, const ChoDoc& c, std::string& loi);
int nhanCho(const std::string& duong, std::string& may);           // phần nghìn đã đọc ở máy khác, -1 là không có
void henGui(const std::string& duong, Loai l, const ChoDoc& c);     // gửi lúc máy rảnh tay
bool conHen();                                       // còn chỗ đọc chờ gửi, và mạng có thể nối được
bool dangNghi();                                     // Wi-Fi bật nhưng đang nghỉ vì lâu không dùng
void guiHen();
bool syncDangNhap(const std::string& ten, const std::string& mk, std::string& loi);

struct MucKho { std::string ten, phu, link, tep; bool thuMuc = false; };
bool docKho(const std::string& url, std::vector<MucKho>& ra, std::string& tieuDe, std::string& loi);
}  // namespace kg::mang
