// Công cụ: máy tính, lịch, thời tiết, thống kê, từ đã tra, tra từ, hỏi AI.
#include <Arduino.h>
#include <Logging.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "kg_app.h"
#include "kg_congcu.h"
#include "kg_loa.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#include "kg_tudien.h"

namespace kg {
void moGanDay(const Gan& g); void danhThuc();
namespace {
std::string ketQua = "0";

// Lưới 3 x 4: bảy công cụ sẵn, Trò chơi, rồi tới công cụ cài thêm; ô cuối để thêm. Quá 12 ô thì sang trang.
struct ManCongCu : ManHinh {
  struct Oc { std::string hinh, ten, phu; Viec lam, giu; }; std::vector<Oc> v; int trang = 0;
  const char* ten() override { return "congcu"; }
  void menu(MenuMan& m) override { m.ten = "Công cụ"; m.phu = "Giữ tay vào công cụ cài thêm để bỏ"; m.them("cong", "Thêm công cụ", themCongCu); m.them("luoi", "Ô phím Menu", moSuaMenu); m.them("tai", "Nhận tệp", moNhanTep); }
  int tong() const { return std::max(1, (int(v.size()) + 11) / 12); }
  void vao() override {
    const Ngay n = homNay(); int d = 0, m = 0; if (n.co) amLich(n.d, n.m, n.y, d, m);
    std::string con = "Còn " + theTrong(); { const size_t p = con.find(','); if (p != std::string::npos && p >= sizeof("Còn 10") - 1) con.erase(p, 2); }  /* từ 10 GB bỏ số lẻ cho vừa ô */
    v.clear();
    v.push_back({"tinh", "Máy tính", ketQua, moMayTinh, nullptr}); v.push_back({"thecc", "Thẻ nhanh", "QR, giấy tờ", [] { moThenhanh(); }, nullptr}); v.push_back({"lich", "Lịch", n.co ? "Âm " + std::to_string(d) + "/" + std::to_string(m) : "Âm dương", moLich, nullptr});
    v.push_back({"maynang", "Thời tiết", mang::troi.co ? std::to_string(mang::troi.nhiet) + "°, " + chuThuong(mang::chuTroi(mang::troi.ma)) : "Chưa lấy", moThoiTiet, nullptr}); v.push_back({"thumuc", "Tệp", con, [] { moTep("/"); }, nullptr}); v.push_back({"tai", "Nhận tệp", "Qua Wi-Fi", moNhanTep, nullptr});
    v.push_back({"cot", "Thống kê", std::to_string(phutDoc(0)) + " phút", moThongKe, nullptr});
    if (CO_AI) v.push_back({"hoi", "Hỏi AI", "Cần Wi-Fi", [] { moHoi("", ""); }, nullptr});
    const auto ds = dsCongCu(); int tro = 0; for (const auto& c : ds) tro += c.tro;
    v.push_back({"trochoi", "Trò chơi", tro ? std::to_string(tro) + " trò" : "Chưa có", moTroChoi, nullptr});
    for (const auto& c : ds) if (!c.tro) v.push_back({c.hinh, c.ten, c.phu, [c] { moCongCuThem(c); }, [this, c] { boCongCu(c, [this] { vao(); veLai(); }); }});
    v.push_back({"cong", "Thêm", "Chép tệp", themCongCu, nullptr}); trang = std::min(trang, tong() - 1);
  }
  void lat(int d) { sangTrang(trang, tong(), d); } bool sang(int d) override { lat(d); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dau("Công cụ"); if (tong() > 1) { chu(40, 88, std::to_string(trang + 1) + " / " + std::to_string(tong()), K34B, DEN, PHAI, 484, 104); nutTron(539, 88, trang + 1 < tong() ? "toi" : "lui", [this] { lat(trang + 1 < tong() ? 1 : -1); }); }
    for (int i = 0; i < 12 && trang * 12 + i < int(v.size()); ++i) {
      const Oc& c = v[trang * 12 + i]; const O o{40 + (i % 3) * 207, 206 + (i / 3) * 212, 190, 200}; tron(o, 32, TRANG, 3);
      hinh(c.hinh.c_str(), o.x + 18, o.y + 18, 74, DEN, 1.8f); if (doRong(c.ten, K34B) > 164) chuNhieu(o.x + 18, o.y + 106, c.ten, K30B, 164, 38, 2);  /* tên dài thì viết hai dòng, bỏ dòng phụ */ else { chu(o.x + 18, o.y + 108, c.ten, K34B, DEN, TRAI, 0, 42); chu(o.x + 18, o.y + 148, catVua(c.phu, K30, 162), K30, DEN, TRAI, 0, 36); }
      nut(o, c.lam, c.giu);
    }
    duoi(2);
  }
};

// ---------------------------------------------------------------- máy tính
std::string soHien(double v) {
  if (std::isnan(v) || std::isinf(v)) return "Lỗi";
  if (std::fabs(v) >= 1e15 || (v != 0 && std::fabs(v) < 1e-9)) { char b[32]; snprintf(b, sizeof(b), "%.6g", v); std::string s = b; for (char& c : s) if (c == '.') c = ','; return s; }
  char b[48]; const double t = std::fabs(v); const int nguyen = t < 1 ? 1 : int(std::floor(std::log10(t))) + 1; snprintf(b, sizeof(b), "%.*f", std::max(0, std::min(10, 14 - nguyen)), t); std::string s = b, le; const size_t p = s.find('.');
  if (p != std::string::npos) { le = s.substr(p + 1); s.resize(p); while (!le.empty() && le.back() == '0') le.pop_back(); }
  std::string r; for (size_t i = 0; i < s.size(); ++i) { if (i && (s.size() - i) % 3 == 0) r += '.'; r += s[i]; }
  if (!le.empty()) r += "," + le;
  return v < 0 && r != "0" ? "−" + r : r;
}
// Đổi đơn vị nằm ngay trong Máy tính: cùng bàn phím, tính ra số nào đổi luôn số đó. he: hệ số về đơn vị gốc; nhiệt độ tính riêng.
struct DonVi { const char* ten; double he; }; struct NhomDv { const char* ten; std::vector<DonVi> dv; };
const std::vector<NhomDv>& nhomDv() {
  static const std::vector<NhomDv> N = {
      {"Đất đai", {{"m²", 1}, {"sào Bắc Bộ", 360}, {"sào Trung Bộ", 500}, {"công Nam Bộ", 1000}, {"mẫu Bắc Bộ", 3600}, {"mẫu Trung Bộ", 5000}, {"hecta", 1e4}, {"km²", 1e6}}},
      {"Độ dài", {{"mm", .001}, {"cm", .01}, {"m", 1}, {"km", 1000}, {"inch", .0254}, {"foot", .3048}, {"yard", .9144}, {"dặm Anh", 1609.344}, {"hải lý", 1852}}},
      {"Khối lượng", {{"g", .001}, {"lạng", .1}, {"kg", 1}, {"yến", 10}, {"tạ", 100}, {"tấn", 1000}, {"ounce", .028349523125}, {"pound", .45359237}}},
      {"Vàng", {{"gam", 1}, {"phân", .375}, {"chỉ", 3.75}, {"lượng (cây)", 37.5}, {"ounce vàng", 31.1034768}}},
      {"Thể tích", {{"ml", .001}, {"lít", 1}, {"m³", 1000}, {"gallon Mỹ", 3.785411784}, {"thìa cà phê", .005}, {"thìa canh", .015}}},
      {"Nhiệt độ", {{"°C", 0}, {"°F", 0}, {"K", 0}}},
      {"Tốc độ", {{"km/giờ", 1 / 3.6}, {"m/giây", 1}, {"dặm/giờ", .44704}, {"hải lý/giờ", 1852 / 3600.}}}};
  return N;
}
double doiDv(int n, int a, int b, double x) {
  const auto& v = nhomDv()[n].dv; if (v[a].he) return x * v[a].he / v[b].he;
  const double c = a == 0 ? x : a == 1 ? (x - 32) / 1.8 : x - 273.15; return b == 0 ? c : b == 1 ? c * 1.8 + 32 : c + 273.15;
}
std::string soGon(double v) {  // kết quả đổi: đủ dùng, không kéo đuôi số lẻ
  const double t = std::fabs(v); if (t >= 1e15 || (t && t < 1e-7)) return soHien(v);
  const int le = t >= 1000 ? 2 : t >= 1 ? 4 : 7; const double k = std::pow(10., le); return soHien(std::round(v * k) / k);
}
struct ManMayTinh : ManHinh {
  static inline bool doi = false; int nh = 0, tu = 6, sang = 1;
  void menu(MenuMan& m) override { m.ten = "Máy tính"; m.them("doi", doi ? "Bỏ đổi đơn vị" : "Đổi đơn vị", [] { doi = !doi; veLai(); }); if (doi) m.them("mucluc", "Loại đơn vị", [this] { chonNhom(); }); m.them("rac", "Xoá hết số", [this] { bam("C"); }); }
  void vao() override { int a, b, c; if (sscanf(cd.doiDv.c_str(), "%d,%d,%d", &a, &b, &c) == 3 && a >= 0 && a < int(nhomDv().size())) { const int k = int(nhomDv()[a].dv.size()); if (b >= 0 && b < k && c >= 0 && c < k) { nh = a; tu = b; sang = c; } } }
  void cat() { cd.doiDv = std::to_string(nh) + "," + std::to_string(tu) + "," + std::to_string(sang); hoanCaiDat(); veLai(); }
  void chonNhom() { std::vector<MucChon> v; for (const auto& n : nhomDv()) { MucChon m; m.ten = n.ten; m.phu = std::string(n.dv[0].ten) + ", " + n.dv[1].ten + ", " + n.dv[2].ten; v.push_back(m); } chonMot("Đổi gì", v, nh, [this](int i) { if (i != nh) { nh = i; tu = 0; sang = 1; } cat(); }); }
  void chonDv(bool dau_) { std::vector<MucChon> v; for (const auto& d : nhomDv()[nh].dv) { MucChon m; m.ten = d.ten; v.push_back(m); } chonMot(dau_ ? "Đổi từ" : "Sang", v, dau_ ? tu : sang, [this, dau_](int i) { int &x = dau_ ? tu : sang, &y = dau_ ? sang : tu; if (i == y) y = x; x = i; cat(); }); }
  void veDoi(const std::string& s, double v) {
    nutTo({173, 88, 350, 104}, nhomDv()[nh].ten, false, [this] { chonNhom(); }, "mucluc");
    const auto dong = [&](int y, const std::string& t, const char* dv, bool dau_) {
      int c = 64; while (c > 34 && doRong(t, KieuNet{SS7, uint8_t(c)}) > 330) c -= 4; chu(40, y, catVua(t, KieuNet{SS7, uint8_t(c)}, 330), KieuNet{SS7, uint8_t(c)}, DEN, TRAI, 0, 105);
      nutTo({384, y, 260, 105}, dv, false, [this, dau_] { chonDv(dau_); }, nullptr, 32); };
    dong(204, s, nhomDv()[nh].dv[tu].ten, true); dong(319, "= " + soGon(doiDv(nh, tu, sang, v)), nhomDv()[nh].dv[sang].ten, false);
  }
  std::vector<double> so; std::vector<char> ph; std::string go, dong; double kq = 0; bool coKq = true;
  const char* ten() override { return "maytinh"; }
  static double gt(const std::string& s) { std::string t = s; for (char& c : t) if (c == ',') c = '.'; return atof(t.c_str()); }
  static std::string hienGo(const std::string& g) { const size_t p = g.find(','); std::string s = soHien(gt(g.substr(0, p))); if (g[0] == '-' && s[0] != '\xE2') s = "−" + s; return p == std::string::npos ? s : s + g.substr(p); }
  static double tinh(std::vector<double> a, std::vector<char> p) {
    for (size_t i = 0; i < p.size();) if (p[i] == '*' || p[i] == '/') { a[i] = p[i] == '*' ? a[i] * a[i + 1] : a[i] / a[i + 1]; a.erase(a.begin() + i + 1); p.erase(p.begin() + i); } else ++i;
    double r = a.empty() ? 0 : a[0]; for (size_t i = 0; i < p.size(); ++i) r = p[i] == '+' ? r + a[i + 1] : r - a[i + 1];
    return std::fabs(r) < 1e15 ? std::round(r * 1e11) / 1e11 : r;
  }
  std::string bieu() const { std::string s; for (size_t i = 0; i < so.size(); ++i) { s += soHien(so[i]); if (i < ph.size()) s += ph[i] == '*' ? " × " : ph[i] == '/' ? " ÷ " : ph[i] == '-' ? " − " : " + "; } return s; }
  void bam(const std::string& k) {
    if (k == "C") { so.clear(); ph.clear(); go.clear(); dong.clear(); kq = 0; coKq = true; }
    else if (isdigit(uint8_t(k[0])) || k == ",") {
      if (coKq && so.empty()) { dong.clear(); go.clear(); } coKq = false;
      if (k == ",") { if (go.find(',') == std::string::npos) go += go.empty() ? "0," : ","; } else if (go.size() < 15) { if (go == "0") go = k; else go += k; }
    }
    else if (k == "±") { if (go.empty() && coKq) go = [&] { char b[32]; snprintf(b, sizeof(b), "%.15g", kq); std::string s = b; for (char& c : s) if (c == '.') c = ','; return s; }(); if (!go.empty()) { if (go[0] == '-') go.erase(0, 1); else go = "-" + go; } coKq = false; }
    else if (k == "%") {
      // theo thói quen máy tính bỏ túi: 200 + 10 % là thêm 10 phần trăm của 200
      double v = go.empty() ? kq : gt(go); if (!ph.empty() && (ph.back() == '+' || ph.back() == '-')) v = tinh(so, std::vector<char>(ph.begin(), ph.end() - 1)) * v / 100; else v /= 100;
      char b[40]; snprintf(b, sizeof(b), "%.12g", v); go = b; for (char& c : go) if (c == '.') c = ','; coKq = false;
    }
    else if (k == "=") { if (!go.empty() || !ph.empty()) { if (go.empty()) ph.pop_back(); else so.push_back(gt(go)); dong = bieu(); kq = tinh(so, ph); ketQua = soHien(kq); so.clear(); ph.clear(); go.clear(); coKq = true; } }
    else {
      const char p = k == "×" ? '*' : k == "÷" ? '/' : k == "−" ? '-' : '+';
      if (go.empty() && !ph.empty() && !coKq) ph.back() = p; else { so.push_back(go.empty() ? kq : gt(go)); go.clear(); ph.push_back(p); }
      coKq = false;
    }
    veLai();
  }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho(doi ? "" : "Máy tính", doi ? "tinh" : "doi", [] { doi = !doi; veLai(); });
    const std::string tren_ = ph.empty() ? dong : bieu(), to_ = !go.empty() ? hienGo(go) : ph.empty() ? soHien(kq) : soHien(tinh(so, std::vector<char>(ph.begin(), ph.end() - 1)));
    if (doi) veDoi(to_, !go.empty() ? gt(go) : ph.empty() ? kq : tinh(so, std::vector<char>(ph.begin(), ph.end() - 1))); else {
    const KieuNet k1{SS5, 38}; std::string t = tren_; while (doRong(t, k1) > 600 && t.size() > 4) { const size_t p = t.find(' '); if (p == std::string::npos) break; t = "…" + t.substr(p + 1); }
    chu(40, 214, t, k1, DEN, PHAI, 604, 46); int c = 116; while (c > 44 && doRong(to_, KieuNet{SS3, uint8_t(c)}) > 604) c -= 6;
    chu(40, 262, to_, KieuNet{SS3, uint8_t(c)}, DEN, PHAI, 604, 122); }
    const int bn = doi ? 151 : 156, cn = doi ? 137 : 142;
    static const char* H[5][4] = {{"C", "±", "%", "÷"}, {"7", "8", "9", "×"}, {"4", "5", "6", "−"}, {"1", "2", "3", "+"}, {"0", "", ",", "="}};
    for (int r = 0; r < 5; ++r) for (int i = 0; i < 4; ++i) {
      const std::string k = H[r][i]; if (k.empty()) continue; const int cot = i == 3 ? (cd.trai ? 0 : 3) : i + cd.trai; const O o{40 + cot * 155, CAO - 40 - cn - (4 - r) * bn, k == "0" ? 294 : 139, cn};
      tron(o, 28, i == 3 ? DEN : TRANG, 3); chu(o.x, o.y, k, KieuNet{SS5, 58, 14}, i == 3 ? TRANG : DEN, GIUA, o.w, o.h); nut(o, [this, k] { bam(k); });
    }
  }
};

// ---------------------------------------------------------------- lịch
struct ManLich : ManHinh {
  int m, y, chonNgay = 0; ManLich() { const Ngay n = homNay(); m = n.co ? n.m : 1; y = n.co ? n.y : 2026; chonNgay = n.co ? n.d : 1; }
  const char* ten() override { return "lich"; }
  void menu(MenuMan& mn) override {
    mn.ten = "Lịch"; mn.them("lich", "Hôm nay", [this] { const Ngay n = homNay(); if (n.co) { m = n.m; y = n.y; chonNgay = n.d; } veLai(); });
    mn.them("tim", "Tới ngày", [this] { goChu("Tới ngày (24/12/2026)", "", [this](const std::string& s) { int a, b, c; if (sscanf(s.c_str(), "%d/%d/%d", &a, &b, &c) != 3 || b < 1 || b > 12 || c < 1900 || c > 2199 || a < 1 || a > soNgay(1, b == 12 ? 1 : b + 1, b == 12 ? c + 1 : c) - soNgay(1, b, c)) { bao("Gõ theo dạng 24/12/2026"); return; } m = b; y = c; chonNgay = a; veLai(); }, GO_DIACHI); });
    mn.muc.push_back(mucGhim("lich"));
  }
  void lat(int d) { m += d; while (m < 1) { m += 12; --y; } while (m > 12) { m -= 12; ++y; } const Ngay n = homNay(); chonNgay = n.co && n.m == m && n.y == y ? n.d : 1; veLai(); }
  bool phim(Phim p, bool giu) override { if (p != Phim::TRUOC && p != Phim::SAU) return false; lat((p == Phim::SAU ? 1 : -1) * (giu ? 12 : 1)); return true; }
  bool vuot(int h) override { lat(h == 0 || h == 2 ? 1 : -1); return true; }
  static std::string le(int d, int m, int ad, int am) {
    static const struct { int d, m; const char* t; } D[] = {{1, 1, "Tết Dương lịch"}, {14, 2, "Lễ tình nhân"}, {8, 3, "Quốc tế Phụ nữ"}, {30, 4, "Ngày Thống nhất"}, {1, 5, "Quốc tế Lao động"}, {1, 6, "Quốc tế Thiếu nhi"}, {2, 9, "Quốc khánh"}, {20, 10, "Phụ nữ Việt Nam"}, {20, 11, "Nhà giáo Việt Nam"}, {24, 12, "Đêm Giáng sinh"}, {25, 12, "Giáng sinh"}},
        A[] = {{1, 1, "Mùng 1 Tết"}, {2, 1, "Mùng 2 Tết"}, {3, 1, "Mùng 3 Tết"}, {15, 1, "Rằm tháng Giêng"}, {10, 3, "Giỗ Tổ Hùng Vương"}, {15, 4, "Lễ Phật đản"}, {5, 5, "Tết Đoan ngọ"}, {15, 7, "Lễ Vu lan"}, {15, 8, "Tết Trung thu"}, {23, 12, "Ông Công Ông Táo"}};
    for (const auto& x : D) if (x.d == d && x.m == m) return x.t;
    for (const auto& x : A) if (x.d == ad && x.m == am) return x.t;
    if (ad == 15) return am == 12 ? "Rằm tháng Chạp" : "Rằm tháng " + std::to_string(am);
    if (ad == 1) return "Mùng 1 tháng " + std::string(am == 12 ? "Chạp" : am == 1 ? "Giêng" : std::to_string(am));
    return "";
  }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Tháng " + std::to_string(m) + ", " + std::to_string(y), "lich", [this] { const Ngay n = homNay(); if (n.co) { m = n.m; y = n.y; chonNgay = n.d; veLai(); } });
    static const char* T[] = {"T2", "T3", "T4", "T5", "T6", "T7", "CN"}; const auto cx = [](int i) { return 40 + 604 * i / 7; }; const int W = 86;
    for (int i = 0; i < 7; ++i) chu(cx(i), 204, T[i], K30N, DEN, GIUA, W, 56);
    const int j1 = soNgay(1, m, y), so = (m == 12 ? soNgay(1, 1, y + 1) : soNgay(1, m + 1, y)) - j1, dau_ = j1 % 7; const Ngay n = homNay(); const int hang = (dau_ + so + 6) / 7, h = hang > 5 ? 98 : 112;
    for (int d = 1; d <= so; ++d) {
      const int o = dau_ + d - 1, x = cx(o % 7), q = 262 + o / 7 * h; const bool nay = n.co && n.d == d && n.m == m && n.y == y; int ad, am; amLich(d, m, y, ad, am);
      if (nay) tron({x, q, W, h - 4}, 22, DEN); else if (d == chonNgay) tron({x, q, W, h - 4}, 22, KHONG, 3);
      chu(x, q + (h - 90) / 2, std::to_string(d), KieuNet{SS5, 40, 14}, nay ? TRANG : DEN, GIUA, W, 46); chu(x, q + (h - 90) / 2 + 46, ad == 1 || d == 1 ? std::to_string(ad) + "/" + std::to_string(am) : std::to_string(ad), KieuNet{SS5, 30}, nay ? TRANG : DEN, GIUA, W, 36);
      nut({x, q, W, h}, [this, d] { chonNgay = d; veLai(); });
    }
    int q = 262 + 5 * 112 + 30; if (hang > 5) q = 262 + 6 * 98 + 6;
    gach(40, q, 604, 3); int ad, am; amLich(chonNgay, m, y, ad, am); const std::string l = le(chonNgay, m, ad, am);
    chu(40, q + 16, std::string(thuTen((j1 + chonNgay) % 7)) + " " + std::to_string(chonNgay) + ", âm lịch " + std::to_string(ad) + " tháng " + std::to_string(am), K34B, DEN, TRAI, 0, 44);
    std::string d2 = l;
    if (l.empty()) for (int i = 1; i < 40 && d2.empty(); ++i) { int a, b, c, e, f; tuSoNgay(j1 + chonNgay - 1 + i, a, b, c); amLich(a, b, c, e, f); const std::string t = le(a, b, e, f); if (!t.empty()) d2 = t + ": " + chuThuong(thuTen((j1 + chonNgay + i) % 7)) + " " + std::to_string(a) + "/" + std::to_string(b); }
    chu(40, q + 62, catVua(d2, K34, 604), K34, DEN, TRAI, 0, 44);
    nutTo({40, CAO - 152, 294, 112}, "Tháng " + std::to_string(m == 1 ? 12 : m - 1), false, [this] { lat(-1); }, "lui"); nutTo({350, CAO - 152, 294, 112}, "Tháng " + std::to_string(m == 12 ? 1 : m + 1), false, [this] { lat(1); }, "toi", 34, true);
  }
};

