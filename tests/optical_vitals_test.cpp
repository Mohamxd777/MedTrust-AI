#include "../MediTrustBand/OpticalVitals.h"
#include "../MediTrustBand/VibrationTiming.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

static int calls = 0;
static bool validHR = true, validO2 = true;
static int candidateHR = 72, candidateO2 = 97;
static void calculate(uint32_t *ir, int32_t size, uint32_t *red,
                      int32_t *o2, int8_t *o2Flag, int32_t *hr, int8_t *hrFlag) {
  assert(size == 100);
  for (int i = 0; i < size; ++i) assert(ir[i] == red[i] + 10000);
  ++calls;
  *hr = candidateHR;
  *hrFlag = validHR;
  *o2 = candidateO2;
  *o2Flag = validO2;
}

static void feed(OpticalVitals &v, uint32_t &now, int count) {
  static uint32_t phase = 0;
  for (int i = 0; i < count; ++i) {
    const int wave = static_cast<int>(500 * sin(2.0 * 3.141592653589793 * phase++ / 21.0));
    v.addSample(60000 + wave, 70000 + wave, now, calculate);
    now += 40;
  }
}

int main() {
  OpticalVitals v;
  uint32_t now = 0;
  assert(!v.heartRateValid() && !v.oxygenValid());
  feed(v, now, 99);
  assert(calls == 0 && v.contact());
  assert(!v.heartRateValid() && !v.oxygenValid());
  feed(v, now, 1);
  assert(calls == 1 && v.heartRate() == 72 && v.oxygen() == 97);
  feed(v, now, 24);
  assert(calls == 1);
  validO2 = false;
  feed(v, now, 1);
  assert(calls == 2 && v.heartRateValid() && !v.oxygenValid());
  assert(v.oxygen() == 0);
  validHR = false;
  validO2 = true;
  feed(v, now, 25);
  assert(!v.heartRateValid() && !v.oxygenValid());
  validHR = true;
  feed(v, now, 25);
  assert(v.heartRateValid() && v.oxygenValid());
  v.addSample(1000, 1000, now, calculate);
  assert(!v.contact() && v.samples() == 0);
  assert(!v.heartRateValid() && !v.oxygenValid());
  feed(v, now, 99);
  assert(!v.heartRateValid());
  feed(v, now, 1);
  assert(v.heartRateValid());
  v.expire(now - 40 + 4999);
  assert(v.heartRateValid());
  v.expire(now - 40 + 5000);
  assert(!v.contact() && !v.heartRateValid() && !v.oxygenValid());

  feed(v, now, 100);
  now += 300; // Lost continuity cannot be combined with the preceding window.
  feed(v, now, 1);
  assert(!v.heartRateValid() && v.samples() == 1);
  v.addSample(262143, 262143, now, calculate);
  assert(v.contact() && !v.heartRateValid() && v.samples() == 0);
  feed(v, now, 100);
  assert(v.heartRateValid());
  candidateO2 = 101;
  feed(v, now, 25);
  assert(!v.oxygenValid());
  candidateHR = 0;
  feed(v, now, 25);
  assert(!v.heartRateValid());
  candidateO2 = 97;
  candidateHR = 72;
  v.reset();
  now = UINT32_MAX - 2000U;
  feed(v, now, 100);
  assert(v.heartRateValid());
  v.expire(now - 40 + 5000);
  assert(!v.heartRateValid());

  assert(vibrationPulseOn(1000, 1000));
  assert(vibrationPulseOn(1499, 1000));
  assert(!vibrationPulseOn(1500, 1000));
  assert(vibrationPulseOn(2000, 1000));
  assert(!vibrationPulseOn(19999, 1000));
  assert(!vibrationPulseOn(499, UINT32_MAX));
  puts("Paired optical windows, validity, contact loss, stale data, gaps, clipping, and vibration timing: PASS");
}
