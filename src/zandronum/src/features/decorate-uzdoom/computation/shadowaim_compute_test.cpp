// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "shadowaim_compute.h"

#include <gtest/gtest.h>

using namespace zx::decorateuzdoom;

TEST(ShadowAimCompute, SeeingInvisibleIgnoresShadowsUnlessShadowAimSaysOtherwise)
{
	EXPECT_TRUE(ComputeAffectedByShadows(false, false));
	EXPECT_FALSE(ComputeAffectedByShadows(true, false));
	EXPECT_TRUE(ComputeAffectedByShadows(true, true));
	EXPECT_TRUE(ComputeAffectedByShadows(false, true));
}

TEST(ShadowAimCompute, OnlyAShadowedTargetOrADoShadowBlockShooterTracesTheLineOfFire)
{
	EXPECT_FALSE(ComputeShadowTraces(true, false, false));
	EXPECT_TRUE(ComputeShadowTraces(true, true, false));
	EXPECT_TRUE(ComputeShadowTraces(true, false, true));
	EXPECT_FALSE(ComputeShadowTraces(false, true, true));
}

TEST(ShadowAimCompute, AShadowedTargetWithNothingBetweenStillSpoilsTheAim)
{
	EXPECT_EQ(ComputeShadowSeen(true, true, false), ShadowSeen::Target);
}

TEST(ShadowAimCompute, ABlockerInTheLineOfFireSpoilsTheAimWhateverTheTarget)
{
	EXPECT_EQ(ComputeShadowSeen(true, true, true), ShadowSeen::Blocker);
	EXPECT_EQ(ComputeShadowSeen(true, false, true), ShadowSeen::Blocker);
}

TEST(ShadowAimCompute, ADoShadowBlockShooterAimsTrueAtAPlainTargetWithNothingBetween)
{
	EXPECT_EQ(ComputeShadowSeen(true, false, false), ShadowSeen::None);
}

TEST(ShadowAimCompute, NothingSpoilsTheAimWithoutATrace)
{
	EXPECT_EQ(ComputeShadowSeen(false, true, true), ShadowSeen::None);
}

TEST(ShadowAimCompute, DefaultFactorsLeaveTheSpreadBitForBit)
{
	for (int r = -255; r <= 255; ++r)
	{
		const int64_t spread = int64_t(r) * (int64_t(1) << 21);
		EXPECT_EQ(ComputeShadowSpread(spread, 65536, 65536), spread);
	}
}

TEST(ShadowAimCompute, TheFactorsScaleTheSpreadAndZeroRemovesIt)
{
	EXPECT_EQ(ComputeShadowSpread(1 << 21, 2 * 65536, 65536), 2 << 21);
	EXPECT_EQ(ComputeShadowSpread(-(1 << 21), 65536 / 2, 65536), -(1 << 20));
	EXPECT_EQ(ComputeShadowSpread(1 << 21, 65536, 65536 / 4), 1 << 19);
	EXPECT_EQ(ComputeShadowSpread(1 << 21, 0, 65536), 0);
}
