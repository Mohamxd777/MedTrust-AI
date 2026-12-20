#include "../MediTrustBand/OpticalSignalQuality.h"
#include <assert.h>
#include <stdio.h>

int main() {
  uint32_t red[100], ir[100];
  for (int i = 0; i < 100; ++i) {
    const double wave = sin(2 * 3.141592653589793 * 1.2 * i / 25.0);
    red[i] = 60000 + 500 * wave;
    ir[i] = 100000 + 1000 * wave;
  }
  assert(assessOpticalSignal(ir, red, 100, 72).acceptable());
  assert(!assessOpticalSignal(ir, red, 100, 214).acceptable());
  for (int i = 0; i < 100; ++i) {
    // Curved baseline: high short-lag correlation, but no pulse at 214 BPM.
    const double baseline = sin(2 * 3.141592653589793 * 0.15 * i / 25.0);
    red[i] = 60000 + 500 * baseline;
    ir[i] = 100000 + 1000 * baseline;
  }
  const OpticalSignalQuality slow = assessOpticalSignal(ir, red, 100, 214);
  assert(slow.periodicity > .65f && slow.channelCorrelation > .75f);
  assert(!slow.acceptable());
  for (int i = 0; i < 100; ++i) {
    const double wave = sin(2 * 3.141592653589793 * i / 7.0);
    red[i] = 60000 + 500 * wave;
    ir[i] = 100000 + 1000 * wave;
  }
  assert(assessOpticalSignal(ir, red, 100, 214).acceptable()); // Do not simply reject high rates.
  puts("Pulse periodicity vs. curved baseline, wrong period, and high-rate waveform: PASS");
}
