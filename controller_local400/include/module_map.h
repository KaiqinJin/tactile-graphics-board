#pragma once
#include <stdint.h>
namespace tactile {
inline uint8_t moduleBits(uint32_t coils, unsigned module) {
  uint8_t bits = 0;
  if (module >= 3)
    return 0;
  for (unsigned i = 0; i < 20; ++i)
    if (i % 3 == module && (coils & (1UL << i)))
      bits |= uint8_t(1U << (i / 3));
  return bits;
}
constexpr uint8_t outputRegister(unsigned channel) {
  return uint8_t(0x20 + channel);
}
} // namespace tactile
