// Bàn phím màn hình có Telex, và bàn số nhập mã PIN.
#include <Arduino.h>

#include <algorithm>
#include <cstring>

#include "kg_app.h"
#include "kg_telex.h"

namespace kg {
namespace {
struct ManGo : ManHinh {
  std::string td, s, phim_; size_t con = 0; std::function<void(const std::string&)> xong; KieuGo k = GO_CHU; bool hoa = false, khoaHoa = false, viet = true, hien = true; int lop_ = 0;
  const char* ten() override { return "go"; }
  Day kieu() override { return NHANH; }
  static size_t lui1(const std::string& t, size_t i) { if (!i) return 0; --i; while (i && (uint8_t(t[i]) & 0xC0) == 0x80) --i; return i; }
  static size_t toi1(const std::string& t, size_t i) { if (i >= t.size()) return t.size(); ++i; while (i < t.size() && (uint8_t(t[i]) & 0xC0) == 0x80) ++i; return i; }
  size_t dauTu() const { size_t i = con; while (i) { const size_t j = lui1(s, i); const uint8_t c = uint8_t(s[j]); if (c < 0x80 && !isalpha(c)) break; i = j; } return i; }
  // hết một từ mà không thành tiếng Việt (vd "river" ra "rỉve") thì trả lại phím đã gõ
  void traPhim() { if (phim_.empty() || !viet || k != GO_CHU) return; const size_t a = dauTu(); const std::string cu = s.substr(a, con - a); if (cu != phim_ && telex(phim_) == cu && !amTiet(cu)) { s.replace(a, con - a, phim_); con = a + phim_.size(); } }
  void chuoi(const std::string& t) {
    const bool cai = t.size() == 1 && isalpha(uint8_t(t[0]));
    if (!cai) traPhim();
    if (cai && viet && k == GO_CHU) {
      const size_t a = dauTu(); const std::string cu = s.substr(a, con - a);
      if (telex(phim_) != cu) phim_ = phimCua(cu);
      phim_ += t; const std::string m = telex(phim_); s.replace(a, con - a, m); con = a + m.size();
    } else { s.insert(con, t); con += t.size(); phim_.clear(); }
    if (hoa && !khoaHoa) hoa = false;
    veLai();
  }
  void xoa() { if (!con) return; const size_t j = lui1(s, con); s.erase(j, con - j); con = j; phim_.clear(); veLai(); }
  bool phim(Phim p, bool giu) override {
    if (p == Phim::TRUOC) { con = giu ? 0 : lui1(s, con); phim_.clear(); veLai(); return true; }
    if (p == Phim::SAU) { con = giu ? s.size() : toi1(s, con); phim_.clear(); veLai(); return true; }
    return false;
  }
  void het() { traPhim(); const auto f = xong; std::string r = s; while (!r.empty() && r.back() == ' ') r.pop_back(); lui(); f(r); }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho(td, s.empty() ? nullptr : "rac", [this] { s.clear(); con = 0; phim_.clear(); veLai(); });
    // ô chữ, con trỏ là vạch đứng
    const O o{40, 216, 604, 330}; tron(o, 28, TRANG, 3);
    const KieuNet kn{SS5, 40}; std::string h = s; size_t c = con;
    if (k == GO_MATKHAU && !hien) { h.clear(); c = 0; for (size_t i = 0; i < s.size(); i = toi1(s, i)) { h += "•"; if (i < con) c = h.size(); } }
    int x = o.x + 24, y = o.y + 20; const int phai = o.p() - 24; int cx = x, cy = y;
    std::vector<std::pair<std::string, O>> dong; std::string d; int dy = y, w = 0; size_t dauDong = 0;
    for (size_t i = 0; i <= h.size();) {
      if (i == c) { cx = x + w; cy = dy; }
      if (i >= h.size()) break;
      const size_t j = toi1(h, i); const std::string ky = h.substr(i, j - i); const int wk = doRong(ky, kn);
      if (x + w + wk > phai) { dong.push_back({d, {x, dy, w, 54}}); d.clear(); w = 0; dy += 54; dauDong = i; if (i == c) { cx = x; cy = dy; } }
      d += ky; w = doRong(d, kn); i = j;
    }
    (void)dauDong; dong.push_back({d, {x, dy, w, 54}});
    const int bo = std::max(0, (cy - y) / 54 - 4); for (const auto& q : dong) { const int yy = q.second.y - bo * 54; if (yy >= y && yy < o.d() - 50) chu(x, yy, q.first, kn, DEN, TRAI, 0, 54); }
    to({cx, cy - bo * 54 + 4, 4, 46}, DEN);
    if (k == GO_MATKHAU) nutTo({40, 566, 604, 105}, hien ? "Che mật khẩu" : "Hiện mật khẩu", false, [this] { hien = !hien; veLai(); });
    else if (k == GO_CHU) chu(40, 566, viet ? "Gõ kiểu Telex: aa â, ow ơ, dd đ, s sắc, f huyền" : "Đang gõ không dấu", K30, DEN, TRAI, 0, 44);
    static const char* C[2][3] = {{"qwertyuiop", "asdfghjkl", "zxcvbnm"}, {"1234567890", "@#%&*-+()", "!\"':;/?"}};
    static const char* C3[3] = {"_=<>[]{}\\|", "~^`$€£¥°•", "…“”–«»"};
    const int H = 112, y0 = CAO - 24 - 4 * H - 3 * 10;
    for (int r = 0; r < 3; ++r) {
      std::vector<std::string> ky; const char* q = lop_ == 2 ? C3[r] : C[lop_][r]; const char* e = q + strlen(q);
      while (q < e) { const char* a = q; maTiep(q, e); ky.push_back(std::string(a, q)); }
      const int n = int(ky.size()), W = 61, g = 6; int x0 = (RONG - n * W - (n - 1) * g) / 2;
      for (int i = 0; i < n; ++i) {
        std::string t = ky[i]; if (lop_ == 0 && hoa) t[0] = char(t[0] - 32);
        const O b{x0 + i * (W + g), y0 + r * (H + 10), W, H}; tron(b, 16, TRANG, 3); chu(b.x, b.y, t, KieuNet{SS5, 44, 14}, DEN, GIUA, b.w, b.h);
        nutNhanh({b.x - 3, b.y - 5, W + 6, H + 10}, [this, t] { chuoi(t); });
      }
      if (r == 2) {
        const O a{12, y0 + 2 * (H + 10), 92, H}, z{RONG - 104, y0 + 2 * (H + 10), 92, H};
        tron(a, 16, hoa && !lop_ ? DEN : TRANG, 3);
        if (lop_) chu(a.x, a.y, lop_ == 1 ? "€…" : "12", K34N, DEN, GIUA, a.w, a.h); else hinh("vao", a.x + 22, a.y + 32, 48, hoa ? TRANG : DEN, khoaHoa ? 3.5f : 2, 270);
        nutNhanh(a, [this] { if (lop_) lop_ = 3 - lop_; else { if (khoaHoa) hoa = khoaHoa = false; else hoa = !hoa; } veLai(); }, [this] { if (!lop_) { hoa = khoaHoa = true; veLai(); } });
        tron(z, 16, TRANG, 3); hinh("lui", z.x + 22, z.y + 32, 48, DEN, 2.6f); nutNhanh(z, [this] { xoa(); }, [this] { while (con && s[lui1(s, con)] == ' ') { const size_t j = lui1(s, con); s.erase(j, con - j); con = j; } const size_t a2 = [&] { size_t i = con; while (i && s[lui1(s, i)] != ' ') i = lui1(s, i); return i; }(); s.erase(a2, con - a2); con = a2; phim_.clear(); veLai(); });
      }
    }
    const int y3 = y0 + 3 * (H + 10);
    // phím hàng cuối: phẩy và chấm đứng hai bên phím cách
    const auto kf = [&](int x, int w, const std::string& t, int co, Viec v) { const O b{x, y3, w, H}; tron(b, 16, TRANG, 3); chu(b.x, b.y, t, KieuNet{SS7, uint8_t(co)}, DEN, GIUA, w, H); nutNhanh({x - 3, y3 - 5, w + 7, H + 10}, std::move(v)); };
    kf(12, 104, lop_ ? "abc" : "123", 34, [this] { lop_ = lop_ ? 0 : 1; veLai(); });
    if (k == GO_CHU) kf(124, 78, viet ? "VI" : "EN", 34, [this] { viet = !viet; phim_.clear(); veLai(); }); else kf(124, 78, k == GO_DIACHI ? "/" : "@", 40, [this] { chuoi(k == GO_DIACHI ? "/" : "@"); });
    kf(210, 70, ",", 52, [this] { chuoi(","); });
    kf(288, 160, "cách", 34, [this] { chuoi(" "); });
    kf(456, 70, ".", 52, [this] { chuoi("."); });
    nutTo({534, y3, 138, H}, "Xong", true, [this] { het(); });
  }
};
struct ManPin : ManHinh {
  std::string td, s; std::function<void(const std::string&)> xong;
  const char* ten() override { return "mapin"; }
  bool sang(int) override { return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt();
    if (hoiMoCho()) {  // mở máy: giờ và ngày thay cho tiêu đề
      const Ngay n = homNay(); nutTron(40, 88, "lui", [] { lui(); }); chu(0, 80, gioChu(), KieuNet{SS7, 116}, DEN, GIUA, RONG, 120);
      if (n.co) chu(0, 200, std::string(thuTen(n.thu)) + ", " + std::to_string(n.d) + " tháng " + std::to_string(n.m), K34, DEN, GIUA, RONG, 44);
    } else dauNho(td);
    chu(40, 252, "Nhập mã PIN", KieuNet{SS7, 40}, DEN, GIUA, 604, 50);
    for (int i = 0; i < 4; ++i) hinhTron(RONG / 2 + (i - 1.5f) * 80, 350, 22, i < int(s.size()) ? DEN : TRANG, 4);
    for (int i = 0; i < 12; ++i) {
      const O o{40 + (i % 3) * 207, 418 + (i / 3) * 156, 190, 140}; if (i == 9) continue;
      tron(o, 32, TRANG, 3);
      if (i == 11) { hinh("lui", o.x + 65, o.y + 40, 60, DEN, 2.5f); nutNhanh(o, [this] { if (!s.empty()) s.pop_back(); veLai(); }); continue; }
      const std::string c = std::to_string(i == 10 ? 0 : i + 1); chu(o.x, o.y, c, KieuNet{SS5, 64, 14}, DEN, GIUA, o.w, o.h);
      nutNhanh(o, [this, c] { if (s.size() >= 4) return; s += c; if (s.size() == 4) { const auto f = xong; const std::string p = s; lui(); f(p); } else veLai(); });
    }
    chu(40, 1062, "Sai 5 lần thì khoá 10 phút.", K30, DEN, GIUA, 604, 40);
  }
};
}  // namespace
void goChu(const std::string& t, const std::string& d, std::function<void(const std::string&)> x, KieuGo k) { auto* m = new ManGo; m->td = t; m->s = d; m->con = d.size(); m->xong = std::move(x); m->k = k; mo(m); }
void hoiPin(const std::string& t, std::function<void(const std::string&)> x) { auto* m = new ManPin; m->td = t; m->xong = std::move(x); mo(m); }
}  // namespace kg
