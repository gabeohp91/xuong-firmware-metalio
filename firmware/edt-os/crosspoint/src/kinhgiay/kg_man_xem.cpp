// Xem phim đã đổi sang ảnh: hình chạy theo tiếng, khung nào không kịp thì bỏ. Dừng lại thì vẽ đủ 16 mức xám.
#include <Arduino.h>
#include <Logging.h>

#include <algorithm>

#include "kg_app.h"
#include "kg_avi.h"
#include "kg_goi.h"
#include "kg_nghe.h"

namespace kg {
namespace {
std::string phutGiay(uint32_t ms) { char b[16]; snprintf(b, sizeof(b), "%u:%02u", unsigned(ms / 60000), unsigned(ms / 1000 % 60)); return b; }
struct ManXem : ManHinh {
  bool dangDoc() override { return true; }
  Bo b; NguonTep tep; Avi avi; Khoi jpg; int khung_ = -1, daVe = 0, boQua = 0; bool coTieng = false, chay = true, het = false, daDung = false; uint32_t moc = 0, cuoi = 0, dauTieng = 0; unsigned long goc = 0, lucDau = 0, msGiai = 0;
  const char* ten() override { return "xem"; } bool ngang() override { return avi.w > avi.h; }   // phim đã xoay sẵn lúc đổi thì cứ để dọc
  Day kieu() override { return daDung ? XAM : SACH; }  // mở phim: quét sạch màn cũ, sau đó mới chạy nhanh
  bool thucLau() override { return chay; }
  uint32_t cho() const { return coTieng ? nghe::cho() : chay ? moc + uint32_t(millis() - goc) : moc; }
  bool mo_(std::string& loi) { if (!tep.mo(b.tap[0].duong)) { loi = "Không mở được tệp phim"; return false; } if (!avi.mo(tep, loi)) return false; coTieng = !avi.tieng.empty(); return true; }
  void batDau() { if (coTieng) { if (!nghe::phatTep(b, 0)) coTieng = false; if (nghe::cho() + 3000 > avi.dai()) nghe::nhayToi(0); } else nghe::tat(); dauTieng = cuoi = cho(); goc = lucDau = millis(); }
  ~ManXem() override { LOG_INF("XEM", "ve %d khung, bo %d, giai %lu ms moi khung", daVe, boQua, daVe ? msGiai / daVe : 0); if (nghe::co() && nghe::duong() == b.tap[0].duong) nghe::tat(); }
  void roi() override { if (chay) dungLai(); }
  void dungLai() { if (!chay) return; moc = cho(); chay = false; if (coTieng) nghe::dung(); }
  void tiep() { if (chay) return; if (het) { het = false; moc = 0; khung_ = -1; if (coTieng && !nghe::co()) { nghe::phatTep(b, 0, 0); chay = true; return; } if (coTieng) nghe::nhayToi(0); } goc = millis(); chay = true; if (coTieng && !nghe::dangPhat()) nghe::dungTiep(); }
  void toi(int32_t giay) { const int64_t t = std::max<int64_t>(0, std::min<int64_t>(int64_t(avi.dai()) - 500, int64_t(cho()) + giay * 1000)); if (coTieng) { if (!nghe::co()) return; nghe::nhayToi(uint32_t(t)); } moc = uint32_t(t); goc = millis(); het = false; if (!chay) { khung_ = -1; veLai(XAM); } }
  bool lay(int n, bool nhanh) {
    if (n < 0 || n >= int(avi.hinh.size())) return false; const KhucAvi k = avi.hinh[n]; const unsigned long t0 = millis();
    if (jpg.n < k.co && !jpg.cap(k.co + k.co / 2)) return false; if (tep.doc(k.cho, jpg.p, k.co) != k.co) return false;
    NguonNho g(jpg.p, k.co); Anh a; if (!giaiAnh(g, RONG, CAO, a)) return false;
    msGiai += millis() - t0;
    if (nhanh) dayPhim(a); else { to({0, 0, RONG, CAO}, TRANG); int w = a.w, h = a.h; if (RONG > CAO) { w = RONG; h = a.h * RONG / a.w; if (h > CAO) { h = CAO; w = a.w * CAO / a.h; } } const O o{(RONG - w) / 2, (CAO - h) / 2, w, h}; if (w == a.w) ganAnh(a, o); else ganPhan(a, o, 0, 0, 1, 1); }
    khung_ = n; ++daVe; return true;
  }
  void nhip() override {
    if (!chay || !daDung || coNoi()) return;   // màn này dựng xong khung đầu đã; lời báo đang hiện thì giữ hình, tiếng vẫn chạy
    if (coTieng && !nghe::co() && cuoi + 2000 < avi.dai()) {
      if (cuoi < dauTieng + 300) { coTieng = false; moc = dauTieng; goc = millis(); LOG_INF("XEM", "khong co tieng, chay theo dong ho"); }  // loa hỏng: vẫn xem được
      else { chay = false; moc = cuoi; veLai(XAM); return; }                                                          // tiếng bị tắt giữa chừng (hẹn tắt): dừng ở đó
    }
    const int n = int(uint64_t(cho()) * 1000 / avi.usKhung); cuoi = cho();
    if (n >= int(avi.hinh.size()) || (coTieng && !nghe::co())) { chay = false; het = true; moc = avi.dai(); if (coTieng) nghe::tat(); LOG_INF("XEM", "het phim"); veLai(SACH); return; }
    if (n == khung_) return;
    if (khung_ >= 0 && n > khung_ + 1) boQua += n - khung_ - 1;
    lay(n, true);
  }
  void nutPhat() { if (chay) { dungLai(); veLai(XAM); } else { tiep(); xoaNut(); nut({0, 0, RONG, CAO}, [this] { nutPhat(); }); } }
  bool phim(Phim p, bool giu) override {
    if (p == Phim::MENU) { nutPhat(); return true; }
    if (p == Phim::TRUOC || p == Phim::SAU) { toi((p == Phim::SAU ? 1 : -1) * (giu ? 60 : 10)); return true; }
    if (p == Phim::TANG || p == Phim::GIAM) { const int d = p == Phim::TANG ? 1 : -1; if (giu) { chinhSang(d); demNoi("den", "Sáng", cd.sang); } else loa(d); return true; }
    return false;
  }
  void loa(int d) { chinhLoa(d); demNoi("loa", "Loa", cd.loa); }
  bool vuot(int h) override { if (h >= 2) loa(h == 2 ? 1 : -1); else toi(h == 0 ? 10 : -10); return true; }
  void ve() override {
    // Đang chạy mà phải vẽ lại (vừa mở, lời báo hiện hay tắt) thì cũng vẽ khung hiện tại, không thì màn cũ trong khung vẽ đè lên phim.
    daDung = true;
    if (!lay(khung_ >= 0 ? khung_ : std::min(int(avi.hinh.size()) - 1, int(uint64_t(cho()) * 1000 / avi.usKhung)), false)) to({0, 0, RONG, CAO}, TRANG);
    nut({0, 0, RONG, CAO}, [this] { nutPhat(); });
    if (chay) return;
    const O o = lop(391); const uint32_t c = cho(), d = avi.dai();
    chu(o.x, o.y, catVua(b.ten, K34B, o.w - 200), K34B, DEN, TRAI, 0, 44); chu(o.x, o.y, phutGiay(std::min(c, d)) + " / " + phutGiay(d), K30, DEN, PHAI, o.w, 44);
    vach({o.x, o.y + 62, o.w, 24}, d ? int(uint64_t(std::min(c, d)) * 1000 / d) : 0); for (int i = 0; i < 20; ++i) nut({o.x + i * o.w / 20, o.y + 44, o.w / 20 + 1, 105}, [this, i, d] { toi(int32_t((int64_t(d) * i / 20 - int64_t(cho())) / 1000)); });
    const auto cx = [&](int i) { return o.x + o.w * (2 * i + 1) / 8; }; const int y = o.y + 161;
    ap(cx(0), y, 105, "lui", "Đóng", [] { lui(); }, false, 56); ap(cx(1), y, 105, "truoc", "Lùi 10 giây", [this] { toi(-10); }, false, 56); ap(cx(2), y, 105, "phat", het ? "Xem lại" : "Xem tiếp", [this] { nutPhat(); }, false, 56); ap(cx(3), y, 105, "sau", "Tới 10 giây", [this] { toi(10); }, false, 56);
  }
};
}  // namespace
bool moXem(const Bo& b, int i) {
  if (i < 0 || i >= int(b.tap.size())) return false;
  if (biKhoa(b.tap[i].duong)) { quaKhoa([b, i] { moXem(b, i); }); return true; }
  auto* m = new ManXem; m->b.ten = tenHien(tenDep(b.tap[i].duong)); m->b.duong = b.duong; m->b.tap.push_back(b.tap[i]);
  std::string l; if (!m->mo_(l)) { m->coTieng = false; delete m; hoiLai("Chưa xem được phim này", l, "Đã rõ", nullptr); return false; }
  m->batDau(); mo(m); return true;
}
}  // namespace kg
