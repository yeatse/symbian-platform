// SPDX-License-Identifier: Apache-2.0

#ifndef SYMBIAN_GUEST_VFP_MATH_H_
#define SYMBIAN_GUEST_VFP_MATH_H_

#include <absl/base/nullability.h>

// lld's --wrap redirects references to the wrapper. The __real_ aliases
// retain the original OpenC entry points for exceptional and slow paths.
extern "C" {
#ifdef __SYMBIAN32__
#define SYMBIAN_MATH_ENTRY(type, name, args) \
  type __real_##name args;                   \
  type __wrap_##name args
#else
#define SYMBIAN_MATH_ENTRY(type, name, args) type __wrap_##name args
#endif

SYMBIAN_MATH_ENTRY(float, fabsf, (float));
SYMBIAN_MATH_ENTRY(float, copysignf, (float, float));
SYMBIAN_MATH_ENTRY(float, fminf, (float, float));
SYMBIAN_MATH_ENTRY(float, fmaxf, (float, float));
SYMBIAN_MATH_ENTRY(float, sqrtf, (float));
SYMBIAN_MATH_ENTRY(float, hypotf, (float, float));
SYMBIAN_MATH_ENTRY(float, truncf, (float));
SYMBIAN_MATH_ENTRY(float, floorf, (float));
SYMBIAN_MATH_ENTRY(float, ceilf, (float));
SYMBIAN_MATH_ENTRY(float, roundf, (float));
SYMBIAN_MATH_ENTRY(long, lroundf, (float));
SYMBIAN_MATH_ENTRY(float, modff, (float, float* absl_nonnull));
SYMBIAN_MATH_ENTRY(float, frexpf, (float, int* absl_nonnull));
SYMBIAN_MATH_ENTRY(float, scalbnf, (float, int));
SYMBIAN_MATH_ENTRY(float, ldexpf, (float, int));
SYMBIAN_MATH_ENTRY(int, ilogbf, (float));
SYMBIAN_MATH_ENTRY(float, logbf, (float));
SYMBIAN_MATH_ENTRY(float, nextafterf, (float, float));
SYMBIAN_MATH_ENTRY(float, fmodf, (float, float));
SYMBIAN_MATH_ENTRY(float, logf, (float));
SYMBIAN_MATH_ENTRY(float, log10f, (float));
SYMBIAN_MATH_ENTRY(float, log1pf, (float));
SYMBIAN_MATH_ENTRY(float, exp2f, (float));
SYMBIAN_MATH_ENTRY(float, expf, (float));
SYMBIAN_MATH_ENTRY(float, expm1f, (float));
SYMBIAN_MATH_ENTRY(float, powf, (float, float));
SYMBIAN_MATH_ENTRY(float, sinf, (float));
SYMBIAN_MATH_ENTRY(float, cosf, (float));
SYMBIAN_MATH_ENTRY(float, tanf, (float));
SYMBIAN_MATH_ENTRY(float, atanf, (float));
SYMBIAN_MATH_ENTRY(float, atan2f, (float, float));
SYMBIAN_MATH_ENTRY(float, asinf, (float));
SYMBIAN_MATH_ENTRY(float, acosf, (float));
SYMBIAN_MATH_ENTRY(float, tanhf, (float));
#undef SYMBIAN_MATH_ENTRY
}

#endif  // SYMBIAN_GUEST_VFP_MATH_H_
