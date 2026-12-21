// SPDX-License-Identifier: Apache-2.0

#include "guest_log2f.h"

#include <bit>
#include <cstdint>

#include <math.h>

extern "C" float log2f(float value) {
  const auto bits = std::bit_cast<std::uint32_t>(value);
  if (bits == 0 || bits >= 0x7f800000u) {
    // Preserve OpenC's pole/domain handling and NaN propagation.
    return ::logf(value);
  }
  return symbian::runtime::Log2Positive(value);
}
