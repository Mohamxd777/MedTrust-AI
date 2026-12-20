#pragma once
#include <stdint.h>
#include <math.h>

struct OpticalSignalQuality {
  float periodicity = 0;
  float channelCorrelation = 0;
  float peakProminence = 0;
  bool acceptable() const {
    return periodicity >= 0.65f && channelCorrelation >= 0.75f && peakProminence >= 0.20f;
  }
};

inline void detrendOptical(const uint32_t *input, float *output, int count) {
  const float middle = (count - 1) * 0.5f;
  double mean = 0, covariance = 0, variance = 0;
  for (int i = 0; i < count; ++i) mean += input[i];
  mean /= count;
  for (int i = 0; i < count; ++i) {
    const double position = i - middle;
    covariance += position * (input[i] - mean);
    variance += position * position;
  }
  const double slope = variance ? covariance / variance : 0;
  for (int i = 0; i < count; ++i)
    output[i] = input[i] - mean - slope * (i - middle);
}

inline float opticalCorrelation(const float *a, const float *b, int count) {
  double sumA = 0, sumB = 0, aa = 0, bb = 0, ab = 0;
  for (int i = 0; i < count; ++i) {
    sumA += a[i]; sumB += b[i];
    aa += a[i] * a[i]; bb += b[i] * b[i]; ab += a[i] * b[i];
  }
  aa -= sumA * sumA / count;
  bb -= sumB * sumB / count;
  ab -= sumA * sumB / count;
  if (aa <= 1 || bb <= 1) return 0;
  return ab / sqrt(aa * bb);
}

inline OpticalSignalQuality assessOpticalSignal(const uint32_t *ir, const uint32_t *red,
                                                int count, int heartRate) {
  OpticalSignalQuality quality;
  if (count != 100 || heartRate <= 30 || heartRate >= 220) return quality;
  float x[100], y[100];
  detrendOptical(ir, x, count);
  detrendOptical(red, y, count);
  quality.channelCorrelation = opticalCorrelation(x, y, count);
  float correlations[51] = {};
  for (int lag = 1; lag <= 50; ++lag)
    correlations[lag] = opticalCorrelation(x, x + lag, count - lag);
  const int expectedLag = static_cast<int>(1500.0f / heartRate + 0.5f); // 25 samples/s.
  for (int lag = expectedLag - 1; lag <= expectedLag + 1; ++lag) {
    if (lag < 2 || lag >= count / 2) continue;
    const float correlation = correlations[lag];
    if (correlation > quality.periodicity) quality.periodicity = correlation;
    // Slow baseline drift is also highly correlated with itself at short lags.
    // Require a genuine local correlation peak after an intervening trough.
    if (correlation > correlations[lag - 1] && correlation >= correlations[lag + 1]) {
      float trough = 1;
      for (int preceding = 2; preceding <= lag - 2; ++preceding)
        if (correlations[preceding] < trough) trough = correlations[preceding];
      const float prominence = correlation - trough;
      if (prominence > quality.peakProminence) quality.peakProminence = prominence;
    }
  }
  return quality;
}
