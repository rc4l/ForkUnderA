// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <climits>
#include <cstddef>

#include "features/actor-refs/computation/actorrefs_compute.h"

using namespace zx::actorrefs;

TEST(ActorRefs, OnlyTidsAtOrBelowTheRefMaxAreReferences)
{
	EXPECT_TRUE(ComputeIsRef(-1073741824));
	EXPECT_TRUE(ComputeIsRef(INT_MIN));
	EXPECT_FALSE(ComputeIsRef(-1073741823));
	EXPECT_FALSE(ComputeIsRef(-490));
	EXPECT_FALSE(ComputeIsRef(-1));
	EXPECT_FALSE(ComputeIsRef(0));
	EXPECT_FALSE(ComputeIsRef(1));
	EXPECT_FALSE(ComputeIsRef(INT_MAX));
}

TEST(ActorRefs, ATidInTheReferenceRangeIsNeverGiven)
{
	EXPECT_EQ(ComputeGivenTid(-1073741829), 0);
	EXPECT_EQ(ComputeGivenTid(INT_MIN), 0);
	EXPECT_EQ(ComputeGivenTid(-490), -490);
	EXPECT_EQ(ComputeGivenTid(0), 0);
	EXPECT_EQ(ComputeGivenTid(9000), 9000);
}

TEST(ActorRefs, AReferenceMatchesOnlyItsActorAndATidEveryCarrier)
{
	const int ref = -1073741836;
	EXPECT_TRUE(ComputeTidMatches(ref, 0, true));
	EXPECT_TRUE(ComputeTidMatches(ref, 7, true));
	EXPECT_FALSE(ComputeTidMatches(ref, ref, false));
	EXPECT_TRUE(ComputeTidMatches(-12, -12, false));
	EXPECT_FALSE(ComputeTidMatches(-12, 0, true));
	EXPECT_TRUE(ComputeTidMatches(7, 7, false));
	EXPECT_FALSE(ComputeTidMatches(7, 8, true));
	EXPECT_TRUE(ComputeTidMatches(0, 0, false));
}

TEST(ActorRefs, EachKindWarnsOnceUntilTheListIsCleared)
{
	const char *warned[2];
	size_t count = 0;
	EXPECT_TRUE(ComputeWarnOnce("Thing_ChangeTID", warned, count, 2));
	EXPECT_FALSE(ComputeWarnOnce("Thing_ChangeTID", warned, count, 2));
	EXPECT_TRUE(ComputeWarnOnce("Spawn", warned, count, 2));
	EXPECT_EQ(count, 2u);
	EXPECT_TRUE(ComputeWarnOnce("A_SpawnItemEx", warned, count, 2));
	EXPECT_TRUE(ComputeWarnOnce("A_SpawnItemEx", warned, count, 2)) << "past capacity it warns rather than staying silent";
	EXPECT_EQ(count, 2u);
	count = 0;
	EXPECT_TRUE(ComputeWarnOnce("Thing_ChangeTID", warned, count, 2));
}
