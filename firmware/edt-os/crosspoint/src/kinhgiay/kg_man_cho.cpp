// Màn chờ: phần tranh phủ kín màn, trên đó một tấm thông tin xếp theo hàng. Kèm màn cài đặt "Màn chờ và khoá".
#include <HalStorage.h>

#include <algorithm>
#include <cstring>

#include "kg_app.h"
#include "kg_qr.h"
#include "kg_tinthe.h"
#include "kg_truyen.h"

namespace kg {
std::string dongCho(const Gan& g);
namespace {
const char* const KCHO[4] = {"Bìa đang đọc", "Ảnh của bạn", "Ghép bìa", "Tờ lịch và mã"};
const Gan* sachCho() { const Gan* g = ganNhat(true); return g ? g : ganNhat(false); }

// ---------------------------------------------------------------- tấm thông tin
// Mỗi mục một hàng đủ bề ngang, hàng nào không có gì thì không chiếm chỗ.
struct Tam {
  bool ngay = false; const Gan* g = nullptr; std::string tg; std::vector<std::string> lg, nhan; int cao = 0;
  static constexpr int H_NGAY = 112, H_DOC = 118, DONG = 44, CACH = 20, CHAN = 56;
  Tam() {
    ngay = cd.choNgay && cd.kieuCho != 3 && homNay().co;
    if (cd.choDoc) g = sachCho();
    if (!chuGhim(tg, lg, cd.kieuCho == 3 ? 3 : 5)) { tg.clear(); lg.clear(); }
    if (cd.choNhan && !cd.loiNhan.empty()) nganDong(cd.loiNhan, KieuNet{SS5, 32}, 540, 3, nhan);
    int n = 0;
    const auto them = [&](int h) { cao += h + (n++ ? CACH : 0); };
    if (ngay) them(H_NGAY);
    if (g) them(H_DOC);
    if (!tg.empty()) them(DONG + int(lg.size()) * DONG);
    if (!nhan.empty()) them(int(nhan.size()) * DONG);
    if (cao) cao += 24 + 8 + CHAN;
  }
  int dinh() const { return cao ? MAN_H - 32 - cao : MAN_H - 32; }
};
void veCachMo(int cy, bool tat);
void veTam(const Tam& t, bool tat) {
  if (!t.cao) return;
  const O o{32, t.dinh(), MAN_W - 64, t.cao};
  kinh(o, 36, cd.giay);
  const int x = o.x + 32, w = o.w - 64; int y = o.y + 24; bool dau = true;
  const auto ke = [&] { if (!dau) { gach(x, y + Tam::CACH / 2 - 1, w, 2); y += Tam::CACH; } dau = false; };
  if (t.ngay) {
    ke(); const Ngay n = homNay(); int ad, am; amLich(n.d, n.m, n.y, ad, am);
    const KieuNet so{SS7, 116}; const std::string s = std::to_string(n.d); const int sw = doRong(s, so);
    chu(x, y, s, so, DEN, TRAI, 0, Tam::H_NGAY - 4);
    chu(x + sw + 28, y + 6, std::string(thuTen(n.thu)) + ", tháng " + std::to_string(n.m), KieuNet{SS7, 40}, DEN, TRAI, 0, 52);
    chu(x + sw + 28, y + 60, "Âm lịch " + std::to_string(ad) + " tháng " + std::to_string(am), KieuNet{SS5, 32}, DEN, TRAI, 0, 42);
    y += Tam::H_NGAY;
  }
  if (t.g) {
    ke(); const Gan& g = *t.g;
    chu(x, y, catVua(g.ten, KieuNet{SS7, 36}, w), KieuNet{SS7, 36}, DEN, TRAI, 0, 48);
    chu(x, y + 48, catVua(dongCho(g), KieuNet{SS5, 32}, w), KieuNet{SS5, 32}, DEN, TRAI, 0, 42);
    vach({x, y + 98, w, 14}, g.tong ? int(std::min<uint64_t>(1000, (uint64_t(g.trang) + 1) * 1000 / g.tong)) : 0);
    y += Tam::H_DOC;
  }
  if (!t.tg.empty()) {
    ke(); hinh("ghim", x, y + 4, 34, DEN, 2.4f); chu(x + 46, y, catVua(t.tg, K34B, w - 46), K34B, DEN, TRAI, 0, Tam::DONG); y += Tam::DONG;
    for (const auto& s : t.lg) { chu(x, y, catVua(s, K34, w), K34, DEN, TRAI, 0, Tam::DONG); y += Tam::DONG; }
  }
  if (!t.nhan.empty()) { ke(); for (const auto& s : t.nhan) { chu(x, y, s, KieuNet{SS5, 32}, DEN, TRAI, 0, Tam::DONG); y += Tam::DONG; } }
  veCachMo(o.d() - Tam::CHAN - 4, tat);
}
void veCachMo(int cy, bool tat) {
  const std::string c = tat ? "Đã tắt hẳn. Giữ phím Nguồn để bật" : cd.moCho == 2 ? "Chạm hoặc bấm Nguồn để mở" : cd.moCho == 1 ? "Bấm Nguồn rồi nhập mã PIN" : "Bấm phím Nguồn để mở";
  const int cw = doRong(c, K30), cx = (MAN_W - cw - 44) / 2;
  hinh(tat ? "nguon" : "khoa", cx, cy + 9, 34, DEN, 2.4f); chu(cx + 44, cy, c, K30, DEN, TRAI, 0, 52);
}

// ---------------------------------------------------------------- phần tranh
// Ảnh đủ cỡ của kiểu đang dùng giữ trong bộ nhớ: vào màn chờ lần sau, hay xem thử, không phải giải lại.
struct { std::string khoa; Anh a; } tranh;
std::vector<const Gan*> sachGhep(std::vector<const Bo*>& bo) {
  std::vector<const Gan*> g; std::vector<uint32_t> da;
  const auto moi = [&](uint32_t m) { if (std::find(da.begin(), da.end(), m) != da.end()) return false; da.push_back(m); return true; };
  for (const Gan& x : gan) if (x.loai < L_MP3 && moi(x.ma)) g.push_back(&x);
  for (const Bo& b : tv.truyen) if (!b.tap.empty() && moi(b.tap[0].ma)) bo.push_back(&b);
  for (const Bo& b : tv.taiLieu) if (!b.tap.empty() && b.tap[0].loai == L_EPUB && moi(b.tap[0].ma)) bo.push_back(&b);
  return g;
}
std::string khoaTranh(int k) {
  if (k == 0) { const Gan* g = sachCho(); return g ? "0" + std::to_string(g->ma) : ""; }
  if (k == 1) return cd.anhCho.empty() || trongKhoa(cd.anhCho) || !Storage.exists(cd.anhCho.c_str()) ? "" : "1" + cd.anhCho;
  std::string s = "2"; std::vector<const Bo*> b; int n = 0;
  for (const Gan* g : sachGhep(b)) if (n++ < 9) s += std::to_string(g->ma) + ",";
  for (const Bo* x : b) if (n++ < 9) s += std::to_string(x->tap[0].ma) + ",";
  return s;
}
// Sáu bìa mới đọc rồi tới thư viện, lưới 2 x 3 trong một ô bất kỳ. Trả về số bìa có thật.
int veGhep(const O& o, int day) {
  std::vector<const Anh*> v; std::vector<const Bo*> bo; int m = 0;
  const auto oThu = [&](int i) { const int c = i % 2, h = i / 2; const int x0 = o.x + (o.w + day) * c / 2, y0 = o.y + (o.h + day) * h / 3; return O{x0, y0, (o.w - day) / 2, (o.h - 2 * day) / 3}; };
  const auto dat = [&](uint32_t ma, const std::string& d, Loai l) { if (m >= 6) return; if (const Anh* a = bia(ma, d, l)) ganAnh(*a, oThu(m++)); };
  to(o, DEN);
  for (const Gan* g : sachGhep(bo)) dat(g->ma, g->duong, g->loai);
  for (const Bo* b : bo) dat(b->tap[0].ma, b->tap[0].duong, b->tap[0].loai);
  for (int i = m; i < 6; ++i) { to(oThu(i), TRANG); toCheo(oThu(i), 5, 12); }
  return m;
}
bool veTranh(int k) {
  const std::string s = khoaTranh(k);
  if (s.empty()) return false;
  if (tranh.khoa != s || !tranh.a) {
    tranh.khoa.clear();
    if (k == 2) { if (veGhep({0, 0, MAN_W, MAN_H}, 6) < 2) return false; if (tranh.a.cap(MAN_W, MAN_H)) { std::memcpy(tranh.a.d.p, khung(), size_t(MAN_W) * MAN_H); tranh.khoa = s; } return true; }
    const Gan* g = k ? nullptr : sachCho();
    if (!(k ? anhTo(cd.anhCho, loaiTep(cd.anhCho), tranh.a) : anhTo(g->duong, g->loai, tranh.a))) { tranh.a = Anh(); return false; }
    raiHat(tranh.a); tranh.khoa = s;
  }
  ganAnh(tranh.a, {0, 0, MAN_W, MAN_H});
  return true;
}

// ---------------------------------------------------------------- tờ lịch và mã
struct MaCho { std::string ma, ten, anh; TinThe t; };  // anh: chỗ này đặt nguyên một tấm ảnh
std::vector<MaCho> maCho() {
  std::vector<MaCho> r;
  for (const std::string* p : {&cd.qrCho, &cd.qrCho2}) {
    std::string s; if (p->empty() || (!r.empty() && *p == cd.qrCho)) continue;
    MaCho m;
    if (loaiTep(*p) == L_ANH) { if (Storage.exists(p->c_str())) { m.anh = *p; r.push_back(m); } continue; }
    if (!docThe(*p, s)) continue;
    std::string g; tachThe(s, m.ma, g); if (m.ma.empty()) continue;
    m.t = hieuThe(s); m.ten = tenHien(tenDep(*p)); r.push_back(m);
  }
  return r;
}
// Đầu tờ lịch: dải đen ghi thứ, số ngày thật lớn, tháng và âm lịch bên phải. Cao 412.
void veDauLich(const Ngay& n) {
  int ad, am; amLich(n.d, n.m, n.y, ad, am);
  to({0, 0, MAN_W, 128}, DEN);
  const KieuNet so{SS7, 230}; const std::string s = std::to_string(n.d);
  chu(0, 0, thuTen(n.thu), KieuNet{SS7, 60}, TRANG, GIUA, MAN_W, 126);
  const int w = doRong(s, so), x0 = (MAN_W - w - 40 - 260) / 2, x = x0 + w + 40;
  chu(x0, 136, s, so, DEN, TRAI, 0, 270);
  chu(x, 178, "Tháng " + std::to_string(n.m), KieuNet{SS7, 54}, DEN, TRAI, 0, 66);
  chu(x, 246, std::to_string(n.y), KieuNet{SS5, 44}, DEN, TRAI, 0, 54);
  chu(x, 304, "Âm lịch " + std::to_string(ad) + "/" + std::to_string(am), KieuNet{SS5, 38}, DEN, TRAI, 0, 48);
}
// Lưới cả tháng, hôm nay nền đen. Ngày mùng một và rằm có chấm dưới số.
void veLuoiThang(const Ngay& n, int y, int day) {
  static const char* const T[7] = {"T2", "T3", "T4", "T5", "T6", "T7", "CN"};
  const int j1 = soNgay(1, n.m, n.y), so = soNgay(1, n.m % 12 + 1, n.y + n.m / 12) - j1, lech = (n.thu + 6 - (n.d - 1) % 7 + 7) % 7;
  const int hg = (lech + so + 6) / 7, h = std::min(100, (day - y - 52) / hg), x0 = 40, w = 604;
  y += std::max(0, (day - y - 52 - hg * h) / 2);
  for (int i = 0; i < 7; ++i) chu(x0 + w * i / 7, y, T[i], K30B, DEN, GIUA, w / 7, 44);
  gach(x0, y + 46, w, 2); y += 52;
  for (int d = 1; d <= so; ++d) {
    const int i = lech + d - 1, cx = x0 + w * (2 * (i % 7) + 1) / 14, cy = y + (i / 7) * h + h / 2; const bool nay = d == n.d;
    if (nay) tron({cx - 38, cy - h / 2 + 3, 76, h - 6}, 20, DEN);
    chu(cx - 43, cy - 26, std::to_string(d), KieuNet{nay || i % 7 == 6 ? SS7 : SS5, 38}, nay ? TRANG : DEN, GIUA, 86, 46);
    int a, b; amLich(d, n.m, n.y, a, b); if ((a == 1 || a == 15) && h >= 56) hinhTron(cx, cy + 25, 4, nay ? TRANG : DEN);
  }
}
void veMaCho(const Ngay& n, int day, const std::vector<MaCho>& v) {
  std::vector<TinThe> t; for (const auto& m : v) t.push_back(m.t);
  auto d = dongTin(t, cd.choTin, 620); const bool hai = v.size() > 1; if (d.empty() && !hai && v[0].anh.empty()) d.push_back({catVua(v[0].ten, KieuNet{SS7, 46}, 620), KieuNet{SS7, 46}, 60});
  int cao = 0; for (const auto& x : d) cao += x.h;
  int y = n.co ? 412 : 60; const auto co = [&] { return std::min(hai ? 312 : 560, day - y - cao - (hai ? 74 : 8)); };
  if (n.co && co() < (hai ? 312 : 400)) y = 148;                               // chật thì tờ lịch thu thành một dải
  while (co() < (hai ? 290 : 380) && d.size() > 1) { cao -= d.back().h; d.pop_back(); }  // vẫn chật thì bớt dòng cuối
  if (n.co && y == 148) {
    int ad, am; amLich(n.d, n.m, n.y, ad, am); to({0, 0, MAN_W, 128}, DEN);
    chu(40, 0, std::string(thuTen(n.thu)) + " " + std::to_string(n.d) + "/" + std::to_string(n.m), KieuNet{SS7, 50}, TRANG, TRAI, 0, 126); chu(40, 0, "Âm " + std::to_string(ad) + "/" + std::to_string(am), KieuNet{SS5, 38}, TRANG, PHAI, 604, 126);
  } else if (n.co) veDauLich(n);
  const int c = std::max(200, co());
  if (y == 148) y += std::max(0, (day - y - c - cao - (hai ? 74 : 8)) / 3);     // còn chỗ thì thả xuống cho cân
  const auto ma = [](const O& o, const std::string& s) { if (!veQr(o, s)) chuNhieu(o.x + 10, o.y + o.h / 2 - 60, "Chữ dài quá, không vẽ được mã", KieuNet{SS5, 34}, o.w - 20, 44, 3, GIUA); };
  // Ảnh: thu vừa ô, giữ tỉ lệ, đổi sang 16 mức xám. Một ảnh đứng riêng thì dùng cả bề ngang.
  const auto anh = [](const O& o, const std::string& p) { NguonTep g; Anh a; if (!g.mo(p) || !giaiAnh(g, o.w, o.h, a)) { chuNhieu(o.x + 10, o.y + o.h / 2 - 40, "Không mở được ảnh này", KieuNet{SS5, 34}, o.w - 20, 44, 2, GIUA); return; } raiHat(a); const O q{o.x + (o.w - a.w) / 2, o.y + (o.h - a.h) / 2, a.w, a.h}; ganAnh(a, q); tron(q, 0, KHONG, 3); };
  if (!hai && !v[0].anh.empty()) { anh({32, y, MAN_W - 64, day - y - cao - 8}, v[0].anh); return; }
  if (!hai) ma({(MAN_W - c) / 2, y, c, c}, v[0].ma);
  else for (int i = 0; i < 2; ++i) { const O o{(MAN_W / 2 - c) / 2 + (i ? MAN_W / 2 - 8 : 8), y, c, c}; if (!v[i].anh.empty()) { anh({o.x, y, c, d.empty() ? std::min(c * 3 / 2, day - y - 8) : c}, v[i].anh); continue; } ma(o, v[i].ma); chu(o.x, y + c, catVua(v[i].ten, KieuNet{SS7, 32}, 272), KieuNet{SS7, 32}, DEN, GIUA, c, 44); }
  veDongTin(d, y + c + (hai ? 74 : 8));
}
bool veLichMa(int day) {
  const Ngay n = homNay(); const auto v = maCho();
  if (!v.empty()) { veMaCho(n, day - 20, v); return true; }
  if (!n.co) return false;
  if (day < 780) {                                                            // tấm thông tin cao quá thì chỉ còn chỗ cho phần đầu
    veDauLich(n); return true;
  }
  veDauLich(n); veLuoiThang(n, 416, day - 16);
  return true;
}
}  // namespace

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
int veDongTin(const std::vector<DongTin>& d, int y) { for (const auto& x : d) { chu(0, y, x.s, x.k, DEN, GIUA, MAN_W, x.h); y += x.h; } return y; }
void veManCho(bool tat) {
  boCat(); to({0, 0, MAN_W, MAN_H}, TRANG);
  const Tam t; const int k = cd.kieuCho;
  if (k == 3 && !t.cao) { if (!veLichMa(MAN_H - 92)) veNen(); veCachMo(MAN_H - 84, tat); return; }  // nền trắng: dòng mở máy đứng thẳng ở đáy, không cần tấm
  if (!(k == 3 ? veLichMa(t.dinh()) : veTranh(k))) { veNen(); if (!coNen()) to({0, 0, MAN_W, MAN_H}, TRANG); }
  veTam(t, tat);
}

// ---------------------------------------------------------------- cài đặt màn chờ và khoá
namespace {
struct ManKieuCho : ManHinh {
  static constexpr int W = 139, H = 247;
  Anh nho[4]; std::string khoa[4]; int dangLam_ = 0; bool xong[4] = {};
  const char* ten() override { return "tccho"; }
  Day kieu() override { return XAM; }
  static O oThu(int i) { return {40 + i * 155, 206, W, H}; }
  void vao() override { for (int i = 0; i < 4; ++i) { const std::string s = i == 3 ? cd.qrCho + "|" + cd.qrCho2 : khoaTranh(i); if (!xong[i] || khoa[i] != s) { khoa[i] = s; xong[i] = false; } } dangLam_ = 0; }
  // Hình nhỏ dựng lần lượt lúc rảnh, mỗi vòng một cái: màn mở ra ngay, bấm chọn không phải chờ.
  void nhip() override {
    while (dangLam_ < 4 && xong[dangLam_]) ++dangLam_;
    if (dangLam_ >= 4 || manBan()) return;
    const int i = dangLam_++; xong[i] = true; nho[i] = Anh();
    if (i < 2 && !khoa[i].empty()) {
      const Gan* g = i ? nullptr : sachCho(); const Anh* b = g ? bia(g->ma, g->duong, g->loai) : nullptr;
      if (i) { if (!anhTo(cd.anhCho, loaiTep(cd.anhCho), nho[i], W, H)) nho[i] = Anh(); }
      else if (b) chup(i, [&](const O& o) { ganAnh(*b, o); });
    } else if (i == 2) chup(i, [&](const O& o) { if (veGhep(o, 2) < 2) to(o, TRANG); });
    veLai(XAM);
  }
  template <typename F> void chup(int i, F ve_) { const O o = oThu(i); boCat(); ve_(o); if (nho[i].cap(W, H)) for (int y = 0; y < H; ++y) std::memcpy(nho[i].d.p + y * W, khung() + (o.y + y) * MAN_W + o.x, W); }
  static void lichNho(const O& o) {  // tờ lịch vẽ thẳng, không cần thu nhỏ
    const Ngay n = homNay(); to(o, TRANG); to({o.x, o.y, o.w, 34}, DEN);
    chu(o.x, o.y + 40, n.co ? std::to_string(n.d) : "--", KieuNet{SS7, 72}, DEN, GIUA, o.w, 76);
    if (!cd.qrCho.empty() || !cd.qrCho2.empty()) hinh("qr", o.x + 35, o.y + 124, 70);
    else for (int i = 0; i < 28; ++i) to({o.x + 13 + (i % 7) * 16, o.y + 130 + (i / 7) * 18, 9, 9}, DEN);
  }
  void menu(MenuMan& m) override { m.ten = "Màn chờ"; m.them("ghim", "Ghim nội dung", [this] { ghim_(); }); m.them("qr", "Mã và chữ", moThongTinCho); m.them("sua", "Sửa lời nhắn", suaNhan); m.them("khoa", "Xem thử", xemCho); }
  static void suaNhan() { goChu("Lời nhắn ở màn chờ", cd.loiNhan, [](const std::string& s) { cd.loiNhan = s; cd.choNhan = !s.empty(); hoanCaiDat(); veLai(XAM); }); }
  void ghim_() {
    static const char* const MA[4] = {"", "lua:Việc cần làm", "lich", "troi"}; std::vector<MucChon> v(4); v[0].ten = "Không ghim gì"; v[1].ten = "Việc cần làm"; v[1].phu = "Các việc chưa xong"; v[1].hinh = "viec"; v[2].ten = "Ngày sắp tới"; v[2].phu = "Lễ, rằm, mùng một"; v[2].hinh = "lich"; v[3].ten = "Thời tiết"; v[3].phu = "Hôm nay và hai ngày tới"; v[3].hinh = "maynang";
    int x = -1; for (int i = 0; i < 4; ++i) if (cd.ghimCho == MA[i]) x = i;
    chonMot("Ghim lên màn chờ", v, x, [](int i) { ghim(MA[i]); veLai(XAM); });
  }
  // Đặt cách mở máy. Chọn mã PIN thì hỏi mã trước; chưa có mã thì đặt luôn, chung với Khoá truyện và Thẻ riêng tư.
  static void datMo(int i) {
    const auto lam = [i] { cd.moCho = i; hoanCaiDat(); veLai(); };
    if (i != 1 || cd.moCho == 1) { lam(); return; }
    const auto pin = [lam] { moBangPin("Khoá máy bằng mã PIN", [lam] { lam(); bao("Từ giờ mở máy phải nhập mã PIN"); }); };
    if (biMat("pin").empty()) hoiLai("Đặt mã PIN", "Mã này mở máy, mở truyện đã khoá và Thẻ riêng tư. Quên mã thì không mở lại trên máy được, nên nhớ kỹ.", "Đặt mã PIN", pin); else pin();
  }
  void chonAnh() { moChonAnh("Ảnh màn chờ", "/Anh/ManCho", [](const std::string& d) { cd.anhCho = d; cd.kieuCho = 1; hoanCaiDat(); veLai(XAM); }); }
  void dung(int k) { if (k == 1 && cd.anhCho.empty()) { chonAnh(); return; } cd.kieuCho = k; hoanCaiDat(); veLai(XAM); }
  bool sang(int d) override { const int b = d > 0 ? 1 : 3; int k = (cd.kieuCho + b) % 4; if (k == 1 && cd.anhCho.empty()) k = (k + b) % 4; dung(k); return true; }  // chưa chọn ảnh thì lướt qua, không kẹt ở màn chọn ảnh
  void ve() override {
    boCat(); to({0, 0, MAN_W, MAN_H}, TRANG); tt(); dauNho("Màn chờ và khoá", "phat", xemCho);
    const int k = cd.kieuCho;
    for (int i = 0; i < 4; ++i) {
      const O o = oThu(i);
      if (i == 3) lichNho(o.thu(4)); else if (nho[i]) ganAnh(nho[i], o, true, 24);
      else { tron(o, 24, TRANG); if (xong[i]) hinh(i == 1 ? "anh" : "sach", o.x + 40, o.y + 94, 60); }
      tron(o, 24, KHONG, i == k ? 8 : 3);
      chuNhieu(o.x - 6, o.d() + 8, KCHO[i], i == k ? K30B : K30, W + 12, 36, 2, GIUA);
      nut({o.x - 7, o.y, W + 15, H + 84}, [this, i] { dung(i); });
    }
    if (k == 1) nutTo({40, 552, 604, 105}, "Chọn ảnh khác", false, [this] { chonAnh(); }, "anh");
    else if (k == 3) nutTo({40, 552, 604, 105}, "Mã và chữ", false, moThongTinCho, "qr");
    else { tron({40, 552, 604, 105}, 28, KHONG, 2); chuNhieu(60, 562, k ? "Sáu cuốn mới đọc, thiếu thì lấy thêm trong tủ sách." : "Bìa cuốn mở gần nhất. Chưa đọc cuốn nào thì hiện hình nền.", K30, 564, 42, 2, GIUA); }
    chu(40, 680, "Hiện thêm trên màn chờ", K34B, DEN, TRAI, 0, 48);
    bat({40, 736, 294, 96}, k == 3 ? "Ngày (có sẵn)" : "Ngày và âm lịch", cd.choNgay || k == 3, [k] { if (k == 3) { bao("Tờ lịch luôn có ngày"); return; } cd.choNgay = !cd.choNgay; hoanCaiDat(); veLai(); });
    bat({350, 736, 294, 96}, "Đang đọc", cd.choDoc, [] { cd.choDoc = !cd.choDoc; hoanCaiDat(); veLai(); });
    bat({40, 848, 294, 96}, cd.ghimCho.empty() ? "Ghim nội dung" : "Ghim: " + (cd.ghimCho == "lich" ? std::string("Ngày lễ") : cd.ghimCho == "troi" ? std::string("Thời tiết") : cd.ghimCho.compare(0, 4, "lua:") ? cd.ghimCho : cd.ghimCho.substr(4)), !cd.ghimCho.empty(), [this] { ghim_(); });
    bat({350, 848, 294, 96}, "Lời nhắn", cd.choNhan, [] { if (cd.choNhan) { cd.choNhan = false; hoanCaiDat(); veLai(); } else suaNhan(); });
    chu(40, 966, "Mở máy bằng", K34B, DEN, TRAI, 0, 48);
    chon({40, 1022, 604, 105}, {"Phím Nguồn", "Mã PIN", "Chạm"}, cd.moCho, datMo);
    chu(40, 1138, cd.moCho == 2 ? "Dễ mở nhầm trong túi" : cd.moCho ? "Chạm màn không mở, bấm Nguồn rồi nhập mã" : "Chạm màn không mở", K30, DEN, GIUA, 604, 44);
  }
};
}  // namespace
void moKieuCho() { mo(new ManKieuCho); }
}  // namespace kg
