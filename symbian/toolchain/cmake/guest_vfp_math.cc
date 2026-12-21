// SPDX-License-Identifier: Apache-2.0

#include "guest_vfp_math.h"

#include <bit>
#include <cstdint>

#include <math.h>

#ifdef __SYMBIAN32__
#define ORIGINAL(name) __real_##name
#else
#define ORIGINAL(name) ::name
#endif

namespace {
using std::uint32_t;
constexpr uint32_t kSign = 0x80000000u;
constexpr uint32_t kMinNormal = 0x00800000u;
constexpr uint32_t kInfinity = 0x7f800000u;

inline uint32_t Bits(float x) {
  return std::bit_cast<uint32_t>(x);
}

inline float Float(uint32_t bits) {
  return std::bit_cast<float>(bits);
}

inline uint32_t Magnitude(float x) {
  return Bits(x) & ~kSign;
}

inline float Abs(float x) {
  return Float(Magnitude(x));
}

inline float WithSign(float x, float sign) {
  return Float(Magnitude(x) | (Bits(sign) & kSign));
}

inline bool Normal(uint32_t magnitude) {
  return magnitude - kMinNormal < kInfinity - kMinNormal;
}

// Ordering the bit patterns also distinguishes signed zeros and denormals
// when an application runs with flush-to-zero enabled.
inline uint32_t Ordered(float x) {
  const auto bits = Bits(x);
  return bits & kSign ? ~bits : bits ^ kSign;
}

inline bool Moderate(float x) {
  return Magnitude(x) - Bits(0x1p-60f) <= Bits(0x1p60f) - Bits(0x1p-60f);
}

enum class Rounding { kTrunc, kFloor, kCeil, kNearestAway };

template <Rounding mode>
inline float Integral(float x) {
  const uint32_t bits = Bits(x);
  const uint32_t mag = bits & ~kSign;
  if (mag >= Bits(0x1p23f) || mag == 0) {
    return x;
  }
  const int shift = 150 - static_cast<int>(mag >> 23);
  const uint32_t unit = shift > 23 ? Bits(1.0f) : (1u << shift);
  const uint32_t base = shift > 23 ? 0u : mag & ~(unit - 1);
  bool increment = false;
  if constexpr (mode == Rounding::kFloor) {
    increment = (bits & kSign) && base != mag;
  } else if constexpr (mode == Rounding::kCeil) {
    increment = !(bits & kSign) && base != mag;
  } else if constexpr (mode == Rounding::kNearestAway) {
    increment = shift > 23 ? mag >= Bits(0.5f) : mag - base >= unit / 2;
  }
  return Float((bits & kSign) | (base + (increment ? unit : 0)));
}

// Adding to the biased exponent is exact for normal inputs and outputs.
// Reject out-of-range adjustments before the signed addition.
inline float Scale(float x, int n) {
  const uint32_t mag = Magnitude(x);
  const int exponent = static_cast<int>(mag >> 23);
  if (Normal(mag) && n > -exponent && n < 255 - exponent) {
    return Float(Bits(x) + (static_cast<uint32_t>(n) << 23));
  }
  return ORIGINAL(scalbnf)(x, n);
}
}  // namespace

extern "C" float __wrap_fabsf(float x) {
  return Abs(x);
}

extern "C" float __wrap_copysignf(float x, float y) {
  return WithSign(x, y);
}

extern "C" float __wrap_fminf(float x, float y) {
  if (Magnitude(x) > kInfinity || Magnitude(y) > kInfinity) {
    return ORIGINAL(fminf)(x, y);
  }
  return Ordered(x) < Ordered(y) ? x : y;
}

extern "C" float __wrap_fmaxf(float x, float y) {
  if (Magnitude(x) > kInfinity || Magnitude(y) > kInfinity) {
    return ORIGINAL(fmaxf)(x, y);
  }
  return Ordered(x) > Ordered(y) ? x : y;
}

extern "C" float __wrap_sqrtf(float x) {
  if (Normal(Bits(x))) {
    return __builtin_sqrtf(x);
  }
  return Magnitude(x) == 0 ? x : ORIGINAL(sqrtf)(x);
}

