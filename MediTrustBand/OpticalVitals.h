#pragma once

#include <stdint.h>
#include <string.h>
#include "OpticalSignalQuality.h"

// Fixed-rate red/IR windows for the installed Maxim reference algorithm.
// Software-valid results are estimates, not clinical accuracy guarantees.
class OpticalVitals {
public:
  static constexpr uint16_t WINDOW = 100;
  static constexpr uint16_t STEP = 25;
  static constexpr uint32_t STALE_MS = 5000;
  static constexpr uint32_t MAX_SAMPLE_GAP_MS = 250;
  typedef void (*Calculator)(uint32_t *, int32_t, uint32_t *, int32_t *, int8_t *, int32_t *, int8_t *);

  OpticalVitals() { reset(); }

  void reset() {
    count_ = 0;
    contact_ = false;
    haveSample_ = false;
    lastSample_ = 0;
    hr_ = spo2_ = 0;
    hrValid_ = spo2Valid_ = false;
    quality_ = OpticalSignalQuality{};
  }

  void expire(uint32_t now) {
    if (haveSample_ && static_cast<uint32_t>(now - lastSample_) >= STALE_MS) reset();
  }

  void addSample(uint32_t red, uint32_t ir, uint32_t now, Calculator calculate) {
    if (ir <= 50000) {
      reset();
      return;
    }
    if (haveSample_ && static_cast<uint32_t>(now - lastSample_) > MAX_SAMPLE_GAP_MS) reset();
    contact_ = true;
    haveSample_ = true;
    lastSample_ = now;
    // Reject clipped or absent channels rather than displaying a fixed number.
    if (!red || red >= 262143 || ir >= 262143) {
      count_ = 0;
      hr_ = spo2_ = 0;
      hrValid_ = spo2Valid_ = false;
      return;
    }

    red_[count_] = red;
    ir_[count_] = ir;
    if (++count_ != WINDOW) return;

    int32_t hr = 0, oxygen = 0;
    int8_t hrFlag = 0, oxygenFlag = 0;
    calculate(ir_, WINDOW, red_, &oxygen, &oxygenFlag, &hr, &hrFlag);
    quality_ = assessOpticalSignal(ir_, red_, WINDOW, hr);
    hrValid_ = hrFlag && hr > 30 && hr < 220 && quality_.acceptable();
    // Oxygen requires a detected pulse as well as the reference oxygen flag.
    spo2Valid_ = hrValid_ && oxygenFlag && oxygen > 0 && oxygen <= 100;
    hr_ = hrValid_ ? hr : 0;
    spo2_ = spo2Valid_ ? oxygen : 0;

    memmove(red_, red_ + STEP, (WINDOW - STEP) * sizeof(red_[0]));
    memmove(ir_, ir_ + STEP, (WINDOW - STEP) * sizeof(ir_[0]));
    count_ = WINDOW - STEP;
  }

  bool contact() const { return contact_; }
  bool heartRateValid() const { return hrValid_; }
  bool oxygenValid() const { return spo2Valid_; }
  int heartRate() const { return hr_; }
  int oxygen() const { return spo2_; }
  uint16_t samples() const { return count_; }
  OpticalSignalQuality quality() const { return quality_; }

private:
  uint32_t red_[WINDOW], ir_[WINDOW];
  uint16_t count_;
  uint32_t lastSample_;
  int hr_, spo2_;
  bool contact_, haveSample_, hrValid_, spo2Valid_;
  OpticalSignalQuality quality_;
};
