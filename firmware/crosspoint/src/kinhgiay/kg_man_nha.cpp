// Bốn ô thông tin ở màn chính: mỗi ô một điều cần biết, bấm là vào chỗ dùng, giữ để đổi ô.
#include <ArduinoJson.h>

#include <algorithm>

#include "kg_app.h"
#include "kg_mang.h"
#include "kg_nghe.h"

namespace kg {
void moGanDay(const Gan& g);
std::string tenLe(int d, int m, int ad, int am);
std::string dongCho(const Gan& g);

namespace {
struct Tin { std::string chinh, phu; int phan = -1; Viec v; };  // phan: phần nghìn cho vạch tiến độ
const Gan* ganDoc() { for (const Gan& g : gan) if (g.loai < L_MP3) return &g; return nullptr; }

Tin docTiep() {
  const Gan* g = ganDoc();
  if (!g) return {"Chọn sách", "Mở tủ sách", -1, [] { moDoc(); }};
  const Gan x = *g;
  return {x.ten, dongCho(x), -1, [x] { moGanDay(x); }};
}
Tin viecCan() {
  std::string s, dau; int con = 0, tong = 0;
  JsonDocument j;
  if (docTep("/.may/congcu/Việc cần làm.json", s, 200000) && !deserializeJson(j, s)) {
    const std::string v = j["viec"] | std::string();
    for (size_t i = 0; i < v.size();) { size_t e = v.find('\n', i); if (e == std::string::npos) e = v.size(); if (e > i) { ++tong; if (v[i] == '0') { if (!con++) dau = v.substr(i + 1, e - i - 1); } } i = e + 1; }
  }
  const Viec mo_ = [] { chayMuc("lua:Việc cần làm"); };
  if (!tong) return {"Chưa có việc", "Bấm để thêm", -1, mo_};
  if (!con) return {"Xong hết rồi", std::to_string(tong) + " việc đã xong", -1, mo_};
  return {dau, con > 1 ? "Còn " + std::to_string(con) + " việc" : "Việc cuối cùng", -1, mo_};
}
Tin sapToi() {
  const Viec v = [] { moLich(); };
  const Ngay n = homNay();
  if (!n.co) return {"Chưa có ngày giờ", "Nối Wi-Fi để lấy", -1, v};
  const int j0 = soNgay(n.d, n.m, n.y);
  for (int k = 0; k < 40; ++k) {
    int d, m, y, ad, am; tuSoNgay(j0 + k, d, m, y); amLich(d, m, y, ad, am);
    const std::string t = tenLe(d, m, ad, am);
    if (t.empty()) continue;
    const std::string ng = std::to_string(d) + "/" + std::to_string(m);
    return {t, k == 0 ? "Hôm nay" : k == 1 ? "Ngày mai, " + ng : "Còn " + std::to_string(k) + " ngày, " + ng, -1, v};
  }
  return {"Không có gì", "", -1, v};
}
Tin homNayDoc() {
  const int p = phutDoc(0); int lien = 0;
  for (int i = p > 0 ? 0 : 1; i < 400 && phutDoc(i) > 0; ++i) ++lien;
  return {std::to_string(p) + " / " + std::to_string(cd.mucTieu) + " phút", lien > 1 ? "Liền " + std::to_string(lien) + " ngày" : p >= cd.mucTieu ? "Đủ mục tiêu" : "Mục tiêu mỗi ngày", std::min(1000, p * 1000 / std::max(1, cd.mucTieu)), [] { moThongKe(); }};
}
Tin ngheTiep() {
  const Viec v = [] { moNgheMan(); };
  if (nghe::co()) return {nghe::ten(), nghe::dangPhat() ? "Đang phát" : "Đang dừng", -1, v};
  for (const Gan& g : gan) if (g.loai == L_MP3 || g.loai == L_WAV) return {g.ten, "Nghe tiếp", -1, v};
  return {"Chọn bài nghe", std::to_string(tv.nghe.size()) + " mục trên thẻ", -1, v};
}
Tin ngayMai() {
  const Viec v = [] { moThoiTiet(); };
  const Ngay n = homNay();
  if (n.co) { const int j = soNgay(n.d, n.m, n.y) + 1; for (const auto& q : mang::troi.ngay) if (q.j == j) return {std::to_string(q.thap) + " – " + std::to_string(q.cao) + "°", std::string(mang::chuTroi(q.ma)) + ", mưa " + std::to_string(q.mua) + "%", -1, v}; }
  return {"Chưa có dự báo", "Bấm để lấy", -1, v};
}
Tin theNhanh() {
  std::vector<MucTM> v; lietKe(THENHANH, v); int n = 0;
  for (const auto& m : v) if (!m.thuMuc && m.ten[0] != '.') ++n;
  return {n ? std::to_string(n) + " thẻ" : "Chưa có thẻ", "QR, danh thiếp, thẻ", -1, [] { moThenhanh(); }};
}
Tin pinMay() {
  const int p = pinPt();
  return {p < 0 ? "Không đọc được" : std::to_string(p) + "%", pinSac() ? "Đang cắm cáp" : p < 0 ? "" : "Đọc khoảng " + std::to_string(std::max(1, p * 32 / 100)) + " giờ", p < 0 ? -1 : p * 10, [] { moCaiDatPin(); }};
}
const struct O1 { const char *ma, *hinh, *ten, *mo; Tin (*lay)(); } LOAI_O[] = {
    {"doctiep", "sach", "Đọc tiếp", "Cuốn đang đọc và chỗ đang đọc", docTiep}, {"viec", "viec", "Việc cần làm", "Việc đầu tiên chưa xong", viecCan},
    {"sapden", "lich", "Sắp tới", "Ngày lễ, rằm, mùng một", sapToi}, {"homnay", "cot", "Đọc hôm nay", "Số phút so với mục tiêu", homNayDoc},
    {"nghe", "nghe", "Đang nghe", "Bài hoặc sách nói gần nhất", ngheTiep}, {"mai", "maynang", "Ngày mai", "Dự báo thời tiết", ngayMai},
    {"the", "thecc", "Thẻ nhanh", "Số thẻ đang có", theNhanh}, {"pin", "pin", "Pin", "Phần trăm và số giờ đọc", pinMay}};
const O1* timO(const std::string& m) { for (const O1& o : LOAI_O) if (m == o.ma) return &o; return nullptr; }
std::vector<std::string> bonO() { std::vector<std::string> r; size_t i = 0; while (r.size() < 4 && i <= cd.oNha.size()) { size_t e = cd.oNha.find(',', i); if (e == std::string::npos) e = cd.oNha.size(); r.push_back(cd.oNha.substr(i, e - i)); i = e + 1; } static const char* MD[4] = {"doctiep", "viec", "sapden", "homnay"}; for (int k = 0; k < 4; ++k) { if (k >= int(r.size())) r.push_back(MD[k]); else if (!timO(r[k])) r[k] = MD[k]; } return r; }
Tin nho[4]; std::string maNho[4]; bool coNho = false;

void doiO(int i) {
  std::vector<MucChon> v; int x = -1; const auto o = bonO();
  for (const O1& l : LOAI_O) { MucChon c; c.ten = l.ten; c.phu = l.mo; c.hinh = l.hinh; if (o[i] == l.ma) x = int(v.size()); v.push_back(c); }
  chonMot("Ô " + std::to_string(i + 1) + " ở màn chính", v, x, [i, o](int k) { auto m = o; m[i] = LOAI_O[k].ma; cd.oNha = m[0] + "," + m[1] + "," + m[2] + "," + m[3]; hoanCaiDat(); layONha(); veLaiKieuMan(); });
}
struct ManONha : ManHinh {
  const char* ten() override { return "onha"; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Ô thông tin"); chu(40, 206, "Bốn ô nằm giữa màn chính", K30, DEN, TRAI, 0, 44);
    static const char* CHO[4] = {"Trên trái", "Trên phải", "Dưới trái", "Dưới phải"}; const auto o = bonO();
    for (int i = 0; i < 4; ++i) { const O1* l = timO(o[i]); hang(256 + i * 126, 126, l->hinh, l->ten, CHO[i], "", [i] { doiO(i); }); }
    chuNhieu(40, 790, "Ở màn chính, giữ tay vào một ô cũng đổi được ô đó.", K34, 604, 46, 2);
  }
};
}  // namespace

void layONha() { const auto o = bonO(); for (int i = 0; i < 4; ++i) { maNho[i] = o[i]; nho[i] = timO(o[i])->lay(); } coNho = true; }
void veONha() {
  if (!coNho) layONha();
  for (int i = 0; i < 4; ++i) {
    const O o{40 + (i & 1) * 310, 638 + (i >> 1) * 167, 294, 151};
    const O1* l = timO(maNho[i]); const Tin& t = nho[i];
    kinh(o, 32, cd.giay);
    hinh(l->hinh, o.x + 20, o.y + 14, 40, DEN, 2.2f);
    chu(o.x + 70, o.y + 14, catVua(l->ten, K30B, 208), K30B, DEN, TRAI, 0, 40);
    KieuNet kc{SS7, 38}; for (uint8_t c : {uint8_t(34), uint8_t(30)}) if (doRong(t.chinh, kc) > 256) kc.co = c;  // tên dài thì thu cỡ rồi mới cắt
    const bool v2 = t.phan >= 0;
    chu(o.x + 20, o.y + (v2 ? 50 : 55), catVua(t.chinh, kc, 256), kc, DEN, TRAI, 0, 48);
    if (v2) vach({o.x + 20, o.y + 99, 254, 10}, t.phan);
    chu(o.x + 20, o.y + (v2 ? 111 : 103), catVua(t.phu, K30, 256), K30, DEN, TRAI, 0, v2 ? 34 : 38);
    const Viec v = t.v; nut(o, v, [i] { doiO(i); });
  }
}
// ---- Nội dung ghim lên màn chờ. Công cụ Lua tự đưa chữ qua may.ghim(); riêng Việc cần làm thì đọc thẳng danh sách việc.
bool chuGhim(std::string& ten, std::vector<std::string>& r, int toiDa) {
  r.clear(); const std::string& m = cd.ghimCho; if (m.empty()) return false;
  const Ngay n = homNay();
  if (m == "lich") {
    ten = "Sắp tới"; if (!n.co) return false; const int j0 = soNgay(n.d, n.m, n.y);
    for (int k = 0; k < 60 && int(r.size()) < std::min(3, toiDa); ++k) { int d, t, y, ad, am; tuSoNgay(j0 + k, d, t, y); amLich(d, t, y, ad, am); const std::string s = tenLe(d, t, ad, am); if (!s.empty()) r.push_back((k == 0 ? "Hôm nay" : k == 1 ? "Ngày mai" : std::to_string(d) + "/" + std::to_string(t)) + ": " + s); }
    return !r.empty();
  }
  if (m == "troi") {
    using mang::troi; if (!troi.co || !n.co) return false; ten = "Thời tiết " + troi.noi; const int j = soNgay(n.d, n.m, n.y);
    for (const auto& q : troi.ngay) if (q.j >= j && q.j < j + 3 && int(r.size()) < toiDa) r.push_back(std::string(q.j == j ? "Hôm nay" : q.j == j + 1 ? "Ngày mai" : thuTen((q.j + 1) % 7)) + ": " + std::to_string(q.thap) + " – " + std::to_string(q.cao) + "°, " + chuThuong(mang::chuTroi(q.ma)) + ", mưa " + std::to_string(q.mua) + "%");
    return !r.empty();
  }
  if (m.compare(0, 4, "lua:")) return false;
  ten = m.substr(4); std::string s; JsonDocument j; if (!docTep("/.may/congcu/" + ten + ".json", s, 200000) || deserializeJson(j, s)) return false;
  const bool viec = j["ghim"].isNull(); const std::string v = viec ? j["viec"] | std::string() : j["ghim"] | std::string(); int con = 0;
  for (size_t i = 0; i < v.size();) { size_t e = v.find('\n', i); if (e == std::string::npos) e = v.size(); if (e > i && (!viec || v[i] == '0')) { ++con; if (int(r.size()) < toiDa) r.push_back(viec ? "– " + v.substr(i + 1, e - i - 1) : v.substr(i, e - i)); } i = e + 1; }
  if (viec && con > int(r.size()) && !r.empty()) r.back() = "và " + std::to_string(con - int(r.size()) + 1) + " việc nữa";
  if (viec && !con) { if (v.empty()) return false; r.push_back("Xong hết rồi"); }
  return !r.empty();
}
void ghim(const std::string& ma) { cd.ghimCho = ma; hoanCaiDat(); bao(ma.empty() ? "Đã bỏ ghim" : "Đã ghim, tắt màn là thấy. Ai cầm máy cũng đọc được"); }
MucMenu mucGhim(const std::string& ma) { const bool co = cd.ghimCho == ma; return {"ghim", co ? "Bỏ ghim" : "Ghim màn chờ", [ma, co] { ghim(co ? "" : ma); }}; }
void moONha() { mo(new ManONha); }
}  // namespace kg
