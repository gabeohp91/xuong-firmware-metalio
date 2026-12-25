#include "kg_app.h"

#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <HalHaptics.h>
#include <HalPowerManager.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>

#include "kg_bt.h"
#include "kg_mang.h"
#include "kg_nghe.h"
#ifdef SIMULATOR
#include <SimScreenText.h>
#endif

namespace kg {

const KieuNet K34{SS5, 34}, K34B{SS7, 34}, K34N{SS5, 34, 14}, K30{SS5, 30}, K30N{SS5, 30, 14}, K30B{SS7, 30}, K44{SS7, 44}, K64{SS7, 64};

namespace {
struct Nut { O o; Viec cham, giu; bool nhanh; };
std::vector<Nut> nuts;
std::vector<std::unique_ptr<ManHinh>> ngan;
std::vector<std::unique_ptr<ManHinh>> bo;           // màn đã đóng, xoá ở đầu vòng sau vì có thể đang chạy dở trong nút của nó
int canVe = -1;
std::string loiBao;
unsigned long lucCham = 0;                         // lúc ngón hay phím vừa đặt xuống, 0 là hình của lần đó đã ra
int msCham = 0, msDung = 0;                        // lần bấm gần nhất: từ lúc đặt ngón tới lúc bắt đầu quét; riêng phần dựng hình
unsigned long baoDen = 0;
struct { const char* hinh = nullptr; std::string ten; int so = 0; unsigned long den = 0; } noi;
// Ngón đang đặt trên nút: rung ngay, đảo màu nút sau một nhịp ngắn, phím chữ thì làm luôn.
struct { bool co = false, dao = false, daLam = false, nhanh = false; O o; Viec giu; ManHinh* man = nullptr; unsigned long luc = 0, sang = 0; } ngon;
void daoNut(const O& o) {  // đen trắng hẳn, không xám, để tấm nền dùng lượt quét ngắn
  const int x0 = std::max(0, o.x), x1 = std::min(RONG, o.p()), y0 = std::max(0, o.y), y1 = std::min(CAO, o.d());
  for (int y = y0; y < y1; ++y) { uint8_t* p = khung() + y * RONG; for (int x = x0; x < x1; ++x) p[x] = p[x] > 127 ? DEN : TRANG; }
}

void veNoi() {
  const O o{RONG - 28 - 220, std::min(470, CAO - 290), 220, 264};
  tron(o, 36, TRANG, 4);
  hinh(noi.hinh, o.x + 80, o.y + 22, 60);
  chu(o.x, o.y + 84, std::to_string(noi.so), KieuNet{SS7, 120}, DEN, GIUA, o.w, 112);
  chu(o.x, o.y + 200, noi.ten, K34B, DEN, GIUA, o.w, 44);
}
void veBao() {
  const KieuNet k{SS7, 34};
  std::vector<std::string> d;
  nganDong(loiBao, k, 540, 3, d);
  int w = 0;
  for (const auto& s : d) w = std::max(w, doRong(s, k));
  const O o{(RONG - w) / 2 - 36, std::min(540, CAO / 2) - int(d.size()) * 22, w + 72, int(d.size()) * 44 + 48};
  tron({o.x - 6, o.y - 6, o.w + 12, o.h + 12}, 34, TRANG);
  tron(o, 28, DEN);
  for (size_t i = 0; i < d.size(); ++i) chu(o.x, o.y + 24 + int(i) * 44, d[i], k, TRANG, GIUA, o.w, 44);
}
}  // namespace

void raNgoai(const std::string& s) { LOG_INF("KG", "%s", s.c_str()); }

ManHinh* tren() { return ngan.empty() ? nullptr : ngan.back().get(); }
int soMan() { return int(ngan.size()); }
ManHinh* manThu(int i) { return i >= 0 && i < int(ngan.size()) ? ngan[i].get() : nullptr; }
// Màn thấp nhất phải vẽ: dưới các tấm trồi. Tấm trồi chỉ có bản dọc mà màn dưới đang ngang thì vẽ một mình trên nền trắng.
static bool nenNgang() { int g = int(ngan.size()) - 1; while (g > 0 && ngan[g]->trenNen()) --g; return g >= 0 && ngan[g]->ngang(); }
static bool caNgang() { for (int g = int(ngan.size()) - 1; g >= 0; --g) { if (!ngan[g]->ngang()) return false; if (!ngan[g]->trenNen()) return true; } return false; }
static void apHuong() { datHuong(cd.xoay & 1 ? (caNgang() ? cd.xoay : 0) : cd.xoay); }
void datXoay(int h) {
  cd.xoay = h & 3; hoanCaiDat(); apHuong(); veLai(SACH);
  bao(h & 1 ? "Xoay ngang khi đọc chữ, PDF, xem ảnh và phim" : std::string("Xoay màn: ") + tenXoay(h));
}
void mo(ManHinh* m) {
  if (tren()) tren()->roi();
  ngan.emplace_back(m);
  apHuong(); m->vao();
  raNgoai(std::string("man ") + m->ten());
  veLaiKieuMan();
}
void thay(ManHinh* m) {
  if (!ngan.empty()) { ngan.back()->roi(); bo.push_back(std::move(ngan.back())); ngan.pop_back(); }
  ngan.emplace_back(m);
  apHuong(); m->vao();
  raNgoai(std::string("man ") + m->ten());
  veLaiKieuMan();
}
void lui() {
  if (ngan.size() <= 1) return;
  ngan.back()->roi();
  bo.push_back(std::move(ngan.back()));
  ngan.pop_back();
  apHuong(); ngan.back()->vao();
  raNgoai(std::string("man ") + ngan.back()->ten());
  veLaiKieuMan();
}
void luiMotBuoc() { if (tren() && !tren()->luiMot()) lui(); }
void veNha() {
  while (ngan.size() > 1) { ngan.back()->roi(); bo.push_back(std::move(ngan.back())); ngan.pop_back(); }
  if (ngan.empty()) { moNha(); return; }
  apHuong(); ngan.back()->vao();
  raNgoai("man nha");
  veLaiKieuMan();
}
void veLai(Day d) { canVe = std::max(canVe, int(d)); }
void veLaiKieuMan() { if (tren()) veLai(tren()->kieu()); }
void xoaNut() { nuts.clear(); }
void nut(const O& o, Viec c, Viec g) { nuts.push_back({o, std::move(c), std::move(g), false}); }
void nutNhanh(const O& o, Viec c, Viec g) { nuts.push_back({o, std::move(c), std::move(g), true}); }
void rung(bool dai) { if (dai) HalHaptics::longPress(cd.rung > 0, uint8_t(std::max(0, cd.rung - 1))); else HalHaptics::feedback(cd.rung > 0, true, uint8_t(std::max(0, cd.rung - 1))); }

void veNgay(Day d) {
  if (!tren()) return;
  canVe = -1;
  powerManager.setPowerSaving(false);  // dựng hình ở xung cao nhất, không thì lần chạm đầu sau lúc nghỉ chậm gấp mấy lần
  const unsigned long t0 = millis();
  nuts.clear();
#ifdef SIMULATOR
  sim_screen_text::clear();
#endif
  boCat();
  int g = int(ngan.size()) - 1;
  apHuong();
  if ((cd.xoay & 1) && !(huongMan() & 1) && nenNgang()) to({0, 0, RONG, CAO}, TRANG);
  else while (g > 0 && ngan[g]->trenNen()) --g;   // tấm trồi: vẽ lại màn bên dưới trước
  for (; g < int(ngan.size()); ++g) { nuts.clear(); ngan[g]->ve(); }
  if (noi.den) veNoi();
  if (baoDen) veBao();
  if (noi.den || baoDen || ngon.sang || tren()->trenNen()) boSanRa();
  if (ngon.sang) daoNut(ngon.o);       // phím chữ vừa gõ sáng cùng lúc với chữ hiện ra
  ngon.dao = false;
  LOG_DBG("KG", "dung %s: %lu ms", tren()->ten(), millis() - t0);
  const unsigned long t1 = millis();
  dayRa(d);
  if (lucCham) {
    msDung = int(t1 - t0); msCham = int(millis() - lucCham); lucCham = 0;
    LOG_INF("KG", "phan hoi %s: cham %d ms, dung %d, luot truoc quet %u", tren()->ten(), msCham, msDung, unsigned(msLuotQuet()));
  }
#ifdef SIMULATOR
  if (getenv("KG_SOAT_NUT")) for (const Nut& n : nuts) if (std::min(n.o.w, n.o.h) < 100 && (n.cham || n.giu)) LOG_INF("KG", "nut nho %s %d,%d %dx%d", tren()->ten(), n.o.x, n.o.y, n.o.w, n.o.h);
  if (tren()) raNgoai(std::string("ve ") + tren()->ten());  // kịch bản kiểm chờ dòng này
#endif
}
void bao(const std::string& s) { loiBao = s; baoDen = millis() + 1800; raNgoai("bao " + s); veLai(tren() ? tren()->kieu() : NHANH); }
void dangLam(const std::string& s) { loiBao = s; veBao(); baoDen = 0; dayRa(NHANH); }
void demNoi(const char* h, const char* t, int so) { noi.hinh = h; noi.ten = t; noi.so = so; noi.den = millis() + 1500; veLai(tren() ? tren()->kieu() : NHANH); }
bool coNoi() { return noi.den || baoDen; }

// ---------------------------------------------------------------- đèn, loa
// 10 nấc phủ tới 10% công suất đèn như firmware hãng; bước đều theo cảm nhận mắt.
void apDen() {
  static const uint8_t PT[11] = {0, 3, 8, 15, 24, 34, 45, 57, 70, 84, 100};
  Frontlight.setWarmth(uint8_t(cd.am * 10));
  Frontlight.setBrightness(PT[cd.sang]);
  Frontlight.setOn(cd.sang > 0);
}
void batTatDen() { static int cu = 4; if (cd.sang) { cu = cd.sang; cd.sang = 0; } else cd.sang = cu; apDen(); hoanCaiDat(); demNoi("den", "Sáng", cd.sang); }
void chinhSang(int d) { cd.sang = std::min(10, std::max(0, cd.sang + d)); apDen(); hoanCaiDat(); }
void chinhAm(int d) { cd.am = std::min(10, std::max(0, cd.am + d)); apDen(); hoanCaiDat(); }
void chinhLoa(int d) { cd.loa = std::min(10, std::max(0, cd.loa + d)); nghe::datLoa(cd.loa); hoanCaiDat(); }

int pinPt() { uint16_t p = 0; return powerManager.readBatteryPercentage(p) ? int(p) : -1; }
bool pinSac() { return gpio.isUsbConnected(); }
std::string gioChu() { const Ngay n = homNay(); char b[8]; if (!n.co) return "--:--"; snprintf(b, sizeof(b), "%02d:%02d", n.gio, n.phut); return b; }
const char* thuTen(int t) { static const char* T[] = {"Chủ nhật", "Thứ Hai", "Thứ Ba", "Thứ Tư", "Thứ Năm", "Thứ Sáu", "Thứ Bảy"}; return T[((t % 7) + 7) % 7]; }

// ---------------------------------------------------------------- khối dựng
int tt(const char* giua, bool gioTrai, int mau) {
  if (gioTrai) chu(40, 0, gioChu(), K30N, mau, TRAI, 0, 72);
  if (giua) chu(0, 0, giua, K30N, mau, GIUA, RONG, 72);
  else tron({RONG / 2 - 60, 31, 120, 10}, 5, mau);
  const int p = pinPt();
  hinh("pin", RONG - 84, 14, 44, mau);
  const O long_{RONG - 78, 30, std::max(2, 24 * std::max(p, 0) / 100), 12};
  to(long_, mau);
  const std::string s = p < 0 ? "--" : std::to_string(p) + "%";
  int x = RONG - 96;
  chu(x - 90, 0, s, K30N, mau, PHAI, 90, 72);
  x -= doRong(s, K30N) + 12 + 36;
  if (mang::dangNoi()) { hinh("wifi", x, 18, 36, mau); x -= 48; }
  if (bt::daNoi()) { hinh("bt", x, 18, 36, mau); x -= 48; }
  if (nghe::dangPhat()) hinh("loa", x, 18, 36, mau);
  nut({0, 0, RONG, 80}, [] { moNhanh(); });
  return 72;
}
void duoi(int x) {
  to({0, CAO - 148, RONG, 148}, TRANG);
  gach(0, CAO - 148, RONG, 3);
  static const char* H[] = {"sach", "nghe", "congcu", "caidat"};
  static const char* T[] = {"Đọc", "Nghe", "Công cụ", "Cài đặt"};
  for (int i = 0; i < 4; ++i) {
    const O o{24 + i * 159, CAO - 148 + 3 + 6, 159, 132};
    if (i == x) tron(o, 28, DEN);
    const int m = i == x ? TRANG : DEN;
    hinh(H[i], o.x + 50, o.y + 18, 58, m);
    chu(o.x, o.y + 80, T[i], K30N, m, GIUA, o.w, 34);
    nut({o.x, CAO - 148, o.w, 148}, [i, x] {
      if (i == x) return;
      veNha();
      if (i == 0) moDoc(); else if (i == 1) moNgheMan(); else if (i == 2) moCongCu(); else moCaiDat();
    });
  }
}
void nutTron(int x, int y, const char* h, Viec v, int co, int quay) {
  tron({x, y, 105, 105}, 52, TRANG, 3);
  hinh(h, x + (105 - co) / 2, y + (105 - co) / 2, co, DEN, 2, quay);
  nut({x, y, 105, 105}, std::move(v));
}
void dau(const std::string& t, const char* h, Viec v) {
  // tay trái: nút tìm về bên trái, ngón cái với tới
  if (cd.trai) {
    int x = 40;
    if (h) { nutTron(40, 88, h, std::move(v)); x += 105 + 28; }
    chu(x, 88, t, K64, DEN, TRAI, 0, 104);
  } else {
    chu(40, 88, t, K64, DEN, TRAI, 0, 104);
    if (h) nutTron(539, 88, h, std::move(v));
  }
}
void dauNho(const std::string& t, const char* h, Viec v, Viec ve) {
  nutTron(40, 88, "lui", ve ? std::move(ve) : [] { lui(); });
  chu(173, 88, catVua(t, K44, h ? 340 : 470), K44, DEN, TRAI, 0, 104);
  if (h) nutTron(539, 88, h, std::move(v));
}
void nutTo(const O& o, const std::string& t, bool den, Viec v, const char* h, int co, bool sau) {
  tron(o, 28, den ? DEN : TRANG, 3);
  const int m = den ? TRANG : DEN, ch = 48;
  const KieuNet k{SS7, uint8_t(co)};
  const std::string s = catVua(t, k, o.w - 32 - (h ? ch + 16 : 0));
  const int w = doRong(s, k) + (h ? ch + (s.empty() ? 0 : 16) : 0);
  int x = o.x + (o.w - w) / 2;
  if (h && !sau) { hinh(h, x, o.y + (o.h - ch) / 2, ch, m); x += ch + 16; }
  chu(x, o.y, s, k, m, TRAI, 0, o.h);
  if (h && sau) hinh(h, x + doRong(s, k) + 16, o.y + (o.h - ch) / 2, ch, m);
  nut(o, std::move(v));
}
void chon(const O& o, const std::vector<std::string>& ds, int x, std::function<void(int)> v, const std::vector<const char*>& hs) {
  const int n = int(ds.size());
  tron(o, 28, TRANG, 3);
  for (int i = 0; i < n; ++i) {
    const int a = o.x + o.w * i / n, b = o.x + o.w * (i + 1) / n;
    const O q{a, o.y, b - a, o.h};
    if (i == x) tron(q, 28, DEN, 0, DEN, (i == 0 ? 9 : 0) | (i == n - 1 ? 6 : 0));
    else if (i && i != x + 1) to({a, o.y, 3, o.h}, DEN);
    const int m = i == x ? TRANG : DEN;
    const char* h = i < int(hs.size()) ? hs[i] : nullptr;
    const std::string s = catVua(ds[i], K34N, q.w - 16 - (h ? 58 : 0));
    const int w = doRong(s, K34N) + (h ? 58 : 0);
    int tx = a + (q.w - w) / 2;
    if (h) { hinh(h, tx, o.y + (o.h - 44) / 2, 44, m); tx += 58; }
    chu(tx, o.y, s, K34N, m, TRAI, 0, o.h);
    nut(q, [v, i] { v(i); });
  }
}
void ap(int cx, int y, int co, const char* h, const std::string& t, Viec v, bool bong, int ch, int rb) {
  const O o{cx - co / 2, y, co, co};
  if (bong && !cd.giay) {
    // bóng iPod: chuyển sắc và vệt sáng nửa trên
    tron({o.x - 2, o.y - 2, co + 4, co + 4}, 28, TRANG);
    tron(o, 26, DEN);
    uint8_t* p = khung();
    for (int j = 0; j < co; ++j) {
      const float f = float(j) / co;
      int m = f < .6f ? int(0x4d + (0x1c - 0x4d) * f / .6f) : int(0x1c * (1 - (f - .6f) / .4f));
      for (int i = 0; i < co; ++i) {
        uint8_t& q = p[(o.y + j) * RONG + o.x + i];
        if (q > 40) continue;  // góc bo giữ nguyên
        const float ex = (i - co * .5f) / (co * .8f), ey = (j + co * .07f) / (co * .55f);
        int g = m;
        if (ex * ex + ey * ey < 1) { const float s = .1f + .32f * std::max(0.f, (f + .62f) / 1.1f); g = int(m + (255 - m) * s); }
        q = uint8_t(std::min(255, g));
      }
    }
  } else tron(o, 26, DEN);
  hinh(h, cx - ch / 2, y + (co - ch) / 2, ch, TRANG);
  chu(cx - 100, y + co + 10, t, K30N, DEN, GIUA, 200, 34);
  const int w = std::max(rb, std::max(co, doRong(t, K30N))) + 16;
  nut({cx - w / 2, y - 8, w, co + 60}, std::move(v));
}
void bat(const O& o, const std::string& t, bool co, Viec v) {
  tron(o, 28, co ? DEN : TRANG, 3);
  chu(o.x, o.y, catVua(t, K34N, o.w - 16), K34N, co ? TRANG : DEN, GIUA, o.w, o.h);
  nut(o, std::move(v));
}
void hang(int y, int cao, const char* h, const std::string& t, const std::string& phu, const std::string& gt, Viec v, Viec giu, const char* cuoi) {
  int x = 40, p = 644;
  if (h) { hinh(h, x, y + (cao - 56) / 2, 56); x += 80; }
  if (cuoi) { hinh(cuoi, p - 36, y + (cao - 36) / 2, 36, DEN, 2.5f); p -= 60; }
  if (!gt.empty()) { const std::string s = catVua(gt, K34, 280); const int w = doRong(s, K34); chu(p - w, y, s, K34, DEN, TRAI, 0, cao); p -= w + 24; }
  const int w = p - x;
  if (phu.empty()) chu(x, y, catVua(t, K34B, w), K34B, DEN, TRAI, 0, cao);
  else {
    const int d = (cao - 44 - 34) / 2;
    chu(x, y + d, catVua(t, K34B, w), K34B, DEN, TRAI, 0, 44);
    chu(x, y + d + 44, catVua(phu, K30, w), K30, DEN, TRAI, 0, 34);
  }
  gach(40, y + cao - 2, 604, 2);
  if (v || giu) nut({24, y, 636, cao}, std::move(v), std::move(giu));
}
void vach(const O& o, int f) {
  tron(o, o.h / 2, TRANG, 3);
  const int w = std::max(0, std::min(1000, f)) * (o.w) / 1000;
  if (f > 0) { const O c = vungCat(); datCat({o.x, o.y, std::max(w, o.h / 2), o.h}); tron(o, o.h / 2, DEN); datCat(c); }
}
void buoc(const O& o, const KBuoc& k, std::function<void(int)> v) {
  const int n = k.rongNut;
  tron(o, 30, TRANG, 3);
  if (k.den) to({o.x + n, o.y, o.w - 2 * n, o.h}, DEN);
  to({o.x + n - 3, o.y, 3, o.h}, DEN);
  to({o.p() - n, o.y, 3, o.h}, DEN);
  if (!k.hetTru) chu(o.x, o.y, k.tru, KieuNet{SS5, uint8_t(k.coTru), 14}, DEN, GIUA, n, o.h);
  if (!k.hetCong) chu(o.p() - n, o.y, k.cong, KieuNet{SS5, uint8_t(k.coCong), 14}, DEN, GIUA, n, o.h);
  const int m = k.den ? TRANG : DEN;
  const KieuNet ks{k.fSo, uint8_t(k.coSo)};
  const int gw = o.w - 2 * n;
  const std::string so = catVua(k.so, ks, gw - 12);
  const int wt = k.ten.empty() ? 0 : doRong(k.ten, K34N), ws = doRong(so, ks), wu = k.sau.empty() ? 0 : doRong(k.sau, K34N);
  const int ho = 14;
  const int w = (k.hinhTen ? 52 + ho : 0) + (wt ? wt + ho : 0) + ws + (wu ? wu + ho : 0);
  int x = o.x + n + (gw - w) / 2;
  if (k.hinhTen) { hinh(k.hinhTen, x, o.y + (o.h - 52) / 2, 52, m); x += 52 + ho; }
  if (wt) { chu(x, o.y, k.ten, K34N, m, TRAI, 0, o.h); x += wt + ho; }
  chu(x, o.y, so, ks, m, TRAI, 0, o.h); x += ws + ho;
  if (wu) chu(x, o.y, k.sau, K34N, m, TRAI, 0, o.h);
  if (k.giua) nut({o.x + n, o.y, gw, o.h}, k.giua);
  nut({o.x, o.y, n, o.h}, [v] { v(-1); }, [v] { v(-5); });
  nut({o.p() - n, o.y, n, o.h}, [v] { v(1); }, [v] { v(5); });
}
O lop(int cao) {
  const O o{16, CAO - 16 - cao, RONG - 32, cao};
  tron(o, 36, TRANG, 4);
  nut(o, [] {});
  return o.thu(28);
}
bool sangTrang(int& t, int tong, int d, const char* gi) {
  const int n = std::max(0, std::min(tong - 1, t + d));
  if (n != t) { t = n; veLai(); return true; }
  bao(tong <= 1 ? std::string("Chỉ có một ") + gi : d > 0 ? std::string("Đã hết, đây là ") + gi + " cuối" : std::string("Đang ở ") + gi + " đầu");
  return false;
}
void nutTrang(int y, int trang, int tong, std::function<void(int)> v) { if (tong > 1) nutTrang(O{40, y, 604, 105}, trang, tong, std::move(v)); }
void nutTrang(const O& o, int trang, int tong, std::function<void(int)> v, const char* gi, Viec giua) {
  KBuoc k; k.giua = std::move(giua);
  k.so = std::to_string(trang + 1); k.sau = "/ " + std::to_string(tong); k.coSo = 48; k.tru = "‹"; k.cong = "›";
  k.hetTru = trang == 0; k.hetCong = trang == tong - 1;
  buoc(o, k, [v, trang, tong, gi](int d) { int t = trang; if (sangTrang(t, tong, d, gi)) v(t); });
}
void trong_(int y, const char* h, const std::string& t, const std::string& phu) {
  hinh(h, (RONG - 120) / 2, y, 120, DEN, 1.6f);
  const int them = doRong(t, K44) > 604 ? 54 : 0;
  if (them) chuNhieu(40, y + 150, t, K44, 604, 54, 2, GIUA); else chu(40, y + 150, t, K44, DEN, GIUA, 604, 54);
  chuNhieu(70, y + 216 + them, phu, K34, 544, 44, 5, GIUA);
}

// ---------------------------------------------------------------- hộp hỏi, danh sách chọn, chữ dài
namespace {
struct ManHoi : ManHinh {
  bool trenNen() override { return true; }
  bool ngang() override { return true; }
  std::string t, nd, co, khong; Viec lam;
  std::vector<std::string> d;
  const char* ten() override { return "hoilai"; }
  void ve() override {
    // tấm hỏi nằm trên khung đang có, nền giữ nguyên
    nut({0, 0, RONG, CAO}, [] { lui(); });
    d.clear(); nganDong(nd, K34, RONG - 88, 8, d);
    const int cao = 28 * 2 + 56 + int(d.size()) * 44 + 30 + 116;
    const O o = lop(cao);
    chu(o.x, o.y, catVua(t, KieuNet{SS7, 40}, o.w), KieuNet{SS7, 40}, DEN, TRAI, 0, 50);
    for (size_t i = 0; i < d.size(); ++i) chu(o.x, o.y + 60 + int(i) * 44, d[i], K34, DEN, TRAI, 0, 44);
    const int y = o.d() - 112, w = (o.w - 16) / 2;
    if (!lam) { nutTo({o.x, y, o.w, 112}, co, true, [] { lui(); }); return; }
    nutTo({o.x, y, w, 112}, khong, false, [] { lui(); });
    nutTo({o.x + w + 16, y, w, 112}, co, true, [this] { const Viec l = lam; lui(); if (l) l(); });
  }
};
struct ManChon : ManHinh {
  std::string t, rong; std::vector<MucChon> ds; int x = -1, trang = 0; std::function<void(int)> lam;
  const char* ten() override { return "chonmot"; }
  int moiTrang() const { return ds.size() > 8 ? 7 : 8; }
  int tong() const { return std::max(1, (int(ds.size()) + moiTrang() - 1) / moiTrang()); }
  void lat(int d) { sangTrang(trang, tong(), d); } bool sang(int d) override { lat(d); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG);
    tt(); dauNho(t);
    if (ds.empty()) { trong_(420, "tim", rong, ""); return; }
    const int n = moiTrang();
    for (int i = 0; i < n; ++i) {
      const int k = trang * n + i;
      if (k >= int(ds.size())) break;
      hang(204 + i * 112, 112, ds[k].hinh, ds[k].ten, ds[k].phu, ds[k].gt, [this, k] { const auto l = lam; lui(); l(k); }, nullptr, k == x ? "dung2" : "toi");
    }
    nutTrang(CAO - 145, trang, tong(), [this](int p) { trang = p; veLai(); });
  }
};
struct ManChu : ManHinh {
  std::string t; std::vector<std::string> d; int trang = 0;
  const char* ten() override { return "docchu"; }
  static constexpr int N = 20;
  int tong() const { return std::max(1, (int(d.size()) + N - 1) / N); }
  void lat(int k) { sangTrang(trang, tong(), k); } bool sang(int k) override { lat(k); return true; }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG);
    tt(); dauNho(t);
    for (int i = 0; i < N && trang * N + i < int(d.size()); ++i) chu(40, 210 + i * 42, d[trang * N + i], KieuNet{SS5, 30}, DEN, TRAI, 0, 42);
    nutTrang(CAO - 145, trang, tong(), [this](int p) { trang = p; veLai(); });
  }
};
}  // namespace
void hoiLai(const std::string& t, const std::string& nd, const std::string& co, Viec lam, const std::string& khong) {
  auto* m = new ManHoi; m->t = t; m->nd = nd; m->co = co; m->khong = khong; m->lam = std::move(lam); mo(m);
}
void chonMot(const std::string& t, std::vector<MucChon> ds, int x, std::function<void(int)> lam, const std::string& rong) {
  auto* m = new ManChon; m->t = t; m->ds = std::move(ds); m->x = x; m->lam = std::move(lam); m->rong = rong;
  if (x >= 0) m->trang = x / m->moiTrang();
  mo(m);
}
void docChu(const std::string& t, const std::string& nd) {
  auto* m = new ManChu; m->t = t;
  for (size_t i = 0; i <= nd.size();) { size_t e = nd.find('\n', i); if (e == std::string::npos) e = nd.size(); std::vector<std::string> r; nganDong(nd.substr(i, e - i), KieuNet{SS5, 30}, 604, 400, r); if (r.empty()) r.push_back(""); m->d.insert(m->d.end(), r.begin(), r.end()); i = e + 1; }
  mo(m);
}

