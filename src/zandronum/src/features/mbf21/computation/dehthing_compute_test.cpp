// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/dehthing_compute.h"

#include <gtest/gtest.h>

using namespace zx::mbf21;

TEST(DehThing, ANegativeValueStaysNegativeAndAnUnsignedOneFits)
{
	int64_t v = 0;
	char *end = nullptr;
	// [Doruk-Aksoy] Windows' 32-bit strtoul made "-65536" 4294901760, a fixed-point speed of nearly 65536 units.
	EXPECT_TRUE(ComputeDehNumber("-65536", v, &end));
	EXPECT_EQ(-65536, v);
	EXPECT_TRUE(ComputeDehNumber("4294967295", v, &end));
	EXPECT_EQ(4294967295LL, v);
	EXPECT_TRUE(ComputeDehNumber("-2147483648", v, &end));
}

TEST(DehThing, AValueOutsideEveryIntIsRefusedAndTextLeavesEndAtTheStart)
{
	int64_t v = 0;
	char *end = nullptr;
	EXPECT_FALSE(ComputeDehNumber("4294967296", v, &end));
	EXPECT_FALSE(ComputeDehNumber("-2147483649", v, &end));
	char text[] = "weapons/pistol";
	EXPECT_TRUE(ComputeDehNumber(text, v, &end));
	EXPECT_EQ(0, v);
	EXPECT_EQ(text, end);
}

TEST(DehThing, BloodColorTakesUZDoomsNineColours)
{
	EXPECT_EQ(0u, ComputeDehBloodColor(0));
	EXPECT_EQ(0xffcccccc, ComputeDehBloodColor(1));
	EXPECT_EQ(0xff63af57, ComputeDehBloodColor(2));
	EXPECT_EQ(0xffff8000, ComputeDehBloodColor(8));
}

TEST(DehThing, AHealthBonusCapDoublesDehackedsMaxHealthUnlessCompatDehHealth)
{
	EXPECT_EQ(200, ComputeHealthBonusMax(200, 100, false));
	EXPECT_EQ(300, ComputeHealthBonusMax(-1, 150, false));
	EXPECT_EQ(150, ComputeHealthBonusMax(-1, 150, true));
}

TEST(DehThing, BloodColorOutsideTheTableIsDoomsRed)
{
	EXPECT_EQ(0u, ComputeDehBloodColor(9));
	EXPECT_EQ(0u, ComputeDehBloodColor(-1));
}

// [Doruk-Aksoy] A patched key becomes a DehackedPickup, which the automap skipped as no key.
TEST(DehThing, TheAutomapDrawsAPatchedKeyByWhatItReplaces)
{
	EXPECT_TRUE(ComputeAutomapDrawsKey(true, false, false));
	EXPECT_FALSE(ComputeAutomapDrawsKey(false, false, false));
	EXPECT_TRUE(ComputeAutomapDrawsKey(false, true, true));
	EXPECT_FALSE(ComputeAutomapDrawsKey(false, true, false));
}
