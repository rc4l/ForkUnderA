// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/methods_compute.h"

#include <gtest/gtest.h>

using namespace zx::decoratemethods;

TEST(DecorateMethodsFov, NoFovKeepsEverything)
{
	EXPECT_TRUE(ComputeInFov(180, 0, 0));
	EXPECT_TRUE(ComputeInFov(180, 0, -5));
}

TEST(DecorateMethodsFov, KeepsWithinTheFovEitherWay)
{
	EXPECT_TRUE(ComputeInFov(30, 0, 30));
	EXPECT_TRUE(ComputeInFov(-30, 0, 30));
	EXPECT_FALSE(ComputeInFov(31, 0, 30));
	EXPECT_FALSE(ComputeInFov(-31, 0, 30));
}

TEST(DecorateMethodsFov, WrapsAroundTheCircle)
{
	EXPECT_TRUE(ComputeInFov(350, 10, 30)) << "20 degrees apart across 0";
	EXPECT_TRUE(ComputeInFov(10, 350, 30));
	EXPECT_TRUE(ComputeInFov(190, 0, 170)) << "190 is 170 the other way";
	EXPECT_FALSE(ComputeInFov(190, 0, 169));
	EXPECT_TRUE(ComputeInFov(-190, 0, 170));
}

TEST(DecorateMethodsFront, FacingNorthKeepsWhatIsAhead)
{
	EXPECT_TRUE(ComputeRoughFrontKeeps(0, 100, 90));
	EXPECT_FALSE(ComputeRoughFrontKeeps(0, -100, 90));
}

TEST(DecorateMethodsFront, FacingEastKeepsWhatUZDoomsLineKeeps)
{
	// [Doruk-Aksoy] UZDoom's line (-sin, -cos) keeps what is behind an east-facing searcher, which ours keeps alike.
	EXPECT_FALSE(ComputeRoughFrontKeeps(100, 0, 0));
	EXPECT_TRUE(ComputeRoughFrontKeeps(-100, 0, 0));
	EXPECT_TRUE(ComputeRoughFrontKeeps(0, 0, 0)) << "on the line";
}
