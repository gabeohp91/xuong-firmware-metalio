#include "HalClock.h"

#include <sys/time.h>
#include <Logging.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <time.h>

#include <string>

HalClock halClock;  // Singleton instance

namespace {
// UTC calendar date -> Unix epoch, no timezone involvement (newlib has no
// timegm). Days-from-civil per Howard Hinnant's algorithm.
time_t epochFromUtc(const Rtc::DateTime& dt) {
  int y = dt.year;
  const int m = dt.month;
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153u * static_cast<unsigned>(m + (m > 2 ? -3 : 9)) + 2u) / 5u + dt.day - 1u;
  const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  const long days = static_cast<long>(era) * 146097L + static_cast<long>(doe) - 719468L;
  return static_cast<time_t>(days) * 86400 + dt.hour * 3600L + dt.minute * 60L + dt.second;
}

// 2026-01-01: an earlier time means nothing has set it since power-up.
constexpr time_t EARLIEST_VALID = 1767225600;
constexpr time_t LATEST_VALID = 4102444800;  // 2100-01-01, the chip's range

#ifdef KG_THU_GIO  // host test: fake system clock
}  // namespace
time_t sysNow();
void sysSet(time_t t);
namespace {
#else
time_t sysNow() { return time(nullptr); }
void sysSet(const time_t t) {
  const timeval tv{t, 0};
  settimeofday(&tv, nullptr);
}
#endif
bool plausible(const time_t t) { return t > EARLIEST_VALID && t < LATEST_VALID; }

// The Metalio Plus's PCF8563 NACKs the first access after the shared 400 kHz bus
// has been idle; the next one gets through (measured on the device).
bool readRtc(Rtc& rtc, time_t& out) {
  Rtc::DateTime dt;
  for (int attempt = 0; attempt < 3; ++attempt) {
    if (attempt > 0) delay(2);
    if (!rtc.now(dt)) continue;
    if (dt.month < 1 || dt.month > 12 || dt.day < 1 || dt.day > 31 || dt.hour > 23 || dt.minute > 59 || dt.second > 59) continue;
    out = epochFromUtc(dt);
    if (plausible(out)) return true;
  }
  return false;
}
}  // namespace

// The system clock is the one everything reads. The chip only carries the time through a
// power-off: it is read once here, then checked against the system clock by tick().
void HalClock::begin() {
  _available = _sdkRtc.begin();
  const time_t sys = sysNow();
  time_t chip = 0;
  const bool chipOk = _available && readRtc(_sdkRtc, chip);
  const bool stopped = _available && _sdkRtc.wasStopped();
  _valid = plausible(sys);  // survives a restart and deep sleep, not a power-off
  if (chipOk && !stopped) {
    // After deep sleep the system clock ran on a coarse oscillator, so the chip is the better of
    // the two, unless it is far behind: then it stood still or missed the last write.
    if (!_valid || chip >= sys - 600) {
      sysSet(chip);
      _valid = _fromChip = true;
      _before = plausible(sys) ? sys : 0;
    } else {
      _writeChip = true;
    }
  } else if (_available && _valid) {
    _writeChip = true;
  }
  _chip0 = chipOk && !stopped ? chip : 0;
  _lastTickMs = _beginMs = millis();
  LOG_INF("CLK", "chip %s%s, %lld; system %lld; using %s", !_available ? "not found" : chipOk ? "read" : "has no valid time",
          stopped ? " (was stopped)" : "", static_cast<long long>(chip), static_cast<long long>(sys),
          _fromChip ? "chip" : _valid ? "system" : "none");
}

void HalClock::setTimezone(const char* posixTz) {
  setenv("TZ", posixTz && posixTz[0] != '\0' ? posixTz : "UTC0", 1);
  tzset();
}

