#include "kg_mang.h"

#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <HalClock.h>
#include <HalGPIO.h>
#include <Logging.h>
#include <SecureHttpClient.h>
#include <WebServer.h>
#include <WiFi.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <atomic>
#include <memory>

#include "chung_thu.inc"
#include "kg_app.h"
#include "kg_chu.h"
#include "kg_ma.h"
#include "kg_nguon.h"
#include "kg_sach.h"

namespace kg::mang {
Troi troi;
std::vector<Nhan> dsNhan;
bool nhanDoi = false;

namespace {
unsigned long lucDung = 0, troiToi = 0;
bool hoiHttp = false;  // lần xin giờ này đã hỏi đường HTTP chưa
bool daGio = false; unsigned long lucGio = 0, lucXin = 0;  // lấy giờ mạng được chưa, lấy được lúc nào, hỏi lúc nào
std::unique_ptr<WebServer> web;
struct Luu { std::string ten, mk; };
std::vector<Luu> docLuu() {
  std::vector<Luu> r; JsonDocument j;
  const std::string s = biMat("wifi");
  if (!s.empty() && !deserializeJson(j, s)) for (JsonObject o : j.as<JsonArray>()) r.push_back({o["s"] | "", o["p"] | ""});
  return r;
}
void ghiLuu(const std::vector<Luu>& r) {
  JsonDocument j; JsonArray a = j.to<JsonArray>();
  for (const Luu& l : r) { JsonObject o = a.add<JsonObject>(); o["s"] = l.ten; o["p"] = l.mk; }
  std::string s; serializeJson(j, s); datBiMat("wifi", s);
}
bool noiThu(const std::string& t, const std::string& mk) {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(t.c_str(), mk.empty() ? nullptr : mk.c_str());
  const unsigned long het = millis() + 15000;
  while (WiFi.status() != WL_CONNECTED && long(het - millis()) > 0) {
    if (WiFi.status() == WL_CONNECT_FAILED) break;
    delay(100);
  }
  return WiFi.status() == WL_CONNECTED;
}
bool boDo() { gpio.update(); return gpio.wasHomeKeyTapped(); }

// Tự nối ngầm: mỗi lần nhịp chỉ xem một chút rồi trả ngay, màn hình và phím không phải chờ.
enum BuocNen : uint8_t { N_NGHI, N_DO, N_NOI, N_GIO };
BuocNen buocNen = N_NGHI;
unsigned long hetNen = 0, lanToi = 4000;           // hạn của bước đang chạy; lúc thử nối kế tiếp
int hong = 0;                                      // số lần nối hỏng liền nhau
bool chiLayGio = false, tinMoi = false, daXinGio = false;
void toiNen(BuocNen b, unsigned long ms) { buocNen = b; hetNen = millis() + ms; }
void huyNen() {                                    // có việc cần mạng ngay: nhường chỗ
  if (buocNen == N_DO) WiFi.scanDelete();
  if (buocNen == N_DO || buocNen == N_NOI) WiFi.disconnect();
  if (buocNen != N_NGHI) buocNen = N_NGHI;
}
}  // namespace
static bool nghi = false;  // lâu không dùng nên tắt sóng, tới lúc cần mới nối lại
bool dangNghi() { return nghi && cd.wifi && !dangNoi(); }
void hoanNoi(unsigned long ms) { hong = 0; nghi = false; lanToi = millis() + ms; }
bool coTroiMoi() { const bool c = tinMoi; tinMoi = false; return c; }

bool dangNoi() { return WiFi.getMode() != WIFI_OFF && WiFi.status() == WL_CONNECTED; }
std::string tenNoi() { return dangNoi() ? std::string(WiFi.SSID().c_str()) : ""; }
std::vector<std::string> daLuu() { std::vector<std::string> r; for (const Luu& l : docLuu()) r.push_back(l.ten); return r; }
void quen(const std::string& t) { auto r = docLuu(); r.erase(std::remove_if(r.begin(), r.end(), [&](const Luu& l) { return l.ten == t; }), r.end()); ghiLuu(r); if (tenNoi() == t) tatWifi(); }
void banDung() { lucDung = millis(); }
void tatWifi() { dongNhan(); buocNen = N_NGHI; daXinGio = false; if (WiFi.getMode() != WIFI_OFF) { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); } }
bool quet(std::vector<Song>& ra) {
  ra.clear();
  huyNen();
  WiFi.mode(WIFI_STA);
  const int n = WiFi.scanNetworks();
  if (n < 0) return false;
  for (int i = 0; i < n; ++i) {
    const std::string t = WiFi.SSID(i).c_str();
    if (t.empty()) continue;
    const int m = WiFi.RSSI(i);
    auto c = std::find_if(ra.begin(), ra.end(), [&](const Song& s) { return s.ten == t; });
    if (c == ra.end()) ra.push_back({t, m, WiFi.encryptionType(i) != WIFI_AUTH_OPEN}); else c->manh = std::max(c->manh, m);
  }
  WiFi.scanDelete();
  std::sort(ra.begin(), ra.end(), [](const Song& a, const Song& b) { return a.manh > b.manh; });
  banDung();
  return true;
}
bool noi(const std::string& t, const std::string& mk, std::string& loi) {
  huyNen();
  if (!noiThu(t, mk)) { loi = "Chưa nối được. Kiểm tra lại mật khẩu, hoặc đứng gần bộ phát hơn."; WiFi.disconnect(true); return false; }
  auto r = docLuu();
  r.erase(std::remove_if(r.begin(), r.end(), [&](const Luu& l) { return l.ten == t; }), r.end());
  r.insert(r.begin(), {t, mk});
  if (r.size() > 8) r.resize(8);
  ghiLuu(r);
  banDung();
  layGio();
  return true;
}
bool noiSan(std::string* loi) {
  banDung();
  while (buocNen == N_NOI && !dangNoi() && long(hetNen - millis()) > 0 && WiFi.status() != WL_CONNECT_FAILED) delay(50);  // đang nối dở thì chờ nốt
  if (dangNoi()) return true;
  huyNen();
  const auto r = docLuu();
  if (r.empty()) { if (loi) *loi = "Chưa có mạng Wi-Fi nào. Vào Cài đặt, Kết nối để thêm."; return false; }
  std::vector<Song> s;
  if (r.size() > 1) quet(s);
  // Mạng dò thấy trước; sau đó thử mạng dùng gần nhất trong số không thấy, vì mạng ẩn không hiện khi dò.
  bool thuAn = false;
  for (const bool thay : {true, false}) for (const Luu& l : r) {
    if (r.size() > 1 && std::any_of(s.begin(), s.end(), [&](const Song& x) { return x.ten == l.ten; }) != thay) continue;
    if (r.size() == 1 && !thay) break;
    if (!thay) { if (thuAn) break; thuAn = true; }
    if (noiThu(l.ten, l.mk)) { banDung(); if (!daGio) layGio(); return true; }
  }
  if (loi) *loi = "Không thấy mạng đã lưu ở quanh đây.";
  WiFi.disconnect(true); WiFi.mode(WIFI_OFF);
  return false;
}
// Mạng chặn NTP, hoặc máy chủ giờ không trả lời: đọc giờ ở tiêu đề Date của một trang nhỏ. Trang phải trả đúng thứ đã hẹn, để không nhận nhầm giờ của trang đăng nhập Wi-Fi.
static time_t giayDate(const std::string& s) {  // "Thu, 24 Dec 2026 13:52:07 GMT"
  int d, y, h, m, g; char t[4] = "";
  if (sscanf(s.c_str(), "%*3s, %d %3s %d %d:%d:%d", &d, t, &y, &h, &m, &g) != 6) return 0;
  static const char* const TH = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char* p = strstr(TH, t);
  if (!p || strlen(t) != 3 || (p - TH) % 3) return 0;
  return time_t(soNgay(d, int(p - TH) / 3 + 1, y) - 2440588) * 86400 + h * 3600 + m * 60 + g;
}
static time_t gioHttp() {
  static const struct { const char *url, *than; int ma; } NOI[] = {{"http://connectivitycheck.gstatic.com/generate_204", "", 204}, {"http://www.msftconnecttest.com/connecttest.txt", "Microsoft Connect Test", 200}};
  for (const auto& n : NOI) {
    freeink::SecureHttpClient c; std::string r;
    c.setTimeout(6000); c.setUserAgent("KinhGiay/1.0");
    if (!c.begin(n.url)) continue;
    const int ma = c.sendRequest("GET", nullptr, 0, [&](const uint8_t* q, size_t k) { if (r.size() + k > 200) return false; r.append(reinterpret_cast<const char*>(q), k); return true; }, [] { return false; });
    const time_t t = ma == n.ma && r == n.than ? giayDate(c.getHeader("date")) : 0;
    c.end();
    if (t) return t;
  }
  return 0;
}
// Hỏi ở luồng riêng: luồng chỉ đụng vào hộp này, vòng lặp chính mới đặt giờ.
struct HopGio { time_t t = 0; unsigned long luc = 0; std::atomic<bool> xong{false}; };
static HopGio* hopGio = nullptr;
static void luongGio(void* p) { HopGio* h = static_cast<HopGio*>(p); h->t = gioHttp(); h->luc = millis(); h->xong = true; vTaskDelete(nullptr); }
static void coGio(const char* tu) { daGio = true; lucGio = millis(); tinMoi = true; troiToi = 0; if (buocNen == N_GIO) buocNen = N_NGHI; LOG_INF("MANG", "tu lay gio: dat (%s)", tu); }
static void nhipGio() {
  if (!daGio && daXinGio && halClock.pollNtp()) coGio("NTP");  // trả lời muộn cũng nhận
  if (hopGio && hopGio->xong) {
    if (!daGio && hopGio->t && halClock.setUtc(hopGio->t + time_t((millis() - hopGio->luc) / 1000))) coGio("HTTP");
    delete hopGio; hopGio = nullptr;
  }
}
bool layGio() {
  if (!dangNoi()) return false;
  daGio = halClock.syncFromNTP();
  if (!daGio) { const time_t t = gioHttp(); daGio = t && halClock.setUtc(t); }
  lucGio = millis(); LOG_INF("MANG", "gio %s", daGio ? "dat" : "hong");
  return daGio;
}

