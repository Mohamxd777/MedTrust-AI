#pragma once
#include <stdint.h>

inline bool vibrationPulseOn(uint32_t now, uint32_t started) {
  return ((static_cast<uint32_t>(now - started) / 500U) % 2U) == 0;
}
