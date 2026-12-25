// Cài đặt nhanh: sáu ô do người dùng xếp, ba hàng chỉnh đèn và loa. Vuốt từ mép trên xuống hoặc chạm thanh trạng thái là mở.
#include <algorithm>
#include <cstring>

#include "kg_app.h"
#include "kg_bt.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#include "kg_nguon.h"

namespace kg {
const char* tenXoay(int h) { static const char* const T[4] = {"Dọc", "Ngang", "Dọc ngược", "Ngang ngược"}; return T[h & 3]; }
namespace {
// Danh mục ô: mã lưu trong cài đặt, hình, tên, dòng giải thích ở màn chọn.
const struct Muc { const char *ma, *hinh, *ten, *phu; } MUC[] = {
    {"wifi", "wifi", "Wi-Fi", "Bật, tắt; giữ để chọn mạng"}, {"bt", "bt", "Bluetooth", "Nối tai nghe; giữ để chọn máy"}, {"nhantep", "tai", "Nhận tệp", "Gửi từ điện thoại, máy tính"},
    {"xoay", "xoay", "Xoay màn", "Dọc, ngang, lộn ngược"}, {"den", "den", "Đèn đọc", "Bật, tắt đèn"}, {"sachman", "sachman", "Làm sạch", "Xoá bóng mờ trên màn"},
    {"pin", "pin", "Mức pin", "Nhanh, Cân bằng, Bền"}, {"ousb", "ban", "Ổ USB", "Mở thẻ trên máy tính"}, {"thecc", "thecc", "Thẻ nhanh", "Mã QR, giấy tờ"},
    {"cho", "khoa", "Khoá máy", "Ra màn chờ ngay"}, {"tocdo", "tinh", "Tốc độ màn", "Nét hoặc nhanh"}, {"tay", "tay", "Cầm tay", "Trái hoặc phải"}, {"nen", "trang", "Nền", "Kính mờ hoặc giấy trắng"}};
constexpr int SO_MUC = sizeof(MUC) / sizeof(MUC[0]);
const char* const MAC_DINH = "wifi,bt,nhantep,xoay,den,sachman";
const Muc* tim(const std::string& ma) { for (const Muc& m : MUC) if (ma == m.ma) return &m; return nullptr; }
std::vector<std::string> cacO() {
  std::vector<std::string> r; const std::string* p = &cd.oNhanh;
  for (size_t i = 0; r.size() < 6 && i <= p->size();) { size_t e = p->find(',', i); if (e == std::string::npos) e = p->size(); std::string s = p->substr(i, e - i); if (!tim(s) || std::find(r.begin(), r.end(), s) != r.end()) s.clear(); r.push_back(s); i = e + 1; }
  r.resize(6); return r;
}
// Đặt mục vào ô i; mục đó đang ở ô khác thì hai ô đổi chỗ, nên không bao giờ có hai ô giống nhau.
void datO(int i, const std::string& ma) {
  auto o = cacO(); for (int k = 0; k < 6; ++k) if (k != i && o[k] == ma) o[k] = o[i]; o[i] = ma;
  std::string r; for (int k = 0; k < 6; ++k) r += (k ? "," : "") + o[k]; cd.oNhanh = r; hoanCaiDat();
}
void hoiO(int i) {
  const auto o = cacO(); std::vector<MucChon> v; int x = -1;
  for (int k = 0; k < SO_MUC; ++k) { MucChon c; c.ten = MUC[k].ten; c.phu = MUC[k].phu; c.hinh = MUC[k].hinh; if (o[i] == MUC[k].ma) x = k; else for (int q = 0; q < 6; ++q) if (o[q] == MUC[k].ma) c.gt = "Ô " + std::to_string(q + 1); v.push_back(c); }
  chonMot("Ô " + std::to_string(i + 1), v, x, [i](int k) { datO(i, MUC[k].ma); veLaiKieuMan(); });
}
struct ManSuaNhanh : ManHinh {
  const char* ten() override { return "suanhanh"; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Ô cài đặt nhanh"); chu(40, 206, "Chạm một ô để đổi việc của nó", K30, DEN, TRAI, 0, 44); const auto o = cacO();
    for (int i = 0; i < 6; ++i) { const Muc* m = tim(o[i]); hang(262 + i * 118, 118, m ? m->hinh : "cong", m ? m->ten : "Trống", m ? m->phu : "", "Ô " + std::to_string(i + 1), [i] { hoiO(i); }); }
    nutTo({40, CAO - 152, 604, 112}, "Xếp lại như ban đầu", false, [] { cd.oNhanh = MAC_DINH; hoanCaiDat(); veLai(); }, "nua");
  }
};
void chonXoay() {
  std::vector<MucChon> v(4); static const char* const P[4] = {"Như bình thường", "Khi đọc chữ, PDF, xem ảnh và phim", "Mọi màn, khi cầm ngược máy", "Ngang, đầu máy ở phía bên kia"};
  for (int i = 0; i < 4; ++i) { v[i].ten = tenXoay(i); v[i].phu = P[i]; v[i].hinh = "xoay"; }
  chonMot("Xoay màn", v, cd.xoay, [](int i) { datXoay(i); });
}

struct ManNhanh : ManHinh {
  int hang = 0;
  const char* ten() override { return "nhanh"; }
  Day kieu() override { return cd.giay ? NHANH : XAM; }
  void nhip() override { if (bt::doi()) veLai(kieu()); }
  bool phim(Phim p, bool giu) override {
    if (p == Phim::TRUOC || p == Phim::SAU) { hang = (hang + (p == Phim::SAU ? 1 : 2)) % 3; veLai(kieu()); return true; }  // chọn hàng
    if (p != Phim::TANG && p != Phim::GIAM) return false;
    doi(hang, (p == Phim::TANG ? 1 : -1) * (giu ? 3 : 1));
    return true;
  }
  bool vuot(int h) override { if (h == 2) lui(); return true; }
  void doi(int h, int d) { hang = h; if (h == 0) chinhSang(d); else if (h == 1) chinhAm(d); else chinhLoa(d); veLai(kieu()); }

