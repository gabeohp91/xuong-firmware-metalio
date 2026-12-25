#include "kg_bt.h"

#include <Arduino.h>
#include <Logging.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <functional>
#include <mutex>

#include "kg_app.h"
#include "kg_loa.h"
#include "kg_nghe.h"

namespace kg::bt {
namespace {
std::mutex kh;                                    // giữ các danh sách dưới đây; tác vụ nền ghi, màn hình đọc
std::vector<May> thay_, luu_; May dang_; std::string bao_;
std::atomic<uint8_t> tt{TAT}; std::atomic<bool> ban_{false}, moi{false}, vuaNoi{false};
bool daDoc = false; unsigned long hen = 0;
std::function<void()> viec;

void docLuu() {
  if (daDoc) return; daDoc = true;
  const std::string s = biMat("tainghe"); std::lock_guard<std::mutex> g(kh);
  for (size_t i = 0; i < s.size();) { size_t e = s.find('\n', i); if (e == std::string::npos) e = s.size(); if (e - i > 13) luu_.push_back({s.substr(i, 12), s.substr(i + 13, e - i - 13)}); i = e + 1; }
}
void ghiLuu() { std::string s; { std::lock_guard<std::mutex> g(kh); for (const May& m : luu_) s += m.ma + " " + m.ten + "\n"; } datBiMat("tainghe", s); }
void noiGi(const std::string& s) { std::lock_guard<std::mutex> g(kh); bao_ = s; }
void chay(void*) { viec(); ban_ = false; moi = true; nghe::layDuong(); hetTacVu(); }
bool giao(std::function<void()> v) {
  if (ban_) return false;
  ban_ = true; viec = std::move(v); TaskHandle_t h = nullptr;
#if defined(ESP_PLATFORM)
  const bool ok = xTaskCreatePinnedToCoreWithCaps(chay, "kg_bt", 8 * 1024, nullptr, 2, &h, 0, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS;
#else
  const bool ok = xTaskCreatePinnedToCore(chay, "kg_bt", 8 * 1024, nullptr, 2, &h, 0) == pdPASS;
#endif
  if (!ok) { ban_ = false; nghe::layDuong(); bao("Không đủ bộ nhớ cho Bluetooth"); }
  return ok;
}
bool co(const std::string& d, const char* s) { return d.find(s) != std::string::npos; }
int daNgat(const std::string& d) { return d.compare(0, 3, "AT+") && co(d, "DISCON") ? 1 : 0; }  // dòng bắt đầu bằng AT+ có thể là chip nhắc lại lệnh
bool mo2() { std::string l; if (loa::cheDoChip(2, &l)) return true; noiGi(l); tt = TAT; return false; }
void dut() { for (int i = 0; i < 2; ++i) if (loa::lenhChip("AT+DISCONNECT=1", 2000, daNgat)) return; }
// Dò: mỗi máy một dòng "AT+BT:" + 12 số địa chỉ + tên, xong thì "INQ COMPLETE".
int nhanDong(const std::string& d) {
  if (co(d, "INQ COMPLETE")) return 1;
  if (d.compare(0, 6, "AT+BT:") || d.size() < 18) return 0;
  May m{d.substr(6, 12), dungSan(d.substr(18))};
  for (char& c : m.ma) { if (!isxdigit(uint8_t(c))) return 0; c = char(toupper(c)); }
  if (m.ten.empty()) m.ten = "Thiết bị " + m.ma.substr(8);
  std::lock_guard<std::mutex> g(kh);
  for (May& x : thay_) if (x.ma == m.ma) { x.ten = m.ten; return 0; }
  if (thay_.size() < 24) thay_.push_back(m);
  moi = true; return 0;
}
}  // namespace

TT trangThai() { return TT(tt.load()); }
bool daNoi() { return tt == DA_NOI; }
bool ban() { return ban_; }
May dang() { std::lock_guard<std::mutex> g(kh); return dang_; }
std::vector<May> daLuu() { docLuu(); std::lock_guard<std::mutex> g(kh); return luu_; }
std::vector<May> thay() {
  docLuu(); std::lock_guard<std::mutex> g(kh); std::vector<May> r;
  for (const May& m : thay_) if (std::none_of(luu_.begin(), luu_.end(), [&](const May& x) { return x.ma == m.ma; })) r.push_back(m);
  return r;
}
bool doi() { return moi.exchange(false); }

bool tim() {
  if (ban_) return false;
  hen = 0; nghe::tat();                            // đổi chế độ chip khi đường tiếng đang mở thì tiếng bị đứt
  const bool dangNoi = daNoi();
  { std::lock_guard<std::mutex> g(kh); thay_.clear(); }
  return giao([dangNoi] {
    if (!mo2()) return;
    tt = DO; moi = true;
    if (!loa::lenhChip("AT+INQUIRING", 25000, nhanDong)) LOG_INF("BT", "do: het gio");
    tt = dangNoi ? DA_NOI : SAN;
  });
}
bool noi(const May& m, bool ngam) {
  if (ban_) return false;
  hen = 0;
  if (daNoi() && dang().ma == m.ma) return true;
  if (nghe::co()) { if (ngam) return false; nghe::tat(); }
  const bool cu = daNoi(); { std::lock_guard<std::mutex> g(kh); dang_ = m; } tt = NOI; moi = true;
  return giao([m, ngam, cu] {
    if (cu) dut();
    if (!mo2()) return;
    const int k = loa::lenhChip(("AT+CONNECT=" + m.ma).c_str(), ngam ? 12000 : 30000, [](const std::string& d) { return co(d, "CONNECT SUCCESS") ? 1 : co(d, "CONNECT TIMEOUT") || co(d, "FAIL") ? 2 : 0; });
    LOG_INF("BT", "noi: %s", k == 1 ? "duoc" : k ? "chip bao khong thay" : "het gio");
    if (k == 1) { tt = DA_NOI; vuaNoi = true; return; }
    tt = SAN;
    if (ngam) loa::cheDoChip(1, nullptr);
    else noiGi("Không nối được " + m.ten + ". Bật tai nghe, để ở chế độ ghép nối rồi thử lại");
  });
}
void ngat() {
  hen = 0; const bool cu = daNoi();
  if (ban_) return;                                // đang dò, đang nối: để chạy xong, nhịp sau tự trả chip về loa
  if (tt == TAT) return;
  nghe::nhaDuong();                                // giữ bài đang nghe; chip về chế độ loa rồi thì phát tiếp ra loa máy
  tt = TAT; giao([cu] { if (cu) dut(); std::string l; if (!loa::cheDoChip(1, &l)) noiGi(l); });
}
void quen(const std::string& ma) {
  docLuu(); const bool cu = daNoi() && dang().ma == ma;
  { std::lock_guard<std::mutex> g(kh); luu_.erase(std::remove_if(luu_.begin(), luu_.end(), [&](const May& m) { return m.ma == ma; }), luu_.end()); }
  ghiLuu(); moi = true;
  if (!cu || ban_) return;
  nghe::nhaDuong(); tt = SAN;
  giao([] { if (!loa::lenhChip("AT+FACT=1", 2500, [](const std::string& d) { return co(d, "FACT SUCCESS") ? 1 : 0; })) dut(); });
}
void hoanNoi(unsigned long ms) { if (cd.bt && !daNoi() && !daLuu().empty()) hen = millis() + ms; }
void nhip() {
  if (vuaNoi.exchange(false)) {
    docLuu(); { std::lock_guard<std::mutex> g(kh); luu_.erase(std::remove_if(luu_.begin(), luu_.end(), [](const May& m) { return m.ma == dang_.ma; }), luu_.end()); luu_.insert(luu_.begin(), dang_); if (luu_.size() > 8) luu_.resize(8); }
    ghiLuu(); if (!ngu()) bao("Đã nối " + dang().ten);
  }
  std::string s; { std::lock_guard<std::mutex> g(kh); s.swap(bao_); } if (!s.empty()) bao(s);
  if (ban_) return;
  if ((!cd.bt && tt != TAT) || (tt == SAN && tren() && strcmp(tren()->ten(), "bluetooth"))) { ngat(); return; }  // không nối gì thì trả chip về loa máy, khỏi tốn pin
  if (hen && long(millis() - hen) >= 0) { hen = 0; const auto v = daLuu(); if (cd.bt && !v.empty() && !ngu()) noi(v[0], true); return; }
  static unsigned long luc = 0;
  if (!daNoi() || millis() - luc < 300) return;
  luc = millis();
  if (loa::ngheChip(daNgat)) {
    LOG_INF("BT", "tai nghe da ngat"); const bool ph = nghe::dangPhat(); if (ph) nghe::dung(); nghe::nhaDuong(); tt = SAN; moi = true; nghe::layDuong();  // dừng chứ không tự kêu ra loa; bấm phát là ra loa máy, đúng chỗ cũ
    if (!ngu()) bao(ph ? "Tai nghe đã ngắt, máy dừng phát" : "Tai nghe đã ngắt");
  }
}
}  // namespace kg::bt

// ---------------------------------------------------------------- màn Bluetooth
namespace kg {
namespace {
struct ManBt : ManHinh {
  int trang = 0; unsigned long luc = 0; bool can = false; static constexpr int N = 4;
  struct Dong { bt::May m; bool luu; }; std::vector<Dong> v;
  const char* ten() override { return "bluetooth"; }
  bool thucLau() override { return bt::ban(); }
  int tong() const { return std::max(1, (int(v.size()) + N - 1) / N); }
  void nap() { v.clear(); for (auto& m : bt::daLuu()) v.push_back({m, true}); for (auto& m : bt::thay()) v.push_back({m, false}); trang = std::min(trang, tong() - 1); }
  void vao() override { nap(); }
  bool sang(int d) override { sangTrang(trang, tong(), d); return true; }
  void nhip() override { if (bt::doi()) can = true; if (can && millis() - luc > 1200) { can = false; luc = millis(); nap(); veLai(); } }
  static void bat_(bool co) {
    if (cd.bt == co) return; cd.bt = co; hoanCaiDat();
    if (!co) bt::ngat(); else { const auto l = bt::daLuu(); if (l.empty()) bt::tim(); else bt::noi(l[0]); }
    veLai();
  }
  void chonMay(const Dong& d) {
    if (bt::ban()) { bao("Chờ một chút, máy đang tìm hoặc đang nối"); return; }
    if (bt::daNoi() && bt::dang().ma == d.m.ma) { hoiLai("Ngắt " + d.m.ten + "?", "Tiếng sẽ ra loa của máy.", "Ngắt", [] { cd.bt = false; hoanCaiDat(); bt::ngat(); veLai(); }); return; }
    cd.bt = true; hoanCaiDat(); bt::noi(d.m); veLai();
  }
  void quen_(const Dong& d) { if (!d.luu) { chonMay(d); return; } hoiLai("Quên " + d.m.ten + "?", "Lần sau muốn dùng phải ghép nối lại.", "Quên", [d] { bt::quen(d.m.ma); veLai(); }); }
  void ve() override {
    to({0, 0, RONG, CAO}, TRANG); tt();
    dauNho("Bluetooth", "hoi", [] { docChu("Dùng Bluetooth", "Nối tai nghe hoặc loa rời để nghe nhạc, sách nói và giọng đọc.\n\nLần đầu: đặt tai nghe ở chế độ ghép nối (thường là giữ nút nguồn tới khi đèn nháy), bấm Tìm tai nghe, rồi chạm vào tên khi nó hiện ra.\n\nCác lần sau: bật tai nghe trước rồi mở máy, máy tự nối lại chiếc dùng gần nhất. Không thấy tai nghe thì tiếng ra loa máy.\n\nRa màn chờ mà không phát gì thì máy tự ngắt để đỡ tốn pin.\n\nGiữ tay vào một tên để quên nó.\n\nTìm và nối thì bài đang phát dừng lại, chỗ nghe vẫn được nhớ."); });
    const auto t = bt::trangThai(); const bt::May m = bt::dang();
    chon({40, 204, 604, 105}, {"Tắt", "Bật"}, cd.bt ? 1 : 0, [](int i) { bat_(i == 1); });
    const O o{40, 326, 604, 128}; const bool dn = t == bt::DA_NOI; tron(o, 28, dn ? DEN : TRANG, 3); const int mau = dn ? TRANG : DEN;
    hinh(dn ? "nghe" : t == bt::DO ? "tim" : "bt", 66, 358, 64, mau);
    chu(156, 338, catVua(dn || t == bt::NOI ? m.ten : t == bt::DO ? "Đang tìm quanh đây" : cd.bt ? "Chưa nối tai nghe" : "Bluetooth đang tắt", K34B, 470), K34B, mau, TRAI, 0, 52);
    chu(156, 390, dn ? "Đã nối, tiếng ra tai nghe" : t == bt::NOI ? "Đang nối, có thể tới 30 giây" : t == bt::DO ? "Khoảng 10 đến 20 giây" : "Tiếng ra loa của máy", K30, mau, TRAI, 0, 42);
    if (v.empty()) trong_(560, "nghe", t == bt::DO ? "Đang tìm…" : "Chưa có tai nghe nào", "Đặt tai nghe ở chế độ ghép nối rồi bấm Tìm tai nghe.");
    for (int k = 0; k < N && trang * N + k < int(v.size()); ++k) {
      const Dong d = v[trang * N + k]; const bool x = (dn || t == bt::NOI) && m.ma == d.m.ma;
      hang(470 + k * 118, 118, "nghe", d.m.ten, x ? (dn ? "Đang nối" : "Đang nối…") : d.luu ? "Đã lưu, chạm để nối" : "Mới thấy, chạm để ghép", "", [this, d] { chonMay(d); }, [this, d] { quen_(d); }, x && dn ? "dung2" : "toi");
    }
    nutTrang(954, trang, tong(), [this](int p) { trang = p; veLai(); });
    nutTo({40, CAO - 144, 604, 112}, t == bt::DO ? "Đang tìm…" : "Tìm tai nghe", true, [] { if (!cd.bt) { cd.bt = true; hoanCaiDat(); } if (!bt::tim()) bao("Chờ một chút, máy đang tìm hoặc đang nối"); veLai(); }, "tim");
  }
};
}  // namespace
void moBluetooth() { mo(new ManBt); }
}  // namespace kg
