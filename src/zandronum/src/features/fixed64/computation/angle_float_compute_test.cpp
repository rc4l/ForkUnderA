// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/fixed64/computation/angle_float_compute.h"

using zx::ComputeFloatToAngle;

// [Doruk-Aksoy] A constant expression may hold no undefined conversion, so this refuses to compile on any machine where a plain cast would only fail on ARM64.
static_assert(ComputeFloatToAngle(-1073741824.0) == 0xC0000000u, "a quarter turn back wraps");

TEST(FloatToAngle, NegativeAnglesWrap)
{
	EXPECT_EQ(0xFFFFFFFFu, ComputeFloatToAngle(-1.0));
	EXPECT_EQ(0xE0000000u, ComputeFloatToAngle(-536870912.0));
}

TEST(FloatToAngle, AFullTurnAndMoreWrap)
{
	EXPECT_EQ(0u, ComputeFloatToAngle(4294967296.0));
	EXPECT_EQ(0x40000000u, ComputeFloatToAngle(4294967296.0 + 1073741824.0));
}

TEST(FloatToAngle, FractionsAreCutTowardZero)
{
	EXPECT_EQ(2u, ComputeFloatToAngle(2.9));
	EXPECT_EQ(0xFFFFFFFEu, ComputeFloatToAngle(-2.9));
}