// ---------------------------------------------------------------- vòng lặp: sự kiện
namespace {
struct { uint8_t nut; Phim phim; bool xuong = false, daGiu = false; unsigned long luc = 0; } ph[] = {
#ifdef SIMULATOR
    {HalGPIO::BTN_UP, Phim::TRUOC}, {HalGPIO::BTN_DOWN, Phim::SAU},
#else  // FREEINK_METALIO_PLUS_FRONT_PAGE_KEYS: hai phím lật dưới màn có mã riêng, không lẫn với tăng, giảm bên cạnh
    {HalGPIO::BTN_LEFT, Phim::TRUOC}, {HalGPIO::BTN_RIGHT, Phim::SAU},
#endif
    {HalGPIO::BTN_UP, Phim::TANG}, {HalGPIO::BTN_DOWN, Phim::GIAM},
    {HalGPIO::BTN_CONFIRM, Phim::MENU}, {HalGPIO::BTN_POWER, Phim::NGUON}};
unsigned long lucBam = 0;

void xuLyPhim(Phim p, bool giu) {
  static const char* T[] = {"HOME", "TRUOC", "SAU", "MENU", "TANG", "GIAM", "NGUON"};
  LOG_DBG("KG", "phim %s%s", T[int(p)], giu ? " giu" : "");
  if (const int h = huongMan(); h == 1 || h == 2) p = p == Phim::TRUOC ? Phim::SAU : p == Phim::SAU ? Phim::TRUOC : p == Phim::TANG ? Phim::GIAM : p == Phim::GIAM ? Phim::TANG : p;  // cầm lộn thì phím đổi bên theo
  if (ngu()) {  // màn chờ: phím Nguồn mở máy, giữ thì tắt hẳn; đang phát tiếng thì Menu dừng, phát và Tăng, Giảm chỉnh loa mà không bật màn
    if (p == Phim::MENU && nghe::co()) { nghe::dungTiep(); return; }
    if (p == Phim::NGUON && giu) { ngatMay(false); return; }
    if (p == Phim::NGUON || !khoaCho()) { moKhoaCho(); return; }
    if ((p == Phim::TANG || p == Phim::GIAM) && nghe::dangPhat()) chinhLoa(p == Phim::TANG ? 1 : -1);
    return;
  }
  if (hoiMoCho() && p != Phim::TANG && p != Phim::GIAM) { if (p == Phim::NGUON && giu) ngatMay(false); else if (p == Phim::HOME || p == Phim::NGUON) lui(); return; }  // chưa qua mã PIN thì chỉ lùi về màn chờ được
  if (tren() && tren()->phim(p, giu)) return;
  if (p == Phim::TRUOC || p == Phim::SAU) { if (tren() && !tren()->sang((p == Phim::SAU ? 1 : -1) * (giu ? 5 : 1)) && !tren()->trenNen()) bao("Màn này chỉ có một trang"); return; }
  switch (p) {
    case Phim::HOME: loiBao.clear(); baoDen = 0; 
      if (giu) { const bool nha = soMan() <= 1; if (!nha) veNha(); if (nha || !cd.homeLui) moThenhanh(); }  // giữ: về thẳng màn chính; đang ở màn chính thì mở Thẻ nhanh
      else if (soMan() > 1) { if (cd.homeLui) luiMotBuoc(); else veNha(); }
      break;
    case Phim::NGUON: if (giu) ngatMay(false); else moCho(false); break;
    case Phim::MENU: {
      const std::string t = tren() ? tren()->ten() : "";
      if (t == "go" || t == "mapin") break;  // đang gõ dở thì phím này không làm mất chữ
      if (giu) chayMuc(cd.menuGiu); else if (tren() && tren()->trenNen()) lui(); else if (soMan() > 1) moMenuMan(); else moMenuPhim();
      break;
    }
    case Phim::TANG: case Phim::GIAM: {
      const int d = p == Phim::TANG ? 1 : -1;
      if (nghe::dangPhat() && !giu) { chinhLoa(d); demNoi("loa", "Loa", cd.loa); }  // đang phát: bấm là loa, giữ là đèn
      else if (giu && !nghe::dangPhat()) { chinhAm(d); demNoi("am", "Ấm", cd.am); } else { chinhSang(d); demNoi("den", "Sáng", cd.sang); }
      break;
    }
    default: break;
  }
}
// Nút dưới ngón. Bấm trượt ra ngoài mép nút vài điểm mà chỉ trúng nền (tấm trồi, trang sách, chỗ trống) thì vẫn tính cho nút gần nhất.
int timNut(int x, int y) {
  int i = int(nuts.size()) - 1;
  while (i >= 0 && !nuts[i].o.co(x, y)) --i;
  if (i >= 0 && nuts[i].o.w * nuts[i].o.h <= 150000) return i;
  int gan = i, xa = 24;
  for (int j = int(nuts.size()) - 1; j > i; --j) {
    const O& o = nuts[j].o; if (o.w * o.h > 150000 || !(nuts[j].cham || nuts[j].giu)) continue;
    const int k = std::max(std::max(o.x - x, x - o.p() + 1), std::max(o.y - y, y - o.d() + 1));
    if (k < xa) { xa = k; gan = j; }
  }
  return gan;
}
void chamMan(int x, int y, bool giu) {
  LOG_DBG("KG", "cham %d,%d%s", x, y, giu ? " giu" : "");
  if (const int i = timNut(x, y); i >= 0) {
    const Viec v = giu ? nuts[i].giu : nuts[i].cham;
    if (v) { v(); return; }
    if (giu) { if (nuts[i].nhanh) return; if (tren() && tren()->giu(x, y)) return; if (nuts[i].cham) { const Viec c = nuts[i].cham; c(); } }
    return;
  }
  if (!tren()) return;
  if (giu) tren()->giu(x, y); else tren()->cham(x, y);
}
inline void doi(float nx, float ny, int& x, int& y) { tuDoc(std::max(0, std::min(MAN_W - 1, MAN_W - 1 - int(ny * MAN_W))), std::max(0, std::min(MAN_H - 1, int(nx * MAN_H))), x, y); }
}  // namespace

