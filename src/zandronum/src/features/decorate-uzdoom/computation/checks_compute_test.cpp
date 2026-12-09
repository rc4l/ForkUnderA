// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/checks_compute.h"

#include <gtest/gtest.h>

using namespace zx::decorateuzdoom;

TEST(DecorateChecks, InventoryReachedByAmountOrByBeingFull)
{
	EXPECT_TRUE(ComputeInventoryReached(5, 10, 5));
	EXPECT_FALSE(ComputeInventoryReached(4, 10, 5));
	EXPECT_FALSE(ComputeInventoryReached(9, 10, 0));
	EXPECT_TRUE(ComputeInventoryReached(10, 10, 0));
	EXPECT_TRUE(ComputeInventoryReached(10, 10, -1));
}

TEST(DecorateChecks, AccuracyFactorHalvesEveryTwentyPoints)
{
	EXPECT_EQ(ComputeAccuracyFactor(0), 1.0);
	EXPECT_EQ(ComputeAccuracyFactor(19), 1.0);
	EXPECT_EQ(ComputeAccuracyFactor(20), 0.5);
	EXPECT_EQ(ComputeAccuracyFactor(100), 1.0 / 32);
	EXPECT_EQ(ComputeAccuracyFactor(-40), 1.0);
	EXPECT_EQ(ComputeAccuracyFactor(100000), 1.0 / (1 << 30));
}

TEST(DecorateChecks, FrozenAsTheTickerFreezes)
{
	EXPECT_FALSE(ComputeIsFrozen(false, false, false, false, false));
	EXPECT_TRUE(ComputeIsFrozen(false, true, false, false, false));
	EXPECT_FALSE(ComputeIsFrozen(true, true, false, false, false));
	EXPECT_TRUE(ComputeIsFrozen(false, true, true, false, false));
	EXPECT_FALSE(ComputeIsFrozen(false, true, true, true, false));
	EXPECT_FALSE(ComputeIsFrozen(false, true, true, false, true));
}

TEST(DecorateChecks, LocalViewIsTheCameraOrItsPlayerOnAPlainCamera)
{
	EXPECT_TRUE(ComputeIsLocalView(true, false, true, false, false));
	EXPECT_FALSE(ComputeIsLocalView(false, false, true, false, false));
	EXPECT_FALSE(ComputeIsLocalView(false, true, false, false, false));
	EXPECT_TRUE(ComputeIsLocalView(false, true, true, false, false));
	EXPECT_FALSE(ComputeIsLocalView(false, true, true, true, false));
	EXPECT_FALSE(ComputeIsLocalView(false, true, true, false, true));
}

TEST(DecorateChecks, AgeAndLevelSpawnTime)
{
	EXPECT_EQ(ComputeAge(500, 380), 120);
	// [Doruk-Aksoy] Spawned at total tic 380 in a level begun at total tic 300 gives level tic 80.
	EXPECT_EQ(ComputeLevelSpawnTime(380, 500, 200), 80);
}
