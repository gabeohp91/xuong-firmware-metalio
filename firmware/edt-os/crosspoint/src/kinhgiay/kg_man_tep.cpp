// Tệp, nhận tệp, thẻ nhanh và thẻ riêng tư.
#include <Arduino.h>
#include <Logging.h>
#include <WiFi.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>

#include <ArduinoJson.h>

#include "kg_anhnho.h"
#include "kg_app.h"
#include "kg_ma.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#include "kg_nguon.h"
#include "kg_qr.h"
#include "kg_tinthe.h"
#include "kg_truyen.h"
#ifndef SIMULATOR
#include <esp_random.h>
#endif

namespace kg {
bool theDung(uint64_t& t, uint64_t& d) { t = Storage.sdTotalBytes(); d = 0; return t && Storage.sdUsedBytes(d); }
std::string theTrong() { uint64_t t, d; return theDung(t, d) ? coVN(t > d ? t - d : 0) : std::string("không rõ"); }
bool moTepBatKy(const std::string& d) {
  const Loai l = loaiTep(d);
  if (l == L_CBZ) moTapTruyen(d);
  else if (l == L_EPUB || l == L_PDF || l == L_DOCX || l == L_TXT) moTaiLieu(d);
  else if (l == L_PHIM) { Bo b; b.ten = tenHien(tenDep(d)); b.duong = d; Tep t; t.duong = d; t.loai = l; { NguonTep g; if (g.mo(d)) { t.co = g.co(); t.ma = maTep(g); } } b.tap.push_back(t); return moXem(b, 0); }
  else if (l == L_MP3 || l == L_WAV) { for (const Bo& b : tv.nghe) for (size_t i = 0; i < b.tap.size(); ++i) if (b.tap[i].duong == d) { nghe::phatTep(b, int(i)); moNgheMan(); return true; } Bo b; b.ten = tenHien(tenDep(d)); Tep t; t.duong = d; t.loai = l; { NguonTep g; if (g.mo(d)) { t.co = g.co(); t.ma = maTep(g); } } b.tap.push_back(t); nghe::phatTep(b, 0); moNgheMan(); }
  else return false;
  return true;
}
namespace {
// Chọn một ảnh trên lưới ảnh nhỏ.
struct ManChonAnh : ManHinh {
  std::string t; std::vector<OAnh> v; std::function<void(int)> lam; int trang = 0; LuoiAnh l;
  ManChonAnh(const std::string& td, const std::vector<std::string>& ds, int x, std::function<void(int)> f) : t(td), lam(std::move(f)) { for (const auto& d : ds) { OAnh o; o.duong = d; o.ten = tenHien(tenDep(d)); o.dau = int(v.size()) == x; v.push_back(std::move(o)); } if (x > 0) trang = x / LuoiAnh::N; }
  const char* ten() override { return "chonanh"; } int tong() const { return std::max(1, (int(v.size()) + LuoiAnh::N - 1) / LuoiAnh::N); }
  void lat(int d) { sangTrang(trang, tong(), d); } bool sang(int d) override { lat(d); return true; }
  void roi() override { l.thoi(); } void nhip() override { if (l.nhip()) veLai(); }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho(t);
    if (v.empty()) { trong_(420, "anh", "Chưa có ảnh nào", "Gửi ảnh từ điện thoại qua Nhận tệp, hoặc chép vào thư mục Anh trên thẻ."); return; }
    l.ve(220, v, trang, [this](int i) { const auto f = lam; lui(); f(i); }, nullptr);
    if (tong() > 1) nutTrang(CAO - 145, trang, tong(), [this](int p) { trang = p; veLai(); });
  }
};
// Xem ảnh lần lượt trong một thư mục. Ảnh kế được giải mã sẵn ở tác vụ nền nên bấm là hiện.
struct AnhSan { std::string d, loi; int w = RONG, h = CAO; Anh a; std::atomic<bool> xong{false}; };
void giaiSan(AnhSan& s) { { NguonTep g; if (!g.mo(s.d) || !giaiAnh(g, s.w, s.h, s.a, false, nullptr, &s.loi)) s.a = Anh(); } s.xong = true; }
void tacVuAnh(void* p) { auto* q = static_cast<std::shared_ptr<AnhSan>*>(p); giaiSan(**q); delete q; hetTacVu(); }
struct ManXemAnh : ManHinh {
  static constexpr int THANH = 152;
  std::string d; std::vector<std::string> v; int i = 0, huong = 1; bool thanh = true; std::vector<std::shared_ptr<AnhSan>> san;
  explicit ManXemAnh(const std::string& x) : d(x) {}
  const char* ten() override { return "xemanh"; } bool ngang() override { return true; }
  void vao() override {  // đọc lại thư mục: có thể vừa đổi tên, xoá hay khoá một ảnh
    const std::string tm = thuMucCha(d); std::vector<MucTM> x; v.clear(); lietKe(tm, x);
    for (const auto& m : x) { const std::string p = (tm == "/" ? "" : tm) + "/" + m.ten; if (!m.thuMuc && m.ten[0] != '.' && loaiTep(m.ten) == L_ANH && !biKhoa(p)) v.push_back(p); }
    std::sort(v.begin(), v.end(), xepTuNhien);
    if (v.empty()) { lui(); return; }
    const auto t = std::find(v.begin(), v.end(), d); i = t != v.end() ? int(t - v.begin()) : std::min(i, int(v.size()) - 1); d = v[i];
  }
  void lat(int k) { huong = k > 0 ? 1 : -1; if (sangTrang(i, int(v.size()), k, "ảnh")) d = v[i]; }
  bool sang(int k) override { lat(k); return true; }
  void menu(MenuMan& m) override {
    const std::string x = d; m.ten = tenHien(tenDep(d)); m.phu = "Ảnh " + std::to_string(i + 1) + " / " + std::to_string(v.size());
    m.them("anh", "Hình nền", [x] { bao(datAnhNen(x) ? "Đã đổi hình nền" : "Không mở được ảnh này"); }); m.them("khoa", "Màn chờ", [x] { cd.kieuCho = 1; cd.anhCho = x; hoanCaiDat(); bao("Đã đổi màn chờ"); });
    m.them("luoi", "Mọi ảnh", [this] { moiAnh(); }); m.them("thumuc", "Tệp, đổi tên", [x] { moTep(x); }); m.them("rac", "Xoá", [this, x] { xoaTep(tenCuoi(x), {x}, [this] { vao(); veLai(); }); });
  }
  void moiAnh() { mo(new ManChonAnh("Ảnh trong thư mục", v, i, [this](int k) { i = k; d = v[k]; veLai(); })); }
  std::shared_ptr<AnhSan> xin(const std::string& x) {
    for (const auto& s : san) if (s->d == x && s->w == RONG) return s;
    auto s = std::make_shared<AnhSan>(); s->d = x; san.push_back(s); auto* q = new std::shared_ptr<AnhSan>(s); TaskHandle_t h = nullptr;
#if defined(ESP_PLATFORM)
    const bool ok = xTaskCreatePinnedToCoreWithCaps(tacVuAnh, "kg_anh", 24 * 1024, q, 2, &h, 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS;
#else
    const bool ok = xTaskCreatePinnedToCore(tacVuAnh, "kg_anh", 24 * 1024, q, 2, &h, 1) == pdPASS;
#endif
    if (!ok) { delete q; giaiSan(*s); }
    return s;
  }
  void ve() override {
    auto s = xin(d);
    for (const unsigned long t0 = millis(); !s->xong && millis() - t0 < 250;) delay(4);
    if (!s->xong) { dangLam("Đang mở ảnh…"); while (!s->xong) delay(4); }
    const Anh& a = s->a; const int H = thanh ? CAO - THANH : CAO;
    to({0, 0, RONG, CAO}, TRANG);
    if (a) { const float k = std::min(1.f, float(H) / a.h); const int w = int(a.w * k), h = int(a.h * k); const O o{(RONG - w) / 2, (H - h) / 2, w, h}; if (k < 1) ganPhan(a, o, 0, 0, 1, 1); else ganAnh(a, o); raiHat(o); }
    else { if (!s->loi.empty()) LOG_ERR("ANH", "%s", s->loi.c_str()); trong_(400, "anh", "Không mở được ảnh này", "Ảnh bị hỏng, hoặc không phải JPG, PNG."); }
    // chạm mép để lật như khi đọc truyện, chạm giữa để ẩn hiện thanh nút
    const int b = RONG / 4; nut({0, 0, b, H}, [this] { lat(-1); }); nut({RONG - b, 0, b, H}, [this] { lat(1); }); nut({b, 0, RONG - 2 * b, H}, [this] { thanh = !thanh; veLai(); });
    if (thanh) {
      to({0, H, RONG, THANH}, TRANG); gach(0, H, RONG, 3); const int y = H + 22;
      nutTron(24, y + 3, "dong", [] { luiMotBuoc(); }); nutTron(RONG - 129, y + 3, "menu", [] { moMenuMan(); });
      nutTrang(O{145, y, RONG - 290, 112}, i, int(v.size()), [this](int t) { lat(t - i); }, "ảnh", [this] { moiAnh(); });
    }
    // giữ ảnh đang xem và ảnh kế, bỏ các ảnh khác; ảnh kế giải mã trong lúc người dùng đang nhìn ảnh này
    const int k = i + huong; const std::string ke = k >= 0 && k < int(v.size()) ? v[k] : ""; const int l = i - huong; const std::string truoc_ = l >= 0 && l < int(v.size()) ? v[l] : "";
    san.erase(std::remove_if(san.begin(), san.end(), [&](const std::shared_ptr<AnhSan>& x) { return x->w != RONG || (x->d != d && x->d != ke && x->d != truoc_); }), san.end());
    if (!ke.empty()) xin(ke);
  }
};
std::vector<std::string> bang; bool bangChuyen = false;   // tệp đang chép hoặc chuyển
const char* hinhLoai(const std::string& t, bool tm) { if (tm) return "thumuc"; switch (loaiTep(t)) { case L_CBZ: return "khung"; case L_MP3: case L_WAV: return "nghe"; case L_PHIM: return "video"; case L_ANH: return "anh"; case L_PHONG: return "phong"; case L_EPUB: case L_PDF: case L_DOCX: case L_TXT: return "chu"; default: return "trang"; } }
struct ManTep : ManHinh {
  std::string d; std::vector<MucTM> v; std::vector<bool> ch; int trang = 0; bool nhieu = false, coLuoi = false; std::string loc; LuoiAnh l;
  const char* ten() override { return "tep"; }
  // Thư mục mà ảnh chiếm từ nửa số tệp trở lên thì hiện lưới ảnh nhỏ, nếu người dùng không chọn dạng danh sách.
  bool luoi() const { return coLuoi && cd.luoiAnh && bang.empty(); }  // đang chép, chuyển thì cần hàng lối tắt để tới thư mục đích
  int N() const { return luoi() ? LuoiAnh::N : 5; } int tong() const { return std::max(1, (int(v.size()) + N() - 1) / N()); }
  void roi() override { l.thoi(); } void nhip() override { if (luoi() && l.nhip()) veLai(); }
  static bool an(const std::string& cha, const std::string& t) { return t[0] == '.' || t == "System Volume Information" || (cha == THENHANH && t == "RiengTu") || biKhoa((cha == "/" ? "" : cha) + "/" + t); }
  void vao() override { v.clear(); std::vector<MucTM> x; lietKe(d, x); for (auto& m : x) if (!an(d, m.ten) && (loc.empty() || boDau(m.ten).find(loc) != std::string::npos)) v.push_back(m); std::sort(v.begin(), v.end(), [](const MucTM& a, const MucTM& b) { return a.thuMuc != b.thuMuc ? a.thuMuc : xepTuNhien(a.ten, b.ten); }); ch.assign(v.size(), false); int a = 0, t = 0; for (const auto& m : v) if (!m.thuMuc) { ++t; a += loaiTep(m.ten) == L_ANH; } coLuoi = a && a * 2 >= t; trang = std::min(trang, tong() - 1); }
  std::string du(const MucTM& m) const { return (d == "/" ? "" : d) + "/" + m.ten; }
  bool luiMot() override { if (nhieu) { nhieu = false; vao(); veLai(); return true; } if (d == "/") return false; toi(thuMucCha(d)); return true; }
  void menu(MenuMan& m) override {
    m.ten = d == "/" ? "Thẻ nhớ" : tenCuoi(d); m.phu = "Chạm để mở, giữ tay để ra menu của tệp đó";
    m.them("thumuc", "Thư mục mới", [this] { goChu("Tên thư mục mới", "", [this](const std::string& s) { std::string t; for (char k : s) if (!strchr("/\\:*?\"<>|", k)) t += k; while (!t.empty() && (t.back() == ' ' || t.back() == '.')) t.pop_back(); if (t.empty() || t[0] == '.') { bao("Tên này không dùng được"); return; } const std::string p = (d == "/" ? "" : d) + "/" + t; if (Storage.exists(p.c_str())) { bao("Đã có tên này"); return; } const bool ok = Storage.mkdir(p.c_str()); vao(); veLai(); bao(ok ? "Đã tạo " + t : "Không tạo được"); }); });
    m.them("dung2", "Chọn nhiều", [this] { nhieu = true; veLai(); }); m.them("tim", "Tìm ở đây", [this] { timDay(); });
    if (coLuoi) m.them(cd.luoiAnh ? "mucluc" : "luoi", cd.luoiAnh ? "Danh sách" : "Ảnh nhỏ", [this] { const int i = trang * N(); cd.luoiAnh = !cd.luoiAnh; hoanCaiDat(); l.thoi(); trang = i / N(); veLai(); });
    m.them("sachman", "Quét thẻ", quetLaiThe); m.them("rac", "Thùng rác", moRac); m.them("don", "Dọn dữ liệu", moDonDep);
  }
  void timDay() { goChu("Tìm trong thư mục này", "", [this](const std::string& s) { loc = boDau(s); trang = 0; vao(); veLai(); }); }
  // Thư mục của máy hiện tên tiếng Việt; tên thật trên thẻ ghi ở dòng dưới để khớp với lúc xem bằng máy tính.
  std::string hien(const MucTM& m) const { if (!m.thuMuc) return m.ten; const std::string t = tenNoi(du(m)); const size_t k = t.rfind(" / "); return k == std::string::npos ? t : t.substr(k + 3); }
  void toi(const std::string& x) { d = x.empty() ? "/" : x; trang = 0; loc.clear(); nhieu = false; vao(); veLai(); }
  void lat(int k) { sangTrang(trang, tong(), k); } bool sang(int k) override { lat(k); return true; }
  int soCh() const { return int(std::count(ch.begin(), ch.end(), true)); }
  void menu(int i); void moMuc(int i);
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Tệp", "tim", [this] { timDay(); }, [] { luiMotBuoc(); });
    static const struct { const char *h, *t; const char* const* d; } K[5] = {{"khung", "Truyện", &TRUYEN}, {"chu", "Tài liệu", &TAILIEU}, {"nghe", "Nghe", &NGHE}, {"anh", "Ảnh", &ANH_}, {"congcu", "Cài thêm", &CAITHEM}};
    trang = std::min(trang, tong() - 1); const bool lu = luoi(); const int yD = lu ? 200 : 388;  // lưới ảnh cần chỗ: bớt hàng lối tắt, về gốc thẻ là có lại
    if (!lu) for (int i = 0; i < 5; ++i) { const char* x = *K[i].d; ap(40 + 604 * (2 * i + 1) / 10, 212, 105, K[i].h, K[i].t, [this, x] { toi(x); }, false, 56); }
    std::string dg = "Thẻ nhớ"; if (d != "/") dg += " / " + tenNoi(d); if (!loc.empty()) dg += ", có “" + loc + "”";
    const std::string tr = tong() > 1 && (nhieu || !bang.empty()) ? std::to_string(trang + 1) + " / " + std::to_string(tong()) : ""; chu(40, yD, catVua(dg, K30B, 604 - (tr.empty() ? 0 : 110)), K30B, DEN, TRAI, 0, 40); chu(40, yD, tr, K30B, DEN, PHAI, 604, 40);
    if (v.empty()) trong_(560, "thumuc", loc.empty() ? "Thư mục trống" : "Không thấy tên nào khớp", "");
    if (lu) {
      std::vector<OAnh> o; for (size_t i = 0; i < v.size(); ++i) { OAnh q; q.duong = du(v[i]); q.ten = v[i].thuMuc ? hien(v[i]) : tenHien(tenDep(v[i].ten)); if (v[i].thuMuc || loaiTep(v[i].ten) != L_ANH) q.hinh = hinhLoai(v[i].ten, v[i].thuMuc); q.chon = nhieu && ch[i]; o.push_back(std::move(q)); }
      l.ve(248, o, trang, [this](int i) { if (nhieu) { ch[i] = !ch[i]; veLai(); } else if (v[i].thuMuc) toi(du(v[i])); else moMuc(i); }, [this](int i) { menu(i); });
    } else for (int k = 0; k < N() && trang * N() + k < int(v.size()); ++k) {
      const int i = trang * N() + k; const MucTM& m = v[i]; const int y = 434 + k * 124; const std::string x = du(m); int n = 0; if (m.thuMuc) { std::vector<MucTM> c; lietKe(x, c, 1000); for (const auto& q : c) n += !an(x, q.ten); }
      const bool dang = nghe::co() && nghe::duong() == x; const std::string th = hien(m), ph = m.thuMuc ? std::to_string(n) + " mục" + (th == m.ten ? "" : ", thư mục " + m.ten) : coVN(m.co) + (dang ? ", đang nghe" : std::any_of(gan.begin(), gan.end(), [&](const Gan& g) { return g.duong == x; }) ? ", đang đọc" : "");
      hang(y, 124, nhieu ? (ch[i] ? "dung2" : hinhLoai(m.ten, m.thuMuc)) : hinhLoai(m.ten, m.thuMuc), th, ph, nhieu && ch[i] ? "Đã chọn" : "", [this, i, x] { if (nhieu) { ch[i] = !ch[i]; veLai(); } else if (v[i].thuMuc) toi(x); else moMuc(i); }, [this, i] { menu(i); }, nhieu ? nullptr : "menu");
      if (!nhieu) nut({549, y, 111, 124}, [this, i] { menu(i); });  // nút menu của từng dòng, khỏi phải nhớ là giữ tay
    }
    const int y = CAO - 144; const O a{40, y, 294, 112}, b{350, y, 294, 112};
    if (!bang.empty()) { nutTo(a, "Thôi", false, [] { bang.clear(); veLai(); }); nutTo(b, bangChuyen ? "Chuyển vào đây" : "Chép vào đây", true, [this] { dan(); }, nullptr, 32); }
    else if (nhieu) { nutTo(a, "Thôi", false, [this] { nhieu = false; vao(); veLai(); }); nutTo(b, "Làm gì với " + std::to_string(soCh()), true, [this] { if (!soCh()) { bao("Chạm vào tệp để chọn"); return; } viecNhieu(); }, nullptr, 32); }
    else if (tong() > 1) { nutTron(40, y + 3, "dung2", [this] { nhieu = true; veLai(); }); nutTrang(O{161, y, 362, 112}, trang, tong(), [this](int t) { trang = t; veLai(); }); nutTron(539, y + 3, "tai", [] { moNhanTep(); }); }
    else { nutTo(a, "Chọn nhiều", false, [this] { nhieu = true; veLai(); }); nutTo(b, "Nhận tệp", true, [] { moNhanTep(); }, "tai"); }
  }
  std::vector<std::string> dsCh() const { std::vector<std::string> r; for (size_t i = 0; i < v.size(); ++i) if (ch[i]) r.push_back(du(v[i])); return r; }
  void viecNhieu() {
    std::vector<MucChon> c(3); c[0].ten = "Sao chép"; c[0].hinh = "chep"; c[1].ten = "Chuyển"; c[1].hinh = "chuyen"; c[2].ten = "Xoá vào Thùng rác"; c[2].hinh = "rac";
    const auto ds = dsCh();  // đóng bảng chọn thì màn này đọc lại thư mục và quên các ô đã đánh
    chonMot(std::to_string(ds.size()) + " mục đã chọn", c, -1, [this, ds](int i) { if (i < 2) { bang = ds; bangChuyen = i == 1; nhieu = false; toi(d); bao("Mở thư mục đích rồi bấm nút ở dưới"); } else xoa(ds); });
  }
  void xoa(std::vector<std::string> ds) {
    for (const auto& x : ds) if (chuaKhoa(x)) { bao("Trong đó có mục đã khoá, mở khoá trước đã"); return; }
    hoiLai(ds.size() == 1 ? "Xoá " + tenCuoi(ds[0]) + "?" : "Xoá " + std::to_string(ds.size()) + " mục?", "Chuyển vào Thùng rác, giữ 30 ngày rồi mới mất hẳn.", "Xoá", [this, ds] { dangLam("Đang chuyển vào Thùng rác…"); int h = 0; for (const auto& x : ds) if (vaoThung(x)) boGan(x); else ++h; quetThe(); nhieu = false; vao(); bao(h ? std::to_string(h) + " mục không xoá được" : "Đã chuyển vào Thùng rác"); });
  }
  static bool chepCay(const std::string& a, const std::string& b, int sau = 0) {
    std::vector<MucTM> x; HalFile f; bool tm = false; if (Storage.openFileForRead("TEP", a, f)) { tm = f.isDirectory(); f.close(); } else return false;
    if (!tm) return chepTep(a, b); if (sau > 8) return false; Storage.mkdir(b.c_str()); if (!lietKe(a, x)) return false; bool ok = true; for (const auto& m : x) ok = chepCay(a + "/" + m.ten, b + "/" + m.ten, sau + 1) && ok; return ok;
  }
  void dan() {
    if (!bangChuyen) for (const auto& x : bang) if (chuaKhoa(x)) { bang.clear(); veLai(); bao("Trong đó có mục đã khoá, mở khoá trước đã"); return; }
    dangLam(bangChuyen ? "Đang chuyển…" : "Đang chép…"); int h = 0; const auto ds = bang; bang.clear();
    for (const auto& x : ds) {
      std::string t = tenCuoi(x), den = (d == "/" ? "" : d) + "/" + t; if (den == x && bangChuyen) continue; if (den.compare(0, x.size() + 1, x + "/") == 0) { ++h; continue; }
      const size_t c = t.rfind('.'); for (int k = 2; Storage.exists(den.c_str()); ++k) den = (d == "/" ? "" : d) + "/" + (c == std::string::npos ? t : t.substr(0, c)) + " (" + std::to_string(k) + ")" + (c == std::string::npos ? "" : t.substr(c));
      if (!(bangChuyen ? doiTen(x, den) : chepCay(x, den))) ++h;
    }
    quetThe(); vao(); bao(h ? std::to_string(h) + " mục chưa làm được" : bangChuyen ? "Đã chuyển xong" : "Đã chép xong");
  }
};
struct ManMenuTep : ManHinh {
  ManTep& d; MucTM m; std::string x; ManMenuTep(ManTep& a, int i) : d(a), m(a.v[i]), x(a.du(a.v[i])) {}
  const char* ten() override { return "tepmenu"; } bool trenNen() override { return true; }
  void ve() override {
    nut({0, 0, RONG, CAO}, [] { lui(); }); const bool kh = d.d != THENHANH && !m.ten.empty() && (m.thuMuc ? x != THENHANH : (loaiTep(m.ten) != L_KHAC && loaiTep(m.ten) != L_ANH && loaiTep(m.ten) != L_PHONG)); const O o = lop(kh ? 648 : 520); const Loai l = m.thuMuc ? L_KHAC : loaiTep(m.ten);
    chu(o.x, o.y, catVua(m.ten, KieuNet{SS7, 40}, o.w), KieuNet{SS7, 40}, DEN, TRAI, 0, 50); std::string p = m.thuMuc ? "Thư mục" : coVN(m.co); for (const Gan& g : gan) if (g.duong == x && g.tong) p += l == L_MP3 || l == L_WAV ? ", đang nghe dở" : ", đang đọc trang " + std::to_string(g.trang + 1); if (l == L_ANH) { NguonTep g; int w = 0, h = 0; if (g.mo(x) && coAnh(g, w, h)) p += ", " + std::to_string(w) + " × " + std::to_string(h) + (double(w) * h > 4e6 ? ", lớn nên mở chậm" : ""); } chu(o.x, o.y + 52, p, K30, DEN, TRAI, 0, 38);
    int bo = -1; for (size_t i = 0; i < tv.truyen.size(); ++i) for (const Tep& t : tv.truyen[i].tap) if (t.duong == x) bo = int(i);
    const O a{o.x, o.y + 112, (o.w - 16) / 2, 112}, b{o.x + (o.w + 16) / 2, o.y + 112, (o.w - 16) / 2, 112}; const std::string dg = x;
    if (bo >= 0) nutTo(a, "Vé truyện", false, [bo] { lui(); moVe(bo); }, "the"); else nutTo(a, "Đóng", false, [] { lui(); });
    if (m.thuMuc) nutTo(b, "Mở", true, [this, dg] { lui(); d.toi(dg); }); else if (l == L_ANH) nutTo(b, "Xem ảnh", true, [dg] { lui(); mo(new ManXemAnh(dg)); }); else if (l == L_PHONG) nutTo(b, "Dùng phông", true, [dg] { lui(); cd.phongThe = dg; cd.phong = 5; hoanCaiDat(); moCaiDatChu(); }); else nutTo(b, "Mở", true, [dg] { lui(); if (!moTepBatKy(dg)) bao("Máy chưa mở được loại tệp này"); });
    const int y = o.y + 256; const auto cx = [&](int i) { return o.x + o.w * (2 * i + 1) / 8; };
    ap(cx(0), y, 105, "sua", "Đổi tên", [this] { const size_t c = m.thuMuc ? std::string::npos : m.ten.rfind('.'); const std::string dau = m.ten.substr(0, c), duoi_ = c == std::string::npos ? "" : m.ten.substr(c), dg = x; ManTep* q = &d; lui(); goChu("Tên mới", dau, [q, dg, duoi_](const std::string& s) { std::string t; for (char k : s) if (!strchr("/\\:*?\"<>|", k)) t += k; if (t.empty() || t[0] == '.') { bao("Tên này không dùng được"); return; } const std::string den = (thuMucCha(dg) == "/" ? "" : thuMucCha(dg)) + "/" + t + duoi_; if (den == dg) return; if (Storage.exists(den.c_str())) { bao("Đã có tệp tên này"); return; } if (doiTen(dg, den)) { quetThe(); q->vao(); bao("Đã đổi tên"); } else bao("Không đổi được tên"); }); }, false, 56);
    ap(cx(1), y, 105, "chep", "Sao chép", [dg] { bang = {dg}; bangChuyen = false; lui(); bao("Mở thư mục đích rồi bấm Chép vào đây"); }, false, 56); ap(cx(2), y, 105, "chuyen", "Chuyển", [dg] { bang = {dg}; bangChuyen = true; lui(); bao("Mở thư mục đích rồi bấm Chuyển vào đây"); }, false, 56);
    ap(cx(3), y, 105, "rac", "Xoá", [this, dg] { ManTep* q = &d; lui(); q->xoa({dg}); }, false, 56); if (kh) { const bool da = trongKhoa(dg); nutTo({o.x, o.y + 418, o.w, 112}, da ? "Đã khoá, xem danh sách khoá" : "Khoá bằng mã PIN", false, [dg, da] { lui(); if (da) moKhoaTruyen(); else khoaMuc(dg, [] { bao("Đã khoá"); }); }, "khoa"); }
    chu(o.x, o.d() - 44, "Tệp xoá nằm trong Thùng rác 30 ngày.", K30, DEN, TRAI, 0, 40);
  }
};
// Chạm là mở luôn: ảnh, truyện, sách, bài nghe, phim. Phông và tệp lạ thì ra menu.
void ManTep::moMuc(int i) { const std::string x = du(v[i]); const Loai l = loaiTep(v[i].ten); if (l == L_ANH) kg::mo(new ManXemAnh(x)); else if (l == L_PHONG || l == L_KHAC || !moTepBatKy(x)) menu(i); }
void ManTep::menu(int i) { if (nhieu) { ch[i] = !ch[i]; veLai(); return; } kg::mo(new ManMenuTep(*this, i)); }

struct ManNhanTep : ManHinh {
  size_t dau_ = mang::dsNhan.size(); unsigned long luc = 0; const char* ten() override { return "tai"; } bool thucLau() override { return true; }
  void nhip() override { if (mang::nhanDoi && millis() - luc > 1200) { mang::nhanDoi = false; luc = millis(); veLai(); } }
  void het() { dangLam("Đang ghi mục lục…"); bool co = false; for (const auto& n : mang::dsNhan) co |= n.xong; mang::dongNhan(); mang::dsNhan.clear(); if (co) quetThe(); if (!cd.wifi) mang::tatWifi(); lui(); if (co) bao("Đã nhận xong, tệp nằm đúng mục"); }
  bool phim(Phim p, bool giu) override { if (p == Phim::HOME) { het(); if (giu || !cd.homeLui) veNha(); return true; } return p == Phim::NGUON; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Nhận tệp", nullptr, nullptr, [this] { het(); }); const O o{40, 212, 604, 216}; tron(o, 36, TRANG, 3);
    chuNhieu(70, 234, "Mở trên máy tính hoặc điện thoại cùng Wi-Fi:", K34, 370, 42, 2); chu(70, 322, "metalio.local", KieuNet{SS7, 50}, DEN, TRAI, 0, 56); std::string dc = mang::diaChi(); if (dc.compare(0, 7, "http://") == 0) dc.erase(0, 7); chu(70, 376, "hoặc " + dc, K30, DEN, TRAI, 0, 38); veQr({452, 230, 180, 180}, "http://" + dc);
    const int n = int(mang::dsNhan.size()); if (!n) trong_(520, "tai", "Đang chờ tệp", "Trên trang gửi, chọn nơi để, hoặc để máy tự xếp theo loại tệp.");
    for (int k = 0; k < 4 && k < n; ++k) { const auto& q = mang::dsNhan[n - 1 - k]; const int y = 440 + k * 128, pt = q.tong ? int(uint64_t(q.da) * 1000 / q.tong) : 0; hinh(hinhLoai(q.ten, false), 40, y + 32, 64); chu(128, y + 20, catVua(q.ten, K34B, 370), K34B, DEN, TRAI, 0, 44); chu(128, y + 64, q.hong ? "Bị ngắt, hãy gửi lại" : q.xong ? catVua("Đã vào " + tenNoi(q.den), K30, 510) : std::to_string(pt / 10) + "%, " + coVN(q.da) + " / " + coVN(q.tong), K30, DEN, TRAI, 0, 36); if (!q.xong && !q.hong) vach({524, y + 56, 120, 16}, pt); gach(40, y + 126, 604, 2); }
    uint64_t t, d; if (theDung(t, d)) { hinh("the", 40, 966, 56); chu(120, 956, "Thẻ nhớ còn " + coVN(t - d), K34B, DEN, TRAI, 0, 42); chu(120, 998, "Trên tổng " + coVN(t), K30, DEN, TRAI, 0, 36); } nutTo({40, CAO - 164, 604, 124}, cd.wifi ? "Xong" : "Xong, tắt Wi-Fi", true, [this] { het(); });
  }
};

// ---------------------------------------------------------------- thẻ nhanh
void moSuaThe(const std::string& d, const TinThe& t, std::function<void(const std::string&)> xong = nullptr);
struct The1 { std::string ten, truoc, sau; bool rieng = false; int kieu = 0; TinThe tin; };  // kieu 0 QR, 1 mã vạch, 2 ảnh
constexpr const char* RIENG = "/TheNhanh/RiengTu"; constexpr const char* DSKHOA = "/.may/khoa/ds.json";
void ngauNhien(uint8_t* p, size_t n) {
#ifdef SIMULATOR
  for (size_t i = 0; i < n; ++i) p[i] = uint8_t(rand() ^ (micros() >> (i & 7)));
#else
  esp_fill_random(p, n);
#endif
}
std::string khoaMay() { std::string k = biMat("khoamay"); if (k.size() != 64) { uint8_t b[32]; ngauNhien(b, 32); k = hex(b, 32); datBiMat("khoamay", k); } return k; }
std::string bamPin(const std::string& pin) { uint8_t r[32]; const std::string m = khoaMay() + "pin"; danKhoa(pin, reinterpret_cast<const uint8_t*>(m.data()), m.size(), 3000, r); return hex(r, 32); }
void khoaThe(const std::string& pin, const uint8_t muoi[16], uint8_t ra[32]) { std::string m = khoaMay(); m.append(reinterpret_cast<const char*>(muoi), 16); danKhoa(pin, reinterpret_cast<const uint8_t*>(m.data()), m.size(), 3000, ra); }
// Tệp khoá: "KGK1" muối16 số12 dấu32 rồi dữ liệu đã mã hoá.
bool ghiKhoa(const std::string& nguon, const std::string& dich, const std::string& pin) {
  Khoi k; NguonTep g; if (!g.mo(nguon) || g.co() > (12u << 20) || !k.cap(g.co() + 64)) return false; const uint32_t n = g.co(); if (g.doc(0, k.p + 64, n) != n) return false; g.dong();
  uint8_t kh[32]; memcpy(k.p, "KGK1", 4); ngauNhien(k.p + 4, 28); khoaThe(pin, k.p + 4, kh); hmacSha256(kh, 32, k.p + 64, n, k.p + 32); Sha256 s; s.them(k.p + 64, n); uint8_t goc[32], lai[32]; s.xong(goc);
  ChaCha20(kh, k.p + 20).xor_(0, k.p + 64, n); HalFile f; if (!Storage.openFileForWrite("KHOA", dich, f)) return false; bool ok = true; for (size_t i = 0; ok && i < k.n; i += 32768) { const size_t c = std::min<size_t>(32768, k.n - i); ok = f.write(k.p + i, c) == c; } f.close();
  // đọc lại từ thẻ và giải thử, đúng từng byte mới coi là xong
  NguonTep h; if (!ok || !h.mo(dich) || h.co() != k.n || h.doc(0, k.p, uint32_t(k.n)) != k.n) return false; ChaCha20(kh, k.p + 20).xor_(0, k.p + 64, n); Sha256 t; t.them(k.p + 64, n); t.xong(lai); return !memcmp(goc, lai, 32);
}
bool docKhoa(const std::string& tep, const std::string& pin, Khoi& ra) {
  Khoi k; NguonTep g; if (!g.mo(tep) || g.co() < 65 || !k.cap(g.co()) || g.doc(0, k.p, g.co()) != g.co() || memcmp(k.p, "KGK1", 4)) return false; uint8_t kh[32], d[32]; khoaThe(pin, k.p + 4, kh); const size_t n = k.n - 64; ChaCha20(kh, k.p + 20).xor_(0, k.p + 64, n); hmacSha256(kh, 32, k.p + 64, n, d); if (memcmp(d, k.p + 32, 32)) return false; if (!ra.cap(n)) return false; memcpy(ra.p, k.p + 64, n); return true;
}
std::vector<The1> dsKhoa() { std::vector<The1> r; std::string s; JsonDocument j; if (docTep(DSKHOA, s) && !deserializeJson(j, s)) for (JsonObject o : j.as<JsonArray>()) { The1 t; t.ten = o["t"] | ""; t.truoc = o["a"] | ""; t.sau = o["b"] | ""; t.rieng = true; t.kieu = 2; r.push_back(t); } return r; }
void ghiDsKhoa(const std::vector<The1>& v) { JsonDocument j; JsonArray a = j.to<JsonArray>(); for (const auto& t : v) { JsonObject o = a.add<JsonObject>(); o["t"] = t.ten; o["a"] = t.truoc; o["b"] = t.sau; } std::string s; serializeJson(j, s); ghiTep(DSKHOA, s); }
std::string matThe(const std::string& ten, int& mat) { mat = 0; const std::string b = boDau(ten); for (const char* k : {" - truoc", "-truoc", " truoc"}) if (b.size() > strlen(k) && !b.compare(b.size() - strlen(k), std::string::npos, k)) mat = 1; for (const char* k : {" - sau", "-sau", " sau"}) if (b.size() > strlen(k) && !b.compare(b.size() - strlen(k), std::string::npos, k)) mat = 2; if (!mat) return ten; size_t i = ten.rfind('-'); if (i == std::string::npos) i = ten.rfind(' '); std::string r = ten.substr(0, i); while (!r.empty() && r.back() == ' ') r.pop_back(); return r; }
std::vector<The1> dsThe() {
  std::vector<The1> r; std::vector<MucTM> v; lietKe(THENHANH, v); std::sort(v.begin(), v.end(), [](const MucTM& a, const MucTM& b) { return xepTuNhien(a.ten, b.ten); });
  for (const auto& m : v) { if (m.thuMuc || m.ten[0] == '.') continue; const Loai l = loaiTep(m.ten); const std::string d = std::string(THENHANH) + "/" + m.ten; if (!laThe(m.ten) && l != L_ANH) continue; The1 t; t.ten = tenHien(tenDep(d)); t.truoc = d;
    if (l == L_ANH) { t.kieu = 2; int mat; t.ten = matThe(t.ten, mat); if (mat == 2) { bool co = false; for (auto& q : r) if (q.ten == t.ten && q.kieu == 2) { q.sau = d; co = true; } if (co) continue; } else if (mat == 1) { bool co = false; for (auto& q : r) if (q.ten == t.ten && q.kieu == 2) { q.sau = q.truoc; q.truoc = d; co = true; } if (co) continue; } }
    else { std::string s; docThe(d, s); t.kieu = !s.compare(0, 5, "vach:"); if (!t.kieu) t.tin = hieuThe(s); } r.push_back(t); }
  return r;
}
uint32_t giayMay() { const uint32_t b = bayGio(); return b ? b : millis() / 1000; }
// Hỏi PIN; đúng thì chạy tiếp. Sai 5 lần khoá 10 phút, nhớ cả khi tắt máy.
void quaPin(const std::string& td, std::function<void(const std::string&)> lam) {
  if (biMat("pin").empty()) { hoiPin("Đặt mã PIN mới", [td, lam](const std::string& a) { hoiPin("Nhập lại lần nữa", [td, lam, a](const std::string& b) { if (a != b) { bao("Hai lần nhập không giống nhau"); return; } dangLam("Đang tạo khoá…"); datBiMat("pin", bamPin(a)); datBiMat("saipin", ""); lam(a); }); }); return; }
  const std::string s = biMat("saipin"); const int sai = atoi(s.c_str()); const size_t p = s.find(','); const uint32_t luc = p == std::string::npos ? 0 : strtoul(s.c_str() + p + 1, nullptr, 10), nay = giayMay();
  if (sai >= 5 && nay >= luc && nay - luc < 600) { bao("Đang khoá, thử lại sau " + std::to_string((600 - (nay - luc)) / 60 + 1) + " phút"); return; }
  hoiPin(td, [td, lam, sai, nay, luc](const std::string& x) { dangLam("Đang mở…"); if (bamPin(x) == biMat("pin")) { datBiMat("saipin", ""); lam(x); return; } const int k = (sai >= 5 ? 0 : sai) + 1; (void)luc; datBiMat("saipin", std::to_string(k) + "," + std::to_string(nay)); if (k >= 5) bao("Sai 5 lần, khoá 10 phút"); else { bao("Sai mã PIN, còn " + std::to_string(5 - k) + " lần"); quaPin(td, lam); } });
}
}  // namespace
void moBangPin(const std::string& td, Viec lam) { quaPin(td, [lam](const std::string&) { lam(); }); }
namespace {
bool xoay90(const Anh& a, Anh& r) { if (!r.cap(a.h, a.w)) return false; for (int y = 0; y < r.h; ++y) for (int x = 0; x < r.w; ++x) r.d.p[y * r.w + x] = a.d.p[(a.h - 1 - x) * a.w + y]; return true; }

std::string duongThe(const std::string& ten) { std::string t; for (char c : ten) if (!strchr("/\\:*?\"<>|", c)) t += c; if (t.empty()) t = "Thẻ"; std::string d = std::string(THENHANH) + "/" + t + ".txt"; for (int i = 2; Storage.exists(d.c_str()); ++i) d = std::string(THENHANH) + "/" + t + " " + std::to_string(i) + ".txt"; return d; }
void themThe(const std::string& ten, const std::string& nd) { const std::string d = duongThe(ten); bao(ghiTep(d, nd) ? "Đã thêm " + tenDep(d) : "Không ghi được ra thẻ"); }
// Sửa danh thiếp hoặc thẻ nhận tiền. duong rỗng là thẻ mới.
struct ManSuaThe : ManHinh {
  std::function<void(const std::string&)> xong; std::string duong; TinThe t; bool doi = false; const char* ten() override { return "suathe"; }
  struct Tr { const char *hinh, *ten; std::string TinThe::*m; KieuGo g; };
  void luu() {
    const bool tien = t.loai == MA_TIEN; const std::string nd = tien ? vietTien(t) : vietDanhThiep(t);
    if (tien ? nd.empty() : t.ten.empty()) { bao(tien ? "Chọn ngân hàng và gõ số tài khoản" : "Gõ tên trước đã"); return; }
    std::string d = duong; if (d.empty()) d = duongThe(tien ? "Nhận tiền " + t.nganHang : "Danh thiếp"); else if (loaiTep(d) != L_TXT) d = duongThe(tenDep(d));  // danh bạ .vcf giữ nguyên bản gốc
    if (!ghiTep(d, nd)) { bao("Không ghi được ra thẻ"); return; } const auto x = xong; lui(); if (x) x(d); bao("Đã lưu " + tenDep(d));
  }
  void nganHang() { std::vector<MucChon> v; int x = -1; for (int i = 0; i < SO_NGANHANG; ++i) { MucChon c; c.ten = NGANHANG[i].ten; c.hinh = "tien"; if (t.bin == NGANHANG[i].bin) x = i; v.push_back(c); } chonMot("Ngân hàng", v, x, [this](int i) { t.bin = NGANHANG[i].bin; t.nganHang = NGANHANG[i].ten; doi = true; veLai(); }); }
  void ve() override {
    const bool tien = t.loai == MA_TIEN; to({0, 0, RONG, CAO}, TRANG); tt();
    dauNho(tien ? "Thẻ nhận tiền" : "Danh thiếp", nullptr, nullptr, [this] { if (doi) hoiLai("Bỏ phần vừa sửa?", "Những chỗ vừa gõ chưa được lưu.", "Bỏ", [] { lui(); }); else lui(); });
    static const Tr DT[] = {{"tn", "Tên", &TinThe::ten, GO_CHU}, {"but", "Chức danh", &TinThe::chuc, GO_CHU}, {"nha", "Nơi làm", &TinThe::noi, GO_CHU}, {"may4", "Số máy", &TinThe::may, GO_DIACHI}, {"thu", "Email", &TinThe::thu, GO_DIACHI}, {"ghim", "Địa chỉ", &TinThe::diaChi, GO_CHU}, {"qr", "Trang web", &TinThe::web, GO_DIACHI}}, TT[] = {{"so", "Số tài khoản", &TinThe::tk, GO_DIACHI}, {"tn", "Tên chủ", &TinThe::chuTk, GO_CHU}};
    int y = 206; const auto h = [&](const Tr& r) { const std::string g = t.*r.m; hang(y, 106, nullptr, r.ten, "", g.empty() ? "Thêm" : catVua(r.m == &TinThe::tk ? nhomSo(g) : g, K34, 340), [this, r] { goChu(r.ten, t.*r.m, [this, r](const std::string& s) { t.*r.m = s; doi = true; veLai(); }, r.g); }); y += 106; };
    if (!tien) { for (const Tr& r : DT) h(r); chuNhieu(40, y + 18, "Khách quét mã là có đủ các mục này. Mục để trống thì không hiện.", K30, 604, 40, 2); }
    else {
      hang(y, 106, nullptr, "Ngân hàng", "", t.nganHang.empty() ? "Chọn" : t.nganHang, [this] { nganHang(); }); y += 106; for (const Tr& r : TT) h(r);
      const std::string m = vietTien(t); std::string ma, g; tachThe(m, ma, g);
      if (!m.empty()) veQr({162, y + 16, 360, 360}, ma); else { const O o{162, y + 16, 360, 360}; tron(o, 32, TRANG, 3); chuNhieu(o.x + 20, o.y + 130, "Đủ ngân hàng và số tài khoản thì mã hiện ở đây", K30, 320, 40, 3, GIUA); }
      chuNhieu(40, y + 392, "Quét thử bằng app ngân hàng, xem đúng tên chủ tài khoản rồi hãy đưa người khác.", K30, 604, 40, 2, GIUA);
    }
    nutTo({40, CAO - 144, 604, 112}, "Lưu", true, [this] { luu(); });
  }
};
void moSuaThe(const std::string& d, const TinThe& t, std::function<void(const std::string&)> xong) { auto* m = new ManSuaThe; m->xong = std::move(xong); m->duong = d; m->t = t; mo(m); }
std::string thoat(const std::string& s) { std::string r; for (char c : s) { if (strchr("\\;,:\"", c)) r += '\\'; r += c; } return r; }
using LamThe = std::function<void(const std::string& ten, const std::string& nd)>;
void hoiWifi(LamThe g) { goChu("Tên mạng Wi-Fi", mang::tenNoi(), [g](const std::string& s) { if (s.empty()) return; goChu("Mật khẩu Wi-Fi", "", [g, s](const std::string& m) { g("Wi-Fi " + s, "WIFI:T:" + std::string(m.empty() ? "nopass" : "WPA") + ";S:" + thoat(s) + ";P:" + thoat(m) + ";;"); }, GO_MATKHAU); }, GO_DIACHI); }
void hoiChu(LamThe g) { goChu("Đường dẫn hoặc chữ", "", [g](const std::string& s) { if (s.empty()) return; goChu("Tên thẻ", "Mã QR", [g, s](const std::string& t) { g(t, s); }); }, GO_DIACHI); }
std::string tenTuMa(const std::string& m) { const TinThe t = hieuThe(m); return t.loai == MA_DANHTHIEP ? "Danh thiếp" : t.loai == MA_TIEN ? "Nhận tiền " + t.nganHang : t.loai == MA_WIFI ? "Wi-Fi " + t.mang : "Mã QR"; }
struct ManTheMo : ManHinh {
  The1 t; std::string pin, nd, maAnh; Anh a[2]; bool daDo = false, daVe = false; int mat = 0; unsigned long luc = millis(); bool hong = false, daGiu = false; std::vector<The1> ds; int i = 0;
  void menu(MenuMan& m) override {
    m.ten = t.ten; if (t.kieu == 0 && (t.tin.loai == MA_DANHTHIEP || t.tin.loai == MA_TIEN)) m.them("sua", "Sửa thẻ", [this] { moSuaThe(t.truoc, t.tin); });
    if (t.kieu != 1) m.them("may4", "Ra màn chờ", [this] { if (t.kieu == 2) { cd.kieuCho = 1; cd.anhCho = mat ? t.sau : t.truoc; } else { cd.kieuCho = 3; cd.qrCho = t.truoc; } daGiu = true; hoanCaiDat(); bao("Màn chờ sẽ hiện thẻ này"); });
    const std::string x = t.truoc; m.them("thumuc", "Tệp, đổi tên", [x] { moTep(x); });
  }
  const char* ten() override { return t.rieng ? "themo" : "qr"; } Day kieu() override { return t.rieng ? SACH : NHANH; }
  void nap() {
    nd.clear(); a[0] = Anh(); a[1] = Anh(); mat = 0; hong = false; maAnh.clear(); daDo = false; if (t.kieu != 2) { hong = !docThe(t.truoc, nd); if (t.kieu == 0) { t.tin = hieuThe(nd); std::string g; tachThe(nd, nd, g); return; } while (!nd.empty() && uint8_t(nd.back()) <= 32) nd.pop_back(); if (!nd.compare(0, 3, "\xEF\xBB\xBF")) nd.erase(0, 3); if (t.kieu == 1) nd.erase(0, 5); return; }
    for (int k = 0; k < 2; ++k) { const std::string& d = k ? t.sau : t.truoc; if (d.empty()) continue; Anh x; bool ok; int w = 0, h = 0;
      if (t.rieng) { Khoi b; ok = docKhoa(d, pin, b); if (ok) { NguonNho g(b.p, uint32_t(b.n)); coAnh(g, w, h); const bool ng = w > h; ok = giaiAnh(g, ng ? 1001 : 631, ng ? 631 : 1001, x); memset(b.p, 0, b.n); } } else { NguonTep g; ok = g.mo(d) && coAnh(g, w, h); const bool ng = w > h * 1.15f; ok = ok && giaiAnh(g, ng ? 1001 : 631, ng ? 631 : 1001, x); }
      if (!ok) { hong |= !k; continue; } if (x.w > x.h * 1.15f) xoay90(x, a[k]); else a[k] = std::move(x); raiHat(a[k]); }
  }
  ~ManTheMo() override { for (auto& x : a) if (x) memset(x.d.p, 255, x.d.n); }
  void xong_() { lui(); if (t.rieng) { to({0, 0, RONG, CAO}, TRANG); dayRa(SACH); veLai(SACH); } }
  void vao() override { if (daVe && t.kieu == 0) nap(); }  // vừa sửa thẻ xong thì đọc lại
  void nhip() override { if (!t.rieng && t.kieu == 2 && a[0] && !daDo) { daDo = true; maAnh = docQrTep(t.truoc); if (!maAnh.empty()) { raNgoai("anh co ma"); veLai(); } } if (t.rieng && millis() - luc > 120000) { raNgoai("tu xoa the"); xong_(); } }
  bool phim(Phim p, bool) override { if (t.rieng) { if (p == Phim::HOME || p == Phim::NGUON) { const bool ng = p == Phim::NGUON; xong_(); veNha(); to({0, 0, RONG, CAO}, TRANG); dayRa(SACH); if (ng) moCho(false); return true; } if (p == Phim::MENU) return true; return p == Phim::TRUOC || p == Phim::SAU ? (doiMat(), true) : false; } if (p != Phim::TRUOC && p != Phim::SAU) return false; ke(p == Phim::SAU ? 1 : -1); return true; }
  void doiMat() { if (a[1]) { mat = !mat; veLai(); } } void ke(int d) { if (t.rieng || ds.size() < 2) { doiMat(); return; } i = (i + d + int(ds.size())) % int(ds.size()); t = ds[i]; daGiu = false; nap(); veLai(); }
  bool vuot(int h) override { ke(h == 0 || h == 2 ? 1 : -1); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); daVe = true;
    if (t.kieu == 2) {
      const Anh& x = a[mat]; if (x) { const O o{(RONG - x.w) / 2, 20 + (1001 - x.h) / 2, x.w, x.h}; ganAnh(x, o, true, 24); tron(o, 24, KHONG, 3); } else trong_(380, "thecc", "Không mở được thẻ này", t.rieng ? "Tệp hỏng, hoặc thẻ nhớ từng khoá ở máy khác." : "Ảnh bị hỏng.");
      const int y = CAO - 62 - 112; const bool hai = bool(a[1]);
      if (t.rieng) { if (hai) nutTo({26, y, 268, 112}, mat ? "Mặt trước" : "Mặt sau", false, [this] { doiMat(); }); nutTo({hai ? 310 : 26, y, hai ? 348 : 632, 112}, "Xoá màn, xong", true, [this] { xong_(); }); chu(0, CAO - 54, "Tự xoá khỏi màn sau 2 phút", K30, DEN, GIUA, RONG, 40); }
      else if (!maAnh.empty()) {  // ảnh có mã QR: cho vẽ lại thành mã thật, nét căng và dùng được ở màn chờ
        nutTron(26, y + 3, "lui", [] { lui(); }); nutTo({147, y, 246, 112}, "Vẽ lại mã", false, [this] { const std::string m = maAnh; goChu("Tên thẻ mới", catVua(t.ten, K34, 400) + " mã", [m](const std::string& n) { if (!n.empty()) themThe(n, m); }); }, "qr");
        nutTo({409, y, 249, 112}, daGiu ? "Đang giữ" : "Ra màn chờ", true, [this] { cd.kieuCho = 1; cd.anhCho = mat ? t.sau : t.truoc; hoanCaiDat(); daGiu = true; bao("Màn chờ sẽ hiện ảnh này"); }); }
      else { nutTo({26, y, 268, 112}, hai ? (mat ? "Mặt trước" : "Mặt sau") : "Đóng", false, [this, hai] { if (hai) doiMat(); else lui(); }); nutTo({310, y, 348, 112}, daGiu ? "Đang giữ" : "Giữ khi tắt màn", true, [this] { cd.kieuCho = 1; cd.anhCho = mat ? t.sau : t.truoc; hoanCaiDat(); daGiu = true; bao("Màn chờ sẽ hiện ảnh này"); }); }
      return;
    }
    const bool suaDuoc = t.kieu == 0 && (t.tin.loai == MA_DANHTHIEP || t.tin.loai == MA_TIEN); const auto sua = [this] { moSuaThe(t.truoc, t.tin); };
    tt(); if (suaDuoc) dauNho(t.ten, "sua", sua); else dauNho(t.ten);
    auto d = dongTin({t.tin}, 63, 620); int cao = 0; for (const auto& x : d) cao += x.h; const int c = d.empty() ? 604 : std::min(560, CAO - 164 - 60 - 206 - cao - 10);
    const bool ok = !hong && (t.kieu ? veVach128({40, 420, 604, 260}, nd) : veQr({(RONG - c) / 2, d.empty() ? 220 : 206, c, c}, nd));
    if (!ok) { trong_(420, "qr", hong || nd.empty() ? "Tệp này trống" : "Chữ dài quá, không vẽ được mã", "Sửa lại tệp trong thư mục TheNhanh trên thẻ nhớ."); return; }
    if (!d.empty()) veDongTin(d, 206 + c + 6); else { const std::string p = tomTat(t.tin); chuNhieu(40, 850, p.empty() ? nd : p, KieuNet{SS5, 38}, 604, 48, 2, GIUA); }
    if (ds.size() > 1) chu(40, CAO - 164 - 50, "Vuốt ngang để sang thẻ khác, " + std::to_string(i + 1) + " / " + std::to_string(ds.size()), K30, DEN, GIUA, 604, 40);
    if (!t.kieu) nutTo({40, CAO - 164, 604, 124}, daGiu || (cd.kieuCho == 3 && (cd.qrCho == t.truoc || cd.qrCho2 == t.truoc)) ? "Đang hiện khi tắt màn" : "Hiện mã này khi tắt màn", false, [this] {
      const auto dat = [this](std::string CaiDat::*m) { cd.*m = t.truoc; cd.kieuCho = 3; daGiu = true; hoanCaiDat(); veLai(); };
      if (cd.kieuCho != 3 || cd.qrCho.empty() || cd.qrCho == t.truoc || cd.qrCho2 == t.truoc) { if (cd.qrCho2 != t.truoc || cd.kieuCho != 3) dat(&CaiDat::qrCho); return; }
      std::vector<MucChon> c(2); c[0].ten = "Thêm bên cạnh mã cũ"; c[0].phu = "Hai mã cạnh nhau"; c[0].hinh = "cong"; c[1].ten = "Thay mã cũ"; c[1].phu = "Chỉ còn mã này"; c[1].hinh = "qr";
      chonMot("Màn chờ đang có mã khác", c, -1, [dat](int i) { if (i) cd.qrCho2.clear(); dat(i ? &CaiDat::qrCho : &CaiDat::qrCho2); });
    }, "may4");
  }
};
struct ManTheNhanh : ManHinh {
  std::vector<The1> v, k; std::vector<std::string> moi; int trang = 0; const char* ten() override { return "thenhanh"; }
  void menu(MenuMan& m) override { m.ten = "Thẻ nhanh"; m.them("cong", "Thêm thẻ", [this] { them(); }); m.them("may4", "Mã màn chờ", moThongTinCho); m.them("tai", "Nhận tệp", moNhanTep); }
  void vao() override { v = dsThe(); k = dsKhoa(); moi.clear(); std::vector<MucTM> x; lietKe(RIENG, x); for (const auto& m : x) if (!m.thuMuc && loaiTep(m.ten) == L_ANH) moi.push_back(std::string(RIENG) + "/" + m.ten); trang = std::min(trang, tong() - 1); }
  int tong() const { return std::max(1, std::max((int(v.size()) + 3) / 4, (int(k.size()) + 3) / 4)); }
  bool sang(int d) override { sangTrang(trang, tong(), d); return true; }
  void o(const O& q, const The1& t, Viec c, Viec g) { tron(q, 32, TRANG, 3); const LoaiMa l = t.tin.loai; const char* h = t.kieu == 1 ? "vach" : t.kieu == 2 ? "thecc" : l == MA_WIFI ? "wifi" : l == MA_TIEN ? "tien" : l == MA_DANHTHIEP ? "tn" : "qr"; const std::string phu = t.kieu == 1 ? "Mã vạch" : t.kieu == 2 ? t.sau.empty() ? "Ảnh" : "Hai mặt" : l == MA_WIFI ? "Vào Wi-Fi" : l == MA_TIEN ? t.tin.nganHang : l == MA_DANHTHIEP ? t.tin.ten : l == MA_WEB ? "Đường dẫn" : "Mã QR"; hinh(h, q.x + 24, q.y + 20, 76, DEN, 1.9f); chu(q.x + 24, q.y + 106, catVua(t.ten, K34B, q.w - 44), K34B, DEN, TRAI, 0, 40); chu(q.x + 24, q.y + 146, catVua(phu, K30, q.w - 44), K30, DEN, TRAI, 0, 34); nut(q, std::move(c), std::move(g)); }
  void khoaMoi() {
    const auto ds = moi; quaPin("Khoá " + std::to_string(ds.size()) + " ảnh", [this, ds](const std::string& pin) {
      auto kh = dsKhoa(); int ok = 0; for (const auto& d : ds) { dangLam("Đang khoá " + tenDep(d) + "…"); int mat; const std::string t = matThe(tenHien(tenDep(d)), mat); uint8_t r[8]; ngauNhien(r, 8); const std::string den = "/.may/khoa/" + hex(r, 8) + ".khoa"; if (!ghiKhoa(d, den, pin)) { Storage.remove(den.c_str()); continue; }
        The1* q = nullptr; for (auto& x : kh) if (x.ten == t) q = &x; if (!q) { The1 x; x.ten = t; x.rieng = true; x.kieu = 2; kh.push_back(x); q = &kh.back(); } std::string& m = mat == 2 ? q->sau : q->truoc; if (!m.empty()) Storage.remove(m.c_str()); m = den; ghiDsKhoa(kh); Storage.remove(d.c_str()); ++ok; }
      for (auto& x : kh) if (x.truoc.empty()) std::swap(x.truoc, x.sau); ghiDsKhoa(kh); vao(); bao(ok == int(ds.size()) ? "Đã khoá xong, ảnh gốc trên thẻ đã xoá" : "Khoá được " + std::to_string(ok) + " trên " + std::to_string(ds.size()) + " ảnh"); });
  }
  void ghi(const std::string& ten, const std::string& nd) { themThe(ten, nd); vao(); veLai(); }
  void them() {
    static const struct { const char *h, *t, *p; } M[7] = {{"tn", "Danh thiếp", "Tên, số máy, chức danh, địa chỉ"}, {"tien", "Nhận tiền", "Mã VietQR từ số tài khoản"}, {"wifi", "Wi-Fi", "Khách quét là vào mạng"}, {"qr", "Đường dẫn hoặc chữ", "Mã QR"}, {"vach", "Thẻ thành viên", "Mã vạch từ số thẻ"}, {"tim", "Đọc mã QR từ ảnh", "Ảnh chụp Zalo, ngân hàng, vé…"}, {"thecc", "Ảnh, giấy tờ", "Gửi từ điện thoại qua Nhận tệp"}};
    std::vector<MucChon> c(7); for (int i = 0; i < 7; ++i) { c[i].hinh = M[i].h; c[i].ten = M[i].t; c[i].phu = M[i].p; }
    chonMot("Thêm thẻ", c, -1, [this](int i) {
      if (i < 2) { TinThe t; t.loai = i ? MA_TIEN : MA_DANHTHIEP; moSuaThe("", t); }
      else if (i == 2) hoiWifi([this](const std::string& t, const std::string& nd) { ghi(t, nd); });
      else if (i == 3) hoiChu([this](const std::string& t, const std::string& nd) { ghi(t, nd); });
      else if (i == 5) moChonAnh("Ảnh có mã QR", ANH_, [this](const std::string& d) { dangLam("Đang tìm mã…"); const std::string m = docQrTep(d); if (m.empty()) { bao("Không thấy mã QR trong ảnh này"); veLai(); return; } goChu("Tên thẻ", tenTuMa(m), [this, m](const std::string& n) { if (!n.empty()) ghi(n, m); }); });
      else if (i == 4) goChu("Số trên thẻ", "", [this](const std::string& s) { if (s.empty()) return; goChu("Tên thẻ", "Thẻ thành viên", [this, s](const std::string& t) { ghi(t, "vach:" + s); }); }, GO_DIACHI);
      else hoiLai("Thêm ảnh giấy tờ", "Ở trang Nhận tệp, chọn mục Thẻ nhanh hoặc Thẻ riêng tư rồi gửi ảnh. Ảnh hai mặt đặt tên có đuôi “ - trước” và “ - sau”.", "Mở Nhận tệp", [] { moNhanTep(); }); });
  }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt(); dauNho("Thẻ nhanh", "cong", [this] { them(); });
    if (v.empty() && k.empty() && moi.empty()) { trong_(400, "thecc", "Chưa có thẻ nào", "Bấm dấu cộng để thêm danh thiếp, Wi-Fi hay mã nhận tiền. Ở màn chính, giữ phím Home để mở nhanh trang này."); return; }
    if (v.empty()) chuNhieu(40, 260, "Bấm dấu cộng để thêm danh thiếp, Wi-Fi hay mã nhận tiền.", K34, 604, 44, 3);
    for (int i = 0; i < 4 && trang * 4 + i < int(v.size()); ++i) { const int j = trang * 4 + i; o({40 + (i % 2) * 310, 212 + (i / 2) * 216, 294, 200}, v[j], [this, j] { auto* m = new ManTheMo; m->ds = v; m->i = j; m->t = v[j]; m->nap(); kg::mo(m); }, [this, j] { hoiLai("Bỏ thẻ " + v[j].ten + "?", "Tệp chuyển vào Thùng rác, giữ 30 ngày.", "Bỏ", [this, j] { vaoThung(v[j].truoc); if (!v[j].sau.empty()) vaoThung(v[j].sau); vao(); veLai(); }); }); }
    int y = 654; hinh("khoa", 40, y + 4, 36, DEN, 2.5f); chu(86, y, "Riêng tư, mở bằng mã PIN", K30B, DEN, TRAI, 0, 44); if (tong() > 1) chu(40, y, std::to_string(trang + 1) + " / " + std::to_string(tong()), K30B, DEN, PHAI, 604, 44); y += 56;
    if (k.empty() && moi.empty()) chuNhieu(40, y, "Căn cước, thẻ ngân hàng, bảo hiểm… Gửi ảnh vào mục Thẻ riêng tư, máy sẽ mã hoá bằng mã PIN của bạn.", K34, 604, 44, 4);
    for (int i = 0; i < 4 && trang * 4 + i < int(k.size()); ++i) { const int j = trang * 4 + i; o({40 + (i % 2) * 310, y + (i / 2) * 208, 294, 192}, k[j], [this, j] { const The1 t = k[j]; quaPin(t.ten, [t](const std::string& p) { auto* m = new ManTheMo; m->t = t; m->pin = p; m->nap(); kg::mo(m); }); }, [this, j] { quaPin("Xoá " + k[j].ten, [this, j](const std::string&) { auto ds = dsKhoa(); if (j < int(ds.size())) { Storage.remove(ds[j].truoc.c_str()); if (!ds[j].sau.empty()) Storage.remove(ds[j].sau.c_str()); ds.erase(ds.begin() + j); ghiDsKhoa(ds); } vao(); bao("Đã xoá thẻ khỏi máy"); }); }); }
    if (!moi.empty()) nutTo({40, k.size() > size_t(trang * 4 + 2) ? CAO - 112 : y + (k.empty() ? 0 : 216), 604, 105}, "Khoá " + std::to_string(moi.size()) + " ảnh vừa chép vào", true, [this] { khoaMoi(); }, "khoa");
    else nutTrang(CAO - 106, trang, tong(), [this](int t) { trang = t; veLai(); });
  }
};
}  // namespace
void moTep(const std::string& x) {
  auto* m = new ManTep; HalFile f; bool tm = true; if (x != "/" && Storage.openFileForRead("TEP", x, f)) { tm = f.isDirectory(); f.close(); }
  m->d = tm ? x : thuMucCha(x); if (m->d.empty()) m->d = "/"; mo(m);
  if (!tm) for (size_t i = 0; i < m->v.size(); ++i) if (m->du(m->v[i]) == x) { m->trang = int(i) / m->N(); m->menu(int(i)); break; }
}
void xoaTep(const std::string& ten, std::vector<std::string> ds, Viec xong) {
  hoiLai("Xoá " + ten + "?", (ds.size() > 1 ? std::to_string(ds.size()) + " tập chuyển" : std::string("Chuyển")) + " vào Thùng rác, giữ 30 ngày rồi mới mất hẳn.", "Xoá", [ds, xong] {
    dangLam("Đang chuyển vào Thùng rác…"); int h = 0; for (const auto& t : ds) h += !vaoThung(t); quetThe(); if (xong) xong(); bao(h ? std::to_string(h) + " tệp không chuyển được" : "Đã chuyển vào Thùng rác"); });
}
void quetLaiThe() {
  dangLam("Đang đọc lại thẻ…"); quetThe([](int n) { dangLam("Đang đọc thẻ, " + std::to_string(n) + " tệp…"); });
  int n = 0; for (const auto* v : {&tv.truyen, &tv.taiLieu, &tv.nghe}) for (const Bo& b : *v) n += int(b.tap.size());
  if (tren()) tren()->vao(); veLaiKieuMan(); bao("Đã đọc lại " + std::to_string(n) + " tệp");
}
void moThenhanh() { if (tren() && !strcmp(tren()->ten(), "thenhanh")) return; mo(new ManTheNhanh); }
void moNhanTep() {
  dangLam("Đang nối Wi-Fi…"); std::string l;
  if (!mang::moNhan(l)) { veLai(); hoiLai("Chưa mở được trang nhận tệp", l, "Chọn Wi-Fi", [] { moCaiDatMang(); }); return; }
  mo(new ManNhanTep);
}
// Tạo mã ngay từ màn chờ: gõ mới, hoặc lấy từ ảnh. Ảnh có mã QR thì đọc ra rồi vẽ lại cho nét; không có mã thì trả về chính tấm ảnh.
void moTaoMa(std::function<void(const std::string&)> lam, bool tuAnh) {
  const LamThe g = [lam](const std::string& ten, const std::string& nd) { const std::string d = duongThe(ten); if (!ghiTep(d, nd)) { bao("Không ghi được ra thẻ"); return; } lam(d); bao("Đã tạo " + tenDep(d)); };
  if (tuAnh) { moChonAnh("Ảnh cho màn chờ", ANH_, [lam, g](const std::string& d) { dangLam("Đang tìm mã trong ảnh…"); const std::string m = docQrTep(d); if (!m.empty()) { g(tenTuMa(m), m); return; } lam(d); bao("Ảnh không có mã, đặt nguyên tấm ảnh"); }); return; }
  static const struct { const char *h, *t, *p; } M[4] = {{"tn", "Danh thiếp", "Tên, số máy, chức danh, địa chỉ"}, {"tien", "Nhận tiền", "Mã VietQR từ số tài khoản"}, {"wifi", "Wi-Fi", "Khách quét là vào mạng"}, {"qr", "Đường dẫn hoặc chữ", "Trang web, Zalo, lời nhắn"}};
  std::vector<MucChon> c(4); for (int i = 0; i < 4; ++i) { c[i].hinh = M[i].h; c[i].ten = M[i].t; c[i].phu = M[i].p; }
  chonMot("Tạo mã mới", c, -1, [lam, g](int i) { if (i < 2) { TinThe t; t.loai = i ? MA_TIEN : MA_DANHTHIEP; moSuaThe("", t, lam); } else if (i == 2) hoiWifi(g); else hoiChu(g); });
}
void moChonAnh(const std::string& td, const std::string& tm, std::function<void(const std::string&)> lam) {
  std::vector<std::string> d;
  std::vector<std::string> noi{tm}; if (tm != ANH_) noi.push_back(ANH_); noi.push_back("/pictures");  // thư mục riêng đứng trước, rồi tới ảnh chung
  for (const std::string& t : noi) dsAnh(t, d);  // cả thư mục con
  const std::string nay = tm == "/Anh/HinhNen" ? (cd.hinhNen == 3 ? cd.anhNen : "") : tm == "/Anh/ManCho" && cd.kieuCho == 1 ? cd.anhCho : ""; const auto x = std::find(d.begin(), d.end(), nay);
  mo(new ManChonAnh(td, d, x == d.end() ? -1 : int(x - d.begin()), [d, lam](int i) { lam(d[i]); }));
}
}  // namespace kg
