// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A floating-point angle as 32-bit BAM; straight to unsigned is undefined below 0 and at a full turn, where x64 wraps but ARM64 gives 0 or the largest value.

#ifndef ZX_ANGLE_FLOAT_COMPUTE_H
#define ZX_ANGLE_FLOAT_COMPUTE_H

#include <cstdint>

namespace zx {

// [Doruk-Aksoy] `bam`, an angle in 2^32nds of a turn, cut to whole ones and wrapped into one turn, as x64 always did.
constexpr uint32_t ComputeFloatToAngle(double bam)
{
	return static_cast<uint32_t>(static_cast<int64_t>(bam));
}

} // namespace zx

#endif // ZX_ANGLE_FLOAT_COMPUTE_H
