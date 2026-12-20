#include "../MediTrustBand/OpticalVitals.h"
#include "spo2_algorithm.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void feedWave(OpticalVitals &v, uint32_t &now, double hz, int samples) {
  for (int i = 0; i < samples; ++i) {
    const double wave = sin(2.0 * 3.141592653589793 * hz * i / 25.0);
    v.addSample(static_cast<uint32_t>(60000 + 700 * wave),
                static_cast<uint32_t>(70000 + 2000 * wave), now,
                maxim_heart_rate_and_oxygen_saturation);
    now += 40;
    if (i < 99) assert(!v.heartRateValid() && !v.oxygenValid());
  }
}

int main() {
  OpticalVitals v;
  uint32_t now = 0;
  feedWave(v, now, 1.2, 200); // Synthetic 72 BPM optical waveform.
  printf("Synthetic 72 BPM: HR=%d valid=%d; O2=%d valid=%d\n",
         v.heartRate(), v.heartRateValid(), v.oxygen(), v.oxygenValid());
  assert(v.heartRateValid() && v.heartRate() >= 68 && v.heartRate() <= 76);
  assert(v.oxygenValid() && v.oxygen() > 0 && v.oxygen() <= 100);
  v.addSample(0, 0, now, maxim_heart_rate_and_oxygen_saturation);
  assert(!v.heartRateValid() && !v.oxygenValid());
  feedWave(v, now, 1.0, 200); // Reacquisition from a different signal, 60 BPM.
  assert(v.heartRateValid() && v.heartRate() >= 57 && v.heartRate() <= 63);
  v.reset();
  for (int i = 0; i < 150; ++i) {
    v.addSample(60000, 70000, now, maxim_heart_rate_and_oxygen_saturation);
    now += 40;
  }
  assert(v.contact() && !v.heartRateValid() && !v.oxygenValid());
  v.reset();
  for (int i = 0; i < 150; ++i) {
    v.addSample(60000 + i * 20, 70000 + i * 25, now, maxim_heart_rate_and_oxygen_saturation);
    now += 40;
  }
  assert(!v.heartRateValid() && !v.oxygenValid()); // Baseline drift is not a pulse.
  v.reset();
  uint32_t random = 1234567;
  for (int i = 0; i < 200; ++i) {
    random = random * 1664525U + 1013904223U;
    const int noise = static_cast<int>((random >> 16) & 1023) - 512;
    v.addSample(60000 + noise, 70000 + noise, now, maxim_heart_rate_and_oxygen_saturation);
    now += 40;
  }
  assert(!v.heartRateValid() && !v.oxygenValid()); // Shared random noise is rejected.
  puts("Installed reference algorithm: synthetic pulse, reacquisition, and flat-signal rejection PASS");
}
