#include "kg_loa.h"

#include <Arduino.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>

#ifdef SIMULATOR
#include <HalStorage.h>
#include <SimBridge.h>

// Bản mô phỏng: ghi tiếng ra tệp WAV trên thẻ ảo, đúng nhịp thời gian thật; micro đọc /.may/tam/sim_mic.wav.
namespace kg::loa {
namespace {
HalFile ra, vao;
uint32_t n = 0;
bool dangMo = false;
unsigned long goc = 0;
uint64_t khungPhat = 0;
void dauWav(uint32_t byte) {
  uint8_t h[44] = {'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0};
  const auto p32 = [&](int i, uint32_t v) { for (int k = 0; k < 4; ++k) h[i + k] = uint8_t(v >> (8 * k)); };
  p32(4, byte + 36); p32(24, TAN_SO); p32(28, TAN_SO * 4); h[32] = 4; h[34] = 16; std::memcpy(h + 36, "data", 4); p32(40, byte);
  ra.seek(0); ra.write(h, 44); ra.seek(44 + byte);
}
}  // namespace
bool mo(std::string*) {
  if (dangMo) return true;
  if (!Storage.openFileForWrite("LOA", "/.may/tam/sim_loa.wav", ra)) return false;
  n = 0; dauWav(0); dangMo = true; goc = millis(); khungPhat = 0;
  return true;
}
void tat() { if (dangMo) { dauWav(n); ra.close(); dangMo = false; LOG_INF("LOA", "da ghi %u byte", unsigned(n)); } }
void congSuat(bool m) { if (m) { goc = millis(); khungPhat = 0; } }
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
bool sanSang() { return dangMo; }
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
bool txOn = false, rxOn = false, cheDo = false, uartOn = false;

// Chờ chip trả lời một dòng có chữ mong đợi.
bool choDap(const char* mong, uint32_t ms) {
  char d[96]; size_t k = 0;
  const uint32_t het = millis() + ms;
  while (int32_t(het - millis()) > 0) {
    while (uart.available()) {
      const int c = uart.read();
      if (c == '\r' || c == '\n') { d[k] = 0; if (k) LOG_DBG("LOA", "BH1098G: %s", d); if (std::strstr(d, mong)) return true; if (std::strstr(d, "ERROR") || std::strstr(d, "FAIL")) return false; k = 0; }
      else if (c >= 32 && c < 127 && k + 1 < sizeof(d)) d[k++] = char(c);
    }
    delay(10);
  }
  return false;
}
bool datCheDo() {
  if (cheDo) return true;
  if (!uartOn) { uart.begin(115200, SERIAL_8N1, UART_RX, UART_TX); uartOn = true; }
  for (int lan = 0; lan < 3; ++lan) {
    while (uart.available()) uart.read();
    uart.print("AT+RX=2\r\n"); uart.flush();
    delay(700);
    while (uart.available()) uart.read();
    uart.print("AT+MODE=1\r\n"); uart.flush();
    if (choDap("SET MODE 1", 1500)) return cheDo = true;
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
bool moI2s() {
  if (tx) return true;
  // Chip âm thanh cấp nhịp, ESP32-S31 làm phía nhận nhịp.
  i2s_chan_config_t c = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_SLAVE);
  c.auto_clear = true;
  if (i2s_new_channel(&c, &tx, &rx) != ESP_OK) { tx = rx = nullptr; return false; }
  i2s_std_config_t s = {};
  s.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(TAN_SO);
  s.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO);
  s.gpio_cfg.mclk = I2S_GPIO_UNUSED; s.gpio_cfg.bclk = BCLK; s.gpio_cfg.ws = WS; s.gpio_cfg.dout = DOUT; s.gpio_cfg.din = DIN;
  if (i2s_channel_init_std_mode(tx, &s) != ESP_OK || i2s_channel_init_std_mode(rx, &s) != ESP_OK || i2s_channel_enable(tx) != ESP_OK) { huyI2s(); return false; }
  txOn = true;
  return true;
}
}  // namespace
bool mo(std::string* loi) {
  if (tx) return true;
  if (!freeink::metalioplus::ensureBooted()) { if (loi) *loi = "Mạch nguồn không trả lời"; return false; }
  congSuat(false);
  if (!datCheDo()) { if (loi) *loi = "Chip loa không trả lời"; return false; }
  if (!moI2s()) { if (loi) *loi = "Không mở được đường tiếng"; return false; }
  return true;
}
void tat() { congSuat(false); huyI2s(); }
void congSuat(bool m) { freeink::metalioplus::setOutput(freeink::metalioplus::PIN_AMP_ENABLE, m); }
int ghi(const int16_t* d, int k, int c) {
  if (!tx) return 0;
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
bool sanSang() { return tx != nullptr; }
}  // namespace kg::loa
#endif
