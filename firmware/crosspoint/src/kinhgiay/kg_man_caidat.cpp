// Cài đặt: màn chính, màn chờ, chữ, phím, thẻ nhớ, kết nối, pin, hệ thống.
#include <Arduino.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <HalSystem.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>

#include "kg_app.h"
#include "kg_tinthe.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#include "kg_nguon.h"
#include "kg_truyen.h"
#ifndef SIMULATOR
#include "network/FirmwareFlasher.h"
#include "platform/FirmwareGuard.h"
#endif

namespace kg {
void veNhaThu();
static Khoi dPhong; static std::string phongDaNap;
static const char* PH[5] = {"Literata", "Bitter", "Source Serif", "Be Vietnam", "Source Sans"};
static const Phong FPH[6] = {LT, BT, S4, BV, SS5, NGOAI};
static const char* KCHO[4] = {"Bìa đang đọc", "Ảnh của bạn", "Ghép bìa", "Tờ lịch và mã"};

static bool napPhong(const std::string& d) {
  if (d == phongDaNap && dPhong) return true; phongNgoai(nullptr, 0); dPhong.tra(); phongDaNap.clear(); NguonTep g; if (!g.mo(d) || g.co() > (6u << 20) || !dPhong.cap(g.co()) || g.doc(0, dPhong.p, g.co()) != g.co()) { dPhong.tra(); return false; } if (!phongNgoai(dPhong.p, g.co())) { dPhong.tra(); return false; } phongDaNap = d; return true;
}
void napPhongThe() { if (cd.phong == 5 && !napPhong(cd.phongThe)) { cd.phong = 0; hoanCaiDat(); nhatKy("Không mở được phông " + cd.phongThe + ", dùng lại Literata"); } }
static std::string tenPhong() { return cd.phong == 5 ? tenHien(tenDep(cd.phongThe)) : PH[cd.phong]; }
void khoiDongLai(const std::string& s) {
  if (!s.empty()) dangLam(s); nghe::tat(); if (tren()) tren()->roi(); luuCaiDatNeuCan(true); mang::tatWifi(); choMan();
#ifndef SIMULATOR
  fwguard::confirmIfRunning();
#endif
  raNgoai("khoi dong lai"); delay(200); ESP.restart();
}
namespace {
void thuNho(Anh& a, int w) { const int h = w * CAO / RONG; if (!a.cap(w, h)) return; const uint8_t* k = khung(); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const int x0 = x * RONG / w, x1 = std::max(x0 + 1, (x + 1) * RONG / w), y0 = y * CAO / h, y1 = std::max(y0 + 1, (y + 1) * CAO / h); int t = 0; for (int j = y0; j < y1; ++j) for (int i = x0; i < x1; ++i) t += k[j * RONG + i]; a.d.p[y * w + x] = uint8_t(t / ((x1 - x0) * (y1 - y0))); } }

// ---------------------------------------------------------------- màn chính và hình nền
struct ManNen : ManHinh {
  Anh kinh_, giay_, hn[3]; const char* ten() override { return "tcnen"; } Day kieu() override { return XAM; }
  void lam() { const bool g = cd.giay; cd.giay = false; veNhaThu(); thuNho(kinh_, 246); cd.giay = true; veNhaThu(); thuNho(giay_, 246); cd.giay = g; }
  void vao() override {
    lam(); if (hn[0]) return; const int cu = cd.hinhNen; for (int i = 0; i < 3; ++i) { cd.hinhNen = i; napHinhNen(); veNen(); thuNho(hn[i], 139); } cd.hinhNen = cu; napHinhNen();
  }
  void ve() override {
    boCat(); to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Màn chính", "luoi", [] { moONha(); });
    for (int i = 0; i < 2; ++i) { const bool x = cd.giay == (i == 1); const O o{40 + i * 312, 212, 292, 566}; tron(o, 32, TRANG, x ? 8 : 3); const Anh& a = i ? giay_ : kinh_; if (a) { const O q{o.x + 23, o.y + 18, a.w, a.h}; ganAnh(a, q, true, 18); tron(q, 18, KHONG, 2); } const std::string t = i ? "Giấy trắng" : "Kính mờ"; const int w = doRong(t, K34B) + (x ? 54 : 0); int tx = o.x + (o.w - w) / 2; if (x) { hinh("dung2", tx, o.y + 470, 44, DEN, 3); tx += 54; } chu(tx, o.y + 468, t, K34B, DEN, TRAI, 0, 46); chu(o.x, o.y + 512, i ? "Nhanh, ít bóng mờ" : "Đẹp, mở chậm hơn", K30, DEN, GIUA, o.w, 38); nut(o, [i] { cd.giay = i == 1; hoanCaiDat(); veLai(XAM); }); }
    chu(40, 800, "Hình nền", K34B, DEN, TRAI, 0, 50);
    for (int i = 0; i < 4; ++i) { const O o{40 + i * 155, 860, 139, 247}; if (i < 3) { if (hn[i]) ganAnh(hn[i], o, true, 24); tron(o, 24, KHONG, cd.hinhNen == i ? 8 : 3); } else { tron(o, 24, TRANG, cd.hinhNen == 3 ? 8 : 3); hinh(cd.hinhNen == 3 ? "anh" : "cong", o.x + 40, o.y + 70, 60); chu(o.x, o.y + 146, "Ảnh", K30B, DEN, GIUA, o.w, 38); chu(o.x, o.y + 182, "của bạn", K30, DEN, GIUA, o.w, 38); }
      nut(o, [this, i] { if (i < 3) { cd.hinhNen = i; doi_(); } else moChonAnh("Hình nền", ANH_, [this](const std::string& d) { cd.hinhNen = 3; cd.anhNen = d; doi_(); }); }); }
    chu(40, 1130, cd.hinhNen == 3 ? catVua("Đang dùng " + tenDep(cd.anhNen), K30, 604) : "Ảnh của bạn đặt trong thư mục Anh trên thẻ", K30, DEN, TRAI, 0, 40);
  }
  void doi_() { hoanCaiDat(); dangLam("Đang đổi hình nền…"); napHinhNen(); lam(); veLai(XAM); }
};
// ---------------------------------------------------------------- màn chờ
struct ManThongTinCho : ManHinh {
  const char* ten() override { return "thongtincho"; }
  static std::string tenMa(const std::string& d) { return d.empty() ? "Không có" : catVua(tenHien(tenDep(d)), K34, 300); }
  void chonMa(std::string CaiDat::*m, const char* td) {
    std::vector<MucTM> v; lietKe(THENHANH, v); std::sort(v.begin(), v.end(), [](const MucTM& a, const MucTM& b) { return xepTuNhien(a.ten, b.ten); });
    std::stable_partition(v.begin(), v.end(), [&](const MucTM& t) { return std::string(THENHANH) + "/" + t.ten == cd.*m; });  // thẻ đang dùng lên trước để trang đầu luôn đủ các việc
    std::vector<MucChon> c(3); c[0].ten = "Không có"; c[0].hinh = "lich"; c[1].ten = "Tạo mã mới"; c[1].phu = "Danh thiếp, nhận tiền, Wi-Fi"; c[1].hinh = "cong"; c[2].ten = "Lấy từ ảnh"; c[2].phu = "Đọc mã trong ảnh, hoặc đặt cả ảnh"; c[2].hinh = "anh"; auto d = std::make_shared<std::vector<std::string>>(3); int x = (cd.*m).empty() ? 0 : -1;
    for (const auto& t : v) { const std::string p = std::string(THENHANH) + "/" + t.ten; std::string s; if (t.thuMuc || t.ten[0] == '.' || !laThe(t.ten) || !docThe(p, s) || !s.compare(0, 5, "vach:")) continue; const LoaiMa l = hieuThe(s).loai; MucChon k; k.ten = tenHien(tenDep(t.ten)); k.hinh = l == MA_DANHTHIEP ? "tn" : l == MA_TIEN ? "tien" : l == MA_WIFI ? "wifi" : "qr"; if (p == cd.*m) x = int(c.size()); c.push_back(k); d->push_back(p); }
    if (loaiTep(cd.*m) == L_ANH) { MucChon k; k.ten = tenHien(tenDep(cd.*m)); k.phu = "Ảnh"; k.hinh = "anh"; x = int(c.size()); c.push_back(k); d->push_back(cd.*m); }
    chonMot(td, c, x, [this, d, m](int i) { if (i == 1 || i == 2) { moTaoMa([m](const std::string& p) { cd.*m = p; cd.kieuCho = 3; hoanCaiDat(); veLai(); }, i == 2); return; } cd.*m = (*d)[i]; hoanCaiDat(); veLai(); });
  }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Mã và chữ ở màn chờ");
    hang(206, 106, "qr", "Mã thứ nhất", "", tenMa(cd.qrCho), [this] { chonMa(&CaiDat::qrCho, "Mã thứ nhất"); }); hang(312, 106, "qr", "Mã thứ hai", "", tenMa(cd.qrCho2), [this] { chonMa(&CaiDat::qrCho2, "Mã thứ hai"); });
    chu(40, 440, "Chữ hiện dưới mã", K34B, DEN, TRAI, 0, 48); static const char* const T[6] = {"Tên", "Chức danh", "Số máy", "Email", "Địa chỉ", "Tài khoản"};
    for (int i = 0; i < 6; ++i) bat({40 + (i % 3) * 207, 502 + (i / 3) * 121, 190, 105}, T[i], cd.choTin >> i & 1, [i] { cd.choTin ^= 1 << i; hoanCaiDat(); veLai(); });
    std::vector<TinThe> v; for (const std::string* p : {&cd.qrCho, &cd.qrCho2}) { std::string s; if (!p->empty() && docThe(*p, s)) v.push_back(hieuThe(s)); }
    const auto d = dongTin(v, cd.choTin, 560); int h = 0; for (const auto& x : d) h += x.h; h = std::min(h, 230);
    if (d.empty()) chuNhieu(40, 772, "Bấm vào Mã thứ nhất để tạo mã mới, lấy từ ảnh hay chọn thẻ đã có. Danh thiếp và thẻ nhận tiền có thêm phần chữ này.", K34, 604, 46, 4);
    else { auto e = d; int t = 0; size_t n = 0; while (n < e.size() && t + e[n].h <= 230) t += e[n++].h; e.resize(n); tron({40, 756, 604, 250}, 32, TRANG, 3); veDongTin(e, 756 + (250 - t) / 2); }
    chu(0, 1018, "Ai cầm máy cũng đọc được phần này", K30, DEN, GIUA, RONG, 40);
    nutTo({40, CAO - 144, 294, 112}, "Thẻ nhanh", false, [] { moThenhanh(); }, "thecc"); nutTo({350, CAO - 144, 294, 112}, "Xem thử", true, [] { moCho(false); }, "khoa");
  }
};
struct ManKieuCho : ManHinh {
  void menu(MenuMan& m) override {
    m.ten = "Màn chờ"; m.them("ghim", "Ghim nội dung", [this] { ghim_(); }); m.them("qr", "Mã và chữ", moThongTinCho); m.them("khoa", "Xem thử", [] { moCho(false); });
  }
  void ghim_() {
    static const char* const MA[4] = {"", "lua:Việc cần làm", "lich", "troi"}; std::vector<MucChon> v(4); v[0].ten = "Không ghim gì"; v[1].ten = "Việc cần làm"; v[1].phu = "Các việc chưa xong"; v[1].hinh = "viec"; v[2].ten = "Ngày sắp tới"; v[2].phu = "Lễ, rằm, mùng một"; v[2].hinh = "lich"; v[3].ten = "Thời tiết"; v[3].phu = "Hôm nay và hai ngày tới"; v[3].hinh = "maynang";
    int x = -1; for (int i = 0; i < 4; ++i) if (cd.ghimCho == MA[i]) x = i; chonMot("Ghim lên màn chờ", v, x, [this](int i) { ghim(MA[i]); lam(); veLai(XAM); });
  }
  int k = cd.kieuCho; Anh a; const char* ten() override { return "tccho"; } Day kieu() override { return XAM; } void vao() override { lam(); } void lam() { const int cu = cd.kieuCho; cd.kieuCho = k; veManCho(); thuNho(a, 334); cd.kieuCho = cu; }
  void doi_(int d) { k = (k + d + 4) % 4; lam(); veLai(XAM); } bool vuot(int h) override { if (h < 2) doi_(h == 0 ? 1 : -1); return true; } bool phim(Phim p, bool) override { if (p != Phim::TRUOC && p != Phim::SAU) return false; doi_(p == Phim::SAU ? 1 : -1); return true; }
  void ve() override {
    boCat(); to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Màn chờ", "ghim", [this] { ghim_(); }); nutTron(40, 440, "lui", [this] { doi_(-1); }); nutTron(539, 440, "toi", [this] { doi_(1); }); if (a) { ganAnh(a, {175, 206, a.w, a.h}, true, 24); tron({175, 206, a.w, a.h}, 24, KHONG, 4); }
    { const KieuNet n{SS7, 40}; const std::string s = std::to_string(k + 1) + " / 4"; const int w = doRong(KCHO[k], n) + 20 + doRong(s, K34), x = (RONG - w) / 2; chu(x, 812, KCHO[k], n, DEN, TRAI, 0, 52); chu(x, 812, s, K34, DEN, PHAI, w, 52); }
    bat({40, 880, 190, 105}, "Ngày", cd.choNgay, [this] { cd.choNgay = !cd.choNgay; hoanCaiDat(); lam(); veLai(XAM); }); bat({247, 880, 190, 105}, "Đang đọc", cd.choDoc, [this] { cd.choDoc = !cd.choDoc; hoanCaiDat(); lam(); veLai(XAM); });
    bat({454, 880, 190, 105}, "Lời nhắn", cd.choNhan, [this] { if (cd.choNhan) { cd.choNhan = false; hoanCaiDat(); lam(); veLai(XAM); } else goChu("Lời nhắn ở màn chờ", cd.loiNhan, [this](const std::string& s) { cd.loiNhan = s; cd.choNhan = !s.empty(); hoanCaiDat(); lam(); veLai(XAM); }); });
    const int y = CAO - 32 - 112; const bool cn = k == 1 || k == 3; if (cn) nutTo({40, y, 294, 112}, k == 1 ? "Chọn ảnh" : "Mã và chữ", false, [this] { if (k == 3) { cd.kieuCho = 3; hoanCaiDat(); moThongTinCho(); } else moChonAnh("Ảnh màn chờ", ANH_, [this](const std::string& d) { cd.anhCho = d; cd.kieuCho = 1; hoanCaiDat(); lam(); veLai(XAM); }); }, k == 1 ? "anh" : "qr"); else nutTo({40, y, 294, 112}, "Xem thử", false, [] { moCho(false); }, "khoa"); nutTo({350, y, 294, 112}, cd.kieuCho == k ? "Đang dùng" : "Dùng kiểu này", true, [this] { if (k == 1 && cd.anhCho.empty()) { bao("Chọn ảnh trước đã"); return; } cd.kieuCho = k; hoanCaiDat(); veLai(); });
  }
};
// ---------------------------------------------------------------- chữ
struct ManThemPhong : ManHinh {
  std::vector<std::string> v; std::vector<int> du; int trang = 0; const char* ten() override { return "themphong"; } static constexpr int N = 5; int tong() const { return std::max(1, (int(v.size()) + N - 1) / N); }
  void vao() override { v.clear(); du.clear(); for (const std::string& t : {std::string(PHONG_), std::string("/fonts"), std::string("/.fonts")}) { std::vector<MucTM> m; lietKe(t, m); for (const auto& x : m) if (!x.thuMuc && x.ten[0] != '.' && loaiTep(x.ten) == L_PHONG) v.push_back(t + "/" + x.ten); } std::sort(v.begin(), v.end(), xepTuNhien); }
  int xet(const std::string& d) { if (!napPhong(d)) return 0; for (uint32_t m : {0x1EAFu, 0x1ED9u, 0x01B0u, 0x0111u, 0x1EF9u}) if (!coChu(NGOAI, m)) return 1; return 2; }  // 0 hỏng, 1 thiếu dấu, 2 đủ
  bool sang(int d) override { sangTrang(trang, tong(), d); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Phông của bạn"); chu(40, 206, "Chép tệp .ttf, .otf vào thư mục Phong trên thẻ", K30, DEN, TRAI, 0, 44); if (v.empty()) trong_(420, "phong", "Chưa có phông nào", "Nên dùng phông có đủ dấu tiếng Việt.");
    for (int k = 0; k < N && trang * N + k < int(v.size()); ++k) { const std::string d = v[trang * N + k]; const int y = 256 + k * 140, x = xet(d); if (x) { chu(40, y, x == 2 ? "Ắg" : "Ag", KieuNet{NGOAI, 60}, DEN, TRAI, 0, 138); chu(150, y + 26, catVua(tenHien(tenDep(d)), KieuNet{x == 2 ? NGOAI : SS7, 38}, 420), KieuNet{x == 2 ? NGOAI : SS7, 38}, DEN, TRAI, 0, 48); } else { hinh("phong", 40, y + 38, 60); chu(150, y + 26, catVua(tenHien(tenDep(d)), K34B, 420), K34B, DEN, TRAI, 0, 48); }
      chu(150, y + 76, x == 2 ? "Đủ dấu tiếng Việt" : x ? "Thiếu chữ có dấu" : "Không mở được", K30, DEN, TRAI, 0, 38); if (cd.phong == 5 && cd.phongThe == d) hinh("dung2", 590, y + 44, 52, DEN, 2.5f); gach(40, y + 138, 604, 2);
      nut({24, y, 636, 140}, [this, d, x] { if (!x) { bao("Tệp phông này hỏng"); return; } const auto dung = [d] { cd.phongThe = d; cd.phong = 5; napPhongThe(); hoanCaiDat(); lui(); }; if (x == 1) hoiLai("Phông thiếu chữ có dấu", "Chữ thiếu sẽ hiện bằng phông khác, trang đọc nhìn không đều.", "Vẫn dùng", dung); else dung(); }); }
    napPhongThe(); nutTrang(CAO - 280, trang, tong(), [this](int t) { trang = t; veLai(); }); nutTo({40, CAO - 152, 604, 112}, "Nhận phông từ điện thoại", false, [] { moNhanTep(); }, "tai");
  }
};
struct ManCaiChu : ManHinh {
  const char* ten() override { return "tcchu"; } void vao() override { napPhongThe(); }
  // Màn có nhiều hàng − +: Trước, Sau chọn hàng (hàng nền đen), Tăng, Giảm chỉnh hàng đó.
  int chonHang = 1; bool phim(Phim p, bool giu) override { if (p == Phim::TANG || p == Phim::GIAM) { doi_(chonHang, (p == Phim::TANG ? 1 : -1) * (giu ? 5 : 1)); return true; } if (p != Phim::TRUOC && p != Phim::SAU) return false; chonHang = (chonHang + (p == Phim::SAU ? 1 : 4)) % 5; veLai(); return true; }
  void doi_(int h, int d) { chonHang = h; const auto kep = [&](int& v, int a, int b) { v = std::max(a, std::min(b, v + (d > 0 ? 1 : -1) * (abs(d) >= 5 ? 3 : 1))); }; if (h == 0) { const int n = cd.phongThe.empty() ? 5 : 6; cd.phong = (cd.phong + (d > 0 ? 1 : n - 1)) % n; napPhongThe(); } else if (h == 1) { cd.co = std::max(30, std::min(64, cd.co + (d > 0 ? 2 : -2) * (abs(d) >= 5 ? 3 : 1))); } else if (h == 2) kep(cd.net, 1, 5); else if (h == 3) kep(cd.dong, 12, 20); else kep(cd.le, 1, 6); hoanCaiDat(); veLai(); }
  void ve() override {
    static const int8_t N[5] = {-7, 0, 9, 18, 27}; to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Chữ", "cong", [] { mo(new ManThemPhong); }); const O o{40, 212, 604, 316}; tron(o, 28, TRANG, 3); const KieuNet n{FPH[cd.phong], uint8_t(cd.co), N[cd.net - 1]}; const int dg = cd.co * cd.dong / 10, le = 20 + cd.le * 8; const O c = vungCat(); datCat(o.thu(4));
    chuNhieu(o.x + le - 10, o.y + 14, "Mùa mưa, nước dâng thêm chừng một mét rưỡi trong ba ngày rồi rút. Người dân kê cao nền nhà và chừa lối đi phía sau để thoát nước. Hai bến đò cũ vẫn hoạt động, mỗi ngày phục vụ khoảng bốn trăm lượt khách.", n, o.w - 2 * le + 20, dg, 12); datCat(c);
    for (int i = 0; i < 5; ++i) { KBuoc k; k.coSo = i ? 56 : 40; k.den = i == chonHang; if (i == 0) { k.so = tenPhong(); k.fSo = FPH[cd.phong]; k.tru = "‹"; k.cong = "›"; } else if (i == 1) { k.ten = "Cỡ"; k.so = std::to_string(cd.co); k.tru = k.cong = "A"; k.coTru = 36; k.coCong = 64; k.hetTru = cd.co <= 30; k.hetCong = cd.co >= 64; } else if (i == 2) { k.ten = "Nét"; k.so = std::to_string(cd.net); k.hetTru = cd.net == 1; k.hetCong = cd.net == 5; } else if (i == 3) { k.ten = "Dòng"; k.so = std::to_string(cd.dong / 10) + "," + std::to_string(cd.dong % 10); k.hetTru = cd.dong == 12; k.hetCong = cd.dong == 20; } else { k.ten = "Lề"; k.so = std::to_string(cd.le); k.hetTru = cd.le == 1; k.hetCong = cd.le == 6; }
      k.giua = [this, i] { if (i == 0) { std::vector<MucChon> v; for (const char* p : PH) { MucChon m; m.ten = p; v.push_back(m); } if (!cd.phongThe.empty()) { MucChon m; m.ten = tenHien(tenDep(cd.phongThe)); m.phu = "Phông của bạn"; v.push_back(m); } chonMot("Phông chữ", v, cd.phong, [](int x) { cd.phong = x; napPhongThe(); hoanCaiDat(); veLai(); }); } else { chonHang = i; veLai(); } }; buoc({40, 544 + i * 130, 604, 118}, k, [this, i](int d) { doi_(i, d); }); }
  }
};
// ---------------------------------------------------------------- phím
void cachBam() {
  docChu("Cách bấm và vuốt",
         "Trước, Sau: lùi hoặc tiến một trang, một ảnh, một tháng, một tập. Giữ phím thì đi xa hơn. Vuốt ngang hay dọc cũng vậy, và màn nào nhiều trang đều có nút ‹ ›.\n\n"
         "Tới trang cuối mà bấm tiếp thì máy báo đã hết.\n\n"
         "Màn chính: phím Sau mở cuốn đang đọc, phím Trước mở tủ sách. Vuốt trái là Đọc, vuốt lên là sáu ô phím tắt, vuốt xuống là Chỉnh nhanh.\n\n"
         "Home: lùi một bước, giữ thì về màn chính.\n\n"
         "Menu: mở việc làm được ở màn đang xem.\n\n"
         "Tăng, Giảm: đèn đọc. Đang phát thì là loa, giữ thì là đèn. Ở màn có hàng nền đen, hai phím này chỉnh hàng đó; Trước, Sau đổi hàng.\n\n"
         "Chạm để mở, giữ tay để ra menu của đúng thứ đó: tệp, cuốn sách, bài nghe, thẻ.\n\n"
         "Tấm trồi từ dưới lên: vuốt xuống, chạm ra ngoài hoặc bấm Menu là đóng.");
}
struct ManPhim : ManHinh {
  const char* ten() override { return "phim"; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Phím và tay cầm", "hoi", cachBam); chon({40, 204, 604, 105}, {"Tay trái", "Tay phải"}, cd.trai ? 0 : 1, [](int i) { cd.trai = i == 0; hoanCaiDat(); veLai(); });
    static const char* H[7][3] = {{"Home", "", "Màn chính"}, {"Trước", "Trang, bài trước", "10 trang, tua"}, {"Sau", "Trang, bài sau", "10 trang, tua"}, {"Menu", "Menu của màn", ""}, {"Tăng", "Sáng hơn", "Ấm hơn"}, {"Giảm", "Tối hơn", "Bớt ấm"}, {"Nguồn", "Màn chờ", "Tắt máy"}};
    int y = 318; chu(40, y, "Phím", K30B, DEN, TRAI, 0, 40); chu(196, y, "Bấm", K30B, DEN, TRAI, 0, 40); chu(436, y, "Giữ", K30B, DEN, TRAI, 0, 40); y += 42;
    for (int i = 0; i < 7; ++i) {
      const int c = i == 0 || i == 3 ? 105 : 76; chu(40, y, H[i][0], KieuNet{SS7, 32}, DEN, TRAI, 0, c); chu(196, y, i ? H[i][1] : cd.homeLui ? "Lùi một bước" : "Màn chính", K30, DEN, TRAI, 0, c);
      chu(436, y, i == 3 ? catVua(tenMuc(cd.menuGiu), K30, 164) : i || cd.homeLui ? H[i][2] : "Thẻ nhanh", K30, DEN, TRAI, 0, c); gach(40, y + c - 2, 604, 2);
      if (i == 3) { hinh("toi", 608, y + 35, 36, DEN, 2.5f); nut({24, y, 636, c}, [] { moSuaMenu(); }); }
      if (!i) { hinh("doi", 608, y + 35, 36, DEN, 2.5f); nut({24, y, 636, c}, [] { cd.homeLui = !cd.homeLui; hoanCaiDat(); veLai(); bao(cd.homeLui ? "Bấm Home là lùi một bước, giữ là về màn chính" : "Bấm Home là về thẳng màn chính, giữ là Thẻ nhanh"); }); }
      y += c;
    }
    chu(40, y + 12, "Nút ở màn Nghe", K34B, DEN, TRAI, 0, 46); chon({40, y + 62, 604, 105}, {"Bánh xe", "Hàng nút"}, cd.ngheHang ? 1 : 0, [](int i) { cd.ngheHang = i == 1; hoanCaiDat(); veLai(); });
    chuNhieu(40, y + 178, "Khi đang phát: Tăng, Giảm chỉnh loa, giữ thì chỉnh đèn. Giữ Trước, Sau là tua 30 giây.", K30, 604, 38, 2);
  }
};
// ---------------------------------------------------------------- thẻ nhớ
void kiemThe() {
  dangLam("Đang kiểm tra thẻ…"); Khoi b(1 << 20); std::string kq; if (!b) { bao("Không đủ bộ nhớ"); return; } for (size_t i = 0; i < b.n; ++i) b.p[i] = uint8_t(i * 31 + (i >> 9)); const char* d = "/.may/tam/kiem.bin"; HalFile f; bool ok = Storage.openFileForWrite("THE", d, f); const unsigned long t0 = millis(); for (int k = 0; ok && k < 8; ++k) for (size_t i = 0; ok && i < b.n; i += 65536) ok = f.write(b.p + i, 65536) == 65536; if (f) f.close(); const unsigned long t1 = millis(); NguonTep g; Khoi r(65536); ok = ok && r && g.mo(d) && g.co() == (8u << 20); for (uint32_t i = 0; ok && i < (8u << 20); i += 65536) ok = g.doc(i, r.p, 65536) == 65536 && !memcmp(r.p, b.p + (i & (b.n - 1)), 65536); g.dong(); const unsigned long t2 = millis(); Storage.remove(d);
  const auto toc = [](unsigned long ms) { const int v = int(80000 / std::max(1ul, ms)); return std::to_string(v / 10) + "," + std::to_string(v % 10) + " MB/giây"; }; veLai(); if (ok) hoiLai("Thẻ chạy tốt", "Ghi " + toc(t1 - t0) + ", đọc " + toc(t2 - t1) + ". Đã ghi thử 8 MB rồi đọc lại, dữ liệu khớp hết.", "Đóng", nullptr, "Kiểm lại xong"); else { nhatKy("Kiểm thẻ: ghi đọc lại không khớp"); hoiLai("Thẻ có vấn đề", "Dữ liệu đọc lại không khớp hoặc không ghi được. Hãy chép truyện sang máy tính rồi thay thẻ.", "Đã rõ", nullptr, "Đóng"); }
}
std::string conNgay(int ngay) { const Ngay n = homNay(); if (!n.co || !ngay) return ", giữ 30 ngày"; return ", còn " + std::to_string(std::max(0, std::min(30, 30 - (soNgay(n.d, n.m, n.y) - ngay)))) + " ngày"; }
struct ManRac : ManHinh {
  std::vector<Rac> v; int trang = 0; const char* ten() override { return "rac"; } static constexpr int N = 5; int tong() const { return std::max(1, (int(v.size()) + N - 1) / N); } void vao() override { v = dsRac(); trang = std::min(trang, tong() - 1); } bool sang(int d) override { sangTrang(trang, tong(), d); return true; }
  void ve() override { to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Thùng rác"); if (v.empty()) trong_(420, "rac", "Thùng rác trống", "Tệp xoá trong máy nằm ở đây 30 ngày."); for (int k = 0; k < N && trang * N + k < int(v.size()); ++k) { const Rac r = v[trang * N + k]; hang(212 + k * 126, 126, "trang", tenCuoi(r.goc), coVN(r.co) + conNgay(r.ngay), "Trả lại", [this, r] { if (traRac(r)) { quetThe(); vao(); bao("Đã trả về " + thuMucCha(r.goc)); } else bao("Không trả lại được"); }, nullptr, nullptr); } nutTrang(CAO - 280, trang, tong(), [this](int t) { trang = t; veLai(); }); if (!v.empty()) nutTo({40, CAO - 152, 604, 112}, "Xoá hẳn tất cả", true, [this] { hoiLai("Xoá hẳn " + std::to_string(v.size()) + " mục?", "Không lấy lại được nữa.", "Xoá hẳn", [this] { donRac(true); vao(); bao("Đã dọn Thùng rác"); }); }, "rac"); }
};
struct ManThe : ManHinh {
  uint64_t tong = 0, dung = 0, c[3] = {}, rac = 0; int soTap = 0, soNghe = 0, soTL = 0; bool co = false; const char* ten() override { return "the"; }
  void vao() override { co = theDung(tong, dung); c[0] = c[1] = c[2] = rac = 0; soTap = soNghe = soTL = 0; for (const Bo& b : tv.truyen) for (const Tep& t : b.tap) { c[0] += t.co; ++soTap; } for (const Bo& b : tv.nghe) for (const Tep& t : b.tap) { c[1] += t.co; ++soNghe; } for (const Bo& b : tv.taiLieu) for (const Tep& t : b.tap) { c[2] += t.co; ++soTL; } for (const Rac& r : dsRac()) rac += r.co; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Thẻ nhớ"); const std::string s = co ? coVN(tong - dung) : "--"; const std::string ph = co ? "trống, trên " + coVN(tong) : "Chưa đọc được"; int cs = 110; while (cs > 60 && doRong(s, KieuNet{SS3, uint8_t(cs)}) + doRong(ph, K34) > 580) cs -= 4; chu(40, 212, s, KieuNet{SS3, uint8_t(cs)}, DEN, TRAI, 0, 116); chu(40, 254, ph, K34, DEN, PHAI, 604, 50); const O v{40, 344, 604, 64}; tron(v, 20, TRANG, 3);
    if (co && tong) { const O cu = vungCat(); datCat(v.thu(3)); int x = v.x + 3; const uint64_t khac = dung > c[0] + c[1] + c[2] ? dung - c[0] - c[1] - c[2] : 0; const uint64_t p[4] = {c[0], c[1], c[2], khac}; for (int i = 0; i < 4; ++i) { int w = int(p[i] * 598 / tong); if (p[i] && w < 6) w = 6; if (!w) continue; const O q{x, v.y + 3, w, v.h - 6}; if (i == 0) to(q, DEN); else if (i == 1) toCheo(q, 5, 12); else if (i == 2) toCham(q, 11, 3.4f); else to(q, 170); x += w; to({x, v.y, 3, v.h}, DEN); x += 3; } datCat(cu); tron(v, 20, KHONG, 3); }
    hang(420, 105, "khung", "Truyện tranh", std::to_string(tv.truyen.size()) + " bộ, " + std::to_string(soTap) + " tập", coVN(c[0]), [] { moTep(TRUYEN); }); hang(525, 105, "nghe", "Âm thanh", std::to_string(soNghe) + " tệp", coVN(c[1]), [] { moTep(NGHE); }); hang(630, 105, "chu", "Tài liệu", std::to_string(soTL) + " tệp", coVN(c[2]), [] { moTep(TAILIEU); }); hang(735, 105, "rac", "Thùng rác", "Giữ 30 ngày", coVN(rac), [] { mo(new ManRac); }); hang(840, 105, "don", "Dọn dữ liệu", "Phần thừa, danh sách cũ, làm như mới", "", moDonDep);
    nutTo({40, 957, 294, 105}, "Quét lại", false, quetLaiThe, "sachman"); nutTo({350, 957, 294, 105}, "Kiểm tra thẻ", false, [] { kiemThe(); }, "dung2");
    nutTo({40, 1076, 294, 105}, "Khoá truyện", false, [] { moKhoaTruyen(); }, "khoa", 32); nutTo({350, 1076, 294, 105}, "Tháo thẻ", true, [] { hoiLai("Tháo thẻ nhớ?", "Máy lưu hết rồi ngừng dùng thẻ. Rút thẻ xong thì bấm phím Nguồn hoặc lắp thẻ lại rồi mở máy.", "Tháo thẻ", [] { nghe::tat(); luuCaiDatNeuCan(true); mang::tatWifi(); struct ManThao : ManHinh { const char* ten() override { return "thao"; } bool thucLau() override { return true; } Day kieu() override { return SACH; } bool phim(Phim p, bool) override { if (p == Phim::NGUON) khoiDongLai(""); return true; } void ve() override { to({0, 0, RONG, CAO}, TRANG); hinh("thao", 252, 380, 180, DEN, 1.4f); chu(0, 600, "Rút thẻ được rồi", KieuNet{SS7, 56}, DEN, GIUA, RONG, 70); chuNhieu(60, 690, "Lắp thẻ lại rồi bấm phím Nguồn hoặc nút dưới để mở lại máy.", K34, 564, 46, 3, GIUA); nutTo({40, CAO - 164, 604, 124}, "Mở lại máy", true, [] { khoiDongLai(""); }); } }; mo(new ManThao); }); }, "thao");
  }
};
// ---------------------------------------------------------------- dọn dữ liệu
// Năm mức, từ nhẹ tới nặng. Mức nào cũng nói rõ mất gì trước khi làm.
struct ManDon : ManHinh {
  const char* ten() override { return "dondep"; }
  static void doc_(int n) { dangLam("Đang đọc thẻ, " + std::to_string(n) + " tệp…"); }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Dọn dữ liệu");
    chuNhieu(40, 206, "Chỉ dọn thứ máy tự ghi ra khi dùng. Sách, truyện, nhạc, thẻ nhanh, thẻ riêng tư và mã PIN không bị đụng tới.", K34, 604, 44, 3);
    int y = 356; const int c = 138; const auto h = [&](const char* a, const char* t, const char* p, Viec v) { hang(y, c, a, t, p, "", std::move(v)); y += c; };
    h("don", "Phần thừa", "Bìa, chỗ đọc của tệp đã xoá", [] {
      dangLam("Đang tìm phần thừa…"); quetThe(doc_); const Thua t = donThua(false);
      const std::string giu = t.giu ? " Giữ lại " + std::to_string(t.giu) + " cuốn có ghi chú, dấu trang." : "";
      if (!t.tep) { veLai(); bao("Không có gì thừa"); return; }
      hoiLai("Dọn " + std::to_string(t.tep) + " tệp thừa?", "Được " + coVN(t.co) + ". Sau này chép lại truyện đã xoá thì đọc từ đầu." + giu, "Dọn", [] { dangLam("Đang dọn…"); const Thua r = donThua(true); veLai(); bao("Đã dọn " + std::to_string(r.tep) + " tệp, " + coVN(r.co)); }); });
    h("lsu", "Danh sách đọc gần đây", "Chỗ đọc của từng cuốn vẫn giữ", [] { hoiLai("Xoá danh sách đọc gần đây?", "Màn chính và màn chờ hết hiện cuốn đang đọc. Mở lại cuốn nào thì vẫn ở đúng trang cũ.", "Xoá", [] { xoaGan(); veLai(); bao("Đã xoá danh sách gần đây"); }); });
    h("anh", "Bìa và mục lục", "Dựng lại khi bìa sai hoặc thiếu", [] { hoiLai("Dựng lại bìa và mục lục?", "Máy đọc lại cả thẻ, nhiều truyện thì mất vài phút. Bìa hiện dần khi mở tới.", "Dựng lại", [] { dangLam("Đang đọc lại thẻ…"); dungLaiMucLuc(doc_); veLai(); bao("Đã dựng lại mục lục"); }); });
    h("sach", "Chỗ đọc và thống kê", "Mọi cuốn trở về trang đầu", [] { hoiLai("Xoá mọi chỗ đọc?", "Mất chỗ đang đọc, dấu trang, ghi chú và số phút đã đọc của tất cả các cuốn. Không lấy lại được.", "Xoá", [] { dangLam("Đang xoá…"); nghe::tat(); xoaChoDoc(); veLai(); bao("Mọi cuốn đã về trang đầu"); }); });
    h("nguon", "Như máy mới", "Xoá hết phần máy ghi, rồi mở lại", [] {
      hoiLai("Làm máy như mới?", "Mất thêm: cài đặt, Wi-Fi đã lưu, từ đã tra, việc cần làm và ván chơi trong các công cụ. Không lấy lại được.", "Tiếp", [] {
        hoiLai("Chắc chắn xoá?", "Máy xoá rồi tự mở lại. Sách, thẻ nhanh, thẻ riêng tư, mã PIN, giọng đọc và Thùng rác vẫn còn.", "Xoá và mở lại", [] {
          dangLam("Đang xoá…"); nghe::tat(); for (const char* k : {"wifi", "gemini", "groq", "sync", "opds_ten", "opds_mk"}) datBiMat(k, ""); mang::tatWifi(); veNha(); nhuMayMoi();
          raNgoai("nhu may moi"); khoiDongLai("Xong, đang mở lại máy…");
        }); }); });
    chuNhieu(40, y + 20, "Chỉ muốn đặt lại giao diện, đèn, chữ thì vào Hệ thống, chọn Về cài đặt gốc.", K30, 604, 38, 2);
  }
};
// ---------------------------------------------------------------- Wi-Fi
struct ManWifi : ManHinh {
  std::vector<mang::Song> v; int trang = 0; const char* ten() override { return "wifi"; } static constexpr int N = 6; int tong() const { return std::max(1, (int(v.size()) + N - 1) / N); }
  bool sang(int d) override { sangTrang(trang, tong(), d); return true; }
  void quet_() { dangLam("Đang tìm mạng…"); trang = 0; if (!mang::quet(v)) bao("Không bật được Wi-Fi"); themLuu(); veLai(); }
  // Mạng đã lưu mà lần dò này không thấy (mạng ẩn, hoặc ở xa) vẫn hiện để nối hay quên được.
  void themLuu() { v.erase(std::remove_if(v.begin(), v.end(), [](const mang::Song& s) { return s.manh <= -127; }), v.end()); for (const auto& t : mang::daLuu()) if (std::none_of(v.begin(), v.end(), [&](const mang::Song& s) { return s.ten == t; })) v.push_back({t, -127, true}); }
  void noi_(const std::string& t, const std::string& mk) { dangLam("Đang nối " + t + "…"); std::string l; if (mang::noi(t, mk, l)) { cd.wifi = true; hoanCaiDat(); bao("Đã nối " + t); themLuu(); } else bao(l); veLai(); }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Wi-Fi", "sachman", [this] { quet_(); }); const auto luu = mang::daLuu(); const std::string n = mang::dangNoi() ? mang::tenNoi() : ""; if (v.empty()) trong_(420, "wifi", "Chưa thấy mạng nào", "Bấm nút tròn ở trên để tìm lại.");
    for (int k = 0; k < N && trang * N + k < int(v.size()); ++k) { const auto s = v[trang * N + k]; const bool l = std::find(luu.begin(), luu.end(), s.ten) != luu.end(); const std::string ph = s.manh <= -127 ? std::string("Mạng ẩn hoặc ở xa, đã lưu") : std::string(s.manh > -60 ? "Sóng mạnh" : s.manh > -75 ? "Sóng vừa" : "Sóng yếu") + (l ? ", đã lưu" : s.khoa ? ", có mật khẩu" : ", không mật khẩu");
      hang(212 + k * 118, 118, "wifi", s.ten, ph, "", [this, s, l, n] { if (s.ten == n) { hoiLai(s.ten, "Đang nối. Ngắt mạng này?", "Ngắt", [] { cd.wifi = false; mang::tatWifi(); hoanCaiDat(); veLai(); }); return; } if (l || !s.khoa) noi_(s.ten, ""); else goChu("Mật khẩu " + s.ten, "", [this, s](const std::string& m) { noi_(s.ten, m); }, GO_MATKHAU); }, [this, s, l] { if (l) hoiLai("Quên mạng này?", s.ten + ". Lần sau phải gõ lại mật khẩu.", "Quên", [this, s] { mang::quen(s.ten); themLuu(); veLai(); }); }, s.ten == n ? "dung2" : "toi"); }
    nutTrang(CAO - 280, trang, tong(), [this](int t) { trang = t; veLai(); }); nutTo({40, CAO - 152, 604, 112}, "Gõ tên mạng ẩn", false, [this] { goChu("Tên mạng", "", [this](const std::string& t) { if (!t.empty()) goChu("Mật khẩu " + t, "", [this, t](const std::string& m) { noi_(t, m); }, GO_MATKHAU); }, GO_DIACHI); });
  }
};
// ---------------------------------------------------------------- kho sách OPDS
struct ManKhoMang : ManHinh {
  std::vector<std::string> duong; std::vector<mang::MucKho> v; std::string td = "Kho sách"; int trang = 0; const char* ten() override { return "khomang"; } static constexpr int N = 6; int tong() const { return std::max(1, (int(v.size()) + N - 1) / N); }
  bool toi_(const std::string& u, bool them) { dangLam("Đang tải danh mục…"); std::string l, t; std::vector<mang::MucKho> m; if (!mang::docKho(u, m, t, l)) { bao(l); veLai(); return false; } v = std::move(m); if (!t.empty()) td = t; if (them) duong.push_back(u); trang = 0; veLai(); return true; }
  bool luiMot() override { if (duong.size() <= 1) return false; duong.pop_back(); toi_(duong.back(), false); return true; } bool sang(int d) override { sangTrang(trang, tong(), d); return true; }
  void tai(const mang::MucKho& m) { std::string t; for (char c : m.ten) if (!strchr("/\\:*?\"<>|", c) && uint8_t(c) >= 32) t += c; if (t.size() > 90) { t.resize(90); while (!t.empty() && (uint8_t(t.back()) & 0xC0) == 0x80) t.pop_back(); if (!t.empty() && uint8_t(t.back()) >= 0xC0) t.pop_back(); } const Loai l = loaiTep("a." + m.tep); const std::string d = std::string(l == L_CBZ ? TRUYEN : TAILIEU) + "/" + t + "." + m.tep; if (Storage.exists(d.c_str())) { hoiLai("Đã có trên thẻ", t, "Mở đọc", [d] { moTepBatKy(d); }); return; } std::string loi; dangLam("Đang tải " + t + "…"); if (mang::taiVe(m.link, d, [](int p) { static int cu = -1; if (p / 10 != cu) { cu = p / 10; dangLam("Đang tải, " + std::to_string(p) + "%"); } return true; }, loi, biMat("opds_ten"), biMat("opds_mk"))) { quetThe(); veLai(); hoiLai("Đã tải xong", t, "Mở đọc", [d] { moTepBatKy(d); }, "Để sau"); } else { bao(loi); veLai(); } }
  void ve() override { to({0, 0, RONG, CAO}, TRANG); tt(); dauNho(td, nullptr, nullptr, [] { luiMotBuoc(); }); if (v.empty()) trong_(420, "sach", "Mục này trống", ""); for (int k = 0; k < N && trang * N + k < int(v.size()); ++k) { const auto m = v[trang * N + k]; hang(212 + k * 126, 126, m.thuMuc ? "thumuc" : "sach", m.ten, m.phu, m.thuMuc ? "" : chuThuong(m.tep), [this, m] { if (m.thuMuc) toi_(m.link, true); else hoiLai(m.ten, m.phu.empty() ? "Tải về thẻ?" : m.phu, "Tải về", [this, m] { tai(m); }); }, nullptr, m.thuMuc ? "toi" : "tai"); } nutTrang(CAO - 145, trang, tong(), [this](int t) { trang = t; veLai(); }); }
};
void nhapKho() { goChu("Địa chỉ kho OPDS", cd.opds, [](const std::string& s) { cd.opds = s; hoanCaiDat(); if (s.empty()) { veLai(); return; } goChu("Tên đăng nhập (bỏ trống nếu không có)", biMat("opds_ten"), [](const std::string& t) { datBiMat("opds_ten", t); if (t.empty()) { datBiMat("opds_mk", ""); bao("Đã lưu kho sách"); return; } goChu("Mật khẩu kho sách", "", [](const std::string& m) { datBiMat("opds_mk", m); bao("Đã lưu kho sách"); }, GO_MATKHAU); }, GO_DIACHI); }, GO_DIACHI); }
// ---------------------------------------------------------------- ổ USB
struct ManUsb : ManHinh {
  UsbDriveState st = UsbDriveState::WaitingForHost; bool hong = false, ep = false; unsigned long luc = 0, treo = 0; const char* ten() override { return "ousb"; } bool thucLau() override { return true; } Day kieu() override { return SACH; }
  bool phim(Phim p, bool) override { if ((p == Phim::HOME || p == Phim::NGUON) && (hong || st == UsbDriveState::WaitingForHost)) xong_(); return true; }
  void xong_() { Storage.endUsbDrive(); raNgoai("roi o usb"); delay(200); ESP.restart(); }
  void nhip() override {
    if (luc && !hong) Storage.usbDriveService();
    if (!luc) { luc = millis(); if (!Storage.beginUsbDrive()) { hong = true; raNgoai("khong mo duoc o usb"); veLai(SACH); } return; } if (hong) { if (millis() - luc > 30000) xong_(); return; } const auto m = Storage.usbDriveState(); if (m != st) { st = m; treo = 0; veLai(SACH); }
    if (st == UsbDriveState::Connected && Storage.usbDriveHostSuspended()) { if (!treo) treo = millis(); else if (millis() - treo > 2000) xong_(); } else if (st == UsbDriveState::IoError) { if (!ep) { ep = true; treo = millis(); Storage.disconnectUsbDriveHost(); } else if (millis() - treo > 1000) xong_(); } else treo = 0; if (st == UsbDriveState::WaitingForHost && millis() - luc > 300000) xong_(); if (st == UsbDriveState::Ejected || st == UsbDriveState::Disconnected || st == UsbDriveState::Unsupported) xong_();
  }
  void ve() override { to({0, 0, RONG, CAO}, TRANG); hinh("ban", 252, 360, 180, DEN, 1.4f); chu(0, 580, hong ? "Không mở được ổ USB" : st == UsbDriveState::Connected ? "Máy tính đang mở thẻ" : "Đang chờ máy tính", KieuNet{SS7, 52}, DEN, GIUA, RONG, 66); chuNhieu(60, 666, hong ? "Máy sẽ khởi động lại. Thử cáp khác, hoặc dùng Nhận tệp qua Wi-Fi." : st == UsbDriveState::Connected ? "Chép xong nhớ bấm Eject (Đẩy ra) trên máy tính rồi mới rút cáp. Máy tự mở lại." : "Cắm cáp vào máy tính. Thẻ sẽ hiện thành một ổ đĩa.", K34, 564, 46, 4, GIUA); if (hong || st != UsbDriveState::Connected) nutTo({40, CAO - 164, 604, 124}, "Thôi, mở lại máy", true, [this] { xong_(); }); }
};
void moUsb() { if (coKhoa() && !dangMoKhoa()) { quaKhoa([] { moUsb(); }); return; } hoiLai("Mở thẻ như ổ USB", "Trong lúc này máy không đọc truyện được. Xong việc máy tự khởi động lại.", "Mở ổ USB", [] { dangLam("Đang lưu…"); nghe::tat(); luuCaiDatNeuCan(true); mang::tatWifi(); while (soMan() > 1) lui(); phongNgoai(nullptr, 0); thay(new ManUsb); }); }
// ---------------------------------------------------------------- kết nối
void moAi() {
  std::vector<MucChon> v(2); v[0].ten = "Gemini"; v[0].phu = biMat("gemini").empty() ? "Chưa có khoá" : "Đã có khoá"; v[1].ten = "Groq"; v[1].phu = biMat("groq").empty() ? "Chưa có khoá, cần cho hỏi bằng giọng" : "Đã có khoá";
  chonMot("Trợ lý AI", v, cd.ai, [](int i) { cd.ai = i; hoanCaiDat(); const char* k = i ? "groq" : "gemini"; goChu(std::string("Khoá API ") + (i ? "Groq" : "Gemini"), biMat(k), [k](const std::string& s) { datBiMat(k, s); bao(s.empty() ? "Đã xoá khoá" : "Đã lưu khoá, nằm trong máy, không ra thẻ"); }, GO_MATKHAU); });
}
void moDongBo() {
  if (cd.sync) {
    std::vector<MucChon> v(2); v[0].ten = "Đồng bộ ngay"; v[0].phu = "Gửi chỗ đọc năm cuốn gần nhất"; v[0].hinh = "sachman"; v[1].ten = "Tắt đồng bộ"; v[1].phu = "Tài khoản " + cd.syncTen; v[1].hinh = "nguon";
    chonMot("Đồng bộ chỗ đọc", v, -1, [](int i) {
      if (i) { cd.sync = false; hoanCaiDat(); bao("Đã tắt đồng bộ"); return; }
      dangLam("Đang gửi chỗ đọc…"); std::string l; int ok = 0, k = 0; for (const Gan& g : gan) { ChoDoc c; if (k == 5 || !mang::dongBoDuoc(g.loai) || !docCho(g.ma, c)) continue; ++k; if (mang::guiCho(g.duong, g.loai, c, l)) ++ok; else break; }
      bao(ok == k ? k ? "Đã gửi " + std::to_string(ok) + " cuốn" : "Chưa đọc cuốn nào" : l);
    });
    return;
  }
  goChu("Máy chủ KOSync", cd.syncMay, [](const std::string& m) { if (m.empty()) return; cd.syncMay = m; while (!cd.syncMay.empty() && cd.syncMay.back() == '/') cd.syncMay.pop_back(); goChu("Tên tài khoản", cd.syncTen, [](const std::string& t) { if (t.empty()) return; goChu("Mật khẩu", "", [t](const std::string& p) { dangLam("Đang đăng nhập…"); std::string l; if (mang::syncDangNhap(t, p, l)) { cd.sync = true; cd.syncTen = t; hoanCaiDat(); bao("Đã bật đồng bộ chỗ đọc"); } else bao(l); veLai(); }, GO_MATKHAU); }, GO_DIACHI); }, GO_DIACHI);
}
struct ManKetNoi : ManHinh {
  const char* ten() override { return "ketnoi"; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Kết nối"); const int c = 124; int y = 212; hang(y, c, "wifi", "Wi-Fi", "Tự nối mạng đã lưu, tắt khi máy nghỉ", mang::dangNoi() ? mang::tenNoi() : cd.wifi ? "Đang tìm" : "Tắt", [] { auto* m = new ManWifi; mo(m); m->quet_(); }); y += c; hang(y, c, "tai", "Nhận tệp", "Từ điện thoại, máy tính", "", [] { moNhanTep(); }); y += c;
    if (CO_AI) { const std::string k = biMat(cd.ai ? "groq" : "gemini"); hang(y, c, "hoi", "Trợ lý AI", "Gemini hoặc Groq", k.empty() ? "Chưa có khoá" : cd.ai ? "Groq" : "Gemini", [] { moAi(); }); y += c; } hang(y, c, "sachman", "Đồng bộ chỗ đọc", "KOSync", cd.sync ? cd.syncTen : "Tắt", [] { moDongBo(); }); y += c;
    hang(y, c, "sach", "Kho sách trên mạng", "OPDS, giữ để sửa địa chỉ", cd.opds.empty() ? "Chưa có" : "", [] { if (cd.opds.empty()) nhapKho(); else { auto* m = new ManKhoMang; mo(m); if (!m->toi_(cd.opds, true)) lui(); } }, [] { nhapKho(); }); y += c; hang(y, c, "ban", "Ổ USB", "Cắm cáp vào máy tính", "", [] { moUsb(); });
  }
};
// ---------------------------------------------------------------- pin
struct ManPin : ManHinh {
  const char* ten() override { return "pin"; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Pin và ngủ"); const int p = pinPt(); chu(40, 212, p < 0 ? "--" : std::to_string(p) + "%", KieuNet{SS3, 170}, DEN, TRAI, 0, 180); chu(40, 270, pinSac() ? "Đang cắm cáp" : "Đọc thêm", K34, DEN, PHAI, 604, 44); if (p >= 0 && !pinSac()) chu(40, 314, "khoảng " + std::to_string(std::max(1, p * 32 / 100)) + " giờ", K34B, DEN, PHAI, 604, 44);
    chu(40, 410, "Không chạm vào thì", K34B, DEN, TRAI, 0, 50); KBuoc a; a.ten = "Ngủ sau"; a.so = std::to_string(cd.ngu); a.sau = "phút"; a.hetTru = cd.ngu <= 1; a.hetCong = cd.ngu >= 30; buoc({40, 470, 604, 118}, a, [](int d) { cd.ngu = std::max(1, std::min(30, cd.ngu + d)); hoanCaiDat(); veLai(); }); KBuoc b; b.ten = "Tắt sau"; b.so = std::to_string(cd.tatMay); b.sau = "giờ"; b.hetTru = cd.tatMay <= 1; b.hetCong = cd.tatMay >= 24; buoc({40, 604, 604, 118}, b, [](int d) { cd.tatMay = std::max(1, std::min(24, cd.tatMay + d)); hoanCaiDat(); veLai(); });
    chuNhieu(40, 740, "Ngủ: bấm phím là đọc tiếp ngay. Tắt hẳn: giữ pin nhiều ngày, mở lại chậm hơn. Màn chờ vẫn hiện cả hai lúc.", K30, 604, 38, 4); chu(40, 880, "Đèn theo giờ", K34B, DEN, TRAI, 0, 50); bat({40, 940, 190, 112}, "Tối: ấm", cd.denToi, [] { cd.denToi = !cd.denToi; hoanCaiDat(); veLai(); }); bat({247, 940, 190, 112}, "Khuya: mờ", cd.denKhuya, [] { cd.denKhuya = !cd.denKhuya; hoanCaiDat(); veLai(); }); bat({454, 940, 190, 112}, "Sáng: tắt", cd.denSang, [] { cd.denSang = !cd.denSang; hoanCaiDat(); veLai(); }); chuNhieu(40, 1068, "Tối từ 19 giờ, khuya từ 23 giờ, sáng từ 7 giờ. Bạn vẫn chỉnh tay được lúc nào cũng xong.", K30, 604, 38, 3);
  }
};
// ---------------------------------------------------------------- hệ thống
#ifndef SIMULATOR
const char* loiFw(firmware_flash::Result r) { using R = firmware_flash::Result; switch (r) { case R::TOO_LARGE: return "Tệp to hơn chỗ dành cho firmware."; case R::BAD_CHIP: case R::WRONG_BOARD: return "Tệp này dành cho loại máy khác."; case R::OPEN_FAIL: case R::READ_FAIL: return "Không đọc được tệp."; case R::ERASE_FAIL: case R::WRITE_FAIL: case R::OTADATA_FAIL: return "Ghi vào máy bị lỗi, bản đang dùng vẫn còn nguyên."; case R::OOM: return "Không đủ bộ nhớ."; default: return "Tệp hỏng hoặc không phải firmware."; } }
#endif
void capNhat() {
  std::vector<MucChon> v; auto d = std::make_shared<std::vector<std::string>>(); for (const std::string& t : {std::string("/"), std::string("/firmware"), std::string("/.may/firmware")}) { std::vector<MucTM> m; lietKe(t, m); for (const auto& x : m) if (!x.thuMuc && x.ten.size() > 4 && x.ten[0] != '.' && chuThuong(x.ten.substr(x.ten.size() - 4)) == ".bin") { MucChon c; c.ten = x.ten; c.phu = coVN(x.co); c.hinh = "tai"; v.push_back(c); d->push_back((t == "/" ? "" : t) + "/" + x.ten); } }
  chonMot("Cập nhật từ thẻ", v, -1, [d](int i) {
    const std::string t = (*d)[i]; dangLam("Đang kiểm tệp…");
#ifdef SIMULATOR
    hoiLai("Không cài được", "Simulator không có bộ nhớ firmware.", "Đã rõ", nullptr, "Đóng"); raNgoai("kiem firmware " + t);
#else
    const auto r = firmware_flash::validateImageFile(t.c_str(), 0); if (r != firmware_flash::Result::OK) { hoiLai("Không dùng được tệp này", loiFw(r), "Đã rõ", nullptr, "Đóng"); return; } if (pinPt() >= 0 && pinPt() < 20 && !pinSac()) { hoiLai("Pin yếu", "Sạc trên 20% rồi hãy cập nhật.", "Đã rõ", nullptr, "Đóng"); return; }
    hoiLai("Cài " + tenCuoi(t) + "?", "Mất khoảng một phút, đừng tắt máy. Bản đang dùng được giữ lại, bản mới lỗi thì máy tự quay về.", "Cài", [t] { nghe::tat(); luuCaiDatNeuCan(true); mang::tatWifi(); const auto r = firmware_flash::flashFromSdPath(t.c_str(), [](size_t a, size_t b, void*) { static int cu = -1; const int p = b ? int(uint64_t(a) * 100 / b) : 0; if (p / 10 != cu) { cu = p / 10; dangLam("Đang cài, " + std::to_string(p) + "%"); } }, nullptr); if (r == firmware_flash::Result::OK) khoiDongLai("Đã cài, đang mở bản mới…"); else { nhatKy(std::string("Cập nhật lỗi: ") + firmware_flash::resultName(r)); hoiLai("Chưa cài được", loiFw(r), "Đã rõ", nullptr, "Đóng"); } });
#endif
  }, "Chép tệp .bin vào thư mục gốc của thẻ");
}
std::string banTruoc() {
#ifdef SIMULATOR
  return "";
#else
  return fwguard::previousVersion();
#endif
}
// Làm sạch màn, rung và nháy nút.
struct ManManHinh : ManHinh {
  const char* ten() override { return "manhinh"; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Màn hình");
    int y = 204; const auto muc = [&](const char* a, const char* phu, const std::vector<std::string>& ds, int x, std::function<void(int)> v) {
      chu(40, y, a, K34B, DEN, TRAI, 0, 46); if (*phu) chu(40, y, phu, K30, DEN, PHAI, 604, 46); chon({40, y + 52, 604, 105}, ds, x, std::move(v)); y += 176; };
    muc("Tốc độ đổi màn", cd.tocDo ? "Hiện sớm, làm mịn sau" : "Nét ngay từ đầu", {"Nét", "Nhanh"}, cd.tocDo, [](int i) { cd.tocDo = i; hoanCaiDat(); veLai(SACH); });
    static const int M[4] = {4, 6, 12, 0}; int x = 3; for (int i = 0; i < 3; ++i) if (cd.sachMoi == M[i]) x = i;
    muc("Xoá bóng khi lật", "Chớp một lượt sau", {"4 lần", "6 lần", "12 lần", "Tắt"}, x, [](int i) { cd.sachMoi = M[i]; hoanCaiDat(); veLai(); });
    static const int S[4] = {10, 20, 60, 0}; x = 3; for (int i = 0; i < 3; ++i) if (cd.tuSach == S[i]) x = i;
    muc("Xoá bóng khi ngơi tay", "Trừ lúc đang đọc", {"10 giây", "20 giây", "1 phút", "Tắt"}, x, [](int i) { cd.tuSach = S[i]; hoanCaiDat(); veLai(); });
    muc("Rung khi bấm", "", {"Tắt", "Nhẹ", "Vừa", "Mạnh"}, cd.rung, [](int i) { cd.rung = i; hoanCaiDat(); rung(); veLai(); });
    muc("Nút đổi màu khi bấm", "Không: hình ra sớm", {"Có", "Không"}, cd.nhay ? 0 : 1, [](int i) { cd.nhay = i == 0; hoanCaiDat(); veLai(); });
    int c, d, q; doPhanHoi(c, d, q);
    chu(40, y - 18, "Lần bấm vừa rồi: hình bắt đầu ra sau " + std::to_string(c) + " ms", K30, DEN, TRAI, 0, 36);
    nutTo({40, y + 20, 604, 105}, "Quét sạch ngay", false, [] { boCat(); for (int i = 0; i < 4; ++i) { to({0, 0, RONG, CAO}, i & 1 ? TRANG : DEN); dayRa(SACH); choMan(); } bao("Đã quét sạch màn"); }, "sachman");
  }
};
struct ManGioiThieu : ManHinh {
  const char* ten() override { return "gioithieu"; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Giới thiệu");
    chu(40, 230, "EDT-OS", KieuNet{SS7, 120}, DEN, TRAI, 0, 130);
    chu(40, 366, "Bản " CROSSPOINT_VERSION, KieuNet{SS5, 44}, DEN, TRAI, 0, 56);
    chuNhieu(40, 436, "Hệ điều hành tiếng Việt cho máy đọc sách Metalio E-Ink 4 Plus: đọc truyện, tài liệu, nghe và công cụ hằng ngày, không cần mạng.", K34, 604, 46, 4);
    gach(40, 640, 604, 2);
    const auto d = [](int y, const char* a, const char* b) { chu(40, y, a, K30, DEN, TRAI, 0, 44); chu(40, y + 42, b, KieuNet{SS7, 40}, DEN, TRAI, 0, 52); };
    d(660, "Phát triển", "Nguyễn Duy Tùng"); d(772, "Trang chủ", "duytung.vn");
    gach(40, 886, 604, 2);
    chuNhieu(40, 904, "Dựa trên CrossPoint Reader và FreeInk SDK (giấy phép MIT).", K30, 604, 40, 3);
    nutTo({40, CAO - 152, 604, 112}, "Phần mềm và giấy phép", false, [] { docChu("Giấy phép", "CrossPoint Reader: MIT\nFreeInk SDK: MIT\nEPDiy: LGPL 3.0\nESP-IDF, Arduino-ESP32: Apache 2.0, LGPL 2.1\nvTTS 0.13.0 và ba giọng đọc: Apache 2.0\nLua 5.4: MIT\nquirc: ISC\nlibwebp: BSD 3 điều\nminimp3: CC0\nPhông Literata, Bitter, Source Serif, Be Vietnam, Source Sans: SIL OFL 1.1\n\nBản quyền từng phần thuộc về tác giả của phần đó."); }, "trang");
  }
};
struct ManHeThong : ManHinh {
  std::string cu = banTruoc(); const char* ten() override { return "hethong"; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Hệ thống"); const int c = 108; int y = 206; const auto h = [&](const char* a, const char* t, const std::string& p, const std::string& g, Viec v) { hang(y, c, a, t, p, g, std::move(v)); y += c; };
    h("tai", "Cập nhật", "Tệp .bin trên thẻ", catVua(CROSSPOINT_VERSION, K34, 230), [] { capNhat(); });
    h("lsu", "Quay lại bản trước", cu.empty() ? "Chưa có bản nào khác trong máy" : "Bản " + cu, "", [this] { if (cu.empty()) { bao("Chưa có bản trước để quay lại"); return; } hoiLai("Quay lại bản " + cu + "?", "Máy khởi động lại. Truyện và cài đặt không mất.", "Quay lại", [] {
#ifndef SIMULATOR
      if (fwguard::switchToPrevious()) khoiDongLai("Đang mở bản trước…"); else bao("Bản trước không mở được");
#endif
    }); });
    const Ngay n = homNay(); h("hen", "Ngày giờ", n.co ? std::string(thuTen(n.thu)) + " " + std::to_string(n.d) + "/" + std::to_string(n.m) + "/" + std::to_string(n.y) : "Chưa đặt", gioChu(), [] { moNgayGio(); });
    h("chep", "Sao lưu cài đặt", "Tự chép ra thẻ mỗi ngày", "", [] { std::vector<MucChon> v(2); v[0].ten = "Sao lưu ngay"; v[0].hinh = "chep"; v[1].ten = "Lấy lại bản đã sao lưu"; v[1].hinh = "lsu"; chonMot("Sao lưu cài đặt", v, -1, [](int i) { if (i == 0) { luuCaiDat(); Storage.remove("/.may/caidat_saoluu.json"); bao(chepTep("/.may/caidat.json", "/.may/caidat_saoluu.json") ? "Đã sao lưu" : "Không ghi được"); } else if (!Storage.exists("/.may/caidat_saoluu.json")) bao("Chưa có bản sao lưu"); else if ([] { std::string t; return docTep("/.may/caidat_saoluu.json", t) && !t.empty() && ghiTep("/.may/caidat.json", t); }() && docCaiDat()) { napPhongThe(); napHinhNen(); apDen(); nghe::datLoa(cd.loa); bao("Đã lấy lại cài đặt"); } else bao("Bản sao lưu bị hỏng"); }); });
    h("sachman", "Màn hình", "Bóng mờ, rung, nút đổi màu", "", [] { moManHinh(); });
    h("mucluc", "Nhật ký lỗi", "Nằm trong .may/nhatky trên thẻ", "", [] { std::string s; docTep("/.may/nhatky/may.txt", s, 200000); if (s.size() > 6000) { s.erase(0, s.size() - 6000); const size_t p = s.find('\n'); if (p != std::string::npos) s.erase(0, p + 1); } docChu("Nhật ký lỗi", s.empty() ? "Chưa ghi nhận lỗi nào." : s); });
    h("rac", "Về cài đặt gốc", "Giữ truyện, chỗ đọc, thẻ riêng tư", "", [] { hoiLai("Về cài đặt gốc?", "Đặt lại giao diện, chữ, đèn; quên Wi-Fi. Truyện, chỗ đọc, mã PIN giữ nguyên.", "Đặt lại", [] { cd = CaiDat(); for (const char* k : {"wifi", "gemini", "groq", "sync", "opds_ten", "opds_mk"}) datBiMat(k, ""); mang::tatWifi(); luuCaiDat(); napHinhNen(); apDen(); nghe::datLoa(cd.loa); veNha(); bao("Đã về cài đặt gốc"); }); });
    h("don", "Dọn dữ liệu", "Phần thừa, danh sách cũ, làm như mới", "", moDonDep);
    h("hethong", "Giới thiệu", "Nguyễn Duy Tùng", "EDT-OS", [] { mo(new ManGioiThieu); });
  }
};
struct ManCaiDat : ManHinh {
  void menu(MenuMan& m) override {
    m.ten = "Cài đặt"; m.them("sachman", "Màn hình", moManHinh); m.them("don", "Dọn dữ liệu", moDonDep); m.them("thecc", "Mã màn chờ", moThongTinCho);
    m.them("lsu", "Mở lại máy", [] { hoiLai("Mở lại máy?", "Lưu hết rồi khởi động lại, mất khoảng 5 giây.", "Mở lại", [] { khoiDongLai("Đang mở lại máy…"); }); }); m.them("nguon", "Tắt máy", [] { ngatMay(false); });
  }
  std::string the; const char* ten() override { return "caidat"; } void vao() override { the = "Còn " + theTrong(); }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dau("Cài đặt"); int y = 200; const int p = pinPt(); const auto h = [&](const char* a, const char* t, const std::string& g, Viec v) { hang(y, 106, a, t, "", g, std::move(v)); y += 106; };
    h("anh", "Màn chính", cd.giay ? "Giấy trắng" : "Kính mờ", [] { dangLam("Đang mở…"); mo(new ManNen); }); h("khoa", "Màn chờ", KCHO[cd.kieuCho], [] { dangLam("Đang mở…"); mo(new ManKieuCho); }); h("phong", "Chữ", tenPhong() + " " + std::to_string(cd.co), [] { moCaiDatChu(); }); h("tay", "Phím và tay cầm", cd.trai ? "Tay trái" : "Tay phải", [] { mo(new ManPhim); }); h("the", "Thẻ nhớ", the, [] { mo(new ManThe); }); h("wifi", "Kết nối", mang::dangNoi() ? mang::tenNoi() : "", [] { moCaiDatMang(); }); h("pin", "Pin và ngủ", p < 0 ? "" : std::to_string(p) + "%", [] { mo(new ManPin); }); h("hethong", "Hệ thống", "", [] { mo(new ManHeThong); }); duoi(3);
  }
};
}  // namespace
void moCaiDat() { mo(new ManCaiDat); }
void moCaiDatChu() { mo(new ManCaiChu); }
void moCaiDatPin() { mo(new ManPin); }
void moDonDep() { mo(new ManDon); }
void moRac() { mo(new ManRac); }
void moManHinh() { mo(new ManManHinh); }
void moThongTinCho() { mo(new ManThongTinCho); }
void moCaiDatMang() { mo(new ManKetNoi); }
void moNgayGio() { std::vector<MucChon> v(2); v[0].ten = "Lấy giờ từ mạng"; v[0].hinh = "wifi"; v[1].ten = "Gõ tay"; v[1].phu = "Dạng 24/12/2026 7:30"; v[1].hinh = "sua"; chonMot("Ngày giờ", v, -1, [](int i) { if (i == 0) { dangLam("Đang lấy giờ…"); std::string l; if (!mang::noiSan(&l)) bao(l); else bao(mang::layGio() ? "Đã đặt giờ, " + gioChu() : "Chưa lấy được giờ"); return; } goChu("Ngày giờ (24/12/2026 7:30)", "", [](const std::string& s) { int d, m, y, g, p; if (sscanf(s.c_str(), "%d/%d/%d %d:%d", &d, &m, &y, &g, &p) != 5 || y < 2025 || y > 2099 || m < 1 || m > 12 || d < 1 || d > 31 || g < 0 || g > 23 || p < 0 || p > 59) { bao("Gõ theo dạng 24/12/2026 7:30"); return; } const time_t t = time_t(soNgay(d, m, y) - 2440588) * 86400 + g * 3600 + p * 60 - 7 * 3600; bao(halClock.setUtc(t) ? "Đã đặt giờ" : "Đồng hồ không nhận giờ mới"); }, GO_DIACHI); }); }
}  // namespace kg