void HalClock::tick() {
  if (!_available) return;
  const unsigned long now = millis();
  if (_chip0 != 0) {  // is the chip counting?
    const unsigned long ran = (now - _beginMs) / 1000;
    if (ran < 5) return;
    time_t chip = 0;
    if (!readRtc(_sdkRtc, chip)) {
      if (ran > 30) _chip0 = 0;
      return;
    }
    if (chip - _chip0 + 2 < static_cast<time_t>(ran)) {
      LOG_ERR("CLK", "chip stands still: %lld s in %lu s", static_cast<long long>(chip - _chip0), ran);
      if (_fromChip) {  // its time was old: fall back to what the system clock had, or to no time at all
        _valid = _before != 0;
        if (_valid) sysSet(_before + static_cast<time_t>(ran));
        _fromChip = false;
      }
      _writeChip = _valid;
    }
    _chip0 = 0;
    _lastTickMs = now;
    return;
  }
  if (now - _lastTickMs < (_writeChip ? 5000UL : 60000UL)) return;
  _lastTickMs = now;
  if (!_valid) return;
  if (!_writeChip) {
    time_t chip = 0;
    if (readRtc(_sdkRtc, chip) && chip >= sysNow() - 5 && chip <= sysNow() + 5) return;
    _writeChip = true;
  }
  writeChip();
}

bool HalClock::utcNow(time_t& out) const {
  if (!_valid) return false;
  out = sysNow();
  return true;
}

bool HalClock::localTime(struct tm& out) const {
  time_t utc;
  if (!utcNow(utc)) return false;
  localtime_r(&utc, &out);
  return true;
}

bool HalClock::formatTime(char* buf, size_t bufSize, bool use12Hour) const {
  if (bufSize < (use12Hour ? 9u : 6u)) return false;
  struct tm local;
  if (!localTime(local)) return false;

  if (use12Hour) {
    const bool pm = local.tm_hour >= 12;
    int hour12 = local.tm_hour % 12;
    if (hour12 == 0) hour12 = 12;
    snprintf(buf, bufSize, "%d:%02d %s", hour12, local.tm_min, pm ? "PM" : "AM");
  } else {
    snprintf(buf, bufSize, "%02d:%02d", local.tm_hour, local.tm_min);
  }
  return true;
}

// Writes the system time and reads it back: the shared bus has NACKed writes while WiFi was busy.
// A failure leaves _writeChip set, so tick() tries again.
bool HalClock::writeChip() {
  bool ok = false;
  for (int attempt = 0; attempt < 3 && !ok; ++attempt) {
    if (attempt > 0) delay(10);
    const time_t utc = sysNow();
    struct tm t;
    gmtime_r(&utc, &t);
    Rtc::DateTime dt;
    dt.year = static_cast<uint16_t>(t.tm_year + 1900);
    dt.month = static_cast<uint8_t>(t.tm_mon + 1);
    dt.day = static_cast<uint8_t>(t.tm_mday);
    dt.hour = static_cast<uint8_t>(t.tm_hour);
    dt.minute = static_cast<uint8_t>(t.tm_min);
    dt.second = static_cast<uint8_t>(t.tm_sec);
    dt.weekday = static_cast<uint8_t>(t.tm_wday);
    time_t back = 0;
    ok = _sdkRtc.set(dt) && readRtc(_sdkRtc, back) && back >= utc && back <= utc + 2;
  }
  if (ok != !_writeChip || !ok) LOG_INF("CLK", "chip %s", ok ? "stored" : "not stored, will retry");
  _writeChip = !ok;
  return ok;
}

bool HalClock::store(time_t utc) {
  if (!plausible(utc)) return false;
  sysSet(utc);
  _valid = true;
  _fromChip = false;
  _chip0 = 0;
  _writeChip = _available;
  _lastTickMs = millis();
  LOG_INF("CLK", "time set to %lld UTC", static_cast<long long>(utc));
  if (_available) writeChip();
  return true;
}

void HalClock::startNtp() {
  // configTzTime sets the process timezone: hand it the one already in use.
  const char* tz = getenv("TZ");
  const std::string keep = tz && tz[0] ? tz : "UTC0";
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  // lwIP waits 15 s on a silent server before it asks the next one, so the most reliable goes first
  // (pool.ntp.org did not answer from the network this was tested on).
  configTzTime(keep.c_str(), "time.google.com", "time.cloudflare.com", "pool.ntp.org");
}

bool HalClock::pollNtp() { return sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED && store(time(nullptr)); }

bool HalClock::syncFromNTP() {
  if (WiFi.status() != WL_CONNECTED) {
    LOG_ERR("CLK", "WiFi not connected, cannot sync NTP");
    return false;
  }
  startNtp();
  for (int i = 0; i < 60; i++) {
    if (pollNtp()) return true;
    delay(100);
  }
  LOG_ERR("CLK", "NTP sync timed out");
  return false;
}

bool HalClock::setUtc(time_t utc) { return store(utc); }
