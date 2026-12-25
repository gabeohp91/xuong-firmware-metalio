#include "kg_loa.h"
#include "kg_bt.h"

#include <Arduino.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <vector>

#ifdef SIMULATOR
#include <HalStorage.h>
#include <SimBridge.h>
#include <ctime>

// Bản mô phỏng: ghi tiếng ra tệp WAV trên thẻ ảo, đúng nhịp thời gian thật; micro đọc /.may/tam/sim_mic.wav.
namespace kg::loa {
namespace {
HalFile ra, vao;
uint32_t n = 0;
bool dangMo = false;
unsigned long goc = 0;
uint64_t khungPhat = 0;
int cheDo = 1;  // chế độ chip giả: 1 loa máy, 2 tai nghe
void dauWav(uint32_t byte) {
  uint8_t h[44] = {'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0};
  const auto p32 = [&](int i, uint32_t v) { for (int k = 0; k < 4; ++k) h[i + k] = uint8_t(v >> (8 * k)); };
  p32(4, byte + 36); p32(24, TAN_SO); p32(28, TAN_SO * 4); h[32] = 4; h[34] = 16; std::memcpy(h + 36, "data", 4); p32(40, byte);
  ra.seek(0); ra.write(h, 44); ra.seek(44 + byte);
}
}  // namespace
bool giuCho() { return true; }
bool mo(std::string* loi) {
  if (dangMo) return true;
  if (bt::ban()) { if (loi) *loi = "Đang nối tai nghe, chờ vài giây rồi phát lại"; return false; }
  if (!bt::daNoi()) cheDo = 1;
  if (!Storage.openFileForWrite("LOA", "/.may/tam/sim_loa.wav", ra)) return false;
  n = 0; dauWav(0); dangMo = true; goc = millis(); khungPhat = 0;
  return true;
}
void tat() { if (dangMo) { dauWav(n); ra.close(); dangMo = false; LOG_INF("LOA", "da ghi %u byte", unsigned(n)); } }
void congSuat(bool m) { if (m) { goc = millis(); khungPhat = 0; LOG_INF("LOA", "tieng ra %s", cheDo == 2 ? "tai nghe" : "loa may"); } }
int ghi(const int16_t* d, int k, int c) {
  if (!dangMo) return 0;
  int16_t b[512];
  for (int i = 0; i < k * 2; i += 512) { const int m = std::min(512, k * 2 - i); for (int j = 0; j < m; ++j) b[j] = int16_t(d[i + j] * c / 256); ra.write(b, m * 2); n += m * 2; if (sim_bridge::active()) sim_bridge::sendAudio(b, m); }
  khungPhat += k;
  const long tre = long(khungPhat * 1000 / TAN_SO) - long(millis() - goc);
  if (tre > 60) delay(tre - 60); else if (tre < -200) { goc = millis(); khungPhat = 0; }
  return k;
}
bool thuMo(std::string* loi) { if (Storage.exists("/.may/tam/sim_mic.wav") && Storage.openFileForRead("LOA", "/.may/tam/sim_mic.wav", vao)) { vao.seek(44); return true; } if (loi) *loi = "Không thấy micro"; return false; }
int thu(int16_t* r, int m) { delay(m * 1000 / TAN_SO); const int k = vao.read(r, m * 2); return k > 0 ? k / 2 : 0; }
void thuTat() { vao.close(); }
void quenCheDo() {}
bool sanSang() { return dangMo; }
// Chip giả: thấy ba thiết bị, thiết bị tên có chữ "xa" thì không nối được. Tệp /.may/tam/sim_bt_ngat.txt làm tai nghe tự ngắt; thêm sim_bt_khiphat.txt thì chỉ ngắt sau hai giây phát.
bool cheDoChip(int m, std::string*) { delay(300); if (dangMo) LOG_ERR("LOA", "chip gia: doi che do khi duong tieng dang mo"); cheDo = m; LOG_INF("LOA", "chip gia: che do %d", m); return true; }
int lenhChip(const char* l, uint32_t, const std::function<int(const std::string&)>& f) {
  const std::string s = l; LOG_INF("LOA", "chip gia: %.12s", l);
  std::vector<std::string> d;
  if (s == "AT+INQUIRING") d = {"INQUIRING START", "AT+BT:0000000000A1Tai nghe thử", "AT+BT:0000000000B2Loa phòng khách", "AT+BT:0000000000C3Tai nghe ở xa", "INQ COMPLETE"};
  else if (!s.compare(0, 11, "AT+CONNECT=")) d = {"CONNECTING", s.find("C3") != std::string::npos ? "CONNECT TIMEOUT" : "CONNECT SUCCESS"};
  else if (s == "AT+DISCONNECT=1") d = {"REMOTE DISCON"}; else if (s == "AT+FACT=1") d = {"FACT SUCCESS"};
  for (const auto& x : d) { delay(400); if (const int k = f(x)) return k; }
  return 0;
}
int ngheChip(const std::function<int(const std::string&)>& f) { const char* t = "/.may/tam/sim_bt_ngat.txt"; if (!Storage.exists(t) || (Storage.exists("/.may/tam/sim_bt_khiphat.txt") && (!dangMo || khungPhat < TAN_SO * 2))) return 0; Storage.remove(t); return f("REMOTE DISCON"); }
}  // namespace kg::loa

#else
#include <BoardConfig.h>
#include <HardwareSerial.h>
#include <driver/i2s_std.h>

namespace kg::loa {
namespace {
constexpr gpio_num_t BCLK = GPIO_NUM_42, WS = GPIO_NUM_43, DOUT = GPIO_NUM_44, DIN = GPIO_NUM_45;
constexpr int UART_TX = 39, UART_RX = 38;
HardwareSerial uart(2);
i2s_chan_handle_t tx = nullptr, rx = nullptr;
bool txOn = false, rxOn = false, uartOn = false;
int cheDo = 0;               // chế độ chip đã nhận: 0 chưa biết, 1 loa máy, 2 tai nghe
std::mutex duong;            // mỗi lúc một bên ra lệnh
std::string doDang;          // dòng chip gửi còn dở giữa hai lần đọc

// Đọc các dòng chip gửi. Tên và địa chỉ tai nghe không ghi vào nhật ký.
int docDong(uint32_t ms, const std::function<int(const std::string&)>& f) {
  const uint32_t het = millis() + ms;
  do {
    while (uart.available()) {
      const int c = uart.read();
      if (c == '\r' || c == '\n') {
        if (doDang.empty()) continue;
        std::string d; d.swap(doDang);
        LOG_DBG("LOA", "BH1098G: %s", d.compare(0, 6, "AT+BT:") ? d.c_str() : "AT+BT: ...");
        if (const int k = f(d)) return k;
      } else if (c >= 32 && c != 127 && doDang.size() < 95) doDang += char(c);
    }
    if (ms) delay(10);
  } while (int32_t(het - millis()) > 0);
  return 0;
}
void gui(const char* s) { uart.print(s); uart.print("\r\n"); uart.flush(); }
bool datCheDo(int m) {
  if (cheDo == m) return true;
#ifdef KG_LOG_ROM
  cheDo = m; return true;   // máy ảo không có chip âm thanh; bản này không giao
#endif
  if (!uartOn) { uart.begin(115200, SERIAL_8N1, UART_RX, UART_TX); uartOn = true; }
  cheDo = 0;
  const std::string mong = "SET MODE " + std::to_string(m);
  for (int lan = 0; lan < 3; ++lan) {
    while (uart.available()) uart.read();
    gui(m == 2 ? "AT+TX=1" : "AT+RX=2");
    delay(700);
    while (uart.available()) uart.read();
    doDang.clear(); gui(m == 2 ? "AT+MODE=2" : "AT+MODE=1");
    if (docDong(1500, [&](const std::string& d) { return d.find(mong) != std::string::npos ? 1 : d.find("ERROR") != std::string::npos || d.find("FAIL") != std::string::npos ? 2 : 0; }) == 1) { cheDo = m; return true; }
    LOG_ERR("LOA", "chip am thanh khong dap, lan %d", lan + 1);
    delay(500);
  }
  return false;
}
void huyI2s() {
  if (tx) { if (txOn) i2s_channel_disable(tx); i2s_del_channel(tx); }
  if (rx) { if (rxOn) i2s_channel_disable(rx); i2s_del_channel(rx); }
  tx = rx = nullptr; txOn = rxOn = false;
}
// Vì sao không mở được: gần như luôn là hết RAM trong, nên ghi luôn còn bao nhiêu.
bool hongI2s(const char* buoc, esp_err_t e) {
  constexpr uint32_t LOAI = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
  LOG_ERR("LOA", "%s loi %d; RAM trong con %u, khoi lon nhat %u", buoc, int(e), unsigned(heap_caps_get_free_size(LOAI)), unsigned(heap_caps_get_largest_free_block(LOAI)));
  huyI2s(); return false;
}
// Bộ đệm phát (12 KB RAM trong) xin một lần lúc mở máy rồi giữ luôn: xin lúc bấm Nghe thì Wi-Fi và sách đã lấy hết chỗ.
bool taoKenh(bool thu) {
  // Chip âm thanh cấp nhịp, ESP32-S31 làm phía nhận nhịp.
  i2s_chan_config_t c = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_SLAVE);
  c.auto_clear = true;
  if (const esp_err_t e = i2s_new_channel(&c, &tx, thu ? &rx : nullptr); e != ESP_OK) { tx = rx = nullptr; return hongI2s("tao kenh", e); }
  i2s_std_config_t s = {};
  s.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(TAN_SO);
  s.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO);
  s.gpio_cfg.mclk = I2S_GPIO_UNUSED; s.gpio_cfg.bclk = BCLK; s.gpio_cfg.ws = WS; s.gpio_cfg.dout = DOUT; s.gpio_cfg.din = thu ? DIN : I2S_GPIO_UNUSED;
  esp_err_t e = i2s_channel_init_std_mode(tx, &s); if (e == ESP_OK && thu) e = i2s_channel_init_std_mode(rx, &s);
  return e == ESP_OK || hongI2s("dat kenh", e);
}
bool moI2s() {
  if (txOn) return true;
  if (!tx && !taoKenh(false)) return false;
  if (const esp_err_t e = i2s_channel_enable(tx); e != ESP_OK) return hongI2s("bat kenh", e);
  return txOn = true;
}
}  // namespace
bool giuCho() { return tx || taoKenh(false); }
bool mo(std::string* loi) {
  if (txOn) return true;
  if (!freeink::metalioplus::ensureBooted()) { if (loi) *loi = "Mạch nguồn không trả lời"; return false; }
  if (bt::ban()) { if (loi) *loi = "Đang nối tai nghe, chờ vài giây rồi phát lại"; return false; }
  congSuat(false);
  if (!bt::daNoi()) { std::lock_guard<std::mutex> g(duong); if (!datCheDo(1)) { if (loi) *loi = "Chip loa không trả lời"; return false; } }
  if (!moI2s()) { if (loi) *loi = "Máy đang thiếu bộ nhớ để phát tiếng. Tắt Wi-Fi rồi thử lại"; return false; }
  return true;
}
void tat() {
  congSuat(false);
  if (rx) { huyI2s(); taoKenh(false); return; }   // vừa thu xong: trả phần micro, chỉ giữ phần phát
  if (txOn) { i2s_channel_disable(tx); txOn = false; }
}
void quenCheDo() { std::lock_guard<std::mutex> g(duong); cheDo = 0; }
void congSuat(bool m) { freeink::metalioplus::setOutput(freeink::metalioplus::PIN_AMP_ENABLE, m && !bt::daNoi()); }
int ghi(const int16_t* d, int k, int c) {
  if (!txOn) return 0;
  int32_t b[256];
  int da = 0;
  while (da < k) {
    const int m = std::min(128, k - da);
    for (int i = 0; i < m * 2; ++i) b[i] = int32_t(d[(da * 2) + i]) * c * 256;
    const uint8_t* p = reinterpret_cast<const uint8_t*>(b);
    size_t con = size_t(m) * 8;
    int hut = 0;
    while (con) {
      size_t g = 0;
      const esp_err_t e = i2s_channel_write(tx, p, con, &g, 50);
      p += g; con -= g;
      if (g) hut = 0;
      else if ((e != ESP_OK && e != ESP_ERR_TIMEOUT) || ++hut >= 5) { LOG_ERR("LOA", "duong tieng dung: %d", int(e)); return da; }
    }
    da += m;
  }
  return da;
}
bool thuMo(std::string* loi) {
  if (!mo(loi)) return false;
  if (!rx) { huyI2s(); if (!taoKenh(true) || !moI2s()) { if (loi) *loi = "Máy đang thiếu bộ nhớ để mở micro"; return false; } }
  if (!rxOn) { if (i2s_channel_enable(rx) != ESP_OK) { if (loi) *loi = "Không mở được micro"; return false; } rxOn = true; }
  return true;
}
int thu(int16_t* r, int m) {
  if (!rxOn) return 0;
  int32_t b[256];
  int da = 0;
  while (da < m) {
    size_t g = 0;
    const int k = std::min(128, m - da);
    if (i2s_channel_read(rx, b, size_t(k) * 8, &g, 250) != ESP_OK || !g) break;
    for (size_t i = 0; i < g / 8; ++i) r[da++] = int16_t(std::max<int32_t>(-32767, std::min<int32_t>(32767, b[i * 2] >> 12)));
  }
  return da;
}
void thuTat() { if (rxOn) { i2s_channel_disable(rx); rxOn = false; } }
bool sanSang() { return txOn; }
bool cheDoChip(int m, std::string* loi) {
  std::lock_guard<std::mutex> g(duong);
  if (!freeink::metalioplus::ensureBooted()) { if (loi) *loi = "Mạch nguồn không trả lời"; return false; }
  if (datCheDo(m)) return true;
  if (loi) *loi = "Chip âm thanh không trả lời";
  return false;
}
int lenhChip(const char* l, uint32_t ms, const std::function<int(const std::string&)>& f) { std::lock_guard<std::mutex> g(duong); doDang.clear(); gui(l); return docDong(ms, f); }
int ngheChip(const std::function<int(const std::string&)>& f) { std::unique_lock<std::mutex> g(duong, std::try_to_lock); return g && uartOn ? docDong(0, f) : 0; }
}  // namespace kg::loa
#endif
