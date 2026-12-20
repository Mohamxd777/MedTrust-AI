#pragma once

#include <stdint.h>

// Tracks detected beat intervals, not clinical signal quality.
class HeartRateReading {
public:
  static constexpr uint8_t REQUIRED_INTERVALS = 4;
  static constexpr uint32_t STALE_MS = 5000;

  HeartRateReading() { reset(); }

  void reset() {
    count_ = 0;
    next_ = 0;
    previousBeat_ = 0;
    lastAccepted_ = 0;
    havePreviousBeat_ = false;
    for (uint8_t i = 0; i < REQUIRED_INTERVALS; ++i) rates_[i] = 0;
  }

  void update(bool contact, bool beatDetected, uint32_t now) {
    if (!contact) {
      reset();
      return;
    }

    // Invalid detections must not keep an old measurement alive.
    if (havePreviousBeat_ &&
        static_cast<uint32_t>(now - (count_ ? lastAccepted_ : previousBeat_)) >= STALE_MS) {
      reset();
    }
    if (!beatDetected) return;

    if (!havePreviousBeat_) {
      previousBeat_ = now;
      havePreviousBeat_ = true;
      return; // The first beat establishes timing; it is not a BPM reading.
    }

    const uint32_t elapsed = now - previousBeat_;
    if (!elapsed) return;
    const float rate = 60000.0f / elapsed;
    if (rate >= 220.0f) return; // Ignore short duplicate/noise detections.
    if (rate <= 30.0f) {
      // Do not combine old readings with a new acquisition after a long gap.
      reset();
      previousBeat_ = now;
      havePreviousBeat_ = true;
      return;
    }

    previousBeat_ = now;
    lastAccepted_ = now;
    rates_[next_] = rate;
    next_ = (next_ + 1) % REQUIRED_INTERVALS;
    if (count_ < REQUIRED_INTERVALS) ++count_;
  }

  bool valid() const { return count_ == REQUIRED_INTERVALS; }

  int bpm() const {
    if (!valid()) return 0;
    float sum = 0;
    for (uint8_t i = 0; i < REQUIRED_INTERVALS; ++i) sum += rates_[i];
    return static_cast<int>(sum / REQUIRED_INTERVALS + 0.5f);
  }

private:
  float rates_[REQUIRED_INTERVALS];
  uint8_t count_;
  uint8_t next_;
  uint32_t previousBeat_;
  uint32_t lastAccepted_;
  bool havePreviousBeat_;
};
