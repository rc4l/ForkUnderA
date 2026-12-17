// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/pairhold_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] A ready pair draws; until then the actor keeps its last look, or its texture's own shader when it has none.
TEST(PairHold, AnActorKeepsItsLookUntilThePairIsReady)
{
	EXPECT_EQ(12, ComputeHeldActorShader(12, true, 7, 2, true, 2, 3));
	EXPECT_EQ(7, ComputeHeldActorShader(12, false, 7, 2, true, 2, 3));
	EXPECT_EQ(-1, ComputeHeldActorShader(12, false, -1, -1, false, 2, 3));
	EXPECT_EQ(3, ComputeHeldActorShader(12, false, kNoHeldShader, -1, false, 2, 3));
	EXPECT_EQ(-1, ComputeHeldActorShader(12, false, kNoHeldShader, -1, false, 2, -1));
}

// [Doruk-Aksoy] Another material's look is kept only if it reads no actor row, whose values are the new material's now.
TEST(PairHold, AnotherMaterialsLookIsKeptOnlyWithoutAnActorRow)
{
	EXPECT_EQ(7, ComputeHeldActorShader(12, false, 7, 1, false, 2, 3));
	EXPECT_EQ(3, ComputeHeldActorShader(12, false, 7, 1, true, 2, 3));
	EXPECT_EQ(12, ComputeHeldActorShader(12, true, 7, 1, true, 2, 3));
}

// [Doruk-Aksoy] One actor's looks over two textures, and two actors over one, are kept apart, the plain texture included.
TEST(PairHold, LooksAreKeptByActorAndTexture)
{
	EXPECT_NE(ComputeHeldKey(5, 3), ComputeHeldKey(5, 4));
	EXPECT_NE(ComputeHeldKey(5, 3), ComputeHeldKey(6, 3));
	EXPECT_NE(ComputeHeldKey(5, -1), ComputeHeldKey(5, 0));
	EXPECT_EQ(ComputeHeldKey(0xFFFFFFFFu, 3), ComputeHeldKey(0xFFFFFFFFu, 3));
}

// [Doruk-Aksoy] A look unseen past the span goes, across the frame count's wrap too.
TEST(PairHold, ALookUnseenLongEnoughGoes)
{
	EXPECT_FALSE(ComputeHeldStale(100, 200, 100));
	EXPECT_TRUE(ComputeHeldStale(100, 201, 100));
	EXPECT_FALSE(ComputeHeldStale(0xFFFFFFF0u, 10, 100));
	EXPECT_TRUE(ComputeHeldStale(0xFFFFFF00u, 10, 100));
}

// [Doruk-Aksoy] A quarter of the threads build pairs, never none and never more than 4.
TEST(PairHold, PairsTakeAQuarterOfTheThreads)
{
	EXPECT_EQ(1, ComputePairWorkers(0));
	EXPECT_EQ(1, ComputePairWorkers(4));
	EXPECT_EQ(2, ComputePairWorkers(8));
	EXPECT_EQ(4, ComputePairWorkers(16));
	EXPECT_EQ(4, ComputePairWorkers(32));
}

// [Doruk-Aksoy] A frame starts and takes while its budget lasts, the first at no time spent always.
TEST(PairHold, AFrameBuildsPairsWhileItsBudgetLasts)
{
	EXPECT_TRUE(ComputeWithinPairBudget(0.0));
	EXPECT_TRUE(ComputeWithinPairBudget(kPairStepBudgetMs - 0.01));
	EXPECT_FALSE(ComputeWithinPairBudget(kPairStepBudgetMs));
	EXPECT_FALSE(ComputeWithinPairBudget(40.0));
}

// [Doruk-Aksoy] Every texture shader with every material shader, a -1 on either side asking for nothing.
TEST(PairHold, EachBaseIsAskedForWithEachMaterial)
{
	const std::vector<std::pair<int, int>> asks = ComputePairAsks({ 3, 5 }, { 9, -1, 11 });
	const std::vector<std::pair<int, int>> want = { { 3, 9 }, { 5, 9 }, { 3, 11 }, { 5, 11 } };
	EXPECT_EQ(want, asks);
	EXPECT_TRUE(ComputePairAsks({ -1 }, { 9 }).empty());
	EXPECT_TRUE(ComputePairAsks({}, { 9 }).empty());
}
