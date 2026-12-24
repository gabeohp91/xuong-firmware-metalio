// Mục Nghe: ba thẻ Phát, Kho, Phim; màn chương; màn chọn giọng đọc.
#include <Arduino.h>

#include <algorithm>
#include <cstring>

#include "kg_app.h"
#include "kg_nghe.h"
#include "kg_truyen.h"

namespace kg {
void timMoiThu();
namespace {
std::string phut(uint32_t ms) { const uint32_t g = ms / 1000; return g < 60 ? std::to_string(g) + " giây" : std::to_string(g / 60) + " phút"; }
std::string dongHo(uint32_t ms) { const unsigned g = ms / 1000; char b[20]; if (g < 3600) snprintf(b, sizeof(b), "%u:%02u", g / 60, g % 60); else snprintf(b, sizeof(b), "%u:%02u:%02u", g / 3600, g / 60 % 60, g % 60); return b; }
// Ảnh bìa: bia.jpg hay ảnh đầu tiên trong thư mục của cuốn.
const Anh* biaNghe(const std::string& duong) {
  static std::string cu; static Anh a; const std::string tm = thuMucCha(duong);
  if (tm == cu) return a ? &a : nullptr;
  cu = tm; a = Anh(); if (tm == NGHE || tm == "/") return nullptr;
  std::vector<MucTM> v; lietKe(tm, v, 500); std::sort(v.begin(), v.end(), [](const MucTM& x, const MucTM& y) { return xepTuNhien(x.ten, y.ten); });
  for (const auto& m : v) if (!m.thuMuc && laAnh(m.ten)) { NguonTep g; if (g.mo(tm + "/" + m.ten) && giaiAnh(g, 250, 250, a, true)) { raiHat(a); return &a; } }
  a = Anh(); return nullptr;
}
struct ManChuong : ManHinh {
  Bo b; int trang = 0; static constexpr int N = 7; explicit ManChuong(const Bo& x) : b(x) { const Bo* d = nghe::bo(); if (d && !b.tap.empty() && d->duong == b.duong && !d->tap.empty() && d->tap[0].duong == b.tap[0].duong) trang = nghe::tap() / N; }
  const char* ten() override { return "chuong"; } int tong() const { return std::max(1, (int(b.tap.size()) + N - 1) / N); }
  void lat(int d) { sangTrang(trang, tong(), d); } bool sang(int d) override { lat(d); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho(b.ten); const std::string dang = nghe::co() ? nghe::duong() : "";
    for (int k = 0; k < N && trang * N + k < int(b.tap.size()); ++k) {
      const int i = trang * N + k, y = 208 + k * 122; const Tep& t = b.tap[i]; const bool d = t.duong == dang; ChoDoc c; std::string p = coVN(t.co);
      if (d) p = std::string(nghe::dangPhat() ? "Đang nghe, " : "Đang dừng, ") + phut(nghe::cho()); else if (docCho(t.ma, c)) p = c.xong ? "Đã nghe" : c.cho > 1000 ? "Nghe tới " + phut(c.cho) + (c.tong ? " / " + phut(c.tong) : "") : c.tong ? phut(c.tong) : p;
      chu(40, y, std::to_string(i + 1), K34B, DEN, TRAI, 0, 122); chu(110, y + 20, catVua(tenHien(tenDep(t.duong)), K34B, 460), K34B, DEN, TRAI, 0, 44); chu(110, y + 64, p, K30, DEN, TRAI, 0, 36); if (d) hinh("loa", 588, y + 35, 52);
      gach(40, y + 120, 604, 2); nut({24, y, 636, 122}, [this, i] { const Bo x = b; if (x.tap[i].loai == L_PHIM) { moXem(x, i); return; } dangLam("Đang mở…"); nghe::phatTep(x, i); lui(); moNgheMan(); });
    }
    nutTrang(CAO - 145, trang, tong(), [this](int t) { trang = t; veLai(); });
  }
};
// Chọn giọng đọc và tốc độ. Đang đọc sách thì đổi là nghe ngay.
struct ManGiong : ManHinh {
  std::vector<std::string> v; int trang = 0; static constexpr int N = 4; const char* ten() override { return "giong"; }
  void vao() override { v = nghe::dsGiong(); const std::string d = nghe::giongDang(); for (size_t i = 0; i < v.size(); ++i) if (v[i] == d) trang = int(i) / N; }
  int tong() const { return std::max(1, (int(v.size()) + N - 1) / N); }
  void lat(int d) { sangTrang(trang, tong(), d); } bool sang(int d) override { lat(d); return true; }
  static bool dangThu() { return nghe::laGiong() && nghe::duong().empty(); }
  void thu() { nghe::docSach("Nghe thử giọng", "", {"Trời vừa sáng, sương còn phủ trên mặt sông. Ông lão chống sào đẩy con đò ra giữa dòng, rồi hỏi cô bé: con muốn sang bến nào?"}, {0}); }
  void nhip() override { static bool cu = false; const bool m = dangThu(); if (m != cu) { cu = m; veLai(); } }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Giọng đọc"); const std::string d = nghe::giongDang();
    if (v.empty()) trong_(400, "nghe", "Chưa có giọng đọc", "Gửi tệp giọng .vtts qua Nhận tệp, hoặc chép vào thư mục .may/giong trên thẻ.");
    for (int k = 0; k < N && trang * N + k < int(v.size()); ++k) { const std::string t = v[trang * N + k]; hang(212 + k * 122, 122, "chu", tenDep(t), "", "", [t] { if (dangThu()) nghe::tat(); nghe::doiGiong(t); veLai(); }, nullptr, t == d ? "dung2" : nullptr); }
    nutTrang(716, trang, tong(), [this](int t) { trang = t; veLai(); });
    KBuoc k; k.ten = "Tốc độ"; k.so = std::to_string(nghe::tocDo()) + "%"; k.coSo = 60; k.hetTru = nghe::tocDo() <= 70; k.hetCong = nghe::tocDo() >= 150; k.den = true; buoc({40, 850, 604, 130}, k, [](int n) { nghe::datTocDo(std::min(150, nghe::tocDo() + (n > 0 ? 10 : -10))); veLai(); });
    const bool sach = nghe::co() && !dangThu();
    if (sach) chu(40, CAO - 144, nghe::laGiong() ? "Đổi xong, máy đọc tiếp bằng giọng mới" : "Dừng bài đang phát để nghe thử giọng", K30, DEN, GIUA, 604, 112);
    else if (!v.empty()) nutTo({40, CAO - 144, 604, 112}, dangThu() ? "Dừng nghe thử" : "Nghe thử", true, [this] { if (dangThu()) nghe::tat(); else thu(); veLai(); }, dangThu() ? "dung" : "nghe");
  }
};
// Bài kế: trong cuốn thì sang chương; tệp lẻ thì sang bài lẻ kế bên trong kho. Bài dài nghe tiếp chỗ cũ, bài ngắn phát từ đầu.
void doiBai(int d) {
  if (!nghe::co()) { bao("Chưa phát bài nào"); return; }
  if (!nghe::laGiong() && nghe::soTap() > 1) { if (d > 0 && nghe::tap() + 1 >= nghe::soTap()) { bao("Đã hết, đây là chương cuối"); return; } if (d < 0 && !nghe::tap() && nghe::cho() <= 5000) { bao("Đang ở chương đầu"); return; } }
  if (nghe::laGiong() || nghe::soTap() > 1 || !nghe::bo() || (d < 0 && nghe::cho() > 5000)) { nghe::chuyen(d); return; }
  const std::string dg = nghe::duong(); std::vector<int> v; int x = -1;
  for (size_t i = 0; i < tv.nghe.size(); ++i) { const Bo& b = tv.nghe[i]; if (b.tap.size() != 1 || b.tap[0].loai == L_PHIM) continue; if (b.tap[0].duong == dg) x = int(v.size()); v.push_back(int(i)); }
  if (x < 0 || x + d < 0 || x + d >= int(v.size())) { if (d < 0) nghe::nhayToi(0); bao(d < 0 ? "Đang ở bài đầu" : "Đã hết, đây là bài cuối"); return; }
  const Bo b = tv.nghe[v[x + d]]; ChoDoc c; nghe::phatTep(b, 0, docCho(b.tap[0].ma, c) && c.tong > 600000 ? -1 : 0);
}
void tua(int d) { if (!nghe::co()) return; const int64_t c = int64_t(nghe::cho()) + d * (nghe::laGiong() ? 10 : 30000); nghe::nhayToi(uint32_t(std::max<int64_t>(0, c))); }
void phatBo(const Bo& b0) { const Bo b = b0; int t = 0; for (const Gan& g : gan) { size_t i = 0; while (i < b.tap.size() && b.tap[i].duong != g.duong) ++i; if (i < b.tap.size()) { t = int(i); break; } } if (b.tap[t].loai == L_PHIM) { moXem(b, t); return; } dangLam("Đang mở…"); nghe::phatTep(b, t); moNgheMan(); }
void moBo(const Bo& b0) { const Bo b = b0; if (b.tap.size() > 1) mo(new ManChuong(b)); else phatBo(b); }

int theNghe = 0;  // thẻ đang mở: 0 Phát, 1 Kho, 2 Phim
struct ManNghe : ManHinh {
  uint32_t dauVet = 0, nacVe = 0; O oVach{64, 582, 556, 24}; int trang[3] = {}; std::vector<int> x;
  const char* ten() override { return theNghe == 0 ? "nghe" : theNghe == 1 ? "khonghe" : "khophim"; }
  void vao() override { lapDs(); }
  void lapDs() { x.clear(); if (!theNghe) return; for (size_t i = 0; i < tv.nghe.size(); ++i) if (!tv.nghe[i].tap.empty() && (tv.nghe[i].tap[0].loai == L_PHIM) == (theNghe == 2)) x.push_back(int(i)); trang[theNghe] = std::min(trang[theNghe], tong() - 1); }
  void moThe(int t) { theNghe = t; lapDs(); veLai(); }
  int moi() const { return x.size() > 5 ? 4 : 5; }
  int tong() const { return std::max(1, (int(x.size()) + moi() - 1) / moi()); }
  void lat(int d) { sangTrang(trang[theNghe], tong(), d); }
  void menu(MenuMan& m) override {
    if (theNghe) { m.ten = theNghe == 1 ? "Kho nghe" : "Kho phim"; if (!x.empty()) m.phu = "Giữ tay vào một dòng thì ra menu của dòng đó"; m.them("tim", "Tìm", [] { timMoiThu(); }); m.them("tai", "Nhận tệp", moNhanTep); m.them("sachman", "Quét thẻ", quetLaiThe); m.them("chu", "Giọng đọc", moGiong); m.them("rac", "Thùng rác", moRac); return; }
    const bool co = nghe::co(), gi = nghe::laGiong(); const std::string d = nghe::duong(); m.ten = co ? nghe::ten() : "Nghe";
    if (gi && !d.empty()) m.them("sach", "Mở tài liệu", [] { moDangDoc(); });
    m.them("hen", "Hẹn tắt", [] { hen(); }); m.them("chu", "Giọng đọc", moGiong);
    if (co) { m.them("lsu", "Từ đầu", [] { nghe::nhayToi(0); veLai(); }); m.them("thao", "Tắt hẳn", [] { nghe::tat(); veLai(); bao("Đã tắt hẳn"); }); if (!d.empty()) m.them("thumuc", "Tệp, đổi tên", [d] { moTep(d); }); }
    m.them("doi", cd.ngheHang ? "Kiểu bánh xe" : "Kiểu hàng nút", [] { cd.ngheHang = !cd.ngheHang; hoanCaiDat(); veLai(); });
  }
  // Menu của một cuốn, khi giữ tay vào dòng đó trong Kho.
  void giuBo(const Bo& b0) {
    const Bo b = b0; const bool nhieu = b.tap.size() > 1, ph = b.tap[0].loai == L_PHIM; MenuMan m; m.ten = b.ten; m.phu = dongPhu(b);
    std::vector<std::string> tep; for (const Tep& t : b.tap) tep.push_back(t.duong); const std::string goc = nhieu ? thuMucCha(tep[0]) : tep[0]; const auto sau = [this] { lapDs(); veLai(); };
    m.them("phat", ph ? "Xem" : "Nghe", [b] { phatBo(b); }); if (nhieu) m.them("mucluc", ph ? "Các phim" : "Chương", [b] { mo(new ManChuong(b)); });
    if (!ph) m.them("lsu", "Từ đầu", [b] { dangLam("Đang mở…"); nghe::phatTep(b, 0, 0); moNgheMan(); });
    m.them("thumuc", "Tệp, đổi tên", [goc] { moTep(goc); });
    if (trongKhoa(tep[0])) m.them("khoa", "Đã khoá", moKhoaTruyen); else m.them("khoa", "Khoá", [goc, sau] { khoaMuc(goc, [sau] { sau(); bao("Đã khoá"); }); });
    m.them("rac", "Xoá", [b, tep, sau] { if (nghe::co() && std::find(tep.begin(), tep.end(), nghe::duong()) != tep.end()) nghe::tat(); xoaTep(b.ten, tep, sau); });
    moMenu(std::move(m));
  }
  static bool dangMo(const Bo& b) { if (!nghe::co() || nghe::laGiong()) return false; const std::string d = nghe::duong(); return std::any_of(b.tap.begin(), b.tap.end(), [&](const Tep& t) { return t.duong == d; }); }
  static std::string dongPhu(const Bo& b) {
    const std::string so = std::to_string(b.tap.size()) + (b.tap[0].loai == L_PHIM ? " phim" : " chương");
    if (b.tap.size() > 1) { if (dangMo(b)) return so + ", đang ở chương " + std::to_string(nghe::tap() + 1); for (const Gan& g : gan) for (size_t i = 0; i < b.tap.size(); ++i) if (b.tap[i].duong == g.duong) return so + (g.loai == L_PHIM ? ", đang ở phim " : ", nghe tới ") + std::to_string(i + 1); return so; }
    if (dangMo(b)) return nghe::dangPhat() ? "Đang phát" : "Đang dừng";
    ChoDoc c; if (docCho(b.tap[0].ma, c) && c.tong) return c.xong || c.cho < 1000 ? phut(c.tong) : "Tới " + phut(c.cho) + " / " + phut(c.tong); return coVN(b.tap[0].co);
  }
  static void moDangDoc() { const std::string d = nghe::duong(); const uint32_t c = nghe::choTaiLieu(); if (d.empty()) return; lui(); moTaiLieu(d, c); }
  static uint32_t vet() { uint32_t h = nghe::co() * 1 + nghe::dangPhat() * 2 + nghe::conHen() * 8; h = h * 31 + (nghe::dai() > 0); for (char c : nghe::duong()) h = h * 131 + uint8_t(c); return h; }
  // Tới đâu rồi: năm giây vẽ lại một lần, chỉ riêng thanh và hai con số, phần còn lại của màn đứng yên.
  static uint32_t nac() { return nghe::laGiong() ? nghe::cho() : nghe::cho() / 5000; }
  void tienDo() {
    const uint32_t c = nghe::cho(), d = nghe::dai(); const bool gi = nghe::laGiong(); nacVe = nac(); const int y = oVach.d() + 10;
    vach(oVach, d ? int(std::min<uint64_t>(1000, uint64_t(c) * 1000 / d)) : 0);
    chu(oVach.x, y, gi ? "Đoạn " + std::to_string(c + 1) : dongHo(c), K30, DEN, TRAI, 0, 40); chu(oVach.x, y, !d ? "" : gi ? "trên " + std::to_string(d) : "còn " + dongHo(d > c ? d - c : 0), K30, DEN, PHAI, oVach.w, 40);
  }
  O oLoa() const { return cd.ngheHang ? O{338, 568, 134, 50} : O{276, 514, 160, 50}; }
  void veLoa() { const O o = oLoa(); to(o, TRANG); hinh("loa", o.x + 2, o.y + 5, 40); chu(o.x + 50, o.y, cd.loa ? "Loa " + std::to_string(cd.loa) : "Tắt loa", K30B, DEN, TRAI, 0, 50); }
  void loa(int d) { chinhLoa(d); if (coNoi() || manBan()) { veLai(); return; } veLoa(); dayO(oLoa(), NHANH); }
  void nhip() override {
    if (theNghe == 2) return;
    const uint32_t v = vet(); if (v != dauVet) { dauVet = v; veLai(); return; }
    if (theNghe || !nghe::dangPhat() || nac() == nacVe || coNoi() || manBan()) return;
    const O o{oVach.x - 4, oVach.y - 4, oVach.w + 8, 80}; to(o, TRANG); tienDo(); dayO(o, NHANH);
  }
  bool phim(Phim p, bool giu) override {
    if ((p == Phim::TANG || p == Phim::GIAM) && !theNghe && !giu && nghe::dangPhat()) { loa(p == Phim::TANG ? 1 : -1); return true; }
    if (p != Phim::TRUOC && p != Phim::SAU) return false;
    const int d = p == Phim::SAU ? 1 : -1;
    if (theNghe) lat(d * (giu ? 5 : 1)); else { if (giu) tua(d); else doiBai(d); veLai(); }
    return true;
  }
  bool vuot(int h) override {
    if (theNghe) lat(h == 0 || h == 2 ? 1 : -1);
    else if (h < 2) { doiBai(h == 0 ? 1 : -1); veLai(); }
    else if (nghe::co()) loa(h == 2 ? 1 : -1);
    return true;
  }
  static void hen() { static const int P[] = {0, 10, 20, 30, 45, 60, 90}; std::vector<MucChon> v; for (int p : P) { MucChon m; m.ten = p ? "Sau " + std::to_string(p) + " phút" : "Không hẹn"; v.push_back(m); } chonMot("Hẹn tắt", v, nghe::conHen() ? -1 : 0, [](int i) { nghe::henTat(P[i]); veLai(); }); }
  void nutGiua() {
    if (nghe::co()) { nghe::dungTiep(); veLai(); return; }
    for (const Gan& g : gan) if (g.loai == L_MP3 || g.loai == L_WAV) for (const Bo& b : tv.nghe) for (size_t i = 0; i < b.tap.size(); ++i) if (b.tap[i].duong == g.duong) { const Bo c = b; dangLam("Đang mở…"); nghe::phatTep(c, int(i)); veLai(); return; }
    moThe(1);
  }
  void nutDau() { if (nghe::laGiong()) moGiong(); else if (nghe::bo() && nghe::soTap() > 1) { const Bo b = *nghe::bo(); mo(new ManChuong(b)); } else moThe(1); }
  void ve() override {
    dauVet = vet(); to({0, 0, RONG, CAO}, TRANG); tt(); dau("Nghe", "tim", [] { timMoiThu(); });
    chon({40, 208, 604, 112}, {"Phát", "Kho", "Phim"}, theNghe, [this](int t) { if (t != theNghe) moThe(t); }, {"phat", "mucluc", "video"});
    if (theNghe) veKho(); else vePhat();
    duoi(1);
  }
  void veKho() {
    const bool ph = theNghe == 2;
    if (x.empty()) { trong_(430, ph ? "video" : "nghe", ph ? "Chưa có phim" : "Chưa có gì để nghe", ph ? "Đổi phim trên máy tính bằng Xưởng firmware, rồi chép vào thư mục Nghe." : "Chép MP3, WAV vào thư mục Nghe. Tài liệu chữ thì mở ra rồi bấm Nghe, máy tự đọc."); nutTo({152, 860, 380, 112}, "Nhận tệp", true, [] { moNhanTep(); }, "tai"); return; }
    for (int k = 0; k < moi() && trang[theNghe] * moi() + k < int(x.size()); ++k) {
      const int i = x[trang[theNghe] * moi() + k]; const Bo& b = tv.nghe[i]; const bool d = dangMo(b);
      hang(334 + k * 141, 141, ph ? "video" : "nghe", b.ten, dongPhu(b), "", [this, i, d] { if (d && tv.nghe[i].tap.size() == 1) moThe(0); else moBo(tv.nghe[i]); }, [this, i] { giuBo(tv.nghe[i]); }, d ? "loa" : "toi");
    }
    nutTrang(918, trang[theNghe], tong(), [this](int t) { trang[theNghe] = t; veLai(); });
  }
  void vePhat() {
    const bool co = nghe::co(), gi = nghe::laGiong(), ph = nghe::dangPhat(), h = cd.ngheHang; const bool chuong = !gi && nghe::soTap() > 1;
    const O the{40, 344, 604, h ? 440 : 336}; tron(the, 28, TRANG, 4); oVach = {64, h ? 664 : 582, 556, 24};
    if (!co) {
      hinh("nghe", 292, the.y + (h ? 60 : 34), 100, DEN, 1.6f); const int y = the.y + (h ? 190 : 146); chu(64, y, "Chưa phát gì", K44, DEN, GIUA, 556, 56);
      chuNhieu(84, y + 62, tv.nghe.empty() ? "Chép MP3, WAV vào thư mục Nghe, hoặc mở tài liệu chữ rồi bấm Nghe." : "Bấm nút giữa để nghe tiếp bài gần nhất, hoặc chọn trong Kho.", K30, 516, 40, 2, GIUA);
    } else {
      const int cb = h ? 250 : 190, tx = 64 + cb + (h ? 26 : 24), tw = 624 - tx; const O a{64, h ? 370 : 368, cb, cb};
      const Anh* an = gi || biKhoa(nghe::duong()) ? nullptr : biaNghe(nghe::duong());
      if (an) ganAnh(*an, a); else { const int q = cb * 56 / 100, g = (cb - q) / 2; toCheo(a, 3, 16); tron({a.x + g, a.y + g, q, q}, 28, TRANG, 3); hinh(gi ? "chu" : "nghe", a.x + cb * 32 / 100, a.y + cb * 32 / 100, cb * 36 / 100); }
      tron(a, 0, KHONG, 3); if (gi) nut(a, [] { moDangDoc(); });
      const std::string t = nghe::ten(), bo = nghe::tenBo(); const bool hai = !bo.empty() && !gi; const KieuNet kt{SS7, 42}; const int cao = 50;
      std::vector<std::string> l; nganDong(hai ? bo : t, kt, tw, h ? (hai ? 2 : 3) : hai ? 1 : 2, l); int y = the.y + 22; for (const auto& s : l) { chu(tx, y, s, kt, DEN, TRAI, 0, cao); y += cao; }
      if (hai) { chu(tx, y + 4, catVua(t, K34, tw), K34, DEN, TRAI, 0, 44); y += 48; }
      const std::string g = gi ? tenDep(nghe::giongDang()) + ", " + std::to_string(nghe::tocDo()) + "%" : chuong ? "Chương " + std::to_string(nghe::tap() + 1) + " / " + std::to_string(nghe::soTap()) : "Một bài";
      chu(tx, y + 4, catVua(ph ? g : "Dừng, " + (chuong ? "c" + g.substr(1) : g), K30, tw), K30, DEN, TRAI, 0, 40);
      veLoa(); nut({oLoa().x - 12, oLoa().y - 50, oLoa().w + 12, 105}, [] { moNhanh(); });
      if (nghe::conHen()) { const int hx = h ? 474 : 446; hinh("hen", hx, oLoa().y + 5, 40); chu(hx + (h ? 44 : 50), oLoa().y, std::to_string(nghe::conHen()) + " phút", K30, DEN, TRAI, 0, 50); }
      const uint32_t d = nghe::dai(); tienDo();
      if (d) for (int i = 0; i < 20; ++i) nut({oVach.x + i * oVach.w / 20, oVach.y - 10, oVach.w / 20 + 1, h ? 105 : 100}, [i, d] { nghe::nhayToi(uint32_t(uint64_t(d) * i / 20)); veLai(); });
    }
    const char* dn = gi ? "Giọng" : chuong ? "Chương" : "Kho"; const char* dh = gi ? "chu" : "mucluc";
    const Viec tr = [] { doiBai(-1); veLai(); }, sa = [] { doiBai(1); veLai(); }, trG = [] { tua(-1); veLai(); }, saG = [] { tua(1); veLai(); };
    if (h) {
      const auto n = [&](int nx, const char* hh, const char* t, Viec v, Viec g) { tron({nx, 846, 105, 105}, 52, TRANG, 3); hinh(hh, nx + 26, 872, 52); chu(nx - 20, 960, t, K30N, DEN, GIUA, 145, 38); nut({nx - 4, 836, 113, 166}, std::move(v), std::move(g)); };
      n(40, dh, dn, [this] { nutDau(); }, nullptr); n(155, "truoc", "Trước", tr, trG); n(424, "sau", "Sau", sa, saG); n(539, "hen", "Hẹn tắt", [] { hen(); }, nullptr);
      hinhTron(342, 898, 75, DEN); hinh(ph ? "dung" : "phat", 306, 862, 72, TRANG, 2.5f); nut({267, 823, 150, 150}, [this] { nutGiua(); }); return;
    }
    hinhTron(342, 874, 176, TRANG, 4); hinhTron(342, 874, 70, DEN); hinh(ph ? "dung" : "phat", 308, 840, 68, TRANG, 2.5f);
    chu(252, 706, dn, K34B, DEN, GIUA, 180, 92); chu(252, 950, "Hẹn tắt", K34B, DEN, GIUA, 180, 92); hinh("truoc", 190, 845, 58); hinh("sau", 436, 845, 58);
    nut({252, 698, 180, 105}, [this] { nutDau(); }); nut({252, 945, 180, 105}, [] { hen(); }); nut({160, 810, 112, 128}, tr, trG); nut({412, 810, 112, 128}, sa, saG); nut({272, 804, 140, 140}, [this] { nutGiua(); });
  }
};
bool laManNghe() { const char* t = tren() ? tren()->ten() : ""; return !strcmp(t, "nghe") || !strcmp(t, "khonghe") || !strcmp(t, "khophim"); }
}  // namespace
void moGiong() { mo(new ManGiong); }
// Đang có bài thì mở thẻ Phát, chưa có thì mở Kho.
void moNgheMan() { theNghe = nghe::co() ? 0 : 1; if (laManNghe()) { tren()->vao(); veLai(); } else mo(new ManNghe); }
}  // namespace kg
