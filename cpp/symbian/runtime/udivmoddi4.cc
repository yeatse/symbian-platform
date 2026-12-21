// Unsigned 64-bit division for the ARMv6 profile. compiler-rt's portable
// routine shifts and subtracts in software. ARMv6 guests have a VFP
// double unit: below 2^53 a correctly rounded double quotient is within
// one of the true quotient, so one integer correction step is exact.

#include <cstdint>

#include <absl/base/nullability.h>

extern "C" int __aeabi_idiv0(int);

namespace {

constexpr double kWord = 4294967296.0;

// Exact for value < 2^53.
inline double ToDouble(uint64_t value) {
  return static_cast<double>(static_cast<uint32_t>(value >> 32)) * kWord +
         static_cast<double>(static_cast<uint32_t>(value));
}

// Truncates a non-negative double below 2^53.
inline uint64_t ToInteger(double value) {
  const uint32_t high = static_cast<uint32_t>(value * (1.0 / kWord));
  const uint32_t low =
      static_cast<uint32_t>(value - static_cast<double>(high) * kWord);
  return (static_cast<uint64_t>(high) << 32) | low;
}

// Restoring division from the most significant quotient bit.
uint64_t Restoring(uint64_t a, uint64_t b, uint64_t* absl_nullable rem) {
  const int shift = __builtin_clzll(b) - __builtin_clzll(a);
  uint64_t q = 0;
  b <<= shift;
  for (int i = shift; i >= 0; --i, b >>= 1) {
    q <<= 1;
    if (a >= b) {
      a -= b;
      q |= 1;
    }
  }
  if (rem != nullptr) {
    *rem = a;
  }
  return q;
}

}  // namespace

extern "C" uint64_t __udivmoddi4(uint64_t a, uint64_t b,
                                 uint64_t* absl_nullable rem) {
  if (b == 0) {
    return static_cast<uint64_t>(__aeabi_idiv0(0));
  }
  if (a < b) {
    if (rem != nullptr) {
      *rem = a;
    }
    return 0;
  }
  if ((a >> 53) != 0) {
    return Restoring(a, b, rem);
  }
  uint64_t q = ToInteger(ToDouble(a) / ToDouble(b));
  // |q - a/b| < 1: the remainder is off by at most one divisor.
  uint64_t r = a - q * b;
  if (static_cast<int64_t>(r) < 0) {
    --q;
    r += b;
  } else if (r >= b) {
    ++q;
    r -= b;
  }
  if (rem != nullptr) {
    *rem = r;
  }
  return q;
}
