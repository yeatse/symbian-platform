// SPDX-License-Identifier: Apache-2.0

#ifndef SYMBIAN_GUEST_LOG2F_H_
#define SYMBIAN_GUEST_LOG2F_H_

#include <bit>
#include <cstdint>

namespace symbian::runtime {

// The caller excludes zero, negative and non-finite inputs. Normalize with
// integer shifts so VFP flush-to-zero cannot lose subnormal inputs.
inline float Log2Positive(float x) {
  auto bits = std::bit_cast<std::uint32_t>(x);
  int offset = 0;
  if (bits < 0x00800000u) {
    const int shift = std::countl_zero(bits) - 8;
    bits <<= shift;
    offset = -shift;
  }

  // x = 2^(k + offset) * (1 + r), with 2/3 <= 1 + r < 4/3.
  const int k = (static_cast<int>(bits) - 0x3f2aaaab) >> 23;
  const float r =
      std::bit_cast<float>(bits - (static_cast<std::uint32_t>(k) << 23)) - 1.0f;

  // Interpolate (log2(1+r) - r*log2(e))/r^2 at ten Chebyshev nodes
  // on [-1/3, 1/3]. Split off 2*r to keep the leading product exact.
  float p = 0.167528121532f;
  p = -0.183601541261f + r * p;
  p = 0.156579846695f + r * p;
  p = -0.176316942893f + r * p;
  p = 0.206250265395f + r * p;
  p = -0.240612298955f + r * p;
  p = 0.288536889812f + r * p;
  p = -0.360671471595f + r * p;
  p = 0.48089835168f + r * p;
  p = -0.72134752554f + r * p;
  return (static_cast<float>(k + offset) + 2.0f * r) +
         r * (-0.5573049591110366f + r * p);
}

}  // namespace symbian::runtime

#endif  // SYMBIAN_GUEST_LOG2F_H_