extern "C" float __wrap_hypotf(float x, float y) {
  if (Moderate(x) && Moderate(y)) {
    return __builtin_sqrtf(x * x + y * y);
  }
  return ORIGINAL(hypotf)(x, y);
}

extern "C" float __wrap_truncf(float x) {
  return Integral<Rounding::kTrunc>(x);
}

extern "C" float __wrap_floorf(float x) {
  return Integral<Rounding::kFloor>(x);
}

extern "C" float __wrap_ceilf(float x) {
  return Integral<Rounding::kCeil>(x);
}

extern "C" float __wrap_roundf(float x) {
  return Integral<Rounding::kNearestAway>(x);
}

extern "C" long __wrap_lroundf(float x) {
  if (Magnitude(x) >= Bits(0x1p31f)) {
    return ORIGINAL(lroundf)(x);
  }
  return static_cast<long>(Integral<Rounding::kNearestAway>(x));
}

extern "C" float __wrap_modff(float x, float* absl_nonnull integral) {
  const auto mag = Magnitude(x);
  if (mag >= kInfinity) {
    return ORIGINAL(modff)(x, integral);
  }
  const float whole = Integral<Rounding::kTrunc>(x);
  *integral = whole;
  if (mag < Bits(1.0f)) {
    return x;
  }
  return WithSign(x - whole, x);
}

extern "C" float __wrap_frexpf(float x, int* absl_nonnull exponent) {
  const auto mag = Magnitude(x);
  if (!Normal(mag)) {
    return ORIGINAL(frexpf)(x, exponent);
  }
  *exponent = static_cast<int>(mag >> 23) - 126;
  return Float((Bits(x) & 0x807fffffu) | Bits(0.5f));
}

extern "C" float __wrap_scalbnf(float x, int n) {
  return Scale(x, n);
}

extern "C" float __wrap_ldexpf(float x, int n) {
  return Scale(x, n);
}

extern "C" int __wrap_ilogbf(float x) {
  return Normal(Magnitude(x)) ? static_cast<int>(Magnitude(x) >> 23) - 127
                              : ORIGINAL(ilogbf)(x);
}

extern "C" float __wrap_logbf(float x) {
  return Normal(Magnitude(x))
             ? static_cast<float>(static_cast<int>(Magnitude(x) >> 23) - 127)
             : ORIGINAL(logbf)(x);
}

extern "C" float __wrap_nextafterf(float x, float toward) {
  if (Normal(Magnitude(x)) && Magnitude(toward) <= kInfinity) {
    if (Bits(x) == Bits(toward)) {
      return x;
    }
    const bool increment =
        (Ordered(x) < Ordered(toward)) != ((Bits(x) & kSign) != 0);
    const float next = Float(Bits(x) + (increment ? 1u : -1u));
    if (Normal(Magnitude(next))) {
      return next;
    }
  }
  return ORIGINAL(nextafterf)(x, toward);
}

extern "C" float __wrap_fmodf(float x, float y) {
  const auto a = Magnitude(x), b = Magnitude(y);
  if (a < kInfinity && b <= kInfinity && b != 0) {
    if (a < b) {
      return x;
    }
    if (a == b) {
      return WithSign(0.0f, x);
    }
    // A single subtraction is exact in this range. Avoid subnormal
    // remainders on flush-to-zero devices.
    if (b >= Bits(0x1p-102f) && a < b + kMinNormal) {
      return WithSign(Abs(x) - Abs(y), x);
    }
  }
  return ORIGINAL(fmodf)(x, y);
}

