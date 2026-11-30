// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/line-specials/computation/linespecials_compute.h"

#include <gtest/gtest.h>

using namespace zx::linespecials;

// [Doruk-Aksoy] UZDoom's specials run to 301, past the byte the table held.
TEST(LineSpecials, TheTablesHoldUZDoomsSpecialsThroughThreeHundredAndOne)
{
	EXPECT_EQ(302, kLineSpecialCount);
	EXPECT_TRUE(ComputeSpecialKnown(0));
	EXPECT_TRUE(ComputeSpecialKnown(256));
	EXPECT_TRUE(ComputeSpecialKnown(301));
	EXPECT_FALSE(ComputeSpecialKnown(302));
	EXPECT_FALSE(ComputeSpecialKnown(-1));
}

TEST(LineSpecials, OnlyZeroToTwoFiftyFiveFitAByte)
{
	EXPECT_TRUE(ComputeSpecialFitsByte(0));
	EXPECT_TRUE(ComputeSpecialFitsByte(255));
	EXPECT_FALSE(ComputeSpecialFitsByte(256));
	EXPECT_FALSE(ComputeSpecialFitsByte(-1));
}
