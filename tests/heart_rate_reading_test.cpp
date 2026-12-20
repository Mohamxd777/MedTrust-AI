#include "../MediTrustBand/HeartRateReading.h"
#include <assert.h>
#include <stdio.h>

static void acquire(HeartRateReading &reading, uint32_t start) {
  reading.update(true, true, start);
  assert(!reading.valid());
  for (uint32_t i = 1; i < 4; ++i) {
    reading.update(true, true, start + i * 800);
    assert(!reading.valid());
    assert(reading.bpm() == 0);
  }
  reading.update(true, true, start + 3200);
  assert(reading.valid());
  assert(reading.bpm() == 75); // Synthetic 800 ms intervals, not a default value.
}

int main() {
  HeartRateReading reading;
  assert(!reading.valid() && reading.bpm() == 0);
  reading.update(true, false, 100);
  assert(!reading.valid());
  acquire(reading, 60000); // Uptime must never be used as the first interval.

  reading.update(true, false, 68199);
  assert(reading.valid());
  reading.update(true, false, 68200);
  assert(!reading.valid() && reading.bpm() == 0); // Exactly five seconds stale.

  acquire(reading, 70000);
  reading.update(false, false, 73201);
  assert(!reading.valid() && reading.bpm() == 0);
  reading.update(true, false, 74000);
  assert(!reading.valid());
  acquire(reading, 75000); // Recontact needs a complete new acquisition.

  reading.update(true, true, 78220); // Duplicate after 20 ms is ignored.
  assert(reading.valid() && reading.bpm() == 75);
  reading.update(true, true, 80700); // Long gap clears old averages.
  assert(!reading.valid());
  reading.reset();
  acquire(reading, 90000);
  // Rapid noise produces no accepted intervals and cannot refresh stale data.
  for (uint32_t now = 93220; now <= 93300; now += 20)
    reading.update(true, true, now);
  reading.update(true, false, 98200);
  assert(!reading.valid());

  reading.reset();
  acquire(reading, UINT32_MAX - 3000U); // Acquisition across millis() wraparound.
  reading.update(true, false, 5199);
  assert(!reading.valid());

  reading.reset();
  reading.update(true, true, 0); // Timestamp zero is a valid first beat.
  for (uint32_t now = 1000; now <= 4000; now += 1000)
    reading.update(true, true, now);
  assert(reading.valid() && reading.bpm() == 60);
  reading.update(true, true, 4500);
  assert(reading.valid() && reading.bpm() == 75); // Rolling average uses real samples.

  puts("Heart-rate acquisition, contact reset, stale data, noise, and timer rollover: PASS");
}
