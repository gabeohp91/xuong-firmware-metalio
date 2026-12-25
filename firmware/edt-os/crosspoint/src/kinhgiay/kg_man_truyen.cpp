// Tab Đọc, kho truyện, vé truyện, màn đọc truyện tranh.
#include <Arduino.h>
#include <Logging.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <list>
#include <mutex>

#include "kg_app.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#include "kg_truyen.h"

namespace kg {
void moGanDay(const Gan& g) { if (!conTep(g)) { layONha(); veLaiKieuMan(); bao("Cuốn này không còn trên thẻ, đã bỏ khỏi danh sách"); return; } if (g.loai == L_CBZ) moTapTruyen(g.duong); else moTaiLieu(g.duong); }
static int boCua(const std::string& duong, int* tap = nullptr) { for (size_t i = 0; i < tv.truyen.size(); ++i) for (size_t j = 0; j < tv.truyen[i].tap.size(); ++j) if (tv.truyen[i].tap[j].duong == duong) { if (tap) *tap = int(j); return int(i); } return -1; }
static const Gan* ganCuaBo(const Bo& b) { for (const Gan& g : gan) for (const Tep& t : b.tap) if (t.duong == g.duong) return &g; return nullptr; }
static std::vector<int> xepMoiDoc(const std::vector<Bo>& v) {
  std::vector<std::pair<int, int>> x;
  for (size_t i = 0; i < v.size(); ++i) { int h = 9999; for (size_t g = 0; g < gan.size() && h == 9999; ++g) for (const Tep& t : v[i].tap) if (t.duong == gan[g].duong) { h = int(g); break; } x.push_back({h, int(i)}); }
  std::stable_sort(x.begin(), x.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  std::vector<int> r; for (const auto& a : x) r.push_back(a.second); return r;
}
std::string tapHien(const Bo& b, int t) {
  if (b.tap.size() <= 1) return tenHien(tenDep(b.tap.empty() ? b.ten : b.tap[t].duong));
  return b.ten + ", tập " + std::to_string(t + 1);
}
static std::string dongTL(const Bo& b) {
  ChoDoc c;
  const char* n = tenLoai(b.tap[0].loai); (void)n;
  if (!docCho(b.tap[0].ma, c) || !c.tong) return "Chưa đọc, " + coVN(b.tap[0].co);
  if (c.xong) return "Đã đọc xong";
  return "Trang " + std::to_string(c.trang + 1) + " / " + std::to_string(c.tong);
}
void timMoiThu() {
  goChu("Tìm truyện, tài liệu, bài nghe", "", [](const std::string& q0) {
    const std::string q = boDau(q0); if (q.empty()) return;
    auto kq = std::make_shared<std::vector<std::pair<int, int>>>(); std::vector<MucChon> ds;
    const std::vector<Bo>* v[3] = {&tv.truyen, &tv.taiLieu, &tv.nghe}; const char* h[3] = {"khung", "chu", "nghe"};
    for (int l = 0; l < 3; ++l) for (size_t i = 0; i < v[l]->size(); ++i) { const Bo& b = (*v[l])[i]; if (boDau(b.ten).find(q) == std::string::npos) continue; MucChon m; m.ten = b.ten; m.hinh = h[l]; m.phu = l == 1 ? dongTL(b) : std::to_string(b.tap.size()) + (l ? " chương" : " tập"); ds.push_back(m); kq->push_back({l, int(i)}); }
    chonMot("Tìm “" + q0 + "”", ds, -1, [kq](int i) {
      const auto [l, k] = (*kq)[i];
      if (l == 0) { if (tv.truyen[k].tap.size() == 1) moTapTruyen(tv.truyen[k].tap[0].duong); else moVe(k); }
      else if (l == 1) moTaiLieu(tv.taiLieu[k].tap[0].duong); else moTepBatKy(tv.nghe[k].tap[0].duong);
    }, "Không thấy tên nào khớp");
  });
}

// Menu của một cuốn: mở bằng cách giữ tay vào cuốn đó, hoặc phím Menu khi nó đang ở giữa màn.
static void menuCuon(MenuMan& m, const std::string& d, const std::string& ten, bool tranh, const std::vector<std::string>& tep, Viec sau) {
  m.ten = ten; const Gan* g = nullptr; for (const Gan& x : gan) for (const auto& t : tep) if (!g && x.duong == t) g = &x;
  m.phu = g ? (g->tong ? "Đang đọc trang " + std::to_string(g->trang + 1) : "Mới mở gần đây") : tep.size() > 1 ? std::to_string(tep.size()) + " tập" : "Chưa đọc";
  if (!tranh) { m.them("sach", "Mở đọc", [d] { moTaiLieu(d); }); m.them("nghe", "Nghe đọc", [d] { moNgheTaiLieu(d); }); }
  else { const int b = boCua(tep[0]); if (b >= 0) m.them("the", "Vé truyện", [b] { moVe(b); }); }
  const std::string goc = tep.size() > 1 ? thuMucCha(tep[0]) : tep[0];
  m.them("thumuc", "Tệp, đổi tên", [goc] { moTep(goc); });
  if (g) m.them("lsu", "Bỏ gần đây", [tep, sau] { for (const auto& t : tep) boGan(t); sau(); bao("Đã bỏ khỏi danh sách gần đây"); });
  if (trongKhoa(tep[0])) m.them("khoa", "Đã khoá", moKhoaTruyen); else m.them("khoa", "Khoá", [goc, sau] { khoaMuc(goc, [sau] { sau(); bao("Đã khoá"); }); });
  m.them("rac", "Xoá", [ten, tep, sau] { xoaTep(ten, tep, sau); });
}
static std::vector<std::string> tepCua(const Bo& b) { std::vector<std::string> r; for (const Tep& t : b.tap) r.push_back(t.duong); return r; }
static void menuThuVien(MenuMan& m) {
  m.them("tim", "Tìm", [] { timMoiThu(); }); m.them("tai", "Nhận tệp", moNhanTep); m.them("sachman", "Quét thẻ", quetLaiThe);
  m.them("phong", "Chữ", moCaiDatChu); m.them("rac", "Thùng rác", moRac); m.them("don", "Dọn dữ liệu", moDonDep);
}

static std::string tapNgan(const Bo& b, const std::string& d) { for (size_t i = 0; i < b.tap.size(); ++i) if (b.tap[i].duong == d) return "tập " + std::to_string(i + 1); return "tập 1"; }
namespace {
struct ManDocTab : ManHinh {
  int tab, i = 0, trang = 0; std::vector<int> x;
  std::vector<Bo> tat;  // mục Tất cả: truyện và tài liệu trộn chung
  explicit ManDocTab(int t) : tab(t) {}
  const char* ten() override { return tab == 2 ? "tatca" : tab ? "tailieu" : "doc"; }
  void vao() override {
    tat.clear(); if (tab == 2) { tat = tv.truyen; tat.insert(tat.end(), tv.taiLieu.begin(), tv.taiLieu.end()); std::stable_sort(tat.begin(), tat.end(), xepBo); }
    x = xepMoiDoc(tab == 2 ? tat : tab ? tv.taiLieu : tv.truyen); i = std::min<int>(i, std::max<int>(0, int(x.size()) - 1)); trang = std::min(trang, std::max(0, tong() - 1)); }
  void menu(MenuMan& m) override {
    if (tab || x.empty()) { m.ten = "Tủ sách"; if (!x.empty()) m.phu = "Giữ tay vào một cuốn thì ra menu của cuốn đó"; menuThuVien(m); return; }
    const Bo& b = tv.truyen[x[i]]; menuCuon(m, b.tap[0].duong, b.ten, true, tepCua(b), [this] { vao(); veLai(); });
    m.them("tim", "Tìm", [] { timMoiThu(); }); m.them("sachman", "Quét thẻ", quetLaiThe);
  }
  void giuCuon(const Bo& b, bool tranh) { MenuMan m; menuCuon(m, b.tap[0].duong, b.ten, tranh, tepCua(b), [this] { vao(); veLai(); }); moMenu(std::move(m)); }
  int moi() const { return x.size() > 5 ? 4 : 5; }
  int tong() const { return std::max(1, (int(x.size()) + moi() - 1) / moi()); }
  void lat(int d) {
    if (tab) sangTrang(trang, tong(), d); else if (!x.empty()) sangTrang(i, int(x.size()), d, "bộ");
  }
  bool sang(int d) override { lat(d); return true; }
  void ve() override {
    to({0, 0, MAN_W, MAN_H}, TRANG);
    tt(); dau("Đọc", "tim", [] { timMoiThu(); });
    { const int kx = cd.trai ? 539 : 418; nutTron(kx, 88, "khoa", [] { bamOKhoa(); }); if (coKhoa() && dangMoKhoa()) { hinhTron(kx + 52, 140, 52, DEN); hinh("khoa", kx + 26, 114, 52, TRANG); } }  // nền đen: phần khoá đang mở
    chon({40, 208, 604, 112}, {"Tranh", "Chữ", "Tất cả"}, tab, [this](int t) { if (t == tab) return; tab = t; trang = i = 0; cd.docTab = t; hoanCaiDat(); vao(); veLai(); }, {"khung", "chu", "sach"});
    if (tab) veTaiLieu(); else veTruyen();
    duoi(0);
  }
  void veTruyen() {
    if (x.empty()) { trong_(430, "khung", "Chưa có truyện", "Chép tệp .cbz vào thư mục Truyen trên thẻ nhớ, hoặc gửi từ điện thoại qua Nhận tệp."); nutTo({152, 860, 380, 112}, "Nhận tệp", true, [] { moNhanTep(); }, "tai"); return; }
    static const int S[5] = {-2, 2, -1, 1, 0};
    for (int v : S) {
      const int k = i + v; if (k < 0 || k >= int(x.size())) continue;
      const Bo& b = tv.truyen[x[k]]; const Anh* a = biaBo(b);
      O o;
      if (!v) {
        o = {192, 362, BIA_W, BIA_H};
        if (a) ganAnh(*a, o, true, 6); else { tron(o, 6, TRANG); hinh("khung", o.x + 90, o.y + 150, 120); }
        tron(o, 6, KHONG, 3); boBongDuoi(o.x, o.y + o.h, o.w, o.h, 36);
        const Gan* g = ganCuaBo(b); const Bo bb = b; const std::string d = g ? g->duong : b.tap[0].duong;
        nut(o, [d] { moTapTruyen(d); }); (void)bb;
      } else {
        const bool xa = abs(v) == 2; int t = xa ? 561 : 449, p = xa ? 776 : 640, ct = xa ? 329 : 337, cp = xa ? 419 : 433;
        if (v < 0) { const int q = MAN_W - t; t = MAN_W - p; p = q; std::swap(ct, cp); }
        if (a) biaNghieng(*a, t, p, ct, cp, 578); else { Anh r; if (r.cap(60, 86)) { memset(r.d.p, 255, r.d.n); biaNghieng(r, t, p, ct, cp, 578); } }
        o = {std::max(0, t), 362, std::min(MAN_W, p) - std::max(0, t), 430}; nut(o, [this, v] { lat(v); });
      }
    }
    // vùng chạm bìa giữa phải nằm trên cùng
    const Bo& b = tv.truyen[x[i]]; const Gan* g = ganCuaBo(b); int tap = 0;
    const std::string d = g ? g->duong : b.tap[0].duong; boCua(d, &tap);
    nut({192, 362, BIA_W, BIA_H}, [d] { moTapTruyen(d); }, [this] { giuCuon(tv.truyen[x[i]], true); });
    chu(40, 834, catVua(tapHien(b, tap), K44, 604), K44, DEN, GIUA, 604, 54);
    vach({132, 902, 420, 16}, g && g->tong ? int((g->trang + 1) * 1000 / g->tong) : 0);
    const int y = 938, w2 = 370, w1 = 218;
    const O k{cd.trai ? 40 + w2 + 16 : 40, y, w1, 112}, m{cd.trai ? 40 : 40 + w1 + 16, y, w2, 112};
    nutTo(k, "Kho " + std::to_string(tv.truyen.size()) + " bộ", false, [] { moKho(); });
    nutTo(m, g && g->tong ? "Đọc tiếp trang " + std::to_string(g->trang + 1) : "Mở đọc", true, [d] { moTapTruyen(d); });
  }
  void veTaiLieu() {
    if (x.empty()) { trong_(430, tab == 2 ? "sach" : "chu", tab == 2 ? "Chưa có gì để đọc" : "Chưa có truyện chữ, tài liệu", tab == 2 ? "Chép CBZ, EPUB, PDF, DOCX hoặc TXT vào thẻ nhớ, máy tự xếp vào Tranh hay Chữ." : "Chép tệp EPUB, PDF, DOCX hoặc TXT vào thẻ nhớ, hoặc gửi qua Nhận tệp."); nutTo({152, 860, 380, 112}, "Nhận tệp", true, [] { moNhanTep(); }, "tai"); return; }
    for (int k = 0; k < moi() && trang * moi() + k < int(x.size()); ++k) {
      const Bo& b = (tab == 2 ? tat : tv.taiLieu)[x[trang * moi() + k]]; const int y = 334 + k * 141; const Loai l = b.tap[0].loai; const bool tranh = l == L_CBZ;
      const O o{40, y + 14, 92, 112}; const Anh* a = tab == 2 && (tranh || l == L_EPUB) ? biaBo(b) : nullptr;
      if (a) { ganAnh(*a, o, true, 4, .2f); tron(o, 4, KHONG, 3); }
      else {
        tron(o, 4, TRANG, 3, DEN, 13); tron(o, 26, KHONG, 0);
        // góc gấp của tờ giấy
        to({o.p() - 26, o.y, 26, 26}, TRANG); doan(o.p() - 26, o.y + 1.5f, o.p() - 1.5f, o.y + 26, 3, DEN); doan(o.p() - 25, o.y, o.p() - 25, o.y + 25, 3, DEN); doan(o.p() - 26, o.y + 25, o.p(), o.y + 25, 3, DEN);
        to({o.x, o.d() - 38, o.w, 38}, DEN); chu(o.x, o.d() - 38, tenLoai(l), K30B, TRANG, GIUA, o.w, 38);
      }
      const int w = tranh ? 488 : 372;
      chu(156, y + 28, catVua(b.ten, K34B, w), K34B, DEN, TRAI, 0, 46);
      const Gan* g = tranh ? ganCuaBo(b) : nullptr;
      chu(156, y + 74, catVua(!tranh ? dongTL(b) : g && g->tong ? "Tranh, " + (b.tap.size() > 1 ? "đang ở " + tapNgan(b, g->duong) + ", " : std::string()) + "trang " + std::to_string(g->trang + 1) : b.tap.size() > 1 ? "Tranh, " + std::to_string(b.tap.size()) + " tập" : "Tranh, " + coVN(b.tap[0].co), K30, w), K30, DEN, TRAI, 0, 38);
      gach(40, y + 139, 604, 2);
      const std::string d = g ? g->duong : b.tap[0].duong; const int bi = boCua(b.tap[0].duong);
      if (tranh) nut({24, y, 636, 141}, [d, bi] { if (bi >= 0 && tv.truyen[bi].tap.size() > 1) moVe(bi); else moTapTruyen(d); }, [this, k] { giuCuon(tat[x[trang * moi() + k]], true); });
      else {
        nut({24, y, 500, 141}, [d] { moTaiLieu(d); }, [this, k] { giuCuon((tab == 2 ? tat : tv.taiLieu)[x[trang * moi() + k]], false); });
        const bool dang = nghe::laGiong() && nghe::duong() == d; if (dang) { tron({539, y + 18, 105, 105}, 52, DEN, 0); hinh("loa", 565, y + 44, 52, TRANG); nut({539, y + 18, 105, 105}, [] { moNgheMan(); }); } else nutTron(539, y + 18, "nghe", [d] { moNgheTaiLieu(d); });
      }
    }
    nutTrang(918, trang, tong(), [this](int t) { trang = t; veLai(); });
  }
};

struct ManKho : ManHinh {
  int kieu_ = 0, trang = 0; std::vector<int> x;
  const char* ten() override { return "kho"; }
  void menu(MenuMan& m) override { m.ten = "Kho truyện"; m.phu = "Giữ tay vào một bộ thì ra menu của bộ đó"; menuThuVien(m); }
  void vao() override { if (kieu_ == 0) x = xepMoiDoc(tv.truyen); else { x.clear(); for (size_t i = 0; i < tv.truyen.size(); ++i) x.push_back(int(i)); } trang = std::min(trang, tong() - 1); }
  int moi() const { return x.size() > 9 ? 8 : 9; }
  int tong() const { return std::max(1, (int(x.size()) + moi() - 1) / moi()); }
  void lat(int d) { sangTrang(trang, tong(), d); } bool sang(int d) override { lat(d); return true; }
  void ve() override {
    to({0, 0, MAN_W, MAN_H}, TRANG); tt(); dauNho("Kho truyện", "tim", [] { timMoiThu(); });
    chon({40, 208, 604, 112}, {"Mới đọc", "Tên", "Thư mục"}, kieu_, [this](int t) { if (t == 2) { moTep(TRUYEN); return; } kieu_ = t; trang = 0; vao(); veLai(); });
    if (x.empty()) { trong_(460, "khung", "Chưa có truyện", "Chép tệp .cbz vào thư mục Truyen trên thẻ nhớ."); return; }
    for (int k = 0; k < 9; ++k) {
      const int cx = 40 + (k % 3) * 208, y = 338 + (k / 3) * 284, j = trang * moi() + k;
      const O o{cx, y, 188, 200};
      if (k < moi() && j < int(x.size())) {
        const Bo& b = tv.truyen[x[j]]; const Anh* a = biaBo(b);
        if (a) ganAnh(*a, o, true, 6, .2f); else { tron(o, 6, TRANG); hinh("khung", cx + 52, y + 58, 84); }
        tron(o, 6, KHONG, 3);
        if (b.tap.size() > 1) { const std::string s = std::to_string(b.tap.size()) + " tập"; const int w = doRong(s, K30B) + 20; to({o.p() - w, o.d() - 38, w, 38}, DEN); chu(o.p() - w, o.d() - 38, s, K30B, TRANG, GIUA, w, 38); }
        chuNhieu(cx, y + 208, b.ten, K30B, 188, 33, 2);
        const int bi = x[j]; const std::string d = b.tap[0].duong;
        nut({cx, y, 188, 270}, [bi, d] { if (tv.truyen[bi].tap.size() == 1) moTapTruyen(d); else moVe(bi); }, [this, bi] { MenuMan m; const Bo& q = tv.truyen[bi]; menuCuon(m, q.tap[0].duong, q.ten, true, tepCua(q), [this] { vao(); veLai(); }); moMenu(std::move(m)); });
      } else if (k == 8 && tong() > 1) {
        tron(o, 6, TRANG, 3); hinh("toi", cx + 52, y + 58, 84); chu(cx, y + 208, "Trang " + std::to_string(trang + 1) + " / " + std::to_string(tong()), K30B, DEN, TRAI, 0, 33);
        nut({cx, y, 188, 270}, [this] { trang = (trang + 1) % tong(); veLai(); });
      }
    }
  }
};

struct ManVe : ManHinh {
  int bo_; std::string dg; explicit ManVe(int b) : bo_(b), dg(tv.truyen[b].duong) {}  // nhớ đường dẫn vì số thứ tự đổi khi quét lại hay mở khoá
  std::vector<ChoDoc> c; uint32_t giay = 0, dau = 0; int xong = 0, dang = -1; float phan = 0;
  const char* ten() override { return "ve"; }
  bool sang(int d) override { if (bo_ >= 0 && bo_ < int(tv.truyen.size())) sangTrang(dang, int(tv.truyen[bo_].tap.size()), d, "tập"); return true; }  // chọn tập khác để mở
  void menu(MenuMan& m) override {
    if (bo_ < 0) return; const Bo& b = tv.truyen[bo_]; m.ten = b.ten;
    if (b.tap.size() > 1) m.them("mucluc", "Các tập", [this] { moiTap(); });
    const std::string d = b.tap.size() > 1 ? thuMucCha(b.tap[0].duong) : b.tap[0].duong; m.them("thumuc", "Tệp, đổi tên", [d] { moTep(d); });
    if (ganCuaBo(b)) m.them("lsu", "Bỏ gần đây", [this] { for (const auto& t : tepCua(tv.truyen[bo_])) boGan(t); vao(); veLai(); bao("Đã bỏ khỏi danh sách gần đây"); });
  }
  void vao() override {
    bo_ = -1; for (size_t i = 0; i < tv.truyen.size(); ++i) if (tv.truyen[i].duong == dg) bo_ = int(i);
    if (bo_ < 0) { lui(); return; }
    const Bo& b = tv.truyen[bo_]; c.assign(b.tap.size(), ChoDoc()); giay = dau = 0; xong = 0; phan = 0; dang = -1; uint32_t g = 0;
    for (size_t i = 0; i < b.tap.size(); ++i) { docCho(b.tap[i].ma, c[i]); giay += c[i].giay; if (c[i].batDau && (!dau || c[i].batDau < dau)) dau = c[i].batDau; if (c[i].xong) { ++xong; phan += 1; } else if (c[i].tong) phan += float(c[i].trang + 1) / c[i].tong; if (c[i].gan > g) { g = c[i].gan; dang = int(i); } }
    if (const Gan* q = ganCuaBo(b)) for (size_t i = 0; i < b.tap.size(); ++i) if (b.tap[i].duong == q->duong) dang = int(i);
    if (dang < 0) dang = 0;
  }
  void ve() override {
    to({0, 0, MAN_W, MAN_H}, TRANG); tt(); dauNho("Vé truyện");
    if (bo_ < 0 || bo_ >= int(tv.truyen.size())) return;
    const Bo& b = tv.truyen[bo_];
    const O v{40, 210, 604, 424}; tron(v, 28, TRANG, 3);
    const O o{69, 239, 172, 247}; const Anh* a = biaBo(b);
    if (a) ganAnh(*a, o, true, 6); else hinh("khung", o.x + 46, o.y + 80, 80);
    tron(o, 6, KHONG, 3);
    int y = chuNhieu(267, 236, b.ten, KieuNet{SS7, 50}, 350, 54, 2);
    chu(267, y + 4, b.tap.size() > 1 ? "Tập " + std::to_string(dang + 1) + " trong " + std::to_string(b.tap.size()) : "Truyện một tập", K34, DEN, TRAI, 0, 44);
    uint64_t co = 0; for (const Tep& t : b.tap) co += t.co;
    chu(267, y + 54, "CBZ, " + coVN(co), K30, DEN, TRAI, 0, 36);
    if (dau) { int d, m, n; tuSoNgay(int(dau / 86400) + 2440588, d, m, n); chu(267, y + 90, "Đọc từ " + std::to_string(d) + "/" + std::to_string(m), K30, DEN, TRAI, 0, 36); }
    const char* tr = xong == int(b.tap.size()) ? "Đã xong" : dau ? "Đang đọc" : "Chưa đọc"; const int w = doRong(tr, KieuNet{SS7, 32}) + 36;
    tron({267, 436, w, 52}, 10, xong == int(b.tap.size()) ? DEN : TRANG, 4); chu(267, 436, tr, KieuNet{SS7, 32}, xong == int(b.tap.size()) ? TRANG : DEN, GIUA, w, 52);
    netDut(43, 512, 598, 4, 14, 10);
    const uint32_t ph = giay / 60;
    const std::string s[3] = {std::to_string(int(phan * 100 / b.tap.size() + .5f)) + "%", ph < 60 ? std::to_string(ph) + " phút" : std::to_string(ph / 60) + " giờ " + std::to_string(ph % 60), std::to_string(xong) + " / " + std::to_string(b.tap.size())};
    static const char* const nhan[3] = {"đã đọc", "tổng cộng", "tập đã xong"};
    for (int i = 0; i < 3; ++i) { chu(50 + i * 195, 534, s[i], KieuNet{SS7, 42}, DEN, GIUA, 194, 50); chu(50 + i * 195, 584, nhan[i], K30, DEN, GIUA, 194, 34); }
    const auto cx = [](int i) { return 40 + 604 * (2 * i + 1) / 10; };
    const bool th = c[0].thich;
    ap(cx(0), 656, 112, "dau", th ? "Bỏ thích" : "Yêu thích", [this] { ChoDoc& q = c[0]; q.ma = tv.truyen[bo_].tap[0].ma; q.thich = !q.thich; luuCho(q); veLai(); }, false, 56);
    ap(cx(1), 656, 112, "anh", "Màn chờ", [this] { cd.kieuCho = 1; cd.anhCho = tv.truyen[bo_].tap[dang].duong; hoanCaiDat(); bao("Màn chờ sẽ hiện bìa này"); }, false, 56);
    ap(cx(2), 656, 112, "lsu", "Đọc lại", [this] { hoiLai("Đọc lại từ đầu?", "Mọi tập của bộ này trở về trang đầu. Dấu trang vẫn giữ.", "Đọc lại", [this] { const Bo& q = tv.truyen[bo_]; for (size_t i = 0; i < q.tap.size(); ++i) if (c[i].ma || c[i].gan) { c[i].ma = q.tap[i].ma; c[i].cho = c[i].trang = 0; c[i].xong = false; luuCho(c[i]); boGan(q.tap[i].duong); } vao(); veLai(); }); }, false, 56);
    ap(cx(3), 656, 112, "rac", "Xoá", [this] { const Bo q = tv.truyen[bo_]; hoiLai("Xoá " + q.ten + "?", std::to_string(q.tap.size()) + " tập chuyển vào Thùng rác, giữ 30 ngày rồi mới mất hẳn.", "Xoá", [q] { dangLam("Đang chuyển vào Thùng rác…"); bool ok = true; for (const Tep& t : q.tap) { ok = vaoThung(t.duong) && ok; boGan(t.duong); } quetThe(); lui(); bao(ok ? "Đã chuyển vào Thùng rác" : "Có tệp không chuyển được"); }); }, false, 56);
    ap(cx(4), 656, 112, "khoa", trongKhoa(dg) ? "Đã khoá" : "Khoá", [this] { if (trongKhoa(dg)) moKhoaTruyen(); else khoaMuc(dg, [] { bao("Đã khoá bộ này"); }); }, false, 56);
    chu(40, 832, "Các tập", K30B, DEN, TRAI, 0, 36);
    const int n = int(b.tap.size()), so = n <= 5 ? n : 4, tu = n <= 5 ? 0 : std::max(0, std::min(n - 4, dang - 1));
    for (int k = 0; k < so; ++k) veTap(k, tu + k);
    if (n > 5) nutTo({40 + 4 * 123, 884, 112, 112}, "…", false, [this] { moiTap(); }, nullptr, 48);
    nutTo({40, MAN_H - 164, 604, 124}, c[dang].tong && !c[dang].xong ? "Đọc tiếp trang " + std::to_string(c[dang].trang + 1) : "Mở đọc", true, [this] { moTapTruyen(tv.truyen[bo_].tap[dang].duong); });
  }
  void moiTap() {
    const Bo& b = tv.truyen[bo_]; std::vector<MucChon> ds;
    for (size_t i = 0; i < b.tap.size(); ++i) { MucChon m; m.ten = tenHien(tenDep(b.tap[i].duong)); if (m.ten.empty() || boDau(m.ten) == boDau(b.ten)) m.ten = "Tập " + std::to_string(i + 1); m.phu = c[i].xong ? "Đã đọc xong" : c[i].tong ? "Trang " + std::to_string(c[i].trang + 1) + " / " + std::to_string(c[i].tong) : "Chưa đọc"; ds.push_back(m); }
    chonMot(b.ten, ds, dang, [this](int i) { moTapTruyen(tv.truyen[bo_].tap[i].duong); });
  }
  void veTap(int k, int i) {
    const O t{40 + k * 123, 884, 112, 112}; const bool den = i == dang;
    tron(t, 24, den ? DEN : TRANG, 3); const KieuNet kn{SS7, 44}; const std::string s = std::to_string(i + 1); chu(t.x, t.y, s, kn, den ? TRANG : DEN, GIUA, t.w, t.h);
    if (c[i].xong && !den) { const int r = doRong(s, kn) + 14; gach(t.x + (t.w - r) / 2, t.y + t.h / 2 + 2, r, 4); }
    nut(t, [this, i] { moTapTruyen(tv.truyen[bo_].tap[i].duong); });
  }
};

// ---------------------------------------------------------------- nạp trang ở tác vụ nền
struct TrangSan { int i = -1; bool to = false, hong = false; Anh a; std::vector<O> khung; };   // khung theo phần nghìn của ảnh
std::atomic<bool> boDo{false};
struct Nap {
  std::string duong; std::mutex kh; std::list<std::shared_ptr<TrangSan>> san; std::vector<std::pair<int, bool>> can; std::atomic<bool> dung{false}, xong{true};
  int dam = 5; bool catLe = false, dt = false, trai = false; std::pair<int, bool> dangLam_{-1, false};
  static void chay(void* p) { static_cast<Nap*>(p)->lam(); hetTacVu(); }
  bool batDau(const std::string& d) {
    duong = d; xong = false; dung = false; TaskHandle_t h = nullptr;
#if defined(ESP_PLATFORM)
    const bool ok = xTaskCreatePinnedToCoreWithCaps(chay, "kg_trang", 24 * 1024, this, 2, &h, 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS;
#else
    const bool ok = xTaskCreatePinnedToCore(chay, "kg_trang", 24 * 1024, this, 2, &h, 1) == pdPASS;
#endif
    if (!ok) xong = true;
    return ok;
  }
  void ngung() { dung = true; boDo = true; while (!xong) delay(3); }
  std::shared_ptr<TrangSan> tim(int i, bool to) { std::lock_guard<std::mutex> g(kh); for (auto& t : san) if (t->i == i && t->to == to) return t; return nullptr; }
  // yêu cầu theo thứ tự ưu tiên; việc đang làm mà không còn cần thì bỏ dở
  void xin(std::vector<std::pair<int, bool>> v) {
    std::lock_guard<std::mutex> g(kh);
    for (auto it = san.begin(); it != san.end();) { bool con = false; for (const auto& c : v) con |= c.first == (*it)->i && c.second == (*it)->to; if (con) ++it; else it = san.erase(it); }
    if (dangLam_.first >= 0 && !v.empty() && dangLam_ != v[0]) { bool coDau = false; for (auto& t : san) coDau |= t->i == v[0].first && t->to == v[0].second; bool con = false; for (const auto& c : v) con |= c == dangLam_; if (!coDau || !con) boDo = true; }
    can = std::move(v);
  }
  void quen() { std::lock_guard<std::mutex> g(kh); san.clear(); can.clear(); boDo = true; }
  void lam() {
    GoiTranh g; std::string l;
    if (g.mo(duong, l)) while (!dung) {
      std::pair<int, bool> v{-1, false}; int d; bool c, n;
      { std::lock_guard<std::mutex> k(kh); for (const auto& x : can) { bool co = x.first < 0 || x.first >= g.so(); for (auto& t : san) co |= t->i == x.first && t->to == x.second; if (!co) { v = x; break; } } dangLam_ = v; boDo = false; d = dam; c = catLe; n = dt; }
      if (v.first < 0) { vTaskDelay(pdMS_TO_TICKS(8)); continue; }
      auto t = std::make_shared<TrangSan>(); t->i = v.first; t->to = v.second;
      const unsigned long t0 = millis(); lamTrang(g, *t, d, c, n);
      std::lock_guard<std::mutex> k(kh); dangLam_.first = -1;
      if (!boDo && !dung) { LOG_DBG("TRUYEN", "trang %d%s %dx%d %lu ms", t->i, t->to ? " to" : "", t->a.w, t->a.h, millis() - t0); san.push_back(std::move(t)); }
    }
    xong = true;
  }
  static void timLe(const Anh& a, int& x0, int& y0, int& x1, int& y1) {
    // lề là dải đồng màu quanh mép; bỏ qua số trang nhỏ nằm lẻ (dưới 0,4% điểm đậm)
    x0 = y0 = 0; x1 = a.w; y1 = a.h; const int nen = a.d.p[a.w * 2 + 2] > 128 ? 255 : 0;
    const auto khac = [&](int x, int y) { return abs(int(a.d.p[y * a.w + x]) - nen) > 60; };
    const auto hang = [&](int y) { int n = 0; for (int x = 0; x < a.w; x += 2) n += khac(x, y); return n > a.w / 2 * 4 / 1000 + 1; };
    const auto cot = [&](int x) { int n = 0; for (int y = 0; y < a.h; y += 2) n += khac(x, y); return n > a.h / 2 * 4 / 1000 + 1; };
    const int mx = a.w / 6, my = a.h / 6;
    while (y0 < my && !hang(y0)) ++y0;
    while (a.h - y1 < my && !hang(y1 - 1)) --y1;
    while (x0 < mx && !cot(x0)) ++x0;
    while (a.w - x1 < mx && !cot(x1 - 1)) --x1;
    x0 = std::max(0, x0 - 4); y0 = std::max(0, y0 - 4); x1 = std::min(a.w, x1 + 4); y1 = std::min(a.h, y1 + 4);
  }
  void lamTrang(GoiTranh& g, TrangSan& t, int d, bool cl, bool haiMau) {
    const auto dl = [] { return boDo.load(); };
    Anh a;
    if (!g.giai(t.i, t.to ? 1440 : cl ? 820 : MAN_W, t.to ? 2160 : 2600, a, false, dl)) { t.hong = true; return; }
    if (d != 5) {
      uint8_t b[256]; const float m = std::pow(1.22f, float(d - 5));
      for (int i = 0; i < 256; ++i) b[i] = uint8_t(std::lround(255 * std::pow(i / 255.f, m)));
      for (size_t i = 0; i < a.d.n; ++i) a.d.p[i] = b[a.d.p[i]];
    }
    if (cl) {
      int x0, y0, x1, y1; timLe(a, x0, y0, x1, y1);
      if (x1 - x0 < a.w || y1 - y0 < a.h) { Anh c; if (c.cap(x1 - x0, y1 - y0)) { for (int y = 0; y < c.h; ++y) memcpy(c.d.p + y * c.w, a.d.p + (y + y0) * a.w + x0, c.w); a = std::move(c); } }
    }
    if (t.to) timKhung(a, t.khung); else {
      // co về đúng bề ngang màn (trang nhỏ hơn thì phóng lên)
      if (a.w > a.h * 1.1f) { Anh x; if (xoay(a, 0, 0, a.w, a.h, x, MAN_W, MAN_H)) a = std::move(x); }
      else { int w = MAN_W, h = std::max(1, int(int64_t(a.h) * MAN_W / a.w)); if (h > 1130 && h < 1510) { h = 1130; w = std::max(1, int(int64_t(a.w) * h / a.h)); } if (w != a.w || h != a.h) { Anh x; if (co(a, 0, 0, a.w, a.h, x, w, h)) a = std::move(x); } }
      if (haiMau) hai(a); else raiHat(a);
    }
    t.a = std::move(a);
  }
  static void hai(Anh& a) {  // rải về hai màu để quét nhanh
    static const uint8_t B4[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    for (int y = 0; y < a.h; ++y) { uint8_t* p = a.d.p + y * a.w; for (int x = 0; x < a.w; ++x) p[x] = p[x] > 28 + B4[(y & 3) * 4 + (x & 3)] * 13 ? 255 : 0; }
  }
  static bool co(const Anh& a, float x0, float y0, float x1, float y1, Anh& r, int w, int h) {
    if (w < 1 || h < 1 || !r.cap(w, h)) return false;
    const float sx = (x1 - x0) / w, sy = (y1 - y0) / h;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) r.d.p[y * w + x] = lay(a, x0 + (x + .5f) * sx, y0 + (y + .5f) * sy, sx, sy);
    return true;
  }
  static uint8_t lay(const Anh& a, float fx, float fy, float sx, float sy) {
    if (sx > 1.25f || sy > 1.25f) {
      const int ax = std::max(0, int(fx - sx / 2)), bx = std::min(a.w - 1, int(fx + sx / 2 - .01f)), ay = std::max(0, int(fy - sy / 2)), by = std::min(a.h - 1, int(fy + sy / 2 - .01f)); int t = 0, n = 0;
      for (int j = ay; j <= by; ++j) for (int i = ax; i <= bx; ++i) { t += a.d.p[j * a.w + i]; ++n; }
      return n ? uint8_t(t / n) : 255;
    }
    fx -= .5f; fy -= .5f; const int ix = std::max(0, std::min(a.w - 1, int(fx))), iy = std::max(0, std::min(a.h - 1, int(fy))), jx = std::min(a.w - 1, ix + 1), jy = std::min(a.h - 1, iy + 1);
    const int u = std::max(0, std::min(256, int((fx - ix) * 256))), v = std::max(0, std::min(256, int((fy - iy) * 256)));
    const uint8_t *p = a.d.p + iy * a.w, *q = a.d.p + jy * a.w;
    return uint8_t(((p[ix] * (256 - u) + p[jx] * u) * (256 - v) + (q[ix] * (256 - u) + q[jx] * u) * v) >> 16);
  }
  // Xoay 90 độ theo chiều kim đồng hồ và vừa khung W x H (cầm máy ngang).
  static bool xoay(const Anh& a, float x0, float y0, float x1, float y1, Anh& r, int W, int H) {
    const float t = std::min(H / (x1 - x0), W / (y1 - y0)); const int dai = std::max(1, int((x1 - x0) * t)), rong = std::max(1, int((y1 - y0) * t));
    if (!r.cap(rong, dai)) return false;
    const float s = 1 / t;
    for (int y = 0; y < dai; ++y) for (int x = 0; x < rong; ++x) r.d.p[y * rong + x] = lay(a, x0 + (y + .5f) * s, y1 - (x + .5f) * s, s, s);
    return true;
  }
  // Tìm khung tranh: cắt theo rãnh trắng hoặc đen, ngang trước dọc sau, lặp tới khi không còn rãnh.
  static void timKhung(const Anh& a, std::vector<O>& ra) {
    const int W = 240, H = std::max(8, a.h * W / a.w); Anh n;
    if (!co(a, 0, 0, a.w, a.h, n, W, H)) return;
    const int nen = [&] { int s = 0; for (int x = 0; x < W; ++x) s += n.d.p[W + x] + n.d.p[(H - 2) * W + x]; return s / (2 * W) > 110 ? 255 : 0; }();
    std::vector<uint8_t> m(size_t(W) * H); for (size_t i = 0; i < m.size(); ++i) m[i] = abs(int(n.d.p[i]) - nen) > 42;
    std::vector<O> v; cat(m, W, H, {0, 0, W, H}, 0, v);
    for (const O& o : v) if (o.w * o.h > W * H / 90 && o.w > 20 && o.h > 16) ra.push_back({o.x * 1000 / W, o.y * 1000 / H, o.w * 1000 / W, o.h * 1000 / H});
    if (ra.size() > 14 || ra.empty()) { ra.clear(); ra.push_back({0, 0, 1000, 500}); ra.push_back({0, 500, 1000, 500}); }
  }
  static void cat(const std::vector<uint8_t>& m, int W, int H, O o, int sau, std::vector<O>& ra) {
    const auto hang = [&](int y) { int n = 0; for (int x = o.x; x < o.p(); ++x) n += m[y * W + x]; return n * 100 <= o.w * 2; };
    const auto cot = [&](int x) { int n = 0; for (int y = o.y; y < o.d(); ++y) n += m[y * W + x]; return n * 100 <= o.h * 2; };
    while (o.h > 4 && hang(o.y)) { ++o.y; --o.h; }
    while (o.h > 4 && hang(o.d() - 1)) --o.h;
    while (o.w > 4 && cot(o.x)) { ++o.x; --o.w; }
    while (o.w > 4 && cot(o.p() - 1)) --o.w;
    if (sau < 6 && o.w > 30 && o.h > 24) {
      std::vector<std::pair<int, int>> r;
      for (int y = o.y + 10; y < o.d() - 10;) if (hang(y)) { int e = y; while (e < o.d() && hang(e)) ++e; if (e - y >= 2) r.push_back({y, e}); y = e + 8; } else ++y;
      if (!r.empty()) { int y = o.y; for (const auto& k : r) { cat(m, W, H, {o.x, y, o.w, k.first - y}, sau + 1, ra); y = k.second; } cat(m, W, H, {o.x, y, o.w, o.d() - y}, sau + 1, ra); return; }
      for (int x = o.x + 14; x < o.p() - 14;) if (cot(x)) { int e = x; while (e < o.p() && cot(e)) ++e; if (e - x >= 2) r.push_back({x, e}); x = e + 10; } else ++x;
      if (!r.empty()) {
        std::vector<O> c; int x = o.x; for (const auto& k : r) { c.push_back({x, o.y, k.first - x, o.h}); x = k.second; } c.push_back({x, o.y, o.p() - x, o.h});
        if (cd.phaiTrai) std::reverse(c.begin(), c.end());
        for (const O& q : c) cat(m, W, H, q, sau + 1, ra);
        return;
      }
    }
    ra.push_back(o);
  }
};

struct ManTranh : ManHinh {
  bool dangDoc() override { return true; } std::string dangMo() override { return duong; }
  std::string duong, tenTap; uint32_t ma = 0; int tong = 0, trang = 0, buocT = 0; int bo_ = -1, tap = 0; ChoDoc c; Nap nap;
  bool phong_ = false; float px = 0, py = 0; uint32_t luc = 0; int dem = 0; unsigned long lucLuu = 0; int soBuoc = 1; bool toi_ = true;
  const char* ten() override { return cd.kieuTranh == 2 ? "khung" : "tranh"; }
  Day kieu() override { return NHANH; }
  ~ManTranh() override { nap.ngung(); }
  bool mo_(std::string& l, int t) {
    GoiTranh g; if (!g.mo(duong, l)) return false;
    tong = g.so(); { NguonTep n; if (n.mo(duong)) ma = maTep(n); }
    docCho(ma, c); c.ma = ma; if (!c.batDau) c.batDau = bayGio();
    trang = t >= 0 ? t : int(c.cho); if (trang >= tong) trang = 0;
    bo_ = boCua(duong, &tap); tenTap = bo_ >= 0 ? tapHien(tv.truyen[bo_], tap) : tenHien(tenDep(duong));
    dongBoNap(); return nap.batDau(duong);
  }
  void dongBoNap() { nap.dam = cd.damTranh; nap.catLe = cd.catLe; nap.dt = cd.tranhNhanh; }
  bool canTo() const { return phong_ || cd.kieuTranh != 0; }
  void xin() { const bool t = canTo(); std::vector<std::pair<int, bool>> v{{trang, t}, {trang + 1, cd.kieuTranh != 0}}; if (phong_) v.push_back({trang, false}); else if (cd.kieuTranh == 0) v.push_back({trang - 1, false}); nap.xin(v); }
  std::shared_ptr<TrangSan> lay() {
    xin(); const bool t = canTo(); const unsigned long t0 = millis(); bool da = false;
    for (;;) {
      auto s = nap.tim(trang, t); if (s) return s;
      if (nap.xong) return nullptr;
      if (!da && millis() - t0 > 1500) { da = true; dangLam("Đang mở trang " + std::to_string(trang + 1) + "…"); }
      delay(3);
    }
  }
  void demG() { const uint32_t t = millis() / 1000; if (luc) { const uint32_t g = std::min<uint32_t>(120, t - luc); c.giay += g; ghiDoc(g); } luc = t; }
  void luu() {
    c.cho = c.trang = trang; c.tong = tong; c.gan = bayGio(); luuCho(c);
    Gan g; g.ma = ma; g.duong = duong; g.ten = tenTap; g.loai = L_CBZ; g.trang = trang; g.tong = tong; ghiGan(g); mang::henGui(duong, L_CBZ, c); lucLuu = millis();
  }
  void vao() override { luc = millis() / 1000; }
  void roi() override { demG(); luc = 0; luu(); }
  void nhip() override { if (luc && millis() - lucLuu > 60000) { demG(); luu(); } }
  void toi(int t, bool cuoi = false) {
    demG(); phong_ = false; t = std::max(0, std::min(tong - 1, t)); trang = t; buocT = cuoi ? 999 : 0; ++dem;
    veLai(dem % 12 == 0 ? SACH : NHANH);
  }
  void lat(int d) {
    if (phong_) { phong_ = false; veLai(); return; }
    if (abs(d) == 1) {
      if (d > 0 && buocT + 1 < soBuoc) { ++buocT; veLai(); return; }
      if (d < 0 && buocT > 0) { --buocT; veLai(); return; }
      if (trang + d >= tong) { hetTap(); return; }
      if (trang + d < 0) { bao("Đang ở trang đầu"); return; }
      toi(trang + d, d == -1);
    } else nhay(d);
  }
  void nhay(int k) { int t = trang; if (sangTrang(t, tong, k)) toi(t); }
  void hetTap() {
    c.xong = true; demG(); luu();
    bo_ = boCua(duong, &tap);  // tủ truyện có thể vừa quét lại
    const bool con = bo_ >= 0 && tap + 1 < int(tv.truyen[bo_].tap.size());
    if (!con) { hoiLai("Hết truyện", "Bạn đã đọc xong " + tenTap + ".", "Về Đọc", [] { veNha(); moDoc(0); }, "Ở lại"); return; }
    const std::string d = tv.truyen[bo_].tap[tap + 1].duong;
    hoiLai("Hết " + tenTap, "Đọc tiếp tập " + std::to_string(tap + 2) + "?", "Đọc tiếp", [d] { lui(); moTapTruyen(d, 0); }, "Ở lại");
  }
  bool phim(Phim p, bool giu) override { if (p == Phim::MENU && !giu) { moMenu(); return true; } if (p != Phim::TRUOC && p != Phim::SAU) return false; lat((p == Phim::SAU ? 1 : -1) * (giu ? 10 : 1)); return true; }
  bool vuot(int h) override { const int d = h == 0 || h == 2 ? 1 : -1; if (phong_) { const float b = .3f; if (h == 0) px += b; else if (h == 1) px -= b; else if (h == 2) py += b; else py -= b; px = std::max(0.f, std::min(1.f, px)); py = std::max(0.f, std::min(1.f, py)); veLai(); return true; } lat(h < 2 && cd.phaiTrai ? -d : d); return true; }
  bool chum(float f) override { const int k = f > 1 ? 2 : 0; if (phong_) phong_ = false; else if (cd.kieuTranh != k) { cd.kieuTranh = k; hoanCaiDat(); buocT = 0; } veLai(); return true; }
  bool giu(int x, int y) override { if (cd.kieuTranh) return true; px = x / float(MAN_W); py = std::min(1.f, y / 1130.f); phong_ = true; veLai(); return true; }
  void ve() override {
    to({0, 0, MAN_W, MAN_H}, TRANG);
    auto t = lay(); std::string duoi_ = std::to_string(trang + 1) + " / " + std::to_string(tong), trai_ = tenTap; bool chan = true;
    soBuoc = 1;
    if (!t || t->hong || !t->a) trong_(420, "khung", "Trang này không mở được", "Ảnh trong tệp bị hỏng hoặc quá lớn. Sang trang để đọc tiếp.");
    else {
      const Anh& a = t->a;
      if (phong_) {  // phóng 2 lần quanh chỗ giữ
        const float w = std::min(1.f, MAN_W / (a.w * 1.f)), h = std::min(1.f, 1130.f / a.h); const float x0 = std::max(0.f, std::min(1 - w, px - w / 2)), y0 = std::max(0.f, std::min(1 - h, py - h / 2));
        const O o{0, 0, std::min(MAN_W, int(w * a.w)), std::min(1130, int(h * a.h))}; ganPhan(a, {(MAN_W - o.w) / 2, 0, o.w, o.h}, x0, y0, x0 + w, y0 + h); ditMau({0, 0, MAN_W, 1130}); trai_ = "Đang phóng to, chạm để về";
      } else if (cd.kieuTranh == 2 && !t->khung.empty()) {
        soBuoc = int(t->khung.size()); buocT = std::min(buocT, soBuoc - 1); const O k = t->khung[buocT];
        const float x0 = std::max(0.f, k.x / 1000.f - .008f), y0 = std::max(0.f, k.y / 1000.f - .006f), x1 = std::min(1.f, k.p() / 1000.f + .008f), y1 = std::min(1.f, k.d() / 1000.f + .006f);
        const float kw = (x1 - x0) * a.w, kh = (y1 - y0) * a.h;
        if (kw > kh * 1.35f) { Anh x; if (Nap::xoay(a, x0 * a.w, y0 * a.h, x1 * a.w, y1 * a.h, x, MAN_W, 1130)) ganAnh(x, {(MAN_W - x.w) / 2, (1130 - x.h) / 2, x.w, x.h}); }
        else { const float s = std::min(MAN_W / kw, 1130 / kh); const int w = int(kw * s), h = int(kh * s); ganPhan(a, {(MAN_W - w) / 2, (1130 - h) / 2, w, h}, x0, y0, x1, y1); }
        ditMau({0, 0, MAN_W, 1130}); trai_ = "Khung " + std::to_string(buocT + 1) + " / " + std::to_string(soBuoc);
      } else if (cd.kieuTranh == 1) {
        soBuoc = 2; buocT = std::min(buocT, 1); Anh x; const bool doi = a.w > a.h * 1.1f;
        if (doi) { const int nua = cd.phaiTrai ? 1 - buocT : buocT; const float x0 = nua * a.w / 2.f; const float s = std::min(MAN_W / (a.w / 2.f), 1130.f / a.h); const int w = int(a.w / 2 * s), h = int(a.h * s); ganPhan(a, {(MAN_W - w) / 2, (1130 - h) / 2, w, h}, x0 / a.w, 0, (x0 + a.w / 2.f) / a.w, 1); }
        else if (Nap::xoay(a, 0, buocT * a.h * .48f, a.w, buocT * a.h * .48f + a.h * .52f, x, MAN_W, MAN_H)) { ganAnh(x, {(MAN_W - x.w) / 2, (MAN_H - x.h) / 2, x.w, x.h}); chan = false; }
        ditMau({0, 0, MAN_W, chan ? 1130 : MAN_H}); trai_ = "Nửa " + std::to_string(buocT + 1) + " / 2";
      } else {
        if (a.h > MAN_H) {  // truyện dải dọc: cuộn từng màn, chồng 8%
          const int b = 1040; soBuoc = 1 + std::max(0, (a.h - 1130 + b - 1) / b); buocT = std::min(buocT, soBuoc - 1); const int y0 = std::min(a.h - 1130, buocT * b);
          ganPhan(a, {0, 0, MAN_W, 1130}, 0, float(y0) / a.h, 1, float(y0 + 1130) / a.h); if (soBuoc > 1) trai_ = "Đoạn " + std::to_string(buocT + 1) + " / " + std::to_string(soBuoc);
        } else { chan = a.h <= 1130; ganAnh(a, {(MAN_W - a.w) / 2, chan ? std::max(0, (1130 - a.h) / 2) : (MAN_H - a.h) / 2, a.w, a.h}); }
      }
    }
    if (chan) { to({0, 1130, MAN_W, MAN_H - 1130}, TRANG); chu(44, MAN_H - 78, catVua(trai_, K30N, 420), K30N, DEN, TRAI, 0, 56); chu(44, MAN_H - 78, duoi_, K30N, DEN, PHAI, 596, 56); }
    if (coDau()) { to({MAN_W - 74, 0, 44, 66}, DEN); duongSvg("M0 14l11-11 11 11z", MAN_W - 74, 34, 2, 2, TRANG); }
    const bool p = cd.phaiTrai;
    nut({0, 0, 171, MAN_H}, [this, p] { lat(p ? 1 : -1); }); nut({513, 0, 171, MAN_H}, [this, p] { lat(p ? -1 : 1); }); nut({171, 0, 342, MAN_H}, [this] { if (phong_) { phong_ = false; veLai(); } else moMenu(); });
  }
  void ditMau(const O& o) { if (cd.tranhNhanh) { Anh t; if (t.cap(o.w, o.h)) { for (int y = 0; y < o.h; ++y) memcpy(t.d.p + y * o.w, khung() + (o.y + y) * MAN_W + o.x, o.w); Nap::hai(t); for (int y = 0; y < o.h; ++y) memcpy(khung() + (o.y + y) * MAN_W + o.x, t.d.p + y * o.w, o.w); } } else raiHat(o); }
  bool coDau() const { for (const Mui& m : c.mui) if (!m.kieu && int(m.cho) == trang) return true; return false; }
  void doiDau() { if (coDau()) { c.mui.erase(std::remove_if(c.mui.begin(), c.mui.end(), [this](const Mui& m) { return !m.kieu && int(m.cho) == trang; }), c.mui.end()); bao("Đã bỏ dấu trang"); } else { Mui m; m.cho = trang; m.luc = bayGio(); m.chu = "Trang " + std::to_string(trang + 1); c.mui.push_back(m); bao("Đã đánh dấu trang " + std::to_string(trang + 1)); } luuCho(c); }
  void moMenu();
};

struct ManMenuTranh : ManHinh {
  ManTranh& d; explicit ManMenuTranh(ManTranh& x) : d(x) {}
  const char* ten() override { return "tranhmenu"; }
  bool trenNen() override { return true; }
  bool phim(Phim p, bool giu) override { if (p != Phim::TRUOC && p != Phim::SAU) return false; d.nhay((p == Phim::SAU ? 1 : -1) * (giu ? 10 : 1)); return true; }
  bool vuot(int h) override { if (h == 3) lui(); return true; }
  void ve() override {
    nut({0, 0, MAN_W, MAN_H}, [] { lui(); });
    to({0, 0, MAN_W, 76}, TRANG); tt();
    const O o = lop(530);
    chu(o.x, o.y, catVua(d.tenTap, K34B, o.w), K34B, DEN, TRAI, 0, 44);
    KBuoc k; k.so = std::to_string(d.trang + 1); k.sau = "/ " + std::to_string(d.tong); k.coSo = 48; k.tru = "−10"; k.cong = "+10"; k.coTru = k.coCong = 40; k.rongNut = 112;
    k.giua = [this] { goChu("Đến trang (1 tới " + std::to_string(d.tong) + ")", "", [this](const std::string& s) { const int t = atoi(s.c_str()); if (t > 0) d.toi(t - 1); }); };
    buoc({o.x, o.y + 60, o.w, 112}, k, [this](int n) { d.nhay(n * 10); });
    chon({o.x, o.y + 188, o.w, 112}, {"Trang", "Nửa", "Khung"}, cd.kieuTranh, [this](int i) { cd.kieuTranh = i; hoanCaiDat(); d.buocT = 0; d.phong_ = false; veLai(); }, {"trang", "nua", "khung"});
    const auto cx = [&](int i) { return o.x + o.w * (2 * i + 1) / 8; }; const int y = o.y + 326;
    ap(cx(0), y, 105, "mucluc", "Các tập", [this] { const int b = d.bo_; const std::string dg = d.duong; if (b < 0) { bao("Truyện này chỉ có một tập"); return; } lui(); moVe(b); }, false, 56);
    ap(cx(1), y, 105, "dam", "Hình", [this] { chinh(); }, false, 56);
    ap(cx(2), y, 105, "cat", cd.catLe ? "Để lề" : "Cắt lề", [this] { cd.catLe = !cd.catLe; hoanCaiDat(); d.dongBoNap(); d.nap.quen(); veLai(); }, false, 56);
    ap(cx(3), y, 105, "dau", d.coDau() ? "Bỏ dấu" : "Đánh dấu", [this] { d.doiDau(); }, false, 56);
  }
  void chinh();
};
struct ManChinhHinh : ManHinh {
  ManTranh& d; explicit ManChinhHinh(ManTranh& x) : d(x) {}
  const char* ten() override { return "chinhhinh"; }
  bool trenNen() override { return true; }
  void lai() { hoanCaiDat(); d.dongBoNap(); d.nap.quen(); d.buocT = 0; veLai(); }
  void dam(int n) { const int m = std::max(1, std::min(9, cd.damTranh + n)); if (m == cd.damTranh) return; cd.damTranh = m; lai(); }
  bool phim(Phim p, bool) override { if (p != Phim::TANG && p != Phim::GIAM) return false; dam(p == Phim::TANG ? 1 : -1); return true; }
  void ve() override {
    nut({0, 0, MAN_W, MAN_H}, [] { lui(); });
    const O o = lop(484);
    chu(o.x, o.y, "Hình ảnh trong truyện", K34B, DEN, TRAI, 0, 44);
    KBuoc k; k.hinhTen = "dam"; k.ten = "Độ đậm"; k.so = std::to_string(cd.damTranh); k.hetTru = cd.damTranh <= 1; k.hetCong = cd.damTranh >= 9; k.den = true;
    buoc({o.x, o.y + 60, o.w, 118}, k, [this](int n) { dam(n > 0 ? 1 : -1); });
    chon({o.x, o.y + 194, o.w, 112}, {"Đủ xám, đẹp", "Đen trắng, nhanh"}, cd.tranhNhanh, [this](int i) { cd.tranhNhanh = i; lai(); });
    bat({o.x, o.y + 322, (o.w - 16) / 2, 105}, "Trái sang phải", !cd.phaiTrai, [this] { cd.phaiTrai = false; lai(); });
    bat({o.x + (o.w + 16) / 2, o.y + 322, (o.w - 16) / 2, 105}, "Phải sang trái", cd.phaiTrai, [this] { cd.phaiTrai = true; lai(); });
  }
};
void ManMenuTranh::chinh() { lui(); kg::mo(new ManChinhHinh(d)); }
void ManTranh::moMenu() { kg::mo(new ManMenuTranh(*this)); }
}  // namespace

void moDoc(int tab) { mo(new ManDocTab(tab < 0 ? cd.docTab : tab)); }
void moKho() { mo(new ManKho); }
void moVe(int b) { if (b >= 0 && b < int(tv.truyen.size())) mo(new ManVe(b)); }
void moTapTruyen(const std::string& d, int t) {
  if (biKhoa(d)) { quaKhoa([d, t] { moTapTruyen(d, t); }); return; }
  dangLam("Đang mở " + tenHien(tenDep(d)) + "…");
  // đang đọc truyện khác (từ vé truyện): đóng màn cũ để không giữ hai cuốn
  auto* m = new ManTranh; m->duong = d; std::string l;
  if (!m->mo_(l, t)) { delete m; veLai(); hoiLai("Không mở được truyện", l.empty() ? "Máy thiếu bộ nhớ." : l, "Đã rõ", nullptr, "Đóng"); return; }
  mo(m); m->luu();
  if (t < 0) xemMayKhac(d, m->trang * 1000 / std::max(1, m->tong), [m](int k) { m->toi(m->tong * k / 1000); m->luu(); });
}
}  // namespace kg
