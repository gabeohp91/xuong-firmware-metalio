#pragma once

#include <Arduino.h>
#include <Rtc.h>

class HalClock;
extern HalClock halClock;  // Singleton

class HalClock {
  bool _available = false;
  Rtc _sdkRtc;
  // The RTC keeps UTC; local time comes from newlib's localtime_r under the
  // POSIX TZ rule set via setTimezone(), so zones with DST are correct
  // year-round. Reads never touch the bus: they come from the system clock.
  bool _valid = false;      // the system clock holds a time worth showing
  bool _fromChip = false;   // ... taken from the chip and not yet confirmed by a check that the chip counts
  bool _writeChip = false;  // the chip still has to be given the system time
  time_t _before = 0;       // the system time begin() replaced with the chip's, 0 if there was none
  time_t _chip0 = 0;        // the chip's time at begin(), 0 once the chip has been checked
  unsigned long _beginMs = 0;
  unsigned long _lastTickMs = 0;

  bool writeChip();
  bool store(time_t utc);  // to the system clock and the chip

 public:
  // Call after BoardConfig has selected the active device.
  void begin();

  // Call from the main loop: checks that the chip counts, compares it with the system clock
  // once a minute, and repeats a write that did not get through.
  void tick();

  // True if an RTC is present on this device
  bool isAvailable() const { return _available; }

  // Set the POSIX TZ rule (e.g. "CET-1CEST,M3.5.0,M10.5.0/3") applied to every
  // read. nullptr/empty falls back to UTC.
  void setTimezone(const char* posixTz);

  // Current UTC epoch. Returns false until something has set the time.
  bool utcNow(time_t& out) const;

  // Current wall-clock time in the configured timezone.
  // Returns false if RTC is not available.
  bool localTime(struct tm& out) const;

  // Format the local time into a caller-provided buffer.
  // 24h mode produces "HH:MM" (needs >=6 bytes); 12h mode produces "H:MM AM"/"HH:MM PM" (needs >=9 bytes).
  // Returns false if RTC is not available.
  bool formatTime(char* buf, size_t bufSize, bool use12Hour = false) const;

  // Sync the RTC from an NTP server. Requires WiFi to be connected.
  // Blocks for up to ~5s while waiting for SNTP response.
  // Returns true if the RTC was successfully updated.
  //
  // Debouncing (skip if already synced once) is enforced by the caller, not here,
  // so the HAL stays free of any app-layer settings dependency.
  bool syncFromNTP();

  // The same without waiting: startNtp() sends the request, pollNtp() returns
  // true once the answer is in and stored. The timezone stays as it is.
  void startNtp();
  bool pollNtp();

  // Sets the RTC and the system clock from a UTC epoch the user entered.
  bool setUtc(time_t utc);
};
