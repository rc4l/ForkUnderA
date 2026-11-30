// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "gtest/gtest.h"
#include "features/acs-position/computation/acsposition_compute.h"

using namespace zx::acsposition;

TEST(AcsPosition, FunctionNumbersFollowTheActorData)
{
	EXPECT_EQ(24036, kSetActorOrigin);
	EXPECT_EQ(24037, kSetActorSize);
}

TEST(AcsPosition, EachFlagAsksItsOwnThing)
{
	const OriginPlan none = ComputeOriginPlan(0);
	EXPECT_FALSE(none.testFit);
	EXPECT_FALSE(none.snap);
	EXPECT_TRUE(ComputeOriginPlan(kOriginTestFit).testFit);
	EXPECT_FALSE(ComputeOriginPlan(kOriginTestFit).snap);
	EXPECT_TRUE(ComputeOriginPlan(kOriginNoInterp).snap);
	EXPECT_FALSE(ComputeOriginPlan(kOriginNoInterp).testFit);
	const OriginPlan both = ComputeOriginPlan(kOriginTestFit | kOriginNoInterp | 0x100);
	EXPECT_TRUE(both.testFit);
	EXPECT_TRUE(both.snap);
}

TEST(AcsPosition, TheMoveAnswersOneUnlessAskedAndItDoesNotFit)
{
	EXPECT_EQ(0, ComputeOriginResult(false, false, true));
	EXPECT_EQ(1, ComputeOriginResult(true, false, false));   // [Doruk-Aksoy] A forced move succeeds where it doesn't fit.
	EXPECT_EQ(1, ComputeOriginResult(true, true, true));
	EXPECT_EQ(0, ComputeOriginResult(true, true, false));
}
