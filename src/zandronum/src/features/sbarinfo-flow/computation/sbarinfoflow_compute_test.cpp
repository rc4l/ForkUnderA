// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sbarinfo-flow/computation/sbarinfoflow_compute.h"

#include <gtest/gtest.h>

using namespace zx::sbarinfoflow;

TEST(SBarInfoFlow, CVarIntIsAtLeastUnlessEqual)
{
	EXPECT_TRUE(ComputeCVarIntTruth(3, 2, false));
	EXPECT_TRUE(ComputeCVarIntTruth(2, 2, false));
	EXPECT_FALSE(ComputeCVarIntTruth(1, 2, false));
	EXPECT_FALSE(ComputeCVarIntTruth(3, 2, true));
	EXPECT_TRUE(ComputeCVarIntTruth(2, 2, true));
}

TEST(SBarInfoFlow, WaterLevelIsAtLeast)
{
	EXPECT_TRUE(ComputeWaterLevelTruth(3, 2));
	EXPECT_TRUE(ComputeWaterLevelTruth(2, 2));
	EXPECT_FALSE(ComputeWaterLevelTruth(1, 2));
}

TEST(SBarInfoFlow, InvulnerableByFlagOrEitherGodMode)
{
	EXPECT_FALSE(ComputeInvulnerableTruth(false, false, false));
	EXPECT_TRUE(ComputeInvulnerableTruth(true, false, false));
	EXPECT_TRUE(ComputeInvulnerableTruth(false, true, false));
	EXPECT_TRUE(ComputeInvulnerableTruth(false, false, true));
}

TEST(SBarInfoFlow, NotFlipsTheTruth)
{
	EXPECT_TRUE(ComputeNegatedTruth(true, false));
	EXPECT_FALSE(ComputeNegatedTruth(true, true));
	EXPECT_TRUE(ComputeNegatedTruth(false, true));
}
