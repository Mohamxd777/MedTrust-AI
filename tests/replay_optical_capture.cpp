#include "../MediTrustBand/OpticalVitals.h"
#include "spo2_algorithm.h"
#include <fstream>
#include <string>
#include <stdio.h>

int main(int argc, char **argv) {
  if (argc != 2) return 2;
  std::ifstream input(argv[1]);
  if (!input) return 3;
  OpticalVitals reading;
  std::string line;
  uint32_t redSum = 0, irSum = 0;
  unsigned previousIndex = 0;
  unsigned grouped = 0, windows = 0, acceptedHR = 0, acceptedO2 = 0;
  while (std::getline(input, line)) {
    unsigned index, now, red, ir;
    if (sscanf(line.c_str(), "SAMPLE,%u,%u,%u,%u", &index, &now, &red, &ir) != 4) continue;
    if (previousIndex && index != previousIndex + 1) {
      reading.reset();
      redSum = irSum = grouped = 0;
    }
    previousIndex = index;
    redSum += red;
    irSum += ir;
    if (++grouped == 4) {
      const bool completing = reading.samples() == 99;
      reading.addSample(redSum / 4, irSum / 4, now, maxim_heart_rate_and_oxygen_saturation);
      redSum = irSum = grouped = 0;
      if (completing && reading.samples() == 75) {
        ++windows;
        acceptedHR += reading.heartRateValid();
        acceptedO2 += reading.oxygenValid();
        if (reading.heartRateValid())
          printf("Accepted window: HR=%d O2=%d q=%.3f r=%.3f\n", reading.heartRate(),
              reading.oxygen(), reading.quality().periodicity, reading.quality().channelCorrelation);
      }
    }
  }
  printf("Windows=%u acceptedHR=%u acceptedO2=%u; last q=%.3f r=%.3f\n",
      windows, acceptedHR, acceptedO2, reading.quality().periodicity, reading.quality().channelCorrelation);
}
