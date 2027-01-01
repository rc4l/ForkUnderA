// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/computation/roam_compute.h"
#include "features/fine-chase/computation/steer_compute.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstdlib>
#include <set>

using namespace zx::finechase;

TEST(FineChaseRoam, OwnShareCoversTheClassesRange)
{
	std::set<int> shares;
	for (uint32_t seed = 0; seed < 500; seed++)
	{
		const int share = ComputeOwnShare(20, 30, seed);
		EXPECT_GE(share, 20);
		EXPECT_LE(share, 30);
		EXPECT_EQ(share, ComputeOwnShare(20, 30, seed));
		shares.insert(share);
	}
	EXPECT_EQ(shares.size(), 11u);
	EXPECT_EQ(ComputeOwnShare(0, 0, 77), 0);
	EXPECT_EQ(ComputeOwnShare(-5, -5, 77), 0);
	// [Doruk-Aksoy] A range the wrong way round is its first number, and none is past 100.
	EXPECT_EQ(ComputeOwnShare(40, 10, 77), 40);
	EXPECT_EQ(ComputeOwnShare(300, 400, 77), 100);
}

TEST(FineChaseRoam, WorseTrackersGoFurtherAstray)
{
	EXPECT_LT(ComputeAstrayCost(10).most, ComputeAstrayCost(90).most);
	EXPECT_LT(ComputeAstrayCost(10).least, ComputeAstrayCost(90).least);
	for (int error = 0; error <= 100; error++)
		EXPECT_LT(ComputeAstrayCost(error).least, ComputeAstrayCost(error).most);
}

TEST(FineChaseRoam, StraysAgainOnlyOnceItMadeUpForTheLast)
{
	EXPECT_TRUE(ComputeStrays(40, 39, 500, 600, 100));
	EXPECT_FALSE(ComputeStrays(40, 39, 501, 600, 100));
	EXPECT_FALSE(ComputeStrays(40, 40, 100, 600, 100));
	EXPECT_FALSE(ComputeStrays(0, 0, 0, 600, 0));
}

TEST(FineChaseRoam, TheRoughPlaceNarrowsAsItNears)
{
	EXPECT_EQ(ComputeRoughReach(0, 500), 0);
	EXPECT_EQ(ComputeRoughReach(100, 5000), 120);
	EXPECT_EQ(ComputeRoughReach(100, 100), 50);
	EXPECT_EQ(ComputeRoughReach(100, 1), 0);
}

TEST(FineChaseRoam, LooksToBothSidesInAPause)
{
	EXPECT_EQ(ComputePauseTics(10, -1, -1, 0), 14);
	EXPECT_EQ(ComputePauseTics(10, -1, -1, 15), 29);
	EXPECT_EQ(ComputePauseTics(100, -1, -1, 255), 47);
	EXPECT_EQ(ComputeLookRound(0, 30, 1), 60 * (int32_t)kDegree);
	EXPECT_EQ(ComputeLookRound(15, 30, 1), -60 * (int32_t)kDegree);
	EXPECT_EQ(ComputeLookRound(29, 30, -1), 60 * (int32_t)kDegree);
}

TEST(FineChaseRoam, AClassSetsItsOwnPause)
{
	std::set<int> tics;
	for (int roll = 0; roll < 256; roll++)
		tics.insert(ComputePauseTics(100, 20, 24, roll));
	EXPECT_EQ(tics, (std::set<int>{ 20, 21, 22, 23, 24 }));
	EXPECT_EQ(ComputePauseTics(100, 35, 35, 77), 35);
	EXPECT_EQ(ComputePauseTics(100, 0, 0, 77), 0);
	// [Doruk-Aksoy] A range the wrong way round is its first number.
	EXPECT_EQ(ComputePauseTics(100, 40, 10, 77), 40);
}

TEST(FineChaseRoam, AFlankIsNeverMuchLonger)
{
	EXPECT_EQ(ComputeFlankMore(0), 15);
	EXPECT_EQ(ComputeFlankMore(200), 50);
	EXPECT_EQ(ComputeFlankMore(6000), 150);
}

TEST(FineChaseRoam, LeansToItsOwnSideLessTheNearer)
{
	int left = 0;
	for (uint32_t seed = 0; seed < 400; seed++)
	{
		const int32_t far = ComputeLean(seed, 5000);
		EXPECT_GE(std::abs(far), 12 * (int32_t)kDegree);
		EXPECT_LE(std::abs(far), 35 * (int32_t)kDegree);
		EXPECT_EQ(far, ComputeLean(seed, 768));
		EXPECT_LT(std::abs(ComputeLean(seed, 400)), std::abs(far));
		EXPECT_EQ(ComputeLean(seed, 160), 0);
		EXPECT_EQ(ComputeLean(seed, 0), 0);
		left += far > 0;
	}
	EXPECT_GT(left, 150);
	EXPECT_LT(left, 250);
}

TEST(FineChaseRoam, ATripIsGivenUpInTime)
{
	EXPECT_EQ(ComputeTripTics(0, 128, 4), 70);
	EXPECT_EQ(ComputeTripTics(10, 128, 4), 70 + 450);
	EXPECT_EQ(ComputeTripTics(10, 0, 4), 70 + 4200);
}
