// Màn chính, màn chờ, cài đặt nhanh.
#include <Arduino.h>
#include <HalFrontlight.h>

#include <algorithm>
#include <cstring>

#include "kg_app.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#include "kg_nguon.h"
#include "kg_qr.h"
#include "kg_tinthe.h"
#include "kg_truyen.h"

namespace kg {
void napHinhNen();

std::string dongCho(const Gan& g) {
  if (g.loai == L_CBZ || g.loai == L_PDF) return g.tong ? "Trang " + std::to_string(g.trang + 1) + " / " + std::to_string(g.tong) : "Chưa đọc";
  return g.tong ? "Đọc " + std::to_string(std::min<uint32_t>(100, (g.trang + 1) * 100 / g.tong)) + "%" : "Chưa đọc";
}

namespace {
struct ManNha : ManHinh {
  uint32_t phut = 0;
  const char* ten() override { return "nha"; }
  Day kieu() override { return cd.giay ? NHANH : XAM; }
  void vao() override { mang::coTroiMoi(); phut = bayGio(); layONha(); }
  void nhip() override { const uint32_t p = bayGio(); if (mang::coTroiMoi() || p != phut) { phut = p; layONha(); veLai(kieu()); } }
  bool phim(Phim p, bool giu) override { if (p == Phim::SAU) { chayMuc("doctiep"); return true; } if (p == Phim::TRUOC) { moDoc(); return true; } return false; }
  bool vuot(int h) override { if (h == 0) moDoc(); else if (h == 2) moMenuPhim(); else if (h == 3) moNhanh(); return true; }
  void ve() override {
    const Ngay n = homNay();
    if (cd.giay) to({0, 0, RONG, CAO}, TRANG); else veNen();
    tt(nullptr, false);
    if (n.co) {
      chu(40, 84, gioChu(), KieuNet{SS3, 250}, DEN, GIUA, 604, 250);
      nut({40, 84, 604, 250}, [] { moCho(false); });
    } else {  // chip đồng hồ mất điện nên mất giờ
      hinh("hen", 292, 104, 100);
      chu(40, 210, "Đặt giờ", K64, DEN, GIUA, 604, 66);
      chu(40, 278, mang::daLuu().empty() ? "Lấy từ Wi-Fi hoặc gõ tay" : "Đang tự lấy giờ qua Wi-Fi, hoặc bấm để gõ", K30, DEN, GIUA, 604, 40);
      nut({40, 84, 604, 250}, [] { moNgayGio(); });
    }

    const O a{40, 362, 294, 252}, b{350, 362, 294, 252};
    kinh(a, 36, cd.giay); kinh(b, 36, cd.giay);
    using mang::troi;
    if (troi.co) {
      hinh(mang::hinhTroi(troi.ma), a.x + 24, a.y + 18, 112, DEN, 1.7f);
      chu(a.x, a.y + 18, std::to_string(troi.nhiet) + "°", KieuNet{SS3, 112}, DEN, PHAI, a.w - 24, 112);
      chu(a.x + 26, a.y + 150, catVua(troi.noi, K34B, 242), K34B, DEN, TRAI, 0, 42);
      std::string d = mang::chuTroi(troi.ma);
      const int j = soNgay(n.d, n.m, n.y);
      for (const auto& q : troi.ngay) if (q.j == j) d += ", " + std::to_string(q.thap) + " – " + std::to_string(q.cao) + "°";
      chu(a.x + 26, a.y + 192, catVua(d, K30, 250), K30, DEN, TRAI, 0, 36);
    } else {
      hinh("maynang", a.x + 91, a.y + 24, 112, DEN, 1.7f);
      chu(a.x, a.y + 146, "Thời tiết", K34B, DEN, GIUA, a.w, 42);
      chu(a.x, a.y + 188, "Bấm để lấy", K30, DEN, GIUA, a.w, 36);
    }
    nut(a, [] { moThoiTiet(); });

    tron({b.x, b.y, b.w, 64}, 34, DEN, 0, DEN, 3);
    chu(b.x, b.y, n.co ? thuTen(n.thu) : "Lịch", K34B, TRANG, GIUA, b.w, 62);
    if (n.co) {
      int ad, am; amLich(n.d, n.m, n.y, ad, am);
      chu(b.x, b.y + 66, std::to_string(n.d), KieuNet{SS7, 124}, DEN, GIUA, b.w, 120);
      chu(b.x, b.y + 192, "Tháng " + std::to_string(n.m) + ", âm " + std::to_string(ad) + "/" + std::to_string(am), K30, DEN, GIUA, b.w, 36);
    } else { hinh("lich", b.x + 101, b.y + 80, 92); chu(b.x, b.y + 192, "Nối Wi-Fi để lấy ngày", K30, DEN, GIUA, b.w, 36); }
    nut(b, [] { moLich(); });

    veONha();
    kinh({24, CAO - 22 - 202, 636, 202}, 48, cd.giay);
    const int y = CAO - 22 - 202 + 23;
    ap(24 + 79, y, 112, "sach", "Đọc", [] { moDoc(); }, true);
    ap(24 + 79 + 159, y, 112, "nghe", "Nghe", [] { moNgheMan(); }, true);
    ap(24 + 79 + 318, y, 112, "congcu", "Công cụ", [] { moCongCu(); }, true);
    ap(24 + 79 + 477, y, 112, "caidat", "Cài đặt", [] { moCaiDat(); }, true);
  }
};

// ---------------------------------------------------------------- cài đặt nhanh
struct ManNhanh : ManHinh {
  int hang = 0;
  const char* ten() override { return "nhanh"; }
  Day kieu() override { return cd.giay ? NHANH : XAM; }
  bool phim(Phim p, bool giu) override {
    if (p == Phim::TRUOC || p == Phim::SAU) { hang = (hang + (p == Phim::SAU ? 1 : 2)) % 3; veLai(kieu()); return true; }  // chọn hàng
    if (p != Phim::TANG && p != Phim::GIAM) return false;
    doi(hang, (p == Phim::TANG ? 1 : -1) * (giu ? 3 : 1));
    return true;
  }
  bool vuot(int h) override { if (h == 2) lui(); return true; }
  void doi(int h, int d) { hang = h; if (h == 0) chinhSang(d); else if (h == 1) chinhAm(d); else chinhLoa(d); veLai(kieu()); }
  void ve() override {
    if (cd.giay) to({0, 0, RONG, CAO}, TRANG); else veNen();
    kinh({16, 16, 652, CAO - 32}, 48, cd.giay);
    const int xT = cd.trai ? 531 : 48;
    chu(cd.trai ? 181 : 48, 16, "Cài đặt nhanh", K44, DEN, TRAI, 0, 120);
    nutTron(cd.trai ? 48 : xT + 483, 24, "lui", [] { lui(); }, 48, 90);
    struct OBat { const char* h; std::string t, p; bool co; Viec v; };
    const bool wf = mang::dangNoi();
    OBat o[6] = {
        {"wifi", "Wi-Fi", wf ? mang::tenNoi() : cd.wifi ? "Đang tìm" : "Tắt", wf || cd.wifi, [this] {
           if (mang::dangNoi() || cd.wifi) { cd.wifi = false; mang::tatWifi(); hoanCaiDat(); veLai(kieu()); return; }
           if (mang::daLuu().empty()) { moCaiDatMang(); return; }
           dangLam("Đang nối Wi-Fi…"); std::string l; cd.wifi = true; hoanCaiDat(); if (!mang::noiSan(&l)) { mang::hoanNoi(30000); bao(l); } veLai(kieu()); }},
        {"tai", "Nhận tệp", mang::dangNhan() ? "Đang mở" : "Tắt", mang::dangNhan(), [] { moNhanTep(); }},
        {"tay", "Cầm tay", cd.trai ? "Trái" : "Phải", cd.trai, [this] { cd.trai = !cd.trai; hoanCaiDat(); veLai(kieu()); }},
        {"trang", "Nền", cd.giay ? "Giấy trắng" : "Kính mờ", cd.giay, [this] { cd.giay = !cd.giay; hoanCaiDat(); veLai(kieu()); }},
        {"den", "Đèn đọc", cd.sang ? "Đang bật" : "Tắt", cd.sang > 0, [this] { batTatDen(); veLai(kieu()); }},
        {"sachman", "Làm sạch", "Xoá bóng", false, [] { veLai(SACH); }}};
    for (int i = 0; i < 6; ++i) {
      const O q{48 + (i % 3) * 201, 136 + (i / 3) * 212, 186, 196};
      const int m = o[i].co ? TRANG : DEN;
      tron(q, 32, o[i].co ? DEN : cd.giay ? TRANG : TRANG, 3);
      hinh(o[i].h, q.x + 20, q.y + 18, 64, m);
      chu(q.x + 20, q.y + 100, o[i].t, KieuNet{SS7, 32}, m, TRAI, 0, 38);
      chu(q.x + 20, q.y + 140, catVua(o[i].p, K30, 150), K30, m, TRAI, 0, 34);
      nut(q, o[i].v);
    }
    const struct { const char *h, *t; int v; } b[3] = {{"den", "Sáng", cd.sang}, {"am", "Ấm", cd.am}, {"loa", "Loa", cd.loa}};
    for (int i = 0; i < 3; ++i) {
      KBuoc k; k.hinhTen = b[i].h; k.ten = b[i].t; k.so = std::to_string(b[i].v); k.den = i == hang; k.hetTru = b[i].v == 0; k.hetCong = b[i].v == 10; k.giua = [this, i] { hang = i; veLai(kieu()); };
      buoc({48, 574 + i * 134, 588, 118}, k, [this, i](int d) { doi(i, d); });
    }
    const int y = 990;
    if (nghe::co()) {
      const int x = cd.trai ? 531 : 48;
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
void moNha() { mo(new ManNha); }
void veNhaThu() { ManNha m; boCat(); m.ve(); xoaNut(); }  // vẽ vào khung để thu nhỏ, không đẩy ra màn
void moNhanh() { mo(new ManNhanh); }

// ---------------------------------------------------------------- màn chờ
static int bangCho(bool ve = true) {  // trả về mép trên của bảng; ve = false thì chỉ tính
  const Ngay n = homNay();
  const bool ng = cd.choNgay && cd.kieuCho != 3 && n.co, ky = cd.choNhan && !cd.loiNhan.empty();
  const Gan* g = gan.empty() || !cd.choDoc ? nullptr : &gan[0];
  if (g && g->loai >= L_MP3) g = ganNhat(true) ? ganNhat(true) : ganNhat(false);
  std::string tg; std::vector<std::string> lg; const bool gh = chuGhim(tg, lg, cd.kieuCho == 3 ? 3 : 5); const int hg = gh ? 46 + int(lg.size()) * 46 : 0;
  if (!ng && !g && !ky && !gh) return CAO - 40;
  std::vector<std::string> l;
  if (ky) nganDong(cd.loiNhan, KieuNet{LT, 34}, 540, 3, l);
  const int h1 = ng || g ? 96 : 0, h2 = ky ? int(l.size()) * 42 + (h1 ? 34 : 0) : 0;
  const int hk = gh && h1 + h2 ? 34 : 0; const O o{40, CAO - 48 - hg - hk - h1 - h2 - 52, 604, hg + hk + h1 + h2 + 52};
  if (!ve) return o.y;
  kinh(o, 36, cd.giay);
  const int x = o.x + 32, w = o.w - 64, y = o.y + 26 + hg + hk;
  if (gh) { hinh("ghim", x, o.y + 26, 36, DEN, 2.4f); chu(x + 48, o.y + 22, catVua(tg, K34B, w - 48), K34B, DEN, TRAI, 0, 44); for (size_t i = 0; i < lg.size(); ++i) chu(x, o.y + 72 + int(i) * 46, catVua(lg[i], K34, w), K34, DEN, TRAI, 0, 46); if (hk) gach(x, o.y + 26 + hg + 14, w, 2); }
  if (ng) {
    int ad, am; amLich(n.d, n.m, n.y, ad, am);
    chu(x, y, std::string(thuTen(n.thu)) + " " + std::to_string(n.d) + "/" + std::to_string(n.m), KieuNet{SS7, uint8_t(g ? 38 : 44)}, DEN, TRAI, 0, 52);
    chu(x, y + 52, "Âm lịch " + std::to_string(ad) + " tháng " + std::to_string(am), KieuNet{SS5, 30}, DEN, TRAI, 0, 42);
  }
  if (g) {
    const int gw = ng ? 260 : w;
    chu(x, y, catVua(g->ten, K34B, gw), K34B, DEN, ng ? PHAI : TRAI, ng ? w : 0, 52);
    chu(x, y + 52, dongCho(*g), KieuNet{SS5, 30}, DEN, ng ? PHAI : TRAI, ng ? w : 0, 42);
  }
  if (ky) {
    int q = y + h1;
    if (h1) { gach(x, q + 14, w, 2); q += 30; }
    for (const auto& d : l) { chu(x, q, d, KieuNet{LT, 34}, DEN, TRAI, 0, 42); q += 42; }
  }
  return o.y;
}
std::vector<DongTin> dongTin(const std::vector<TinThe>& v, int bit, int rong) {
  std::vector<DongTin> r; const TinThe *d = nullptr, *t = nullptr;
  for (const auto& x : v) { if (!d && x.loai == MA_DANHTHIEP) d = &x; if (!t && x.loai == MA_TIEN) t = &x; }
  const KieuNet to_{SS7, 46}, vua{SS7, 40}, nho{SS5, 34};
  if (d) {
    if ((bit & 1) && !d->ten.empty()) r.push_back({catVua(d->ten, to_, rong), to_, 58});
    if (bit & 2) { std::string s = d->chuc; if (!d->noi.empty()) s += (s.empty() ? "" : ", ") + d->noi; std::vector<std::string> l; if (!s.empty()) nganDong(s, nho, rong, 2, l); for (auto& x : l) r.push_back({x, nho, 44}); }
    if ((bit & 4) && !d->may.empty()) r.push_back({catVua(nhomSo(d->may), vua, rong), vua, 54});
    if ((bit & 8) && !d->thu.empty()) r.push_back({catVua(d->thu, nho, rong), nho, 44});
    if ((bit & 16) && !d->diaChi.empty()) { std::vector<std::string> l; nganDong(d->diaChi, nho, rong, 2, l); for (auto& x : l) r.push_back({x, nho, 44}); }
  }
  if (t && (bit & 32)) {
    r.push_back({catVua(t->nganHang + " " + nhomSo(t->tk), KieuNet{SS7, 36}, rong), KieuNet{SS7, 36}, 50});
    if (!t->chuTk.empty() && !(d && (bit & 1))) r.push_back({catVua(t->chuTk, nho, rong), nho, 44});
  }
  return r;
}
int veDongTin(const std::vector<DongTin>& d, int y) { for (const auto& x : d) { chu(0, y, x.s, x.k, DEN, GIUA, RONG, x.h); y += x.h; } return y; }
namespace {
// Mã ở màn chờ: chữ sẽ nằm trong mã, và phần hiểu được để viết thành dòng.
struct MaCho { std::string ma, ten, anh; TinThe t; };  // anh: chỗ này đặt nguyên một tấm ảnh
std::vector<MaCho> maCho() { std::vector<MaCho> r; for (const std::string* p : {&cd.qrCho, &cd.qrCho2}) { std::string s; if (p->empty() || (!r.empty() && *p == cd.qrCho)) continue; MaCho m; if (loaiTep(*p) == L_ANH) { if (Storage.exists(p->c_str())) { m.anh = *p; r.push_back(m); } continue; } if (!docThe(*p, s)) continue; std::string g; tachThe(s, m.ma, g); if (m.ma.empty()) continue; m.t = hieuThe(s); m.ten = tenHien(tenDep(*p)); r.push_back(m); } return r; }
bool coMaCho() { return !maCho().empty(); }
void veMaCho(const Ngay& n) {
  const auto v = maCho(); std::vector<TinThe> t; for (const auto& m : v) t.push_back(m.t);
  auto d = dongTin(t, cd.choTin, 620); const bool hai = v.size() > 1; if (d.empty() && !hai && v[0].anh.empty()) d.push_back({catVua(v[0].ten, KieuNet{SS7, 46}, 620), KieuNet{SS7, 46}, 60});
  const int day = bangCho(false) - 20; int cao = 0; for (const auto& x : d) cao += x.h;
  int y = n.co ? 412 : 60; const auto co = [&] { return std::min(hai ? 312 : 560, day - y - cao - (hai ? 74 : 8)); };
  if (n.co && co() < (hai ? 312 : 400)) y = 148;                               // chật thì tờ lịch thu thành một dải
  while (co() < (hai ? 290 : 380) && d.size() > 1) { cao -= d.back().h; d.pop_back(); }  // vẫn chật thì bớt dòng cuối
  int ad = 0, am = 0; if (n.co) amLich(n.d, n.m, n.y, ad, am);
  if (n.co) to({0, 0, RONG, 128}, DEN);
  if (y == 148) {
    chu(40, 0, std::string(thuTen(n.thu)) + " " + std::to_string(n.d) + "/" + std::to_string(n.m), KieuNet{SS7, 50}, TRANG, TRAI, 0, 126); chu(40, 0, "Âm " + std::to_string(ad) + "/" + std::to_string(am), KieuNet{SS5, 38}, TRANG, PHAI, 604, 126);
  } else if (n.co) {
    const KieuNet so{SS7, 230}; const std::string s = std::to_string(n.d);
    chu(0, 0, thuTen(n.thu), KieuNet{SS7, 60}, TRANG, GIUA, RONG, 126);
    const int w = doRong(s, so), x0 = (RONG - w - 40 - 260) / 2, x = x0 + w + 40;
    chu(x0, 136, s, so, DEN, TRAI, 0, 270);
    chu(x, 178, "Tháng " + std::to_string(n.m), KieuNet{SS7, 54}, DEN, TRAI, 0, 66);
    chu(x, 246, std::to_string(n.y), KieuNet{SS5, 44}, DEN, TRAI, 0, 54);
    chu(x, 304, "Âm lịch " + std::to_string(ad) + "/" + std::to_string(am), KieuNet{SS5, 38}, DEN, TRAI, 0, 48);
  }
  const int c = std::max(200, co());
  if (y == 148) y += std::max(0, (day - y - c - cao - (hai ? 74 : 8)) / 3);     // còn chỗ thì thả xuống cho cân
  const auto ma = [](const O& o, const std::string& s) { if (!veQr(o, s)) chuNhieu(o.x + 10, o.y + o.h / 2 - 60, "Chữ dài quá, không vẽ được mã", KieuNet{SS5, 34}, o.w - 20, 44, 3, GIUA); };
  // Ảnh: thu vừa ô, giữ tỉ lệ, đổi sang 16 mức xám. Một ảnh đứng riêng thì dùng cả bề ngang.
  const auto anh = [](const O& o, const std::string& d) { NguonTep g; Anh a; if (!g.mo(d) || !giaiAnh(g, o.w, o.h, a)) { chuNhieu(o.x + 10, o.y + o.h / 2 - 40, "Không mở được ảnh này", KieuNet{SS5, 34}, o.w - 20, 44, 2, GIUA); return; } raiHat(a); const O q{o.x + (o.w - a.w) / 2, o.y + (o.h - a.h) / 2, a.w, a.h}; ganAnh(a, q); tron(q, 0, KHONG, 3); };
  if (!hai && !v[0].anh.empty()) { anh({32, y, RONG - 64, day - y - cao - 8}, v[0].anh); return; }
  if (!hai) ma({(RONG - c) / 2, y, c, c}, v[0].ma);
  else for (int i = 0; i < 2; ++i) { const O o{(RONG / 2 - c) / 2 + (i ? RONG / 2 - 8 : 8), y, c, c}; if (!v[i].anh.empty()) { anh({o.x, y, c, d.empty() ? std::min(c * 3 / 2, day - y - 8) : c}, v[i].anh); continue; } ma(o, v[i].ma); chu(o.x, y + c, catVua(v[i].ten, KieuNet{SS7, 32}, 272), KieuNet{SS7, 32}, DEN, GIUA, c, 44); }
  veDongTin(d, y + c + (hai ? 74 : 8));
}
}  // namespace
void veManCho() {
  boCat();
  to({0, 0, RONG, CAO}, TRANG);
  const Ngay n = homNay();
  int k = cd.kieuCho;
  bool ok = true;
  if (k == 0) {
    const Gan* g = ganNhat(true);
    if (!g) g = ganNhat(false);
    Anh a;
    if ((ok = g && anhTo(g->duong, g->loai, a))) { raiHat(a); ganAnh(a, {0, 0, RONG, CAO}); }
  } else if (k == 1) {
    Anh a;
    if ((ok = !cd.anhCho.empty() && !trongKhoa(cd.anhCho) && anhTo(cd.anhCho, loaiTep(cd.anhCho), a))) { raiHat(a); ganAnh(a, {0, 0, RONG, CAO}); }
  } else if (k == 2) {
    // ghép bìa các bộ mới đọc rồi tới thư viện, xếp lưới 2x3 sát nhau
    std::vector<const Anh*> ds; std::vector<uint32_t> da;
    int m = 0;
    const O oo[6] = {{0, 0, 342, 406}, {342, 0, 342, 406}, {0, 406, 342, 405}, {342, 406, 342, 405}, {0, 811, 342, 405}, {342, 811, 342, 405}};
    const auto dat = [&](uint32_t ma, const std::string& d, Loai l) {
      if (m >= 6 || std::find(da.begin(), da.end(), ma) != da.end()) return;
      const Anh* a = bia(ma, d, l);
      if (!a) return;
      da.push_back(ma); ganAnh(*a, oo[m].thu(3)); ++m;
    };
    for (const Gan& g : gan) if (g.loai < L_MP3) dat(g.ma, g.duong, g.loai);
    for (const Bo& b : tv.truyen) if (!b.tap.empty()) dat(b.tap[0].ma, b.tap[0].duong, b.tap[0].loai);
    for (const Bo& b : tv.taiLieu) if (m < 6 && !b.tap.empty() && b.tap[0].loai == L_EPUB) dat(b.tap[0].ma, b.tap[0].duong, b.tap[0].loai);
    ok = m >= 2;
    if (ok) { to({339, 0, 6, CAO}, DEN); to({0, 403, RONG, 6}, DEN); to({0, 808, RONG, 6}, DEN); if (m < 6) for (int i = m; i < 6; ++i) toCheo(oo[i].thu(3), 5, 12); }
  } else if (k == 3 && (!cd.qrCho.empty() || !cd.qrCho2.empty()) && coMaCho()) {
    veMaCho(n);
  } else if (k == 3 && n.co) {
    to({0, 0, RONG, 170}, DEN);
    chu(0, 0, thuTen(n.thu), KieuNet{SS7, 72}, TRANG, GIUA, RONG, 168);
    chu(0, 210, std::to_string(n.d), KieuNet{SS7, 250}, DEN, GIUA, RONG, 460);
    chu(0, 700, "Tháng " + std::to_string(n.m) + ", " + std::to_string(n.y), KieuNet{SS5, 56, 14}, DEN, GIUA, RONG, 68);
    int ad, am; amLich(n.d, n.m, n.y, ad, am);
    chu(0, 770, "Âm lịch " + std::to_string(ad) + " tháng " + std::to_string(am), KieuNet{SS5, 46}, DEN, GIUA, RONG, 64);
  } else ok = false;
  if (!ok) { veNen(); if (!coNen()) to({0, 0, RONG, CAO}, TRANG); }
  bangCho();
}
}  // namespace kg
