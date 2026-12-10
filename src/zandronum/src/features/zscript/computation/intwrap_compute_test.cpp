// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <climits>
#include "gtest/gtest.h"
#include "features/zscript/computation/intwrap_compute.h"

// [rc4l] trial_lang's 0x7fffffff + 1, which UBSan caught in the interpreter's ADD_RK.
TEST(IntWrap, PastTheEndsWrapsAround)
{
	EXPECT_EQ(zs::ComputeWrapAdd(INT_MAX, 1), INT_MIN);
	EXPECT_EQ(zs::ComputeWrapSub(INT_MIN, 1), INT_MAX);
	EXPECT_EQ(zs::ComputeWrapMul(INT_MAX, 2), -2);
	EXPECT_EQ(zs::ComputeWrapNeg(INT_MIN), INT_MIN);
}

TEST(IntWrap, InRangeIsOrdinaryArithmetic)
{
	EXPECT_EQ(zs::ComputeWrapAdd(-5, 3), -2);
	EXPECT_EQ(zs::ComputeWrapSub(3, 5), -2);
	EXPECT_EQ(zs::ComputeWrapMul(-4, 6), -24);
	EXPECT_EQ(zs::ComputeWrapNeg(7), -7);
}