// ---------------------------------------------------------------- thời tiết
struct ManTroi : ManHinh {
  const char* ten() override { return "thoitiet"; }
  void menu(MenuMan& m) override { m.ten = "Thời tiết"; m.them("tai", "Lấy mới", [this] { lay(); }); m.them("tim", "Đổi nơi", [this] { doiNoi(); }); if (mang::troi.co) m.muc.push_back(mucGhim("troi")); }
  void lay() { dangLam("Đang lấy thời tiết…"); std::string l; if (!mang::layTroi(l)) bao(l); veLai(); }
  void doiNoi() {
    goChu("Tìm nơi xem thời tiết", "", [this](const std::string& t) {
      if (t.empty()) return; dangLam("Đang tìm “" + t + "”…"); std::string l; auto v = std::make_shared<std::vector<mang::Noi>>(); if (!mang::timNoi(t, *v, l)) { bao(l); return; }
      std::vector<MucChon> ds; for (const auto& n : *v) { MucChon m; m.ten = n.ten; ds.push_back(m); }
      chonMot("Chọn nơi", ds, -1, [this, v](int i) { const auto& n = (*v)[i]; cd.thanhPho = n.ten.substr(0, n.ten.find(',')); cd.viDo = n.vd; cd.kinhDo = n.kd; hoanCaiDat(); lay(); }, "Không thấy nơi nào tên này");
    });
  }
  void ve() override {
    const auto& t = mang::troi; to({0, 0, RONG, CAO}, TRANG); tt(); dauNho(t.co ? t.noi : cd.thanhPho, "tim", [this] { doiNoi(); });
    if (!t.co) { trong_(400, "maynang", "Chưa có thời tiết", "Máy lấy dự báo bảy ngày qua Wi-Fi rồi lưu lại, xem lúc nào cũng được."); }
    else {
      hinh(mang::hinhTroi(t.ma), 40, 216, 240, DEN, 1.3f); chu(300, 216, std::to_string(t.nhiet) + "°", KieuNet{SS3, 250}, DEN, PHAI, 344, 250);
      chu(40, 470, catVua(std::string(mang::chuTroi(t.ma)) + ", ẩm " + std::to_string(t.am) + "%, gió " + std::to_string(t.gio) + " km/h", KieuNet{SS5, 40}, 604), KieuNet{SS5, 40}, DEN, TRAI, 0, 52);
      const int gio = t.luc ? int((t.luc % 86400) / 3600) : 0, ph = t.luc ? int(t.luc % 3600 / 60) : 0; const Ngay n = homNay(); const int cu = n.co && t.luc ? soNgay(n.d, n.m, n.y) - (int(t.luc / 86400) + 2440588) : 0; char b[64]; snprintf(b, sizeof(b), "Lấy lúc %02d:%02d%s", gio, ph, cu == 1 ? " hôm qua" : cu > 1 ? ", đã cũ" : ""); chu(40, 526, b, K30, DEN, TRAI, 0, 40);
      const int j = soNgay(n.d, n.m, n.y); std::vector<mang::NgayTroi> v; for (const auto& x : t.ngay) if (x.j > j || !n.co) v.push_back(x); if (v.size() > 4) v.resize(4);
      int lo = 99, hi = -99; for (const auto& x : v) { lo = std::min(lo, x.thap); hi = std::max(hi, x.cao); } const int kh = std::max(1, hi - lo);
      for (size_t i = 0; i < v.size(); ++i) {
        const int y = 584 + int(i) * 112; chu(40, y, thuTen((v[i].j + 1) % 7), K34B, DEN, TRAI, 0, 110); hinh(mang::hinhTroi(v[i].ma), 206, y + 25, 60);
        const O o{290, y + 47, 190, 16}; tron(o, 8, TRANG, 2); const int a = (v[i].thap - lo) * 190 / kh, c = (v[i].cao - lo) * 190 / kh; tron({o.x + a, o.y, std::max(16, c - a), 16}, 8, DEN);
        chu(490, y, std::to_string(v[i].thap) + " – " + std::to_string(v[i].cao) + "°", K34, DEN, PHAI, 154, 110); gach(40, y + 110, 604, 2);
      }
      if (v.empty()) chu(40, 620, "Dự báo đã hết hạn, bấm Lấy mới.", K34, DEN, TRAI, 0, 44);
    }
    nutTo({40, CAO - 164, 604, 124}, "Lấy mới", true, [this] { lay(); }, "tai");
  }
};

