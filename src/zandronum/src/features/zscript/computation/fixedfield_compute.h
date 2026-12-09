// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The conversions the fixed-point and BAM field instructions make between the engine's integers and the doubles a script sees.
#pragma once

#include <cmath>
#include <cstdint>
#include "features/fixed64/computation/xsround_compute.h"

#if defined(_M_X64) || defined(__x86_64__)
#include <emmintrin.h>
#endif

namespace zs {

// [rc4l] A fixed_t's 48.16 bits as a double of map units.
inline double ComputeDoubleFromFixed(int64_t raw)
{
	return double(raw) / 65536.0;
}

// [rc4l] A double of map units as a fixed_t's 48.16 bits, rounded to nearest with ties to even; NaN is 0 and values beyond the range clamp.
inline int64_t ComputeFixedFromDouble(double value)
{
	const double scaled = value * 65536.0;
	if (scaled != scaled) return 0;
	if (!(scaled > -9223372036854775808.0)) return INT64_MIN;
	if (!(scaled < 9223372036854775808.0)) return INT64_MAX;
#if defined(_M_X64) || defined(__x86_64__)
	return _mm_cvtsd_si64(_mm_set_sd(scaled));
#else
	return int64_t(std::nearbyint(scaled));
#endif
}

// [rc4l] A BAM angle_t as degrees in [0, 360), as the engine's ANGLE2DBL reads it.
inline double ComputeDegreesFromBam(uint32_t bam)
{
	return bam * (90. / 1073741824.);
}

// [rc4l] Degrees as a BAM angle_t, rounded as the engine's FLOAT2ANGLE and wrapped to a whole turn; NaN and infinities are 0.
inline uint32_t ComputeBamFromDegrees(double degrees)
{
	const double scaled = degrees * (1073741824. / 90.);
	if (scaled != scaled || scaled - scaled != 0) return 0;
	// [rc4l] Taking whole turns off first is exact and keeps the rounding add below in range for any size of angle.
	return uint32_t(zx::ComputeXsRound(std::fmod(scaled, 4294967296.0), 6755399441055744.0));
}

// [rc4l] What a builder fixed_t vector opcode stands for: its component count and whether it stores.
struct FixedVectorAccess
{
	int Count;
	bool Store;
};

// [rc4l] Decodes a fixed_t vector opcode counted from the first, in the order LXV2, LXV3, SXV2, SXV3.
inline FixedVectorAccess ComputeFixedVectorAccess(int index)
{
	return { 2 + (index & 1), index >= 2 };
}

} // namespace zs