namespace {
// Polynomial coefficients below interpolate the indicated residuals at
// Chebyshev nodes. Keep the evaluation order and single-precision rounding.
inline float LogResidual(float r) {
  // (log1p(r) - r) / r^2 on [-1/3, 1/3].
  float p = 0.11612164612f;
  p = -0.12726289083f + r * p;
  p = 0.108532879f + r * p;
  p = -0.12221359181f + r * p;
  p = 0.14296178997f + r * p;
  p = -0.16677973663f + r * p;
  p = 0.19999853166f + r * p;
  p = -0.24999841364f + r * p;
  p = 0.3333333366f + r * p;
  p = -0.50000000353f + r * p;
  return r * (r * p);
}

constexpr float kLn2High = 0x1.62e8p-1f;
constexpr float kLn2Low = -0.000029088971304690583f;

template <bool base10>
inline float LogNormal(float x) {
  const int k = (static_cast<int>(Bits(x)) - 0x3f2aaaab) >> 23;
  const float r = Float(Bits(x) - (static_cast<uint32_t>(k) << 23)) - 1.0f;
  const float exponent = static_cast<float>(k);
  const float tail = LogResidual(r);
  // Split log(2) so the product of its high part with k is exact.
  if constexpr (base10) {
    const float a = exponent * 0x1.344p-2f;
    const float hi = a + 0.5f * r;
    const float correction = (a - hi) + 0.5f * r;
    return hi + (correction + exponent * 4.605038981195214e-6f +
                 (tail * 0.4342944819032518f - r * 0.06570551809674817f));
  }
  const float a = exponent * kLn2High;
  const float hi = a + r;
  const float correction = (a - hi) + r;
  return hi + (correction + exponent * kLn2Low + tail);
}

inline int Nearest(float x) {
  return static_cast<int>(x + WithSign(0.5f, x));
}

// For a positive normal result, adjust the exponent field directly.
// Callers bound the range so this also works for n == 128 with a factor < 1.
inline float AdjustExponent(float value, int n) {
  return Float(Bits(value) + (static_cast<uint32_t>(n) << 23));
}

inline float Exp2Normal(float x) {
  const int n = Nearest(x);
  const float r = x - static_cast<float>(n);
  // (2^r - 1) / r on [-0.5, 0.5].
  float p = 1.5297323761e-5f;
  p = 0.00015461444699f + r * p;
  p = 0.0013333502386f + r * p;
  p = 0.0096180566785f + r * p;
  p = 0.055504108839f + r * p;
  p = 0.24022650922f + r * p;
  p = 0.69314718056f + r * p;
  return AdjustExponent(1.0f + r * p, n);
}

template <bool minus_one>
inline float ExpNormal(float x) {
  const int n = Nearest(x * 1.4426950408889634f);
  const float k = static_cast<float>(n);
  const float r = (x - k * kLn2High) - k * kLn2Low;
  // (exp(r) - 1 - r) / r^2 on [-ln(2)/2, ln(2)/2].
  float p = 0.00019891103421f;
  p = 0.0013933751388f + r * p;
  p = 0.0083333108239f + r * p;
  p = 0.041666464011f + r * p;
  p = 0.16666666682f + r * p;
  p = 0.50000000136f + r * p;
  const float t = r + r * (r * p);
  if constexpr (minus_one) {
    if (n == 0) {
      return t;
    }
    if (n >= -23 && n <= 24) {
      return AdjustExponent(1.0f, n) * ((1.0f - AdjustExponent(1.0f, -n)) + t);
    }
    return AdjustExponent(1.0f + t, n) - 1.0f;
  }
  return AdjustExponent(1.0f + t, n);
}
}  // namespace

extern "C" float __wrap_logf(float x) {
  return Normal(Bits(x)) ? LogNormal<false>(x) : ORIGINAL(logf)(x);
}

extern "C" float __wrap_log10f(float x) {
  return Normal(Bits(x)) ? LogNormal<true>(x) : ORIGINAL(log10f)(x);
}

extern "C" float __wrap_log1pf(float x) {
  if (Magnitude(x) < Bits(0x1p-24f)) {
    return x;
  }
  return Magnitude(x) <= Bits(1.f / 3.f) ? x + LogResidual(x)
                                         : ORIGINAL(log1pf)(x);
}

extern "C" float __wrap_exp2f(float x) {
  return x >= -126.0f && x < 128.0f ? Exp2Normal(x) : ORIGINAL(exp2f)(x);
}

extern "C" float __wrap_expf(float x) {
  return Magnitude(x) <= Bits(87.0f) ? ExpNormal<false>(x) : ORIGINAL(expf)(x);
}