// ---------------------------------------------------------------- thống kê
struct ManThongKe : ManHinh {
  const char* ten() override { return "thongke"; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Thống kê");
    const int nay = phutDoc(0); const std::string s = std::to_string(nay); chu(40, 212, s, KieuNet{SS3, 190}, DEN, TRAI, 0, 172); const int x = 60 + doRong(s, KieuNet{SS3, 190});
    chu(x, 286, "phút hôm nay", K34B, DEN, TRAI, 0, 44); chu(x, 328, nay >= cd.mucTieu ? "Đã đạt mục tiêu " + std::to_string(cd.mucTieu) : "Mục tiêu " + std::to_string(cd.mucTieu) + " phút", K34, DEN, TRAI, 0, 44);
    vach({40, 402, 604, 28}, nay * 1000 / std::max(1, cd.mucTieu));
    KBuoc k; k.ten = "Mục tiêu"; k.so = std::to_string(cd.mucTieu); k.sau = "phút"; k.coSo = 48; k.rongNut = 112; k.coTru = k.coCong = 56; buoc({40, 446, 604, 105}, k, [this](int d) { cd.mucTieu = std::max(5, std::min(240, cd.mucTieu + 5 * (d > 0 ? 1 : -1))); hoanCaiDat(); veLai(); });
    chu(40, 572, "Bảy ngày qua", K30B, DEN, TRAI, 0, 36); int p[7], mx = 1; for (int i = 0; i < 7; ++i) mx = std::max(mx, p[i] = phutDoc(6 - i));
    const Ngay n = homNay(); const int j = soNgay(n.d, n.m, n.y); static const char* T[] = {"T2", "T3", "T4", "T5", "T6", "T7", "CN"};
    for (int i = 0; i < 7; ++i) { const int cx = 40 + i * 88, h = p[i] * 200 / mx; if (h) { tron({cx, 870 - std::max(h, 8), 74, std::max(h, 8)}, 8, i == 6 ? DEN : TRANG, 3, DEN, 3); } chu(cx, 870 - std::max(h, 8) - 42, std::to_string(p[i]), K30N, DEN, GIUA, 74, 36); if (n.co) chu(cx, 878, T[(j - 6 + i) % 7], K30, DEN, GIUA, 74, 34); }
    gach(40, 870, 604, 3); int y = 926; int d = 0;
    for (const Gan& g : gan) { if (g.loai >= L_MP3 || d == 2) continue; ChoDoc c; docCho(g.ma, c); const uint32_t con = c.trang && c.tong ? uint32_t(uint64_t(c.giay) * (c.tong - c.trang) / std::max<uint32_t>(1, c.trang)) / 60 : 0;
      hang(y, 116, g.loai == L_CBZ ? "khung" : "chu", g.ten, c.xong ? "Đã xong, đọc " + std::to_string(c.giay / 60) + " phút" : con ? "Xong sau khoảng " + (con < 60 ? std::to_string(con) + " phút" : std::to_string(con / 60) + " giờ " + std::to_string(con % 60)) : "Đã đọc " + std::to_string(c.giay / 60) + " phút", c.tong ? std::to_string(std::min<uint32_t>(100, (c.trang + 1) * 100 / c.tong)) + "%" : "", [g] { moGanDay(g); }); y += 116; ++d; }
    if (!d) chu(40, 940, "Đọc một cuốn là có số liệu ở đây.", K34, DEN, TRAI, 0, 44);
  }
};

