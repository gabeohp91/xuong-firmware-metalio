// Phím Menu. Ở màn chính: sáu việc hay dùng do người dùng xếp. Ở mọi màn khác: việc của riêng màn đó. Chọn bằng tay hoặc bằng chính các phím.
#include <algorithm>
#include <cstring>

#include "kg_app.h"
#include "kg_congcu.h"
#include "kg_nghe.h"

namespace kg {
void moGanDay(const Gan& g);
namespace {
void docTiep() { for (const Gan& g : gan) if (g.loai < L_MP3) { const Gan x = g; moGanDay(x); return; } bao("Chưa đọc cuốn nào"); }
void ngheDung() { if (nghe::co()) { nghe::dungTiep(); veLaiKieuMan(); } else moNgheMan(); }
const struct Muc { const char *ma, *hinh, *ten; void (*lam)(); } MUC[] = {
    {"doctiep", "sach", "Đọc tiếp", docTiep}, {"nghe", "nghe", "Nghe, dừng", ngheDung}, {"thecc", "thecc", "Thẻ nhanh", [] { moThenhanh(); }}, {"tinh", "tinh", "Máy tính", moMayTinh},
    {"lich", "lich", "Lịch", moLich}, {"den", "den", "Đèn", batTatDen}, {"sachman", "sachman", "Làm sạch", [] { veLai(SACH); }}, {"tusach", "tim", "Tủ sách", [] { moDoc(); }},
    {"trochoi", "trochoi", "Trò chơi", moTroChoi}, {"tep", "thumuc", "Tệp", [] { moTep("/"); }}, {"thongke", "cot", "Thống kê", moThongKe},
    {"nhantep", "tai", "Nhận tệp", moNhanTep}, {"troi", "maynang", "Thời tiết", moThoiTiet}, {"nhanh", "caidat", "Chỉnh nhanh", moNhanh}};
const Muc* timMuc(const std::string& ma) { for (const Muc& m : MUC) if (ma == m.ma) return &m; return nullptr; }
std::vector<std::string> cacO() { std::vector<std::string> r; size_t i = 0; while (r.size() < 6 && i <= cd.menuO.size()) { size_t e = cd.menuO.find(',', i); if (e == std::string::npos) e = cd.menuO.size(); r.push_back(cd.menuO.substr(i, e - i)); i = e + 1; } r.resize(6); for (auto& s : r) if (!s.empty() && s.compare(0, 4, "lua:") && !timMuc(s)) s.clear(); return r; }
// Công cụ cài thêm cũng đặt được vào ô: mã là "lua:" cùng tên tệp.
bool laThem(const std::string& ma, CongCu& c) { if (ma.compare(0, 4, "lua:")) return false; for (const auto& x : dsCongCu()) if (tenDep(x.tep) == ma.substr(4)) { c = x; return true; } return false; }

// Tấm trồi chọn được bằng phím: Trước, Sau đi qua từng việc, Menu thì chạy.
struct TamChon : ManHinh {
  int x = -1; Khoi nen;
  virtual int so() const = 0; virtual void chay(int i) = 0;
  bool trenNen() override { return !nen; }  // lần đầu vẽ màn bên dưới, các lần sau dùng lại ảnh đã chụp cho nhanh
  bool phim(Phim p, bool giu) override {
    if (p == Phim::MENU) { if (x >= 0 && !giu) chay(x); else lui(); return true; }
    if (p == Phim::TRUOC || p == Phim::SAU) { const int n = so(); x = x < 0 ? (p == Phim::SAU ? 0 : n - 1) : (x + (p == Phim::SAU ? 1 : n - 1)) % n; veLai(); return true; }
    return false;
  }
  bool vuot(int k) override { if (k == 3) lui(); return true; }
  void veNenDuoi() { const size_t n = size_t(RONG) * CAO; if (nen) memcpy(khung(), nen.p, n); else if (nen.cap(n)) memcpy(nen.p, khung(), n); nut({0, 0, RONG, CAO}, [] { lui(); }); }
  void veO(const O& v, int y, int i, const char* h, const std::string& t) {
    const int cx = v.x + v.w * (2 * (i % 3) + 1) / 6, yy = y + (i / 3) * 184;
    if (i == x) tron({cx - 94, yy - 10, 188, 176}, 30, TRANG, 6);
    ap(cx, yy, 105, h, catVua(t, K30N, 186), [this, i] { chay(i); }, false, 58, 160);
  }
};
// Menu ngữ cảnh. Hàng cuối luôn là Lùi và Màn chính, nên màn nào cũng có đường ra dù không thấy nút.
struct ManMenuMan : TamChon {
  MenuMan m; int hang_ = 1;
  const char* ten() override { return "menuman"; } int so() const override { return int(m.muc.size()) + 2; }
  explicit ManMenuMan(MenuMan&& a) : m(std::move(a)) {
    if (m.muc.size() > 9) m.muc.resize(9);
    std::vector<MucMenu> chung; if (nghe::co()) chung.push_back({nghe::dangPhat() ? "dung" : "phat", nghe::dangPhat() ? "Dừng nghe" : "Nghe tiếp", [] { nghe::dungTiep(); veLaiKieuMan(); }});
    chung.push_back({"den", "Đèn", batTatDen}); chung.push_back({"sachman", "Làm sạch", [] { veLai(SACH); }}); chung.push_back({"caidat", "Chỉnh nhanh", moNhanh});
    for (size_t k = 0; k < chung.size() && (m.muc.empty() || m.muc.size() % 3); ++k) m.muc.push_back(chung[k]);  // hàng thiếu ô thì lấp bằng việc chung
    hang_ = (int(m.muc.size()) + 2) / 3; if (m.ten.empty()) m.ten = "Menu";
  }
  void chay(int i) override { const int n = int(m.muc.size()); if (i == n + 1) { veNha(); return; } const Viec v = i < n ? m.muc[i].lam : [] { luiMotBuoc(); }; lui(); if (v) v(); }
  void ve() override {
    veNenDuoi(); const int dau_ = m.phu.empty() ? 80 : 122; const O v = lop(56 + dau_ + hang_ * 184 + 105);
    chu(v.x, v.y, catVua(m.ten, KieuNet{SS7, 40}, v.w), KieuNet{SS7, 40}, DEN, TRAI, 0, 56); if (!m.phu.empty()) chu(v.x, v.y + 56, catVua(m.phu, K30, v.w), K30, DEN, TRAI, 0, 40);
    for (size_t i = 0; i < m.muc.size(); ++i) veO(v, v.y + dau_, int(i), m.muc[i].hinh, m.muc[i].ten);
    const int n = int(m.muc.size()), w = (v.w - 16) / 2, y = v.d() - 105;
    for (int k = 0; k < 2; ++k) { const O o{v.x + k * (w + 16), y, w, 105}; nutTo(o, k ? "Màn chính" : "Lùi", x == n + k, [this, n, k] { chay(n + k); }, k ? "nha" : "lui"); }
  }
};
struct ManMenuPhim : TamChon {
  std::vector<std::string> o; struct { std::string hinh, ten; } h[6];
  const char* ten() override { return "menuphim"; } int so() const override { return 6; }
  void vao() override { o = cacO(); for (int i = 0; i < 6; ++i) { CongCu c; if (const Muc* m = timMuc(o[i])) h[i] = {m->hinh, m->ten}; else if (laThem(o[i], c)) h[i] = {c.hinh, c.ten}; else { o[i].clear(); h[i] = {"cong", "Trống"}; } } }
  void chay(int i) override { const std::string ma = o[i]; lui(); if (ma.empty()) moSuaMenu(); else chayMuc(ma); }
  void ve() override {
    veNenDuoi();
    const bool ng = nghe::co(); const O v = lop(ng ? 684 : 540);
    chu(v.x, v.y, "Menu", KieuNet{SS7, 40}, DEN, TRAI, 0, 60); { const O s{v.p() - 150, v.y - 24, 170, 108}; const int w = doRong("Sửa", K34B); hinh("sua", v.p() - w - 52, v.y + 10, 40); chu(s.x, v.y, "Sửa", K34B, DEN, PHAI, 150, 60); nut(s, [] { lui(); moSuaMenu(); }); }
    int y = v.y + 84;
    if (ng) {
      tron({v.x, y, v.w, 124}, 28, TRANG, 3); tron({v.x, y, 124, 124}, 28, DEN); hinh(nghe::dangPhat() ? "dung" : "phat", v.x + 32, y + 32, 60, TRANG);
      chu(v.x + 148, y + 16, catVua(nghe::ten(), K34B, v.w - 300), K34B, DEN, TRAI, 0, 46); chu(v.x + 148, y + 64, nghe::dangPhat() ? "Đang nghe" : "Đang dừng", K30, DEN, TRAI, 0, 40); hinh("sau", v.p() - 90, y + 36, 52);
      nut({v.x, y, v.w - 130, 124}, [this] { nghe::dungTiep(); veLai(); }); nut({v.p() - 130, y, 130, 124}, [this] { nghe::chuyen(1); veLai(); }); y += 144;
    }
    for (int i = 0; i < 6; ++i) veO(v, y, i, h[i].hinh.c_str(), h[i].ten);
    chu(v.x, v.d() - 44, x < 0 ? "Phím Trước, Sau để chọn ô" : "Bấm phím Menu để mở", K30, DEN, GIUA, v.w, 44);
  }
};
struct ManSuaMenu : ManHinh {
  const char* ten() override { return "suamenu"; }
  static void hoiO(const std::string& td, const std::string& cu, std::function<void(const std::string&)> xong) {
    std::vector<MucChon> v; auto d = std::make_shared<std::vector<std::string>>(); int x = -1;
    for (const Muc& m : MUC) { MucChon c; c.ten = m.ten; c.hinh = m.hinh; if (cu == m.ma) x = int(v.size()); v.push_back(c); d->push_back(m.ma); }
    static std::vector<CongCu> cc; cc = dsCongCu();  // giữ tên hình sống tới khi danh sách đóng
    for (const auto& k : cc) { const std::string ma = "lua:" + tenDep(k.tep); MucChon c; c.ten = k.ten; c.hinh = k.hinh.c_str(); if (cu == ma) x = int(v.size()); v.push_back(c); d->push_back(ma); }
    chonMot(td, v, x, [d, xong](int i) { xong((*d)[i]); });
  }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Phím Menu"); chu(40, 206, "Ở màn chính, phím Menu mở sáu ô này", K30, DEN, TRAI, 0, 44); const auto o = cacO();
    for (int i = 0; i < 6; ++i) hang(256 + i * 106, 106, nullptr, "Ô " + std::to_string(i + 1), "", tenMuc(o[i]), [i, o] { hoiO("Ô " + std::to_string(i + 1), o[i], [i, o](const std::string& s) { std::string r; for (int k = 0; k < 6; ++k) r += (k ? "," : "") + (k == i ? s : o[k]); cd.menuO = r; hoanCaiDat(); veLai(); }); });
    chu(40, 912, "Giữ phím Menu thì làm luôn việc này", K30, DEN, TRAI, 0, 44); hang(956, 106, nullptr, "Giữ phím", "", tenMuc(cd.menuGiu), [] { hoiO("Khi giữ phím Menu", cd.menuGiu, [](const std::string& s) { cd.menuGiu = s; hoanCaiDat(); veLai(); }); });
    chuNhieu(40, 1084, "Ở màn khác, phím Menu mở những việc của chính màn đó. Khi máy tắt màn mà vẫn phát tiếng, phím này dừng và phát.", K30, 604, 38, 3);
  }
};
}  // namespace
std::string tenMuc(const std::string& ma) { if (const Muc* m = timMuc(ma)) return m->ten; CongCu c; return laThem(ma, c) ? c.ten : "Trống"; }
void chayMuc(const std::string& ma) { if (const Muc* m = timMuc(ma)) { m->lam(); return; } CongCu c; if (laThem(ma, c)) moCongCuThem(c); else moMenuPhim(); }
void moMenuPhim() { mo(new ManMenuPhim); }
void moMenu(MenuMan m) { mo(new ManMenuMan(std::move(m))); }
void moMenuMan() { ManHinh* t = tren(); if (!t) return; MenuMan m; t->menu(m); mo(new ManMenuMan(std::move(m))); }
void moSuaMenu() { mo(new ManSuaMenu); }
}  // namespace kg
