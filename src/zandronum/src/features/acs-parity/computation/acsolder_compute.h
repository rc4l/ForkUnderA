// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACSOLDER_COMPUTE_H
#define ZX_ACSOLDER_COMPUTE_H

#include <cstdint>

namespace zx { namespace acsparity {

// [Doruk-Aksoy] UZDoom's answer for GetPolyobjX/Y on a polyobject that is not there (32-bit FIXED_MAX).
const int32_t kAcsNoPolyobj = 0x7FFFFFFF;

// [Doruk-Aksoy] PCD_FIXEDDIV as UZDoom: a quotient past 32 bits (or a zero divisor) clamps to FIXED_MIN/FIXED_MAX by sign.
int32_t ComputeAcsFixedDiv(int32_t a, int32_t b);

// [Doruk-Aksoy] PCD_SIN as UZDoom: the ACS angle (a turn is 65536) in exact double maths, rounded half-even to fixed point.
int32_t ComputeAcsSin(int32_t angle);

// [Doruk-Aksoy] PCD_COS as UZDoom, as ComputeAcsSin.
int32_t ComputeAcsCos(int32_t angle);

// [Doruk-Aksoy] PCD_VECTORANGLE as UZDoom: atan2 normalised to [0, 360) through a BAM, then the ACS angle truncated.
int32_t ComputeAcsVectorAngle(int32_t x, int32_t y);

// [Doruk-Aksoy] A 48.16 fixed value's whole units truncated toward zero, as UZDoom's int() of a double offset.
int32_t ComputeAcsWholeUnits(int64_t fixedRaw);

// [Doruk-Aksoy] SetLineActivation's optional third argument: above 0 sets the repeat bit, 0 clears it, below 0 leaves it.
uint32_t ComputeLineRepeatFlags(uint32_t flags, int repeat, uint32_t repeatBit);

}} // namespace zx::acsparity

#endif // ZX_ACSOLDER_COMPUTE_H