// ---------------------------------------------------------------- tra từ
struct ManTra : ManHinh {
  std::string tu, cau, noi, nghia, nguon; bool coTD = false;
  const char* ten() override { return "tra"; }
  bool trenNen() override { return true; }
  void tra() { std::vector<TuTra> v; if (traTuDien(tu, v)) { coTD = true; nghia.clear(); for (const auto& t : v) nghia += (nghia.empty() ? "" : "\n") + t.nghia; nguon = v[0].bo; luu(); } }
  void hoi() { dangLam("Đang hỏi AI…"); std::string n, l; if (mang::traTu(tu, cau, n, l)) { nghia = n; nguon = "AI trả lời, có thể sai"; coTD = false; luu(); } else bao(l); veLai(); }
  void luu() { std::string n = nghia.substr(0, nghia.find('\n', 1)); if (n.size() < 24) { n = nghia; for (char& c : n) if (c == '\n') c = ' '; } if (n.size() > 160) { size_t e = 160; while (e && (uint8_t(n[e]) & 0xC0) == 0x80) --e; n.resize(e); } if (tu.size() < 60) luuDaTra({tu, n, noi}); }
  void ve() override {
    nut({0, 0, RONG, CAO}, [] { lui(); }); std::vector<std::string> d; const KieuNet k{SS5, 34};
    if (nghia.empty()) nganDong(soTuDien() ? CO_AI ? "Không có trong từ điển trên thẻ. Bấm Hỏi AI để dịch qua Wi-Fi." : "Không có trong từ điển trên thẻ." : "Chưa có từ điển. Chép bộ StarDict vào thư mục TuDien trên thẻ nhớ.", k, 596, 6, d);
    else for (size_t i = 0; i <= nghia.size() && d.size() < 60;) { size_t e = nghia.find('\n', i); if (e == std::string::npos) e = nghia.size(); std::vector<std::string> r; nganDong(nghia.substr(i, e - i), k, 596, 40, r); d.insert(d.end(), r.begin(), r.end()); i = e + 1; }
    const bool nhieu = d.size() > 11; if (nhieu) d.resize(11); const O o = lop(56 + 58 + int(d.size()) * 44 + 50 + 128);
    chu(o.x, o.y, catVua(tu, K44, o.w), K44, DEN, TRAI, 0, 54); for (size_t i = 0; i < d.size(); ++i) chu(o.x, o.y + 62 + int(i) * 44, d[i], k, DEN, TRAI, 0, 44);
    const int y = o.d() - 112; if (!nguon.empty()) chu(o.x, y - 46, catVua(nguon, K30, o.w), K30, DEN, TRAI, 0, 38); const int w = (o.w - 16) / 2;
    if (nhieu) nutTo({o.x, y, w, 112}, "Xem hết", false, [this] { docChu(tu, nghia); }); else nutTo({o.x, y, w, 112}, "Đóng", false, [] { lui(); });
    if (CO_AI) nutTo({o.x + w + 16, y, w, 112}, "Hỏi AI", true, [this] { hoi(); }, "hoi"); else nutTo({o.x + w + 16, y, w, 112}, "Từ đã tra", true, [] { lui(); moTuDien(); }, "dich");
  }
};
void onTu();
struct ManTuDaTra : ManHinh {
  std::vector<DaTra> v; int trang = 0; const char* ten() override { return "tudien"; } void vao() override { v = dsDaTra(); trang = std::min(trang, tong() - 1); } int tong() const { return std::max(1, (int(v.size()) + 4) / 5); }
  void lat(int d) { sangTrang(trang, tong(), d); } bool sang(int d) override { lat(d); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Từ đã tra", "tim", [] { goChu("Tra từ", "", [](const std::string& s) { if (!s.empty()) moTra(s, "", ""); }); });
    if (v.empty()) { trong_(400, "dich", "Chưa tra từ nào", "Lúc đọc, giữ vào một chữ rồi bấm Tra, dịch. Hoặc bấm kính lúp để gõ từ cần tra."); return; }
    for (int i = 0; i < 5 && trang * 5 + i < int(v.size()); ++i) { const int k = trang * 5 + i, y = 204 + i * 142; const DaTra& t = v[k]; chu(40, y + 8, catVua(t.tu, KieuNet{SS7, 40}, 604), KieuNet{SS7, 40}, DEN, TRAI, 0, 48); chu(40, y + 56, catVua(t.nghia, K34, 604), K34, DEN, TRAI, 0, 42); chu(40, y + 98, catVua(t.noi, K30, 604), K30, DEN, TRAI, 0, 34); gach(40, y + 140, 604, 2);
      nut({24, y, 636, 142}, [t] { moTra(t.tu, "", t.noi); }, [this, k] { hoiLai("Bỏ từ này?", v[k].tu, "Bỏ", [this, k] { boDaTra(k); vao(); veLai(); }); }); }
    if (tong() > 1) nutTrang(930, trang, tong(), [this](int p) { trang = p; veLai(); });
    nutTo({40, CAO - 164, 604, 124}, "Ôn " + std::to_string(v.size()) + " từ", true, [] { onTu(); }, "lsu");
  }
};
struct ManOn : ManHinh {
  std::vector<DaTra> v; size_t i = 0; bool mo_ = false; int nho = 0; const char* ten() override { return "on"; }
  ManOn() { v = dsDaTra(); uint32_t h = bayGio() + uint32_t(millis()); for (size_t k = v.size(); k > 1; --k) { h = h * 1664525u + 1013904223u; std::swap(v[k - 1], v[(h >> 8) % k]); } if (v.size() > 20) v.resize(20); }
  void ke(bool n) { nho += n; ++i; mo_ = false; veLai(); }
  bool sang(int d) override { if (i >= v.size()) return false; if (mo_) ke(d > 0); else if (d > 0) { mo_ = true; veLai(); } else bao("Bấm Sau để hiện nghĩa"); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho(i < v.size() ? "Ôn từ " + std::to_string(i + 1) + " / " + std::to_string(v.size()) : "Ôn xong");
    if (i >= v.size()) { trong_(400, "dung2", "Nhớ " + std::to_string(nho) + " trong " + std::to_string(v.size()) + " từ", "Ôn lại vào ngày mai sẽ nhớ lâu hơn."); nutTo({40, CAO - 164, 604, 124}, "Xong", true, [] { lui(); }); return; }
    chu(40, 930, mo_ ? "Phím Sau là đã nhớ, phím Trước là chưa nhớ" : "Phím Sau để hiện nghĩa", K30, DEN, GIUA, 604, 44);
    const O o{40, 220, 604, 640}; tron(o, 36, TRANG, 4); chuNhieu(70, 400, v[i].tu, KieuNet{SS7, 72}, 544, 84, 2, GIUA); chu(70, 780, catVua(v[i].noi, K30, 544), K30, DEN, GIUA, 544, 40);
    if (mo_) { chuNhieu(70, 580, v[i].nghia, KieuNet{SS5, 38}, 544, 48, 4, GIUA); nutTo({40, CAO - 164, 294, 124}, "Chưa nhớ", false, [this] { ke(false); }); nutTo({350, CAO - 164, 294, 124}, "Đã nhớ", true, [this] { ke(true); }); } else { nut(o, [this] { mo_ = true; veLai(); }); nutTo({40, CAO - 164, 604, 124}, "Hiện nghĩa", true, [this] { mo_ = true; veLai(); }); }
  }
};