namespace {
// Ngón vừa đặt xuống. Vùng quá lớn (trang sách, nền tấm trồi) không coi là nút.
void datNgon(int x, int y) {
  ngon.co = ngon.daLam = false; ngon.giu = nullptr;
  if (ngu()) return;
  if (const int i = timNut(x, y); i >= 0) {
    const Nut n = nuts[i];
    if (!n.cham && !n.giu) return;
    if (n.o.w * n.o.h > 200000) return;
    rung();
    ngon.co = true; ngon.nhanh = n.nhanh; ngon.o = n.o; ngon.man = tren(); ngon.luc = millis(); ngon.sang = 0;
    if (n.nhanh) { LOG_DBG("KG", "phim %d,%d", x, y); ngon.daLam = true; ngon.giu = n.giu; if (cd.nhay) ngon.sang = millis(); n.cham(); if (tren() != ngon.man) ngon.sang = 0; }
    return;
  }
}
void xemNgon() {
  const unsigned long nay = millis();
  if (ngon.sang && nay - ngon.sang > 260 && !manBan()) { ngon.sang = 0; if (canVe < 0 && tren() == ngon.man) veLaiKieuMan(); }
  float a, b; unsigned long g = 0;
  if (!ngon.co || ngon.nhanh || ngon.dao || !cd.nhay || canVe >= 0 || manBan() || tren() != ngon.man || nay - ngon.luc < 60 || !gpio.isTouchTapCandidate(a, b, g)) return;
  const Day k = tren()->kieu(); if (k == SACH) return;
  ngon.dao = true; daoNut(ngon.o); dayO(ngon.o, k);
}
void nhacNgon() {  // nhấc ngón: trả nút về như cũ nếu việc của nút không vẽ lại màn
  ngon.co = false; ngon.daLam = false; ngon.giu = nullptr;
  if (ngon.dao) { if (canVe < 0) veLaiKieuMan(); }
}
}  // namespace