std::string maUrl(const std::string& s) { std::string r; char b[4]; for (uint8_t c : s) { if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') r += char(c); else { snprintf(b, sizeof(b), "%%%02X", c); r += b; } } return r; }
std::string sha256Hex(const std::string& s) { Sha256 h; h.them(s.data(), s.size()); uint8_t r[32]; h.xong(r); return hex(r, 32); }
std::string md5Hex(const std::string& s) { Md5 h; h.them(s.data(), s.size()); return h.xong(); }

int goi(const std::string& cach, const std::string& url, const std::string& than, std::string& ra, const std::vector<std::pair<std::string, std::string>>& dau, size_t toiDa) {
  banDung();
  freeink::SecureHttpClient c;
  c.setCACert(CHUNG_THU_GOC);
  c.setTimeout(30000);
  c.setUserAgent("KinhGiay/1.0");
  if (!c.begin(url)) return -1;
  for (const auto& d : dau) c.addHeader(d.first, d.second);
  ra.clear();
  bool lon = false;
  const int ma = c.sendRequest(cach.c_str(), reinterpret_cast<const uint8_t*>(than.data()), than.size(),
                               [&](const uint8_t* p, size_t n) { if (ra.size() + n > toiDa) { lon = true; return false; } ra.append(reinterpret_cast<const char*>(p), n); return true; }, boDo);
  c.end();
  banDung();
  LOG_INF("MANG", "%s %s: %d, %u byte", cach.c_str(), url.substr(0, url.find('?')).c_str(), ma, unsigned(ra.size()));
  return lon ? -2 : ma;
}
bool taiVe(const std::string& url0, const std::string& duong, bool (*tiep)(int), std::string& loi, const std::string& ten, const std::string& mk) {
  std::string url = url0;
  for (int hop = 0; hop < 5; ++hop) {
    freeink::SecureHttpClient c;
    c.setCACert(CHUNG_THU_GOC);
    c.setTimeout(30000);
    c.setUserAgent("KinhGiay/1.0");
    if (!ten.empty() && url.substr(0, url.find('/', 8)) == url0.substr(0, url0.find('/', 8))) c.setBasicAuth(ten, mk);
    if (!c.begin(url)) { loi = "Địa chỉ không đúng"; return false; }
    HalFile f;
    const std::string tam = duong + ".tam";
    if (!Storage.openFileForWrite("MANG", tam, f)) { loi = "Không ghi được lên thẻ"; return false; }
    size_t da = 0; bool ghiHong = false;
    const int ma = c.sendRequest("GET", nullptr, 0, [&](const uint8_t* p, size_t n) {
      if (f.write(p, n) != n) { ghiHong = true; return false; }
      da += n;
      const size_t t = c.hasContentLength() ? c.getContentLength() : 0;
      return !tiep || tiep(t ? int(da * 100 / t) : -int(da >> 10)); }, boDo);
    f.close();
    banDung();
    if (ma == 200 && da && !ghiHong) { c.end(); if (Storage.replaceFile(tam.c_str(), duong.c_str())) return true; loi = "Không ghi được lên thẻ"; return false; }
    Storage.remove(tam.c_str());
    if (ma >= 301 && ma <= 308) {
      std::string l = c.getHeader("location");
      c.end();
      if (l.empty()) break;
      if (l[0] == '/') l = url.substr(0, url.find('/', 8)) + l;
      url = l;
      continue;
    }
    loi = ghiHong ? "Thẻ nhớ đầy hoặc không ghi được" : ma == 401 ? "Máy chủ đòi tên và mật khẩu" : ma == 404 ? "Máy chủ không có tệp này" : "Tải chưa xong, thử lại sau";
    return false;
  }
  loi = "Máy chủ chuyển hướng quá nhiều lần";
  return false;
}
static std::string loiMang(int ma) {
  if (ma == -1 || ma == 0 || (ma < 0 && ma != -2)) return "Không nối được máy chủ. Thử lại khi mạng ổn hơn.";
  if (ma == -2) return "Trả lời quá dài";
  if (ma == 401 || ma == 403) return "Khoá hoặc mật khẩu chưa đúng";
  if (ma == 429) return "Hết lượt dùng lúc này, chờ một lát rồi thử lại";
  return "Máy chủ báo lỗi " + std::to_string(ma);
}

// ---------------------------------------------------------------- thời tiết (Open-Meteo, không cần khoá)
static int nhom(int w) { if (w <= 1) return 0; if (w == 2) return 1; if (w == 3) return 2; if (w == 45 || w == 48) return 3; if (w >= 95) return 5; return 4; }
const char* chuTroi(int w) {
  if (w == 0) return "Trời quang"; if (w == 1) return "Ít mây"; if (w == 2) return "Có mây"; if (w == 3) return "Nhiều mây"; if (w == 45 || w == 48) return "Sương mù";
  if (w >= 51 && w <= 57) return "Mưa phùn"; if (w == 61 || w == 80) return "Mưa nhỏ"; if (w == 63 || w == 81) return "Mưa vừa"; if (w == 65 || w == 82) return "Mưa to";
  if (w >= 71 && w <= 77) return "Có tuyết"; if (w >= 95) return "Dông"; return "Có mưa";
}
const char* hinhTroi(int w) { static const char* H[] = {"den", "maynang", "may", "may", "mua", "mua"}; return H[nhom(w)]; }
bool docTroi() {
  std::string s; JsonDocument j;
  if (!docTep("/.may/thoitiet.json", s) || deserializeJson(j, s)) return false;
  troi.noi = j["noi"] | ""; troi.luc = j["luc"] | 0u; troi.nhiet = j["n"] | 0; troi.ma = j["m"] | 0; troi.am = j["a"] | 0; troi.gio = j["g"] | 0;
  troi.ngay.clear();
  for (JsonObject o : j["ngay"].as<JsonArray>()) troi.ngay.push_back({o["j"] | 0, o["m"] | 0, o["t"] | 0, o["c"] | 0, o["w"] | 0});
  return troi.co = !troi.ngay.empty();
}
static std::string urlTroi() {
  char u[360];
  snprintf(u, sizeof(u), "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max&timezone=Asia%%2FBangkok&forecast_days=7", cd.viDo, cd.kinhDo);
  return u;
}
static bool nhanTroi(const std::string& r, std::string& loi) {
  JsonDocument j;
  if (deserializeJson(j, r) || !j["daily"]["time"].is<JsonArray>()) { loi = "Dữ liệu thời tiết không đọc được"; return false; }
  Troi t;
  t.noi = cd.thanhPho; t.luc = bayGio();
  t.nhiet = int(lroundf(j["current"]["temperature_2m"] | 0.f)); t.ma = j["current"]["weather_code"] | 0; t.am = j["current"]["relative_humidity_2m"] | 0; t.gio = int(lroundf(j["current"]["wind_speed_10m"] | 0.f));
  JsonObject d = j["daily"];
  for (size_t i = 0; i < d["time"].size(); ++i) {
    int y = 0, m = 0, g = 0;
    if (sscanf(d["time"][i] | "", "%d-%d-%d", &y, &m, &g) != 3) continue;
    t.ngay.push_back({soNgay(g, m, y), d["weather_code"][i] | 0, int(lroundf(d["temperature_2m_min"][i] | 0.f)), int(lroundf(d["temperature_2m_max"][i] | 0.f)), d["precipitation_probability_max"][i] | 0});
  }
  t.co = !t.ngay.empty();
  if (!t.co) { loi = "Dữ liệu thời tiết trống"; return false; }
  troi = t;
  JsonDocument k; k["noi"] = t.noi; k["luc"] = t.luc; k["n"] = t.nhiet; k["m"] = t.ma; k["a"] = t.am; k["g"] = t.gio;
  JsonArray a = k["ngay"].to<JsonArray>();
  for (const NgayTroi& n : t.ngay) { JsonObject o = a.add<JsonObject>(); o["j"] = n.j; o["m"] = n.ma; o["t"] = n.thap; o["c"] = n.cao; o["w"] = n.mua; }
  std::string s; serializeJson(k, s); ghiTep("/.may/thoitiet.json", s);
  return true;
}
bool layTroi(std::string& loi) {
  if (!noiSan(&loi)) return false;
  std::string r;
  const int ma = goi("GET", urlTroi(), "", r);
  if (ma != 200) { loi = loiMang(ma); return false; }
  return nhanTroi(r, loi);
}
// Lấy thời tiết ở luồng riêng. Luồng chỉ đụng vào hộp này; vòng lặp chính mới đọc kết quả.
struct HopTroi { std::string url, ra; int ma = 0; std::atomic<bool> xong{false}; };
static HopTroi* hopTroi = nullptr;
static void luongTroi(void* p) {
  HopTroi* h = static_cast<HopTroi*>(p);
  {
    freeink::SecureHttpClient c;
    c.setCACert(CHUNG_THU_GOC); c.setTimeout(15000); c.setUserAgent("KinhGiay/1.0");
    if (c.begin(h->url)) h->ma = c.sendRequest("GET", nullptr, 0, [h](const uint8_t* q, size_t n) { if (h->ra.size() + n > 60000) return false; h->ra.append(reinterpret_cast<const char*>(q), n); return true; }, [] { return false; });
    c.end();
  }
  h->xong = true;
  vTaskDelete(nullptr);
}
static void nhipTroi() {
  if (hopTroi) {
    if (!hopTroi->xong) return;
    std::string l;
    const bool ok = hopTroi->ma == 200 && nhanTroi(hopTroi->ra, l);
    LOG_INF("MANG", "thoi tiet ngam: %d %s", hopTroi->ma, ok ? "dat" : "hong");
    delete hopTroi; hopTroi = nullptr;
    troiToi = millis() + (ok ? 3 * 3600000ul : 600000ul);
    tinMoi |= ok;
    return;
  }
  if (!dangNoi() || long(millis() - troiToi) < 0 || nhanRoi() < 1500) return;
  const uint32_t nay = bayGio();
  if (!nay || (troi.co && troi.noi == cd.thanhPho && nay >= troi.luc && nay - troi.luc < 3 * 3600u)) { troiToi = millis() + 60000; return; }
  hopTroi = new HopTroi; hopTroi->url = urlTroi();
  if (xTaskCreatePinnedToCore(luongTroi, "kg_troi", 16 * 1024, hopTroi, 1, nullptr, 0) != pdPASS) { delete hopTroi; hopTroi = nullptr; troiToi = millis() + 600000; }
}
bool timNoi(const std::string& ten, std::vector<Noi>& ra, std::string& loi) {
  if (!noiSan(&loi)) return false;
  std::string r; JsonDocument j;
  const int ma = goi("GET", "https://geocoding-api.open-meteo.com/v1/search?count=8&language=vi&name=" + maUrl(ten), "", r);
  if (ma != 200) { loi = loiMang(ma); return false; }
  deserializeJson(j, r);
  ra.clear();
  for (JsonObject o : j["results"].as<JsonArray>()) {
    std::string t = o["name"] | "";
    const std::string v = o["admin1"] | "", q = o["country"] | "";
    if (!v.empty() && v != t) t += ", " + v; else if (!q.empty()) t += ", " + q;
    ra.push_back({t, o["latitude"] | 0.f, o["longitude"] | 0.f});
  }
  if (ra.empty()) { loi = "Không tìm thấy nơi này"; return false; }
  return true;
}

// ---------------------------------------------------------------- Hỏi AI
static const char* CHI_DAN = "Bạn là trợ lý trong máy đọc sách. Trả lời bằng tiếng Việt, ngắn gọn, tối đa 120 từ, chữ thuần, không dùng Markdown.";
static std::string tenMo(const char* khoa, const char* macDinh) { std::string s; JsonDocument j; if (docTep("/.may/ai.json", s) && !deserializeJson(j, s) && j[khoa].is<const char*>()) return j[khoa].as<const char*>(); return macDinh; }
static bool hoiGemini(JsonDocument& q, std::string& dap, std::string& loi) {
  const std::string k = biMat("gemini");
  if (k.empty()) { loi = "Chưa có khoá Gemini. Vào Cài đặt, Kết nối, Trợ lý AI để thêm."; return false; }
  if (!noiSan(&loi)) return false;
  std::string t, r; serializeJson(q, t);
  const int ma = goi("POST", "https://generativelanguage.googleapis.com/v1beta/models/" + tenMo("gemini", "gemini-flash-latest") + ":generateContent", t, r, {{"Content-Type", "application/json"}, {"x-goog-api-key", k}});
  JsonDocument j;
  if (ma != 200) { loi = ma == 400 ? "Gemini không nhận yêu cầu, kiểm tra lại khoá" : loiMang(ma); return false; }
  deserializeJson(j, r);
  dap.clear();
  for (JsonObject p : j["candidates"][0]["content"]["parts"].as<JsonArray>()) if (!(p["thought"] | false)) dap += p["text"] | "";
  if (dap.empty()) { loi = "AI không trả lời câu này"; return false; }
  return true;
}
bool hoiAi(const std::vector<Luot>& ds, const std::string& bc, std::string& dap, std::string& loi) {
  JsonDocument q;
  const std::string he = std::string(CHI_DAN) + (bc.empty() ? "" : "\nNgười dùng đang đọc đoạn sau, trả lời dựa trên đó khi câu hỏi liên quan:\n" + bc);
  if (cd.ai == 0) {
    q["systemInstruction"]["parts"][0]["text"] = he;
    for (size_t i = 0; i < ds.size(); ++i) { q["contents"][i]["role"] = ds[i].toi ? "user" : "model"; q["contents"][i]["parts"][0]["text"] = ds[i].chu; }
    if (!hoiGemini(q, dap, loi)) return false;
  } else {
    const std::string k = biMat("groq");
    if (k.empty()) { loi = "Chưa có khoá Groq. Vào Cài đặt, Kết nối, Trợ lý AI để thêm."; return false; }
    if (!noiSan(&loi)) return false;
    q["model"] = tenMo("groq", "openai/gpt-oss-120b");
    q["messages"][0]["role"] = "system"; q["messages"][0]["content"] = he;
    for (size_t i = 0; i < ds.size(); ++i) { q["messages"][i + 1]["role"] = ds[i].toi ? "user" : "assistant"; q["messages"][i + 1]["content"] = ds[i].chu; }
    std::string t, r; serializeJson(q, t);
    const int ma = goi("POST", "https://api.groq.com/openai/v1/chat/completions", t, r, {{"Content-Type", "application/json"}, {"Authorization", "Bearer " + k}});
    if (ma != 200) { loi = loiMang(ma); return false; }
    JsonDocument j; deserializeJson(j, r);
    dap = j["choices"][0]["message"]["content"] | "";
    if (dap.empty()) { loi = "AI không trả lời câu này"; return false; }
  }
  std::string s; for (char c : dungSan(dap)) if (c != '*' && c != '#' && c != '`' && c != '\r') s += c;
  while (!s.empty() && (s.back() == '\n' || s.back() == ' ')) s.pop_back();
  dap = s;
  return true;
}
bool ngheAi(const std::string& tep, std::string& chu, std::string& loi) {
  std::string w;
  if (!docTep(tep, w, 1 << 20)) { loi = "Không đọc được đoạn vừa thu"; return false; }
  if (cd.ai == 0) {
    JsonDocument q;
    q["contents"][0]["parts"][0]["text"] = "Chép lại đúng lời nói trong đoạn tiếng này bằng tiếng Việt có dấu. Chỉ trả về lời đã chép.";
    q["contents"][0]["parts"][1]["inline_data"]["mime_type"] = "audio/wav";
    q["contents"][0]["parts"][1]["inline_data"]["data"] = base64(reinterpret_cast<const uint8_t*>(w.data()), w.size());
    w.clear(); w.shrink_to_fit();
    return hoiGemini(q, chu, loi);
  }
  const std::string k = biMat("groq");
  if (k.empty()) { loi = "Chưa có khoá Groq"; return false; }
  if (!noiSan(&loi)) return false;
  const std::string b = "----KinhGiay7f3a";
  const auto truong = [&](const char* t, const std::string& v) { return "--" + b + "\r\nContent-Disposition: form-data; name=\"" + t + "\"\r\n\r\n" + v + "\r\n"; };
  const std::string t = truong("model", tenMo("groq_nghe", "whisper-large-v3-turbo")) + truong("language", "vi") + "--" + b + "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"a.wav\"\r\nContent-Type: audio/wav\r\n\r\n" + w + "\r\n--" + b + "--\r\n";
  std::string r;
  const int ma = goi("POST", "https://api.groq.com/openai/v1/audio/transcriptions", t, r, {{"Content-Type", "multipart/form-data; boundary=" + b}, {"Authorization", "Bearer " + k}});
  if (ma != 200) { loi = loiMang(ma); return false; }
  JsonDocument j; deserializeJson(j, r); chu = j["text"] | "";
  if (chu.empty()) { loi = "Chưa nghe rõ, thử nói lại"; return false; }
  return true;
}
bool traTu(const std::string& tu, const std::string& cau, std::string& nghia, std::string& loi) {
  return hoiAi({{true, "Dịch sang tiếng Việt, hoặc giải nghĩa nếu đã là tiếng Việt: \"" + tu + "\"" + (cau.empty() ? "" : " trong câu: " + cau) + ". Chỉ trả về nghĩa ngắn, tối đa 25 từ."}}, "", nghia, loi);
}

// ---------------------------------------------------------------- nhận tệp
// Trang gửi tệp: mỗi thư mục trên thẻ là một ô, lấy từ bảng NOI_DE qua /muc nên luôn khớp với máy.
static const char TRANG_WEB[] = R"HTML(<!doctype html><html lang="vi"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Gửi tệp vào máy đọc sách</title>
<style>*{box-sizing:border-box}body{font:17px/1.45 system-ui,sans-serif;max-width:860px;margin:0 auto;padding:20px;color:#111;background:#fff}h1{font-size:26px;margin:0}h2{font-size:17px;margin:22px 0 8px}p{margin:4px 0;color:#444}
#m{display:grid;grid-template-columns:repeat(auto-fill,minmax(190px,1fr));gap:10px}#m button{font:inherit;text-align:left;border:2px solid #111;border-radius:14px;background:#fff;color:#111;padding:10px 12px;cursor:pointer;min-height:88px}#m b{display:block}#m small{display:block;color:#555;font-size:13.5px;overflow-wrap:anywhere}#m .c{background:#111;color:#fff}#m .c small{color:#ddd}#m button.k{outline:4px solid #888}
#o{display:block;border:3px dashed #111;border-radius:18px;padding:34px 16px;text-align:center;margin:14px 0;cursor:pointer}#o.k{background:#111;color:#fff}input[type=file]{display:none}input[type=text]{font:inherit;padding:10px 12px;border:2px solid #111;border-radius:10px;width:100%;margin:4px 0}li{margin:8px 0;overflow-wrap:anywhere}progress{width:100%;height:14px}ul{padding-left:0;list-style:none}.l{color:#a00}</style>
<h1>Gửi tệp vào máy đọc sách</h1><p>Giữ màn Nhận tệp mở trên máy tới khi gửi xong. <span id="t"></span></p>
<h2>1. Chọn nơi để trên thẻ nhớ</h2><div id="m"></div>
<div id="g" hidden><h2 id="gn">Thư mục con (không bắt buộc)</h2><input type="text" id="b" maxlength="80" list="dl" placeholder="Bỏ trống thì để ngay trong thư mục"><datalist id="dl"></datalist></div>
<h2>2. Gửi tệp</h2><label id="o"><span id="on">Thả tệp vào đây, hoặc bấm để chọn</span><input type="file" id="f" multiple></label><ul id="d"></ul>
<script>const $=i=>document.getElementById(i),o=$('o'),f=$('f');let M=[],x=null,h=[],c=0;
const TU={ma:'',ten:'Tự xếp theo loại tệp',phu:'Máy tự chọn thư mục đúng',hien:'',bo:1,con:[],duoi:''};
function chon(m){x=m;[...$('m').children].forEach((e,i)=>e.className=M[i]===m?'c':'');$('g').hidden=!m.bo;$('b').value='';$('gn').textContent=m.ma=='Truyen'?'Tên bộ truyện (không bắt buộc)':m.ma=='SachNoi'?'Tên cuốn (không bắt buộc)':m.ma==''?'Tên bộ truyện hoặc sách nói (không bắt buộc)':'Thư mục con (không bắt buộc)';
$('dl').replaceChildren(...m.con.map(t=>{const e=document.createElement('option');e.value=t;return e}));f.accept=m.duoi?m.duoi.split(' ').map(t=>'.'+t).join(','):'';$('on').textContent='Thả tệp vào đây, hoặc bấm để chọn. Nơi để: '+(m.hien||'tự xếp')}
fetch('/muc').then(r=>r.json()).then(j=>{$('t').textContent=j.trong?'Thẻ còn '+j.trong+'.':'';M=[TU,...j.muc];$('m').replaceChildren(...M.map(m=>{const e=document.createElement('button');e.type='button';for(const[t,v]of[['b',m.ten],['small',m.phu],['small',m.hien]])if(v){const y=document.createElement(t);y.textContent=v;e.append(y)}
e.onclick=()=>chon(m);e.ondragover=v=>{v.preventDefault();e.classList.add('k')};e.ondragleave=()=>e.classList.remove('k');e.ondrop=v=>{v.preventDefault();chon(m);them(v.dataTransfer.files)};return e}));chon(TU)});
o.ondragover=e=>{e.preventDefault();o.className='k'};o.ondragleave=()=>o.className='';o.ondrop=e=>{e.preventDefault();o.className='';them(e.dataTransfer.files)};f.onchange=()=>{them(f.files);f.value=''};
function them(v){const m=x||TU,b=m.bo?$('b').value:'';for(const t of v){const li=document.createElement('li');li.textContent=t.name+' ';const p=document.createElement('progress');p.max=100;p.value=0;li.append(p);$('d').prepend(li);h.push([t,li,p,m.ma,b])}chay()}
function chay(){if(c||!h.length)return;c=1;const[t,li,p,l,b]=h.shift(),r=new XMLHttpRequest(),q=new FormData();q.append('tep',t,t.name);r.upload.onprogress=e=>p.value=e.loaded/e.total*100;
r.onloadend=()=>{p.remove();const ok=r.status==200;li.className=ok?'':'l';li.append(ok?'— đã vào '+r.responseText:'— lỗi: '+(r.responseText||'mất kết nối'));c=0;chay()};
r.open('POST','/tai?co='+t.size+'&l='+encodeURIComponent(l)+'&b='+encodeURIComponent(b));r.send(q)}</script></html>)HTML";
static bool noiConCuaMay(const std::string& d) { for (int i = 0; i < SO_NOI_DE; ++i) if (d == NOI_DE[i].duong) return true; return false; }
static std::string bangNoi() {
  JsonDocument j; uint64_t t = 0, d = 0; if (theDung(t, d)) j["trong"] = coVN(t > d ? t - d : 0);
  JsonArray a = j["muc"].to<JsonArray>();
  for (int i = 0; i < SO_NOI_DE; ++i) {
    const NoiDe& n = NOI_DE[i]; JsonObject o = a.add<JsonObject>();
    o["ma"] = n.ma; o["ten"] = n.ten; o["phu"] = n.phu; o["duoi"] = n.duoi; o["bo"] = n.bo; o["hien"] = n.duong[1] == '.' ? "" : n.duong + 1;
    JsonArray c = o["con"].to<JsonArray>(); if (!n.bo) continue;
    std::vector<MucTM> v; lietKe(n.duong, v, 300); std::sort(v.begin(), v.end(), [](const MucTM& x, const MucTM& y) { return xepTuNhien(x.ten, y.ten); });
    int k = 0; for (const auto& m : v) if (m.thuMuc && m.ten[0] != '.' && !noiConCuaMay(std::string(n.duong) + "/" + m.ten) && !biKhoa(std::string(n.duong) + "/" + m.ten) && k++ < 60) c.add(m.ten);   // tên bộ đã khoá không lộ ra trang
  }
  std::string s; serializeJson(j, s); return s;
}
static HalFile tepNhan;
static std::string duongNhan, loiNhan_;
static std::string sachTen(std::string s) {
  s = dungSan(s);
  const size_t i = s.find_last_of("/\\"); if (i != std::string::npos) s = s.substr(i + 1);
  std::string r; for (uint8_t c : s) r += (c < 32 || std::string("<>:\"/\\|?*").find(char(c)) != std::string::npos) ? '_' : char(c);
  while (!r.empty() && (r[0] == '.' || r[0] == ' ')) r.erase(0, 1);
  while (!r.empty() && (r.back() == '.' || r.back() == ' ')) r.pop_back();
  if (r.size() > 180) { const size_t p = r.rfind('.'); const std::string d = p != std::string::npos && r.size() - p < 8 ? r.substr(p) : ""; size_t n = 170; while (n && (r[n] & 0xC0) == 0x80) --n; r = r.substr(0, n) + d; }
  return r;
}
static void nhanTep() {
  HTTPUpload& u = web->upload();
  banDung();
  if (u.status == UPLOAD_FILE_START) {
    loiNhan_.clear();
    const std::string t = sachTen(u.filename.c_str()), lo = web->arg("l").c_str(), b = sachTen(web->arg("b").c_str());
    const NoiDe* n0 = lo.empty() ? noiChoTep(t, !b.empty()) : noiDe(lo); std::string d;
    if (n0) { d = n0->duong; if (n0->bo && !b.empty()) d += "/" + b; }
    Nhan n; n.ten = t; n.den = d; n.tong = uint32_t(strtoul(web->arg("co").c_str(), nullptr, 10));
    if (t.empty() || !n0) { loiNhan_ = "Máy chưa đọc được loại tệp này"; n.hong = true; }
    else if (!nhanDuoi(*n0, t)) { std::string s = n0->duoi; for (size_t i = 0; (i = s.find(' ', i)) != std::string::npos; i += 2) s.replace(i, 1, ", "); loiNhan_ = std::string("Mục ") + n0->ten + " chỉ nhận " + s; n.hong = true; }
    else {
      if (!Storage.exists(d.c_str())) Storage.mkdir(d.c_str());
      duongNhan = d + "/" + t;
      const size_t p = t.rfind('.');
      for (int i = 2; Storage.exists(duongNhan.c_str()) && i < 100; ++i) duongNhan = d + "/" + t.substr(0, p) + " (" + std::to_string(i) + ")" + (p == std::string::npos ? "" : t.substr(p));
      if (!Storage.openFileForWrite("MANG", duongNhan + ".tam", tepNhan)) { loiNhan_ = "Không ghi được lên thẻ"; n.hong = true; }
    }
    dsNhan.insert(dsNhan.begin(), n); if (dsNhan.size() > 20) dsNhan.resize(20);
    nhanDoi = true;
  } else if (dsNhan.empty()) return;
  else if (u.status == UPLOAD_FILE_WRITE) {
    if (!tepNhan) return;
    if (tepNhan.write(u.buf, u.currentSize) != u.currentSize) { loiNhan_ = "Thẻ nhớ đầy hoặc không ghi được"; tepNhan.close(); Storage.remove((duongNhan + ".tam").c_str()); dsNhan[0].hong = true; nhanDoi = true; }
    const uint32_t cu = dsNhan[0].da; dsNhan[0].da += u.currentSize;
    if (dsNhan[0].tong && cu * 10ull / dsNhan[0].tong != dsNhan[0].da * 10ull / dsNhan[0].tong) nhanDoi = true;
  } else if (u.status == UPLOAD_FILE_END || u.status == UPLOAD_FILE_ABORTED) {
    if (tepNhan) {
      tepNhan.close();
      const bool ok = u.status == UPLOAD_FILE_END && Storage.rename((duongNhan + ".tam").c_str(), duongNhan.c_str());
      if (!ok) { Storage.remove((duongNhan + ".tam").c_str()); if (loiNhan_.empty()) loiNhan_ = "Mất kết nối giữa chừng"; }
      dsNhan[0].xong = ok; dsNhan[0].hong = !ok;
      if (ok) LOG_INF("MANG", "nhan xong %s", duongNhan.c_str());
    }
    nhanDoi = true;
  }
}
bool moNhan(std::string& loi) {
  if (web) return true;
  if (!noiSan(&loi)) return false;
  web.reset(new WebServer(80));
  web->on("/", HTTP_GET, [] { web->send_P(200, "text/html; charset=utf-8", TRANG_WEB, sizeof(TRANG_WEB) - 1); });
  web->on("/muc", HTTP_GET, [] { banDung(); web->send(200, "application/json; charset=utf-8", bangNoi().c_str()); });
  web->on("/tai", HTTP_POST, [] { if (loiNhan_.empty()) web->send(200, "text/plain; charset=utf-8", dsNhan.empty() ? "máy" : kg::tenNoi(dsNhan[0].den).c_str()); else web->send(400, "text/plain; charset=utf-8", loiNhan_.c_str()); }, nhanTep);
  web->onNotFound([] { web->send(404, "text/plain; charset=utf-8", "Không có trang này"); });
  web->begin();
  if (!MDNS.begin("metalio")) LOG_ERR("MANG", "mDNS hong");
  else MDNS.addService("http", "tcp", 80);
  return true;
}
void dongNhan() { if (!web) return; web->stop(); web.reset(); MDNS.end(); if (tepNhan) { tepNhan.close(); Storage.remove((duongNhan + ".tam").c_str()); } }
bool dangNhan() { return web != nullptr; }
std::string diaChi() { return dangNoi() ? std::string(WiFi.localIP().toString().c_str()) : ""; }

static struct { std::string duong; Loai loai = L_KHAC; ChoDoc c; } cho_;
// Wi-Fi đang bật thì tự nối mạng đã lưu: lúc mở máy, lúc thức dậy, lúc rớt mạng. Đồng hồ mất giờ thì cũng tự nối một lần để lấy giờ rồi tắt.
bool conHen() { return cd.wifi && cd.sync && !cho_.duong.empty() && !hong; }
static void nhipNoi() {
  nhipGio();
  const unsigned long nay = millis();
  const bool het = long(nay - hetNen) >= 0;
  const auto thoi = [&](const char* vi) {
    static const uint16_t CHO[] = {10, 30, 120, 600};  // giây
    const unsigned g = CHO[std::min(hong, 3)]; ++hong;
    LOG_INF("MANG", "tu noi: %s, thu lai sau %u giay", vi, g);
    huyNen(); if (!web) { WiFi.mode(WIFI_OFF); } lanToi = millis() + g * 1000ul;
  };
  switch (buocNen) {
    case N_NGHI: {
      if (daGio && nay - lucGio > 6 * 3600000ul) { daGio = false; daXinGio = false; }  // sáu giờ lấy lại một lần
      if (dangNoi()) { nghi = false; if (!daGio && daXinGio && nay - lucXin > 120000ul && !hopGio) daXinGio = false;  // hỏi hụt thì hai phút sau hỏi lại
        if (!daGio && !daXinGio) { daXinGio = true; hoiHttp = false; lucXin = nay; halClock.startNtp(); toiNen(N_GIO, 25000); } return; }
      daXinGio = false;
      if (nghi && !(ngu() && conHen())) return;  // đang nghỉ thì chỉ dậy để gửi chỗ đọc, lúc máy vào màn chờ
      if ((ngu() && !conHen()) || long(nay - lanToi) < 0 || nhanRoi() < 1200 || manBan()) return;
      chiLayGio = !cd.wifi;
      if (chiLayGio && (homNay().co || hong > 1)) { lanToi = nay + 60000; return; }
      if (docLuu().empty()) { lanToi = nay + 60000; return; }
      WiFi.persistent(false); WiFi.mode(WIFI_STA); WiFi.setSleep(false); WiFi.setAutoReconnect(false);
      WiFi.scanNetworks(true);
      LOG_INF("MANG", "tu noi: do mang");
      toiNen(N_DO, 15000);
      return;
    }
    case N_DO: {
      const int n = WiFi.scanComplete();
      if (n < 0 && !het) return;
      const auto r = docLuu();
      const Luu* l = nullptr; int manh = -999;
      for (int i = 0; i < n; ++i) for (const Luu& x : r) if (x.ten == WiFi.SSID(i).c_str() && WiFi.RSSI(i) > manh) { l = &x; manh = WiFi.RSSI(i); }
      WiFi.scanDelete();
      if (!l && r.empty()) { thoi("khong con mang da luu"); return; }
      if (!l) l = &r[0];  // có thể là mạng ẩn, không hiện khi dò
      WiFi.begin(l->ten.c_str(), l->mk.empty() ? nullptr : l->mk.c_str());
      toiNen(N_NOI, 15000);
      return;
    }
    case N_NOI:
      if (WiFi.status() == WL_CONNECTED) { hong = 0; buocNen = N_NGHI; banDung(); tinMoi = true; LOG_INF("MANG", "tu noi: xong, song %d", int(WiFi.RSSI())); return; }
      if (het || WiFi.status() == WL_CONNECT_FAILED) thoi("khong noi duoc");
      return;
    case N_GIO:
      if (!hopGio && !hoiHttp && nay - lucXin > 4000) {  // NTP im bốn giây thì hỏi thêm đường HTTP
        hoiHttp = true; hopGio = new HopGio;
        if (xTaskCreatePinnedToCore(luongGio, "kg_gio", 12 * 1024, hopGio, 1, nullptr, 0) != pdPASS) { delete hopGio; hopGio = nullptr; }
      }
      if (het || !dangNoi()) { buocNen = N_NGHI; LOG_INF("MANG", "tu lay gio: chua duoc"); }
      return;
  }
}
void nhip() {
  if (!web) { nhipNoi(); nhipTroi(); }
  if (!cho_.duong.empty() && nhanRoi() > 2500) guiHen();
  if (web) { web->handleClient(); banDung(); return; }
  const unsigned long han = ngu() ? 3000 : cd.wifi ? MUC_PIN[cd.mucPin].wifi * 1000ul : 120000;
  if (han && WiFi.getMode() != WIFI_OFF && buocNen == N_NGHI && !hopTroi && (cho_.duong.empty() || !dangNoi()) && millis() - lucDung > han) { LOG_INF("MANG", "tu tat Wi-Fi"); tatWifi(); nghi = cd.wifi; }
}

// ---------------------------------------------------------------- đồng bộ chỗ đọc theo KOReader
static std::string maKo(const std::string& duong) {
  NguonTep g;
  if (!g.mo(duong)) return "";
  Md5 m; uint8_t b[1024];
  for (int i = -1; i <= 10; ++i) { const uint64_t o = i < 0 ? 0 : uint64_t(1024) << (2 * i); if (o >= g.co()) break; const uint32_t n = g.doc(uint32_t(o), b, 1024); m.them(b, n); }
  return m.xong();
}
static std::vector<std::pair<std::string, std::string>> dauKo() { return {{"Accept", "application/vnd.koreader.v1+json"}, {"Content-Type", "application/json"}, {"x-auth-user", cd.syncTen}, {"x-auth-key", biMat("sync")}}; }
bool syncDangNhap(const std::string& t, const std::string& mk, std::string& loi) {
  if (!noiSan(&loi)) return false;
  const std::string k = md5Hex(mk);
  std::string r;
  auto d = dauKo(); d[2].second = t; d[3].second = k;
  int ma = goi("GET", cd.syncMay + "/users/auth", "", r, d);
  if (ma == 401) {  // chưa có tài khoản thì tạo
    JsonDocument j; j["username"] = t; j["password"] = k; std::string b; serializeJson(j, b);
    ma = goi("POST", cd.syncMay + "/users/create", b, r, {{"Accept", "application/vnd.koreader.v1+json"}, {"Content-Type", "application/json"}});
    if (ma == 402) { loi = "Tên đã có người dùng, hoặc mật khẩu chưa đúng"; return false; }
  }
  if (ma != 200 && ma != 201) { loi = loiMang(ma); return false; }
  cd.syncTen = t; cd.sync = true; datBiMat("sync", k); luuCaiDat();
  return true;
}
bool dongBoDuoc(Loai l) { return l == L_EPUB || l == L_PDF || l == L_CBZ; }
bool guiCho(const std::string& duong, Loai l, const ChoDoc& c, std::string& loi) {
  if (!cd.sync || !dongBoDuoc(l) || !noiSan(&loi)) return false;
  // KOReader đọc chỗ của EPUB theo đường dẫn trong sách, của PDF và truyện theo số trang
  const std::string cho = l == L_EPUB ? "/body/DocFragment[" + std::to_string((c.cho >> 20) + 1) + "]/body" : std::to_string(l == L_CBZ ? c.trang + 1 : c.le == ~0u ? c.cho + 1 : (c.cho >> 20) * PDF_GOP + 1);
  JsonDocument j; j["document"] = maKo(duong); j["progress"] = cho; j["percentage"] = c.tong ? float(c.trang) / c.tong : 0; j["device"] = "Metalio"; j["device_id"] = md5Hex(cd.syncTen + "kinhgiay");
  std::string b, r; serializeJson(j, b);
  const int ma = goi("PUT", cd.syncMay + "/syncs/progress", b, r, dauKo());
  if (ma != 200 && ma != 202) { loi = loiMang(ma); return false; }
  return true;
}
int nhanCho(const std::string& duong, std::string& may) {
  if (!cd.sync || !dangNoi()) return -1;
  std::string r; JsonDocument j;
  if (goi("GET", cd.syncMay + "/syncs/progress/" + maKo(duong), "", r, dauKo()) != 200 || deserializeJson(j, r) || !j["percentage"].is<float>()) return -1;
  if ((j["device_id"] | std::string()) == md5Hex(cd.syncTen + "kinhgiay")) return -1;
  may = j["device"] | "máy khác";
  return std::max(0, std::min(1000, int(lroundf((j["percentage"] | 0.f) * 1000))));
}
void henGui(const std::string& d, Loai l, const ChoDoc& c) { if (cd.sync && dongBoDuoc(l)) { cho_.duong = d; cho_.loai = l; cho_.c = c; } }
void guiHen() { if (cho_.duong.empty() || !dangNoi()) return; const std::string d = cho_.duong; cho_.duong.clear(); std::string l; if (!guiCho(d, cho_.loai, cho_.c, l)) LOG_ERR("MANG", "dong bo: %s", l.c_str()); }

// ---------------------------------------------------------------- kho sách OPDS
static std::string boThe(const std::string& s) {
  std::string r; bool trong = false;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '<') { trong = true; continue; }
    if (s[i] == '>') { trong = false; continue; }
    if (trong) continue;
    if (s[i] == '&') { const size_t e = s.find(';', i); if (e != std::string::npos && e - i < 10) { const std::string t = s.substr(i + 1, e - i - 1); if (t == "amp") r += '&'; else if (t == "lt") r += '<'; else if (t == "gt") r += '>'; else if (t == "quot") r += '"'; else if (t == "apos") r += '\''; else if (t[0] == '#') themUtf8(r, uint32_t(t[1] == 'x' ? strtoul(t.c_str() + 2, nullptr, 16) : strtoul(t.c_str() + 1, nullptr, 10))); i = e; continue; } }
    r += s[i] == '\n' || s[i] == '\r' || s[i] == '\t' ? ' ' : s[i];
  }
  while (!r.empty() && r.back() == ' ') r.pop_back();
  while (!r.empty() && r[0] == ' ') r.erase(0, 1);
  return dungSan(r);
}
static std::string giua(const std::string& s, const char* the, size_t tu = 0) {
  const std::string m = std::string("<") + the; size_t i = s.find(m, tu);
  while (i != std::string::npos && s[i + m.size()] != '>' && s[i + m.size()] != ' ') i = s.find(m, i + 1);
  if (i == std::string::npos) return "";
  const size_t a = s.find('>', i), b = s.find(std::string("</") + the, a);
  return a == std::string::npos || b == std::string::npos ? "" : boThe(s.substr(a + 1, b - a - 1));
}
static std::string thuocTinh(const std::string& the, const char* t) { const std::string m = std::string(" ") + t + "="; const size_t i = the.find(m); if (i == std::string::npos) return ""; const char q = the[i + m.size()]; const size_t e = the.find(q, i + m.size() + 1); return e == std::string::npos ? "" : boThe(the.substr(i + m.size() + 1, e - i - m.size() - 1)); }
static std::string noiUrl(const std::string& goc, const std::string& l) {
  if (l.find("://") != std::string::npos) return l;
  const size_t h = goc.find("://"); const size_t p = goc.find('/', h + 3);
  if (l.compare(0, 2, "//") == 0) return goc.substr(0, h + 1) + l;
  if (!l.empty() && l[0] == '/') return goc.substr(0, p) + l;
  std::string g = goc.substr(0, goc.find('?')); const size_t c = g.rfind('/');
  return (c > h + 2 ? g.substr(0, c + 1) : g + "/") + l;
}
bool docKho(const std::string& url, std::vector<MucKho>& ra, std::string& td, std::string& loi) {
  if (!noiSan(&loi)) return false;
  std::string x;
  std::vector<std::pair<std::string, std::string>> d{{"Accept", "application/atom+xml"}};
  const std::string t = biMat("opds_ten"), mk = biMat("opds_mk");
  if (!t.empty() && url.substr(0, url.find('/', 8)) == cd.opds.substr(0, cd.opds.find('/', 8))) { const std::string a = t + ":" + mk; d.push_back({"Authorization", "Basic " + base64(reinterpret_cast<const uint8_t*>(a.data()), a.size())}); }
  const int ma = goi("GET", url, "", x, d, 2 << 20);
  if (ma != 200) { loi = loiMang(ma); return false; }
  if (x.find("<feed") == std::string::npos) { loi = "Địa chỉ này không phải kho OPDS"; return false; }
  ra.clear();
  td = giua(x, "title");
  const auto quetLink = [&](const std::string& k, auto&& f) { for (size_t i = k.find("<link"); i != std::string::npos; i = k.find("<link", i + 5)) { const size_t e = k.find('>', i); if (e == std::string::npos) break; f(k.substr(i, e - i)); } };
  for (size_t i = x.find("<entry"); i != std::string::npos; i = x.find("<entry", i + 6)) {
    const size_t e = x.find("</entry>", i);
    if (e == std::string::npos) break;
    const std::string k = x.substr(i, e - i);
    MucKho m; m.ten = giua(k, "title"); m.phu = giua(k, "name");
    int hang = 9;
    quetLink(k, [&](const std::string& l) {
      const std::string rel = thuocTinh(l, "rel"), ty = thuocTinh(l, "type"), h = thuocTinh(l, "href");
      if (h.empty()) return;
      if (rel.find("acquisition") != std::string::npos && rel.find("buy") == std::string::npos) {
        static const char* K[][2] = {{"epub", "epub"}, {"cbz", "cbz"}, {"comicbook", "cbz"}, {"pdf", "pdf"}, {"wordprocessingml", "docx"}, {"text/plain", "txt"}};
        for (int q = 0; q < 6; ++q) if (ty.find(K[q][0]) != std::string::npos && q < hang) { hang = q; m.link = noiUrl(url, h); m.tep = K[q][1]; }
      } else if (hang == 9 && ty.find("atom+xml") != std::string::npos) { m.link = noiUrl(url, h); m.thuMuc = true; }
    });
    if (hang < 9) m.thuMuc = false;
    if (!m.link.empty() && !m.ten.empty()) ra.push_back(m);
  }
  const std::string dau = x.substr(0, x.find("<entry"));
  quetLink(dau, [&](const std::string& l) { if (thuocTinh(l, "rel") == "next") ra.push_back({"Trang sau", "", noiUrl(url, thuocTinh(l, "href")), "", true}); });
  return true;
}
}  // namespace kg::mang
