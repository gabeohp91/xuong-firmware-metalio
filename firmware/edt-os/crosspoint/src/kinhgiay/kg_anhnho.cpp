#include "kg_anhnho.h"

#include <Arduino.h>
#include <Logging.h>

#include <algorithm>
#include <atomic>
#include <list>
#include <memory>
#include <mutex>

#include "kg_nguon.h"

namespace kg {
namespace {
constexpr size_t CO_GOI = NHO_CO * NHO_CO / 2;         // 16 mức xám, hai điểm một byte
enum Kieu : uint8_t { XONG, HONG };
struct Nho { std::string d; Kieu k; Khoi b; };
struct Viec_ { std::string d; bool cat; };             // cat: được ghi ra thẻ (ảnh trong phần đã khoá thì không)
std::mutex kh;
std::list<std::shared_ptr<Nho>> dem;                   // mới dùng đứng đầu
std::vector<Viec_> can;
std::string dangLam_;
bool song = false;
std::atomic<bool> bo{false};
bool boChua() { return bo; }

std::shared_ptr<Nho> tim(const std::string& d) {       // gọi khi đã giữ khoá
  for (auto i = dem.begin(); i != dem.end(); ++i) if ((*i)->d == d) { dem.splice(dem.begin(), dem, i); return dem.front(); }
  return nullptr;
}
bool lamMot(const Viec_& v, Nho& r) {                  // false: bị bỏ dở
  r.d = v.d; r.k = HONG;
  NguonTep g; if (!g.mo(v.d)) return true;
  const uint32_t ma = maTep(g); char t[48];
  snprintf(t, sizeof(t), "/.may/anhnho/%02x", unsigned(ma >> 24)); const std::string thu = t;
  snprintf(t, sizeof(t), "/%06x.bin", unsigned(ma & 0xFFFFFF)); const std::string tep = thu + t;
  if (!r.b.cap(CO_GOI)) return true;
  if (Storage.exists(tep.c_str())) {
    NguonTep c;
    if (c.mo(tep)) { if (c.co() == 1) return true; if (c.co() == CO_GOI && c.doc(0, r.b.p, CO_GOI) == CO_GOI) { r.k = XONG; return true; } }
  }
  const unsigned long t0 = millis(); Anh a; std::string loi;
  const bool ok = giaiAnh(g, NHO_CO, NHO_CO, a, true, boChua, &loi) && a;
  if (bo) return false;
  if (ok) {
    // cắt giữa cho vừa ô vuông, rải về 16 mức rồi gói đôi
    Anh o; if (!o.cap(NHO_CO, NHO_CO)) return true;
    const float s = std::min(float(a.w), float(a.h)) / NHO_CO, x0 = (a.w - s * NHO_CO) / 2, y0 = (a.h - s * NHO_CO) / 2;
    for (int y = 0; y < NHO_CO; ++y) { const uint8_t* h = a.d.p + size_t(std::clamp(int(y0 + (y + .5f) * s), 0, a.h - 1)) * a.w; for (int x = 0; x < NHO_CO; ++x) o.d.p[y * NHO_CO + x] = h[std::clamp(int(x0 + (x + .5f) * s), 0, a.w - 1)]; }
    raiHat(o);
    for (size_t i = 0; i < CO_GOI; ++i) r.b.p[i] = uint8_t(o.d.p[2 * i] / 17 << 4 | o.d.p[2 * i + 1] / 17);
    r.k = XONG;
  } else LOG_ERR("ANH", "anh nho hong: %s", loi.c_str());
  LOG_INF("KG", "anh nho %lu ms", millis() - t0);
  if (v.cat && (ok || loi != "Thiếu bộ nhớ")) { Storage.mkdir("/.may/anhnho");   // thiếu bộ nhớ là chuyện nhất thời, đừng nhớ là ảnh hỏng
    Storage.mkdir(thu.c_str()); HalFile f; if (Storage.openFileForWrite("NHO", tep, f)) { if (ok) f.write(r.b.p, CO_GOI); else f.write(uint8_t(0)); } }
  return true;
}
void chay(void*) {
  for (;;) {
    Viec_ v;
    { std::lock_guard<std::mutex> k(kh); bo = false; while (!can.empty() && tim(can.front().d)) can.erase(can.begin()); if (can.empty()) { dangLam_.clear(); song = false; break; } v = can.front(); can.erase(can.begin()); dangLam_ = v.d; }
    auto n = std::make_shared<Nho>(); const bool xong = lamMot(v, *n);
    { std::lock_guard<std::mutex> k(kh); if (xong) { if (n->k == HONG) n->b.tra(); dem.push_front(n); if (dem.size() > 45) dem.pop_back(); } dangLam_.clear(); }
    delay(1);
  }
  hetTacVu();
}
// Danh sách mới thay danh sách cũ; ảnh đang giải mà không còn cần thì bỏ dở.
void xin(std::vector<Viec_> ds) {
  std::lock_guard<std::mutex> k(kh);
  if (!dangLam_.empty() && std::none_of(ds.begin(), ds.end(), [](const Viec_& v) { return v.d == dangLam_; })) bo = true;
  ds.erase(std::remove_if(ds.begin(), ds.end(), [](const Viec_& v) { return tim(v.d) != nullptr; }), ds.end());  // ảnh đang giải vẫn để trong hàng: lỡ bị bỏ dở thì làm lại, xong rồi thì tự bỏ qua
  can = std::move(ds);
  if (song || can.empty()) return;
  TaskHandle_t h = nullptr;
#if defined(ESP_PLATFORM)
  song = xTaskCreatePinnedToCoreWithCaps(chay, "kg_nho", 24 * 1024, nullptr, 1, &h, 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS;
#else
  song = xTaskCreatePinnedToCore(chay, "kg_nho", 24 * 1024, nullptr, 1, &h, 1) == pdPASS;
#endif
}
size_t soXong(const std::vector<std::string>& v) { std::lock_guard<std::mutex> k(kh); size_t n = 0; for (const auto& d : v) n += tim(d) != nullptr; return n; }
}  // namespace

bool nhoBan() { std::lock_guard<std::mutex> k(kh); return song; }
void nhoThoi(bool cho) {
  { std::lock_guard<std::mutex> k(kh); can.clear(); if (!dangLam_.empty()) bo = true; }
  for (const unsigned long t = millis(); cho && nhoBan() && millis() - t < 5000;) delay(5);
}
void dsAnh(const std::string& tm, std::vector<std::string>& ra, int sau) {
  std::vector<MucTM> v; lietKe(tm, v);
  std::sort(v.begin(), v.end(), [](const MucTM& a, const MucTM& b) { return a.thuMuc != b.thuMuc ? !a.thuMuc : xepTuNhien(a.ten, b.ten); });
  for (const auto& m : v) {
    const std::string p = (tm == "/" ? "" : tm) + "/" + m.ten; if (m.ten.empty() || m.ten[0] == '.' || biKhoa(p)) continue;
    if (m.thuMuc) { if (sau > 0) dsAnh(p, ra, sau - 1); } else if (loaiTep(m.ten) == L_ANH && std::find(ra.begin(), ra.end(), p) == ra.end()) ra.push_back(p);
  }
}

void LuoiAnh::ve(int y0, const std::vector<OAnh>& ds, int trang, const std::function<void(int)>& cham, const std::function<void(int)>& giu) {
  // ảnh của trang này trước, rồi tới các trang bên cạnh theo mức pin
  std::vector<Viec_> x; dangCho.clear();
  const auto them = [&](int t) { for (int k = t * N; t >= 0 && k < (t + 1) * N && k < int(ds.size()); ++k) if (!ds[k].hinh) x.push_back({ds[k].duong, !trongKhoa(ds[k].duong)}); };
  them(trang); for (const auto& v : x) dangCho.push_back(v.d);
  const int san = MUC_PIN[mucDung()].anhNho; if (san > 0) them(trang + 1); if (san > 1) them(trang - 1);
  xin(std::move(x));
  size_t n = soXong(dangCho); for (const unsigned long t = millis(); n < dangCho.size() && millis() - t < 300;) { delay(4); n = soXong(dangCho); }
  con = dangCho.size() - n; lucVe = millis();
  for (int k = 0; k < N && trang * N + k < int(ds.size()); ++k) {
    const int i = trang * N + k, x_ = 40 + (k % 3) * 208, y = y0 + (k / 3) * 268; const OAnh& m = ds[i]; const O o{x_, y, NHO_CO, NHO_CO};
    std::shared_ptr<Nho> a; if (!m.hinh) { std::lock_guard<std::mutex> g(kh); a = tim(m.duong); }
    if (a && a->k == XONG) { Anh b; if (b.cap(NHO_CO, NHO_CO)) { for (size_t j = 0; j < CO_GOI; ++j) { b.d.p[2 * j] = uint8_t((a->b.p[j] >> 4) * 17); b.d.p[2 * j + 1] = uint8_t((a->b.p[j] & 15) * 17); } ganAnh(b, o, true, 6); } tron(o, 6, KHONG, 3); }
    else { tron(o, 6, TRANG, m.hinh ? 0 : 3); hinh(m.hinh ? m.hinh : a ? "dong" : "anh", x_ + 52, y + 52, 84); }  // dấu nhân: ảnh hỏng
    if (m.chon || m.dau) { const O q{o.p() - 62, o.y + 8, 54, 54}; tron(q, 27, DEN, 3, TRANG); hinh("dung2", q.x + 9, q.y + 9, 36, TRANG); }
    chuNhieu(x_, y + 192, m.ten, m.chon || m.dau ? K30B : K30, NHO_CO, 33, 2);
    nut({x_, y, NHO_CO, 262}, [cham, i] { cham(i); }, giu ? Viec([giu, i] { giu(i); }) : Viec());
  }
}
bool LuoiAnh::nhip() {
  if (!con || manBan()) return false;
  const size_t n = dangCho.size() - soXong(dangCho);
  // gom vài ảnh rồi mới vẽ, để màn không nháy theo từng ảnh
  if (n && (n == con || millis() - lucVe < 1500)) return false;
  return true;
}
void LuoiAnh::thoi() { con = 0; nhoThoi(); }
}  // namespace kg