  struct OBat { std::string phu; bool co = false; Viec cham, giu; };
  OBat o1(const std::string& ma) {
    const auto ve_ = [this] { hoanCaiDat(); veLai(kieu()); };
    if (ma == "wifi") {
      const bool wf = mang::dangNoi();
      return {wf ? mang::tenNoi() : mang::dangNghi() ? "Đang nghỉ" : cd.wifi ? "Đang tìm" : "Tắt", wf || cd.wifi, [ve_] {
        if (mang::dangNoi() || (cd.wifi && !mang::dangNghi())) { cd.wifi = false; mang::tatWifi(); ve_(); return; }
        if (mang::daLuu().empty()) { moCaiDatMang(); return; }
        dangLam("Đang nối Wi-Fi…"); std::string l; cd.wifi = true; if (!mang::noiSan(&l)) { mang::hoanNoi(30000); bao(l); } ve_(); }, [] { moCaiDatMang(); }};
    }
    if (ma == "bt") {
      const auto t = bt::trangThai();
      return {t == bt::DA_NOI ? bt::dang().ten : t == bt::NOI ? "Đang nối…" : t == bt::DO ? "Đang tìm…" : cd.bt ? "Chưa nối" : "Tắt", cd.bt, [ve_] {
        const auto l = bt::daLuu(); if (l.empty()) { moBluetooth(); return; }
        cd.bt = !cd.bt; if (cd.bt) bt::noi(l[0]); else bt::ngat(); ve_(); }, [] { moBluetooth(); }};
    }
    if (ma == "nhantep") return {mang::dangNhan() ? "Đang mở" : "Tắt", mang::dangNhan(), [] { moNhanTep(); }, nullptr};
    if (ma == "xoay") return {tenXoay(cd.xoay), cd.xoay != 0, [] { datXoay((cd.xoay + 1) % 4); }, chonXoay};
    if (ma == "den") return {cd.sang ? "Đang bật" : "Tắt", cd.sang > 0, [this] { batTatDen(); veLai(kieu()); }, nullptr};
    if (ma == "sachman") return {"Xoá bóng", false, [] { veLai(SACH); }, nullptr};
    if (ma == "pin") return {MUC_PIN[cd.mucPin].ten, cd.mucPin == 2, [ve_] { cd.mucPin = (cd.mucPin + 1) % 3; cd.ngu = MUC_PIN[cd.mucPin].ngu; cd.tatSau = MUC_PIN[cd.mucPin].tatSau; ve_(); }, [] { moCaiDatPin(); }};
    if (ma == "ousb") return {"Cắm cáp", false, [] { moUsb(); }, nullptr};
    if (ma == "thecc") return {"Mã, giấy tờ", false, [] { moThenhanh(); }, nullptr};
    if (ma == "cho") return {"Ra màn chờ", false, [] { lui(); moCho(false); }, [] { moKieuCho(); }};
    if (ma == "tocdo") return {cd.tocDo ? "Nhanh" : "Nét", cd.tocDo != 0, [ve_] { cd.tocDo = !cd.tocDo; ve_(); }, [] { moManHinh(); }};
    if (ma == "tay") return {cd.trai ? "Trái" : "Phải", cd.trai, [ve_] { cd.trai = !cd.trai; ve_(); }, nullptr};
    if (ma == "nen") return {cd.giay ? "Giấy trắng" : "Kính mờ", cd.giay, [ve_] { cd.giay = !cd.giay; ve_(); }, nullptr};
    return {"Chạm để chọn", false, nullptr, nullptr};
  }
  void ve() override {
    if (cd.giay) to({0, 0, RONG, CAO}, TRANG); else veNen();
    kinh({16, 16, 652, CAO - 32}, 48, cd.giay);
    const int xT = cd.trai ? 531 : 48;
    chu(cd.trai ? 173 : 48, 16, "Cài đặt nhanh", KieuNet{SS7, 42}, DEN, TRAI, 0, 120);
    nutTron(cd.trai ? 48 : 531, 24, "lui", [] { lui(); }, 48, 90);
    nutTron(cd.trai ? 531 : 414, 24, "sua", [] { moSuaNhanh(); }, 48);
    const auto ds = cacO();
    for (int i = 0; i < 6; ++i) {
      const O q{48 + (i % 3) * 201, 144 + (i / 3) * 210, 186, 196}; const Muc* mu = tim(ds[i]); const OBat b = o1(ds[i]);
      const int m = b.co ? TRANG : DEN;
      tron(q, 32, b.co ? DEN : TRANG, 3);
      hinh(mu ? mu->hinh : "cong", q.x + 20, q.y + 18, 64, m);
      chu(q.x + 20, q.y + 100, catVua(mu ? mu->ten : "Trống", KieuNet{SS7, 32}, 158), KieuNet{SS7, 32}, m, TRAI, 0, 38);
      chu(q.x + 20, q.y + 140, catVua(b.phu, K30, 154), K30, m, TRAI, 0, 34);
      nut(q, b.cham ? b.cham : Viec([i] { hoiO(i); }), b.giu ? b.giu : Viec([i] { hoiO(i); }));
    }
    const struct { const char *h, *t; int v; } b[3] = {{"den", "Sáng", cd.sang}, {"am", "Ấm", cd.am}, {"loa", "Loa", cd.loa}};
    for (int i = 0; i < 3; ++i) {
      KBuoc k; k.hinhTen = b[i].h; k.ten = b[i].t; k.so = std::to_string(b[i].v); k.den = i == hang; k.hetTru = b[i].v == 0; k.hetCong = b[i].v == 10; k.giua = [this, i] { hang = i; veLai(kieu()); };
      buoc({48, 578 + i * 134, 588, 118}, k, [this, i](int d) { doi(i, d); });
    }
    const int y = 992;
    if (nghe::co()) {
      const int x = xT;
      tron({x, y, 105, 105}, 26, DEN); hinh(nghe::dangPhat() ? "dung" : "phat", x + 24, y + 24, 56, TRANG);
      nut({x - 8, y - 8, 121, 121}, [this] { nghe::dungTiep(); veLai(kieu()); });
      const int tx = cd.trai ? 48 : 177;
      chu(tx, y + 10, catVua(nghe::ten(), K34B, 450), K34B, DEN, TRAI, 0, 44);
      chu(tx, y + 54, nghe::laGiong() ? "Đang đọc bằng giọng máy" : "Phút " + std::to_string(nghe::cho() / 60000) + " / " + std::to_string(std::max(1u, unsigned(nghe::dai() / 60000))), K30, DEN, TRAI, 0, 36);
      nut({tx, y, 440, 110}, [] { moNgheMan(); });
    } else {
      gach(48, y - 6, 588, 2);
      const int p = pinPt();
      chu(48, y, "Pin " + (p < 0 ? std::string("--") : std::to_string(p) + "%") + (pinSac() ? ", đang cắm cáp" : ""), K34B, DEN, TRAI, 0, 60);
      chu(48, y + 52, "Giữ phím Nguồn để tắt hẳn máy", K30, DEN, TRAI, 0, 44);
    }
    const Ngay n = homNay();
    chu(48, 1120, gioChu() + (n.co ? std::string(", ") + thuTen(n.thu) + " " + std::to_string(n.d) + "/" + std::to_string(n.m) : ""), K30N, DEN, GIUA, 588, 44);
  }
};
}  // namespace
void moNhanh() { mo(new ManNhanh); }
void moSuaNhanh() { mo(new ManSuaNhanh); }
}  // namespace kg