void onTu() { kg::mo(new ManOn); }

// ---------------------------------------------------------------- hỏi AI
struct ManHoiAi : ManHinh {
  std::string ve_, doan_; std::vector<mang::Luot> ds; int trang = 0; std::vector<std::string> d; bool thu_ = false; Khoi pcm; int n = 0; unsigned long dau_ = 0;
  const char* ten() override { return "hoi"; } bool thucLau() override { return thu_; } ~ManHoiAi() override { if (thu_) loa::thuTat(); }
  void xep() { d.clear(); trang = 0; if (ds.size() < 2) return; const std::string& t = ds.back().chu; for (size_t i = 0; i <= t.size();) { size_t e = t.find('\n', i); if (e == std::string::npos) e = t.size(); std::string l = t.substr(i, e - i); for (size_t p; (p = l.find("**")) != std::string::npos;) l.erase(p, 2); while (!l.empty() && l[0] == '#') l.erase(0, 1); if (!l.empty()) { std::vector<std::string> r; nganDong(l, KieuNet{LT, 38}, 604, 100, r); d.insert(d.end(), r.begin(), r.end()); } i = e + 1; } }
  void hoi(const std::string& q) {
    if (q.empty()) return; ds.push_back({true, q}); d.clear(); veNgay(); dangLam("Đang hỏi AI…"); std::string dap, l;
    if (mang::hoiAi(ds, ve_.empty() ? doan_ : "Đang đọc: " + ve_ + (doan_.empty() ? "" : "\nĐoạn đang xem: " + doan_), dap, l)) { ds.push_back({false, dap}); xep(); veLai(); }
    else { ds.pop_back(); xep(); veLai(); if (l.find("khoá") != std::string::npos) hoiLai("Chưa có khoá AI", l, "Nhập khoá", [] { moCaiDatMang(); }); else bao(l); }
  }
  bool phim(Phim p, bool giu) override { if (p == Phim::MENU) { if (thu_) xongThu(); else if (giu) batThu(); return true; } if (p == Phim::TRUOC || p == Phim::SAU) { latT(p == Phim::SAU ? 1 : -1); return true; } return false; }
  static constexpr int N = 11; int tong() const { return std::max(1, (int(d.size()) + N - 1) / N); } void latT(int k) { const int t = std::max(0, std::min(tong() - 1, trang + k)); if (t != trang) { trang = t; veLai(); } } bool vuot(int h) override { latT(h == 0 || h == 2 ? 1 : -1); return true; }
  void batThu() { if (nghe::co()) nghe::tat(); std::string l; dangLam("Đang mở micro…"); if (!pcm.cap(size_t(loa::TAN_SO) * 2 * 30) || !loa::thuMo(&l)) { pcm.tra(); bao(l.empty() ? "Máy thiếu bộ nhớ để thu" : l); return; } thu_ = true; n = 0; dau_ = millis(); veLai(); }
  void nhip() override { if (!thu_) return; danhThuc_(); auto* p = reinterpret_cast<int16_t*>(pcm.p); const int max = loa::TAN_SO * 30; if (n < max) { const int k = loa::thu(p + n, std::min(1600, max - n)); if (k > 0) n += k; } if (n >= max) xongThu(); }
  void danhThuc_();
  void xongThu() {
    thu_ = false; loa::thuTat(); if (n < loa::TAN_SO / 2) { pcm.tra(); bao("Chưa nghe thấy gì, thử lại"); return; }
    std::string w(44, 0); const uint32_t sz = uint32_t(n) * 2; const auto g4 = [&](int i, uint32_t v) { memcpy(&w[i], &v, 4); }; const auto g2 = [&](int i, uint16_t v) { memcpy(&w[i], &v, 2); };
    memcpy(&w[0], "RIFF", 4); g4(4, sz + 36); memcpy(&w[8], "WAVEfmt ", 8); g4(16, 16); g2(20, 1); g2(22, 1); g4(24, loa::TAN_SO); g4(28, loa::TAN_SO * 2); g2(32, 2); g2(34, 16); memcpy(&w[36], "data", 4); g4(40, sz);
    HalFile f; bool ok = Storage.openFileForWrite("HOI", "/.may/tam/hoi.wav", f) && f.write(reinterpret_cast<const uint8_t*>(w.data()), 44) == 44; for (uint32_t i = 0; ok && i < sz; i += 16384) { const uint32_t k = std::min<uint32_t>(16384, sz - i); ok = f.write(pcm.p + i, k) == k; } f.close(); pcm.tra();
    if (!ok) { bao("Không ghi được tiếng ra thẻ"); return; } dangLam("Đang nghe câu hỏi…"); std::string c, l; if (!mang::ngheAi("/.may/tam/hoi.wav", c, l)) { bao(l); return; } hoi(c);
  }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Hỏi AI", ds.empty() ? nullptr : "rac", [this] { ds.clear(); xep(); veLai(); }); int y = 208;
    if (!ve_.empty()) { hinh("chu", 40, y, 40); chu(92, y - 4, catVua("Về: " + ve_, K30, 550), K30, DEN, TRAI, 0, 48); y += 58; }
    if (thu_) { hinh("mic", 252, 420, 180, DEN, 1.4f); chu(40, 640, "Đang nghe bạn nói…", K44, DEN, GIUA, 604, 60); chu(40, 710, "Bấm phím Menu khi nói xong, tối đa 30 giây", K34, DEN, GIUA, 604, 44); nutTo({40, CAO - 172, 604, 132}, "Nói xong", true, [this] { xongThu(); }, nullptr, 40); return; }
    if (ds.empty()) { trong_(y + 130, "hoi", "Hỏi điều gì cũng được", doan_.empty() ? "Gõ câu hỏi, hoặc giữ phím Menu rồi nói. Câu hỏi gửi qua Wi-Fi tới dịch vụ AI bạn chọn." : "Đoạn vừa chọn được gửi kèm câu hỏi."); if (!doan_.empty()) { nutTo({40, 700, 604, 112}, "Giải thích đoạn này", false, [this] { hoi("Giải thích đoạn này thật dễ hiểu"); }); nutTo({40, 828, 604, 112}, "Tóm tắt đoạn này", false, [this] { hoi("Tóm tắt đoạn này trong hai ba câu"); }); } }
    else {
      std::string q; for (const auto& l : ds) if (l.toi) q = l.chu; std::vector<std::string> r; const KieuNet kq{SS5, 38}; nganDong(q, kq, 464, 3, r); int w = 0; for (const auto& s : r) w = std::max(w, doRong(s, kq)); const O o{644 - w - 56, y, w + 56, int(r.size()) * 48 + 44}; tron(o, 34, DEN, 0, DEN, 11); tron({o.p() - 40, o.d() - 40, 40, 40}, 8, DEN); for (size_t i = 0; i < r.size(); ++i) chu(o.x + 28, y + 22 + int(i) * 48, r[i], kq, TRANG, TRAI, 0, 48);
      y = o.d() + 24; const int con = std::min(N, (CAO - 172 - 24 - (tong() > 1 ? 121 : 0) - y) / 54); for (int i = 0; i < con && trang * N + i < int(d.size()); ++i) chu(40, y + i * 54, d[trang * N + i], KieuNet{LT, 38}, DEN, TRAI, 0, 54);
      nutTrang(CAO - 172 - 121, trang, tong(), [this](int p) { trang = p; veLai(); });
    }
    const int yy = CAO - 172; const O a{cd.trai ? 512 : 40, yy, 132, 132}, b{cd.trai ? 40 : 188, yy, 456, 132}; tron(a, 28, TRANG, 3); hinh("phim", a.x + 36, a.y + 36, 60); nut(a, [this] { goChu("Câu hỏi", "", [this](const std::string& s) { hoi(s); }); }); nutTo(b, "Nói câu hỏi", true, [this] { batThu(); }, "mic", 40);
  }
};
void ManHoiAi::danhThuc_() { danhThuc(); }
}  // namespace

void moCongCu() { mo(new ManCongCu); }
void moMayTinh() { mo(new ManMayTinh); }
void moLich() { mo(new ManLich); }
void moThoiTiet() { mo(new ManTroi); if (!mang::troi.co && mang::dangNoi()) static_cast<ManTroi*>(tren())->lay(); }
void moThongKe() { mo(new ManThongKe); }
void moTuDien() { mo(new ManTuDaTra); }
std::string tenLe(int d, int m, int ad, int am) { return ManLich::le(d, m, ad, am); }
void moTra(const std::string& t, const std::string& c, const std::string& n) { auto* m = new ManTra; m->tu = t; m->cau = c; m->noi = n; dangLam("Đang tra…"); m->tra(); mo(m); }
void moHoi(const std::string& v, const std::string& d) { if (tren() && !strcmp(tren()->ten(), "hoi")) return; auto* m = new ManHoiAi; m->ve_ = v; m->doan_ = d; mo(m); }
}  // namespace kg
