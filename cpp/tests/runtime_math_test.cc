// Copyright 2026 The Symbian SDK Authors.
// Licensed under the Apache License, Version 2.0.

#include <bit>
#include <cstdint>
#include <limits>
#include <random>

#include <cmath>
#include <gtest/gtest.h>

#include "guest_log2f.h"
#include "guest_vfp_math.h"
#include "symbian/runtime/math_legacy.h"

namespace {

TEST(RuntimeMathTest, VfpLog2ExactPowersAndReductionBoundaries) {
  for (int e = -149; e <= 127; ++e) {
    const float power = std::ldexp(1.0f, e);
    EXPECT_EQ(symbian::runtime::Log2Positive(power), e);
  }
  for (std::uint32_t exponent = 0; exponent < 255; ++exponent) {
    for (const auto fraction : {1u, 2u, 0x2aaaaau, 0x2aaaabu, 0x2aaaacu,
                                0x400000u, 0x7ffffeu, 0x7fffffu}) {
      const float x = std::bit_cast<float>((exponent << 23) | fraction);
      const float reference =
          static_cast<float>(std::log2(static_cast<double>(x)));
      const float actual = symbian::runtime::Log2Positive(x);
      EXPECT_LE(std::abs(std::bit_cast<std::int32_t>(actual) -
                         std::bit_cast<std::int32_t>(reference)),
                1)
          << x;
    }
  }
}

void CheckDistance(float actual, double expected, int limit) {
  const float reference = static_cast<float>(expected);
  if (std::isnan(reference)) {
    EXPECT_TRUE(std::isnan(actual));
    return;
  }
  EXPECT_EQ(std::signbit(actual), std::signbit(reference));
  const auto a = std::bit_cast<std::uint32_t>(actual);
  const auto b = std::bit_cast<std::uint32_t>(reference);
  EXPECT_LE(std::abs(static_cast<std::int64_t>(a) - b), limit)
      << actual << " vs " << expected;
}

TEST(RuntimeMathTest, VfpExactOperations) {
  std::mt19937 rng(808);
  for (int i = 0; i < 20000; ++i) {
    const auto x = std::bit_cast<float>(static_cast<std::uint32_t>(rng()));
    const auto y = std::bit_cast<float>(static_cast<std::uint32_t>(rng()));
    if (!std::isfinite(x) || !std::isfinite(y)) {
      continue;
    }
    const int shift = static_cast<int>(rng() % 512) - 256;
    CheckDistance(__wrap_ceilf(x), std::ceil(x), 0);
    CheckDistance(__wrap_floorf(x), std::floor(x), 0);
    CheckDistance(__wrap_truncf(x), std::trunc(x), 0);
    CheckDistance(__wrap_roundf(x), std::round(x), 0);
    if (std::abs(x) < 0x1p31f) {
      EXPECT_EQ(__wrap_lroundf(x), std::lround(x));
    }
    CheckDistance(__wrap_fabsf(x), std::fabs(x), 0);
    CheckDistance(__wrap_copysignf(x, y), std::copysign(x, y), 0);
    CheckDistance(__wrap_fminf(x, y), std::fmin(x, y), 0);
    CheckDistance(__wrap_fmaxf(x, y), std::fmax(x, y), 0);
    CheckDistance(__wrap_fmodf(x, y), std::fmod(x, y), 0);
    CheckDistance(__wrap_nextafterf(x, y), std::nextafter(x, y), 0);
    CheckDistance(__wrap_ldexpf(x, shift), std::ldexp(x, shift), 0);
    CheckDistance(__wrap_scalbnf(x, shift), std::scalbn(x, shift), 0);
    int a = 0, b = 0;
    float p = 0, q = 0;
    CheckDistance(__wrap_frexpf(x, &a), std::frexp(x, &b), 0);
    EXPECT_EQ(a, b);
    CheckDistance(__wrap_modff(x, &p), std::modf(x, &q), 0);
    CheckDistance(p, q, 0);
    if (x != 0.f) {
      EXPECT_EQ(__wrap_ilogbf(x), std::ilogb(x));
      CheckDistance(__wrap_logbf(x), std::logb(x), 0);
    }
    CheckDistance(__wrap_sqrtf(std::abs(x)), std::sqrt(std::abs(x)), 0);
  }
}

TEST(RuntimeMathTest, VfpTranscendentals) {
  std::mt19937 rng(2301);
  std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
  for (int i = 0; i < 25000; ++i) {
    const double x = unit(rng);
    const double y = unit(rng);
    const double a = x * 128;
    // Round the input once before computing both sides of the comparison.
    const double b = std::ldexp(static_cast<float>(1.0 + y * 0.5),
                                static_cast<int>(rng() % 240) - 120);
    CheckDistance(__wrap_logf(b), std::log(b), 1);
    CheckDistance(__wrap_log10f(b), std::log10(b), 1);
    CheckDistance(__wrap_log1pf(x), std::log1p(x), 1);
    CheckDistance(__wrap_exp2f(a), std::exp2(a), 1);
    CheckDistance(__wrap_expf(x * 64), std::exp(x * 64), 1);
    CheckDistance(__wrap_expm1f(x * 64), std::expm1(x * 64), 2);
    CheckDistance(__wrap_powf(2.f, a), std::exp2(a), 1);
    CheckDistance(__wrap_powf(b, 2.f), b * b, 1);
    CheckDistance(__wrap_powf(b, 0.5f), std::sqrt(b), 1);
    CheckDistance(__wrap_powf(b, -1.f), 1.0 / b, 1);
    CheckDistance(__wrap_sinf(a), std::sin(a), 2);
    CheckDistance(__wrap_cosf(a), std::cos(a), 2);
    CheckDistance(__wrap_tanf(a), std::tan(a), 2);
    CheckDistance(__wrap_asinf(x), std::asin(x), 2);
    CheckDistance(__wrap_acosf(x), std::acos(x), 2);
    CheckDistance(__wrap_atanf(a), std::atan(a), 2);
    CheckDistance(__wrap_atan2f(y, x), std::atan2(y, x), 2);
    CheckDistance(__wrap_hypotf(x, y), std::hypot(x, y), 1);
    CheckDistance(__wrap_tanhf(x * 8), std::tanh(x * 8), 1);
  }
}

TEST(RuntimeMathTest, VfpExceptionalInputsAndQuadrants) {
  constexpr float inf = std::numeric_limits<float>::infinity();
  constexpr float nan = std::numeric_limits<float>::quiet_NaN();
  constexpr float tiny = std::numeric_limits<float>::denorm_min();
  for (float x : {-0.f, 0.f, tiny, -tiny, -inf, inf, nan, 0.5f, -0.5f, 1.f,
                  -1.f, 128.f, 129.f}) {
    CheckDistance(__wrap_sqrtf(x), std::sqrt(x), 0);
    CheckDistance(__wrap_logf(x), std::log(x), 1);
    CheckDistance(__wrap_sinf(x), std::sin(x), 2);
    CheckDistance(__wrap_ceilf(x), std::ceil(x), 0);
    CheckDistance(__wrap_floorf(x), std::floor(x), 0);
    CheckDistance(__wrap_exp2f(x), std::exp2(x), 1);
    CheckDistance(__wrap_asinf(x), std::asin(x), 2);
    for (float y : {-0.f, 0.f, -inf, inf, nan, 1.f, -1.f}) {
      CheckDistance(__wrap_atan2f(y, x), std::atan2(y, x), 2);
    }
  }
  EXPECT_TRUE(std::signbit(__wrap_fminf(0.f, -0.f)));
  EXPECT_FALSE(std::signbit(__wrap_fmaxf(-0.f, 0.f)));
  EXPECT_EQ(__wrap_fminf(nan, 2.f), 2.f);
  EXPECT_EQ(__wrap_fmaxf(2.f, nan), 2.f);
}

TEST(RuntimeMathTest, MatchesCommonFiniteOperations) {
  std::mt19937_64 random(0x808);
  for (int sample = 0; sample < 100000; ++sample) {
    const double value =
        std::bit_cast<double>(random() & 0x7fffffffffffffffULL);
    const float small =
        std::bit_cast<float>(static_cast<std::uint32_t>(random()));
    const float toward =
        std::bit_cast<float>(static_cast<std::uint32_t>(random()));
    const int exponent = static_cast<int>(random() % 201) - 100;
    if (std::isfinite(value)) {
      int actual_exponent = 0;
      int expected_exponent = 0;
      EXPECT_EQ(
          std::bit_cast<std::uint64_t>(
              symbian::runtime::math::Frexp(value, &actual_exponent)),
          std::bit_cast<std::uint64_t>(std::frexp(value, &expected_exponent)));
      EXPECT_EQ(actual_exponent, expected_exponent);
      EXPECT_EQ(std::bit_cast<std::uint64_t>(
                    symbian::runtime::math::Ldexp(value, exponent)),
                std::bit_cast<std::uint64_t>(std::ldexp(value, exponent)));
      double actual_integral = 0;
      double expected_integral = 0;
      EXPECT_EQ(
          std::bit_cast<std::uint64_t>(
              symbian::runtime::math::Modf(value, &actual_integral)),
          std::bit_cast<std::uint64_t>(std::modf(value, &expected_integral)));
      EXPECT_EQ(std::bit_cast<std::uint64_t>(actual_integral),
                std::bit_cast<std::uint64_t>(expected_integral));
      EXPECT_EQ(
          std::bit_cast<std::uint64_t>(symbian::runtime::math::Round(value)),
          std::bit_cast<std::uint64_t>(std::round(value)));
    }
    if (std::isfinite(small)) {
      EXPECT_EQ(
          std::bit_cast<std::uint32_t>(symbian::runtime::math::Ceil(small)),
          std::bit_cast<std::uint32_t>(std::ceil(small)));
      EXPECT_EQ(std::bit_cast<std::uint32_t>(
                    symbian::runtime::math::Scalbn(small, exponent)),
                std::bit_cast<std::uint32_t>(std::scalbn(small, exponent)));
    }
    if (std::isfinite(small) && std::isfinite(toward)) {
      EXPECT_EQ(std::bit_cast<std::uint32_t>(
                    symbian::runtime::math::Nextafter(small, toward)),
                std::bit_cast<std::uint32_t>(std::nextafter(small, toward)));
    }
  }
}

TEST(RuntimeMathTest, RoundsSubnormalTiesToEven) {
  constexpr double kSmallest = std::numeric_limits<double>::denorm_min();
  EXPECT_EQ(symbian::runtime::math::Ldexp(3.0, -1075), 2.0 * kSmallest);
  EXPECT_EQ(symbian::runtime::math::Ldexp(1.0, -1075), 0.0);
  constexpr float kSmallestFloat = std::numeric_limits<float>::denorm_min();
  EXPECT_EQ(symbian::runtime::math::Scalbn(3.0f, -150), 2.0f * kSmallestFloat);
  EXPECT_EQ(symbian::runtime::math::Scalbn(1.0f, -150), 0.0f);
  EXPECT_TRUE(std::signbit(symbian::runtime::math::Ceil(-0.25f)));
  EXPECT_TRUE(std::signbit(symbian::runtime::math::Round(-0.25)));
}

}  // namespace
