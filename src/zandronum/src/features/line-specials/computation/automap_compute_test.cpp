// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/line-specials/computation/automap_compute.h"

#include <gtest/gtest.h>

using namespace zx::linespecials;

TEST(LineSpecialsAutomap, StylesAreUZDoomsZeroToThirteen)
{
	EXPECT_EQ(14, AMLS_COUNT);
	EXPECT_EQ(8, AMLS_NotSeen);
	EXPECT_TRUE(ComputeAutomapStyleKnown(AMLS_Default));
	EXPECT_TRUE(ComputeAutomapStyleKnown(AMLS_Portal));
	EXPECT_FALSE(ComputeAutomapStyleKnown(AMLS_COUNT));
	EXPECT_FALSE(ComputeAutomapStyleKnown(-1));
}

// [Doruk-Aksoy] A style draws its colour unless it is the default, one with no colour of ours, or the map cheat shows the map's own.
TEST(LineSpecialsAutomap, AStyledLineIsDrawnInItsColourWithoutTheMapCheat)
{
	EXPECT_TRUE(ComputeAutomapStyleDrawn(AMLS_Secret, 0));
	EXPECT_TRUE(ComputeAutomapStyleDrawn(AMLS_OneSided, 4));
	EXPECT_FALSE(ComputeAutomapStyleDrawn(AMLS_Secret, 1));
	EXPECT_FALSE(ComputeAutomapStyleDrawn(AMLS_Secret, 3));
	EXPECT_FALSE(ComputeAutomapStyleDrawn(AMLS_Default, 0));
	EXPECT_FALSE(ComputeAutomapStyleDrawn(AMLS_UnexploredSecret, 0));
	EXPECT_FALSE(ComputeAutomapStyleDrawn(AMLS_Portal, 0));
	EXPECT_FALSE(ComputeAutomapStyleDrawn(AMLS_COUNT, 0));
	EXPECT_FALSE(ComputeAutomapStyleDrawn(-1, 0));
}

TEST(LineSpecialsAutomap, FlagArgumentsPickUZDoomsFourFlagsBitByBit)
{
	const unsigned flags[4] = { 0x20, 0x80, 0x100, 0x40000000 };
	const AutomapFlagChange none = ComputeAutomapFlagChange(0, 0, flags);
	EXPECT_EQ(0u, none.set);
	EXPECT_EQ(0u, none.clear);
	const AutomapFlagChange change = ComputeAutomapFlagChange(1 | 8, 2 | 4, flags);
	EXPECT_EQ(0x20u | 0x40000000u, change.set);
	EXPECT_EQ(0x80u | 0x100u, change.clear);
	// [Doruk-Aksoy] Bits past the fourth name no flag.
	EXPECT_EQ(0u, ComputeAutomapFlagChange(16 | 32, 0, flags).set);
}