extern "C" float __wrap_expm1f(float x) {
  if (Magnitude(x) < Bits(0x1p-24f)) {
    return x;
  }
  return Magnitude(x) <= Bits(87.0f) ? ExpNormal<true>(x) : ORIGINAL(expm1f)(x);
}

extern "C" float __wrap_powf(float x, float y) {
  // Avoid compounding log/exp rounding errors for general powers.
  if (Bits(x) == Bits(2.0f) && y >= -126.0f && y < 128.0f) {
    return Exp2Normal(y);
  }
  if (Normal(Bits(x)) && y == 0.5f) {
    return __builtin_sqrtf(x);
  }
  if (Moderate(x)) {
    if (y == 2.0f) {
      return x * x;
    }
    if (y == -1.0f) {
      return 1.0f / x;
    }
    if (y == 1.0f) {
      return x;
    }
  }
  return ORIGINAL(powf)(x, y);
}

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfPi = 1.57079632679489661923f;
constexpr float kQuarterPi = 0.78539816339744830962f;
constexpr float kHalfPiTail = -4.37113900018624283e-8f;

// Small-angle kernels interpolate the residual after removing the linear
// term (the constant for cosine) as a polynomial in r^2, |r| <= pi/4.
inline float SinSmall(float r, float tail) {
  const float z = r * r;
  float p = 2.724935598e-6f;
  p = -0.00019840082337f + z * p;
  p = 0.0083333318666f + z * p;
  p = -0.16666666664f + z * p;
  return r + (tail + r * (z * p));
}

inline float CosSmall(float r) {
  const float z = r * r;
  float p = -2.7236546937e-7f;
  p = 2.4799855777e-5f + z * p;
  p = -0.001388888507f + z * p;
  p = 0.041666666637f + z * p;
  p = -0.5f + z * p;
  return 1.0f + z * p;
}

inline float TanSmall(float r, float tail) {
  const float z = r * r;
  float p = 0.0017933841886f;
  p = -8.2475604056e-6f + z * p;
  p = 0.0044317376335f + z * p;
  p = 0.0086067901378f + z * p;
  p = 0.021911156083f + z * p;
  p = 0.053964971934f + z * p;
  p = 0.13333343089f + z * p;
  p = 0.33333333286f + z * p;
  return r + (tail + r * (z * p));
}

struct ReducedAngle {
  float r;
  float tail;
};

inline ReducedAngle ReduceAngle(float x, int quadrant) {
  // The first two products are exact for the bounded quadrant index.
  const float n = static_cast<float>(quadrant);
  const float hi = x - n * 0x1.922p0f;
  const float mid = n * 0x1.2aep-18f;
  const float r = hi + mid;
  return {r, ((hi - r) + mid) + n * 8.705515695504166e-10f};
}

template <bool cosine>
inline float SinCos(float x) {
  if (Magnitude(x) < Bits(0x1p-12f)) {
    return cosine ? 1.0f : x;
  }
  const int n = Nearest(x * 0.63661977236758134f);
  const auto [r, tail] = ReduceAngle(x, n);
  const auto quadrant = static_cast<unsigned>(n + int(cosine));
  const float value = (quadrant & 1) ? CosSmall(r + tail) : SinSmall(r, tail);
  return (quadrant & 2) ? -value : value;
}

inline float AtanSmall(float x) {
  // (atan(x) - x) / x^3 on |x| <= tan(pi/8).
  const float z = x * x;
  float p = 0.050431357064f;
  p = -0.086227349469f + z * p;
  p = 0.11071104388f + z * p;
  p = -0.14284137113f + z * p;
  p = 0.19999976997f + z * p;
  p = -0.33333333278f + z * p;
  return x + x * (z * p);
}

inline float AcuteAngle(float y, float x) {
  const float a = y < x ? y : x;
  const float b = y < x ? x : y;
  if (a > b * 0.414213562373095f) {
    return kQuarterPi + (0.5f * kHalfPiTail + AtanSmall((y - x) / (y + x)));
  }
  const float angle = AtanSmall(a / b);
  return y > x ? kHalfPi + (kHalfPiTail - angle) : angle;
}

