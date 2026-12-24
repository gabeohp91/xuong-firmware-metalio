#pragma once

#include <cstdint>

// Decides when a battery-powered device must switch itself off. One low reading
// is not enough: a screen refresh or WiFi burst pulls the voltage down for a
// moment, and a failed gauge read arrives as 0 mV.
class LowBatteryFilter {
 public:
  static constexpr uint16_t CUTOFF_MV = 3100;         // where the vendor firmware switches off
  static constexpr uint16_t MIN_PLAUSIBLE_MV = 2000;  // below: a failed read, not a battery
  static constexpr uint8_t LOW_SAMPLES = 3;
  static constexpr uint32_t POLL_MS = 2000;
  static constexpr uint32_t LOW_POLL_MS = 1000;

  // One reading. Returns true once the battery is empty.
  bool add(const uint16_t millivolts, const bool externalPower) {
    if (externalPower || millivolts > CUTOFF_MV) {
      lowSamples = 0;
    } else if (millivolts >= MIN_PLAUSIBLE_MV && lowSamples < LOW_SAMPLES) {
      ++lowSamples;
    }
    return lowSamples >= LOW_SAMPLES;
  }

  uint32_t nextPollMs() const { return lowSamples > 0 ? LOW_POLL_MS : POLL_MS; }

 private:
  uint8_t lowSamples = 0;
};
