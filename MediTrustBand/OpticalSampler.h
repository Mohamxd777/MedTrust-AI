#pragma once

#include <Arduino.h>
#include "MAX30105.h"
#include "spo2_algorithm.h"
#include "OpticalVitals.h"

class OpticalSampler {
public:
  explicit OpticalSampler(MAX30105 &sensor) : sensor_(sensor) {}

  bool begin(TwoWire &bus) {
    ready_ = sensor_.begin(bus, I2C_SPEED_STANDARD);
    if (ready_) {
      // Reference algorithm: 100 Hz / four-sample averaging = 25 FIFO pairs/s.
      // MAX30102 has RED and IR channels; it has no green channel.
      // Live values were near full-scale at ADC range 4096. Give both channels
      // headroom rather than risking clipping during contact changes.
      sensor_.setup(60, 4, 2, 100, 411, 8192);
      restart();
    }
    return ready_;
  }

  void restart() {
    if (ready_) {
      while (sensor_.available()) sensor_.nextSample();
      sensor_.clearFIFO();
    }
    readings.reset();
  }

  void poll() {
    if (!ready_) return;
    const uint16_t received = sensor_.check();
    // The installed driver retains only three pending software-FIFO entries.
    // Reject discontinuous windows rather than interpreting dropped samples
    // as a different heart rate.
    if (received >= 4) {
      droppedSamples += received;
      restart();
      return;
    }
    while (sensor_.available()) {
      lastRed = sensor_.getFIFORed();
      lastIR = sensor_.getFIFOIR();
      sensor_.nextSample();
      ++sampleCount;
      readings.addSample(lastRed, lastIR, millis(), maxim_heart_rate_and_oxygen_saturation);
    }
    readings.expire(millis());
  }

  bool ready() const { return ready_; }
  OpticalVitals readings;
  uint32_t lastRed = 0, lastIR = 0;
  uint32_t sampleCount = 0, droppedSamples = 0;

private:
  MAX30105 &sensor_;
  bool ready_ = false;
};