inline float AsinSmall(float x) {
  // (asin(x) - x) / x^3 on |x| <= 0.5.
  const float z = x * x;
  float p = 0.030974540371f;
  p = 0.010574415517f + z * p;
  p = 0.023611817009f + z * p;
  p = 0.030269138729f + z * p;
  p = 0.044647663888f + z * p;
  p = 0.074999924044f + z * p;
  p = 0.16666666686f + z * p;
  return x + x * (z * p);
}
}  // namespace

extern "C" float __wrap_sinf(float x) {
  return Magnitude(x) <= Bits(128.0f) ? SinCos<false>(x) : ORIGINAL(sinf)(x);
}

extern "C" float __wrap_cosf(float x) {
  return Magnitude(x) <= Bits(128.0f) ? SinCos<true>(x) : ORIGINAL(cosf)(x);
}

extern "C" float __wrap_tanf(float x) {
  if (Magnitude(x) > Bits(128.0f)) {
    return ORIGINAL(tanf)(x);
  }
  if (Magnitude(x) < Bits(0x1p-13f)) {
    return x;
  }
  const int n = Nearest(x * 0.63661977236758134f);
  const auto [r, tail] = ReduceAngle(x, n);
  const float t = TanSmall(r, tail);
  return (n & 1) ? -1.0f / t : t;
}

extern "C" float __wrap_atanf(float x) {
  if (Magnitude(x) < Bits(0x1p-13f)) {
    return x;
  }
  if (Magnitude(x) >= Bits(0x1p26f)) {
    return Magnitude(x) > kInfinity ? ORIGINAL(atanf)(x) : WithSign(kHalfPi, x);
  }
  return WithSign(AcuteAngle(Abs(x), 1.0f), x);
}

extern "C" float __wrap_atan2f(float y, float x) {
  if (!Moderate(y) || !Moderate(x)) {
    return ORIGINAL(atan2f)(y, x);
  }
  const float a = AcuteAngle(Abs(y), Abs(x));
  return WithSign(x < 0.0f ? kPi + (2.0f * kHalfPiTail - a) : a, y);
}

extern "C" float __wrap_asinf(float x) {
  if (Magnitude(x) < Bits(0x1p-13f)) {
    return x;
  }
  if (Magnitude(x) > Bits(1.0f)) {
    return ORIGINAL(asinf)(x);
  }
  if (Abs(x) <= 0.5f) {
    return AsinSmall(x);
  }
  const float a = AsinSmall(__builtin_sqrtf(0.5f * (1.0f - Abs(x))));
  return WithSign(kHalfPi + (kHalfPiTail - 2.0f * a), x);
}

extern "C" float __wrap_acosf(float x) {
  if (Magnitude(x) > Bits(1.0f)) {
    return ORIGINAL(acosf)(x);
  }
  if (Abs(x) <= 0.5f) {
    return kHalfPi + (kHalfPiTail - AsinSmall(x));
  }
  const float a = 2.0f * AsinSmall(__builtin_sqrtf(0.5f * (1.0f - Abs(x))));
  return x > 0.0f ? a : kPi + (2.0f * kHalfPiTail - a);
}

extern "C" float __wrap_tanhf(float x) {
  if (Magnitude(x) < Bits(0x1p-13f)) {
    return x;
  }
  if (Magnitude(x) > kInfinity) {
    return ORIGINAL(tanhf)(x);
  }
  if (Abs(x) >= 10.0f) {
    return WithSign(1.0f, x);
  }
  if (Abs(x) > 1.0f) {
    return WithSign(1.0f - 2.0f / (ExpNormal<false>(2.0f * Abs(x)) + 1.0f), x);
  }
  // (tanh(x) - x) / x^3 on |x| <= 1.
  const float z = x * x;
  float p = -4.8467111959e-5f;
  p = 0.0003376898103f + z * p;
  p = -0.0012421574963f + z * p;
  p = 0.0034783864896f + z * p;
  p = -0.0088262503439f + z * p;
  p = 0.021862575382f + z * p;
  p = -0.053967596691f + z * p;
  p = 0.13333330899f + z * p;
  p = -0.33333333318f + z * p;
  return x + x * (z * p);
}

#undef ORIGINAL
