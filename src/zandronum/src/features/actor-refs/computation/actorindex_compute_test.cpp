// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/computation/actorindex_compute.h"

#include <gtest/gtest.h>

using namespace zx::actorrefs;

namespace {
int a, b;
}

TEST(ActorIndex, ZeroClearsAndTheRangeStopsBelowTwentyBits)
{
	EXPECT_TRUE(ComputeIndexValid(0));
	EXPECT_TRUE(ComputeIndexValid(1));
	EXPECT_TRUE(ComputeIndexValid(kIndexLimit - 1));
	EXPECT_FALSE(ComputeIndexValid(kIndexLimit));
	EXPECT_FALSE(ComputeIndexValid(-1));
}

TEST(ActorIndex, TheTableGrowsToTheIndexGiven)
{
	IndexTable t;
	EXPECT_EQ(t.Size(), 0u);
	EXPECT_EQ(t.Set(&a, 0, 7), nullptr);
	EXPECT_EQ(t.Size(), 8u);
	EXPECT_EQ(t.Holder(7), &a);
	EXPECT_EQ(t.Holder(6), nullptr);
	EXPECT_EQ(t.Holder(8), nullptr) << "past the table";
	EXPECT_EQ(t.Holder(0), nullptr);
	EXPECT_EQ(t.Holder(-3), nullptr);
}

TEST(ActorIndex, AnIndexHasOneHolder)
{
	IndexTable t;
	t.Set(&a, 0, 5);
	EXPECT_EQ(t.Set(&b, 0, 5), &a) << "b takes 5 from a";
	EXPECT_EQ(t.Holder(5), &b);
	EXPECT_EQ(t.Set(&b, 5, 5), nullptr) << "giving b its own index displaces nobody";
	EXPECT_EQ(t.Holder(5), &b);
}

TEST(ActorIndex, MovingAnIndexFreesTheOldOne)
{
	IndexTable t;
	t.Set(&a, 0, 3);
	EXPECT_EQ(t.Set(&a, 3, 9), nullptr);
	EXPECT_EQ(t.Holder(3), nullptr);
	EXPECT_EQ(t.Holder(9), &a);
	EXPECT_EQ(t.Set(&a, 9, 0), nullptr) << "0 clears";
	EXPECT_EQ(t.Holder(9), nullptr);
}

TEST(ActorIndex, ARefusedIndexStillFreesTheOldOne)
{
	IndexTable t;
	t.Set(&a, 0, 4);
	EXPECT_EQ(t.Set(&a, 4, kIndexLimit), nullptr);
	EXPECT_EQ(t.Holder(4), nullptr);
	EXPECT_EQ(t.Size(), 5u) << "a refused index does not grow the table";
}

TEST(ActorIndex, ReleaseFreesOnlyTheHoldersOwnIndex)
{
	IndexTable t;
	t.Set(&a, 0, 2);
	t.Release(&b, 2);
	EXPECT_EQ(t.Holder(2), &a);
	t.Release(&a, 2);
	EXPECT_EQ(t.Holder(2), nullptr);
	t.Release(&a, 40);
	t.Release(&a, 0);
	t.Set(&a, 0, 2);
	t.Reset();
	EXPECT_EQ(t.Size(), 0u);
	EXPECT_EQ(t.Holder(2), nullptr);
}

TEST(ActorIndex, ASetNeedsAnActorAnIndexInRangeAndOnAClientOneOfItsOwn)
{
	EXPECT_EQ(ComputeIndexSet(false, 5, false, false), kIndexNoActor);
	EXPECT_EQ(ComputeIndexSet(true, kIndexLimit, false, false), kIndexOutOfRange);
	EXPECT_EQ(ComputeIndexSet(true, -1, true, true), kIndexOutOfRange) << "the range is checked before the client";
	EXPECT_EQ(ComputeIndexSet(true, 5, true, true), kIndexClientRefused);
	EXPECT_EQ(ComputeIndexSet(true, 5, true, false), kIndexSet) << "a client's own client-side actor";
	EXPECT_EQ(ComputeIndexSet(true, 5, false, true), kIndexSet) << "a server indexes what it sends";
	EXPECT_EQ(ComputeIndexSet(true, 0, false, false), kIndexSet) << "0 clears";
}

TEST(ActorIndex, AMirrorHoldsTheServersIndexAtTheCarriedLevelOrWithNoActorBehindIt)
{
	EXPECT_TRUE(ComputeIndexOnMirror(true, true, true));
	EXPECT_TRUE(ComputeIndexOnMirror(true, true, false));
	EXPECT_FALSE(ComputeIndexOnMirror(true, false, true)) << "the local player has no mirror of itself";
	EXPECT_FALSE(ComputeIndexOnMirror(false, true, true));
	EXPECT_TRUE(ComputeIndexOnMirror(false, true, false)) << "a copy routed after a client joined reaches it only as a mirror";
	EXPECT_FALSE(ComputeIndexOnMirror(false, false, true));
}

TEST(ActorIndex, TheQueryRangeKeepsLoToHiAndHiZeroMeansLoAlone)
{
	EXPECT_TRUE(ComputeIndexInRange(5, 5, 0));
	EXPECT_FALSE(ComputeIndexInRange(6, 5, 0));
	EXPECT_TRUE(ComputeIndexInRange(1, 1, 100));
	EXPECT_TRUE(ComputeIndexInRange(100, 1, 100));
	EXPECT_FALSE(ComputeIndexInRange(101, 1, 100));
	EXPECT_FALSE(ComputeIndexInRange(0, 0, 10)) << "an actor with no index never matches";
	EXPECT_FALSE(ComputeIndexInRange(5, 9, 3)) << "hi below lo keeps nothing";
}