void doPhanHoi(int& cham, int& dung, int& quet) { cham = msCham; dung = msDung; quet = int(msLuotQuet()); }
unsigned long nhanRoi() { return millis() - lucBam; }
void danhThuc() { lucBam = millis(); }

void vongLap() {
  bo.clear();
  const unsigned long nay = millis();
  bool coGi = false;
  if (gpio.wasTouchActivity() || gpio.wasAnyPressed() || gpio.wasAnyReleased() || gpio.wasHomeKeyTapped()) powerManager.setPowerSaving(false);
  if (gpio.wasHomeKeyLongPressed()) { coGi = true; xuLyPhim(Phim::HOME, true); }
  else if (gpio.wasHomeKeyTapped()) { coGi = true; if (!khoaCho()) rung(); xuLyPhim(Phim::HOME, false); }
  for (auto& p : ph) {
#ifdef SIMULATOR
    const bool cb = p.phim == Phim::TRUOC || p.phim == Phim::SAU, tb = p.phim == Phim::TANG || p.phim == Phim::GIAM;
    const bool nhan = gpio.isPressed(p.nut), cam = gpio.isCapacitivePagePressed(p.nut);
    const bool x = cb ? nhan && cam : tb ? nhan && !cam && !ph[p.phim == Phim::TANG ? 0 : 1].xuong : nhan;
#else
    const bool x = gpio.isPressed(p.nut);
#endif
    if (x && !p.xuong) { p.xuong = true; p.daGiu = false; p.luc = nay; coGi = true; if (!khoaCho() || p.phim == Phim::NGUON) sanNguonMan(); lucCham = nay; if (!ngu() && (p.phim == Phim::TRUOC || p.phim == Phim::SAU)) rung(); }
    else if (!x && p.xuong) { p.xuong = false; coGi = true; if (!p.daGiu) xuLyPhim(p.phim, false); }
    else if (x && !p.daGiu && nay - p.luc >= (p.phim == Phim::NGUON ? 1200u : 600u)) { p.daGiu = true; coGi = true; xuLyPhim(p.phim, true); }
  }
  float a, b, c, d;
  int x, y, x2, y2;
  if (gpio.wasTouchDown(a, b)) { coGi = true; if (!khoaCho()) sanNguonMan(); lucCham = nay; doi(a, b, x, y); datNgon(x, y); }
  if (ngon.daLam && gpio.wasTouchLongPress(a, b)) { coGi = true; if (ngon.giu && tren() == ngon.man) { const Viec g = ngon.giu; g(); } gpio.suppressTouchContact(); }
  else if (ngon.daLam) {}              // phím chữ đã làm lúc đặt ngón, lúc nhấc không làm lần nữa
  else if (gpio.wasSwipe(a, b, c, d)) {
    coGi = true;
    doi(a, b, x, y); doi(c, d, x2, y2);
    const int dx = x2 - x, dy = y2 - y, h = abs(dx) > abs(dy) ? (dx < 0 ? 0 : 1) : (dy < 0 ? 2 : 3);
    LOG_DBG("KG", "vuot %d", h);
    if (!ngu() && !hoiMoCho()) {
      if (h == 3 && y < 120 && tren() && std::string(tren()->ten()) != "nhanh") moNhanh();
      else if (tren() && !tren()->vuot(h)) { if (h == 3 && tren()->trenNen()) lui(); else tren()->sang(h == 0 || h == 2 ? 1 : -1); }  // tấm trồi: vuốt xuống là đóng
    }
  } else if (gpio.wasPinch(a)) { coGi = true; if (tren() && !ngu()) tren()->chum(a); }
  else if (gpio.wasTouchLongPress(a, b)) { coGi = true; doi(a, b, x, y); chamMan(x, y, true); gpio.suppressTouchContact(); }
  else if (gpio.wasTouchTap(a, b)) { coGi = true; doi(a, b, x, y); chamMan(x, y, false); }
  if (gpio.wasTouchReleased()) nhacNgon(); else xemNgon();
  if (coGi || gpio.wasTouchActivity()) lucBam = nay;
  if (tren()) tren()->nhip();
  { const std::string l = nghe::loi(); if (!l.empty()) bao(l); }
  const unsigned long gio = millis();
  if (lucCham && gio - lucCham > 3000) lucCham = 0;  // lần bấm này không vẽ gì
  if (noi.den && gio > noi.den) { noi.den = 0; veLaiKieuMan(); }
  if (baoDen && gio > baoDen) { baoDen = 0; veLaiKieuMan(); }
  // Lượt trước còn quét thì gom lại, vẽ một lần khi quét xong; trong lúc đó vẫn nhận chạm.
  if (canVe >= 0) { if (!manBan()) veNgay(Day(canVe)); }
  else if (canHoan() && !manBan() && !ngon.co) { if (tren() && !strcmp(tren()->ten(), "go") && nhanRoi() < 3500) giuHoan(1000); else hoanThien(); }
  else if (cd.tuSach && bongMan() >= 1 && !manBan() && !ngon.co && tren() && !ngu() && !tren()->dangDoc() && !nghe::dangPhat() && nhanRoi() > cd.tuSach * 1000ul) quetSach();
}

}  // namespace kg
