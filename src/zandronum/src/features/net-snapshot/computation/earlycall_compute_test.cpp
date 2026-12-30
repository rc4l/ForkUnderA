// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "earlycall_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

static const unsigned int T = kSnapEarlyCallTics, F = kSnapEarlyCallFrames;

// [Kaori-Chani] A call whose parse resolved, or named no actor, runs as it always did.
TEST(SnapshotEarlyCall, AResolvedCallRunsNow)
{
	EXPECT_EQ(kSnapEarlyRunNow, ComputeEarlyCallQueue(false, 0));
	EXPECT_EQ(kSnapEarlyRunNow, ComputeEarlyCallQueue(false, kSnapEarlyCallMax));
}

// [Kaori-Chani] An unresolved call waits while the queue has room, and runs now once it is full.
TEST(SnapshotEarlyCall, AnUnresolvedCallWaitsUpToTheCap)
{
	EXPECT_EQ(kSnapEarlyWait, ComputeEarlyCallQueue(true, 0));
	EXPECT_EQ(kSnapEarlyWait, ComputeEarlyCallQueue(true, kSnapEarlyCallMax - 1));
	EXPECT_EQ(kSnapEarlyRefused, ComputeEarlyCallQueue(true, kSnapEarlyCallMax));
}

// [Kaori-Chani] An actor found runs the call, even past both bounds or after its id left.
TEST(SnapshotEarlyCall, AFoundActorWins)
{
	EXPECT_EQ(kSnapEarlyFound, ComputeEarlyCallFate(true, false, true, false, 0, 0));
	EXPECT_EQ(kSnapEarlyFound, ComputeEarlyCallFate(true, true, false, false, T, F));
}

// [Kaori-Chani] An id that left runs the call with no activator at once, inside the bounds.
TEST(SnapshotEarlyCall, ADepartedIdRunsWithNoActivator)
{
	EXPECT_EQ(kSnapEarlyLeft, ComputeEarlyCallFate(false, true, true, false, 0, 0));
}

// [Kaori-Chani] Once snapshot traffic stops a call runs with no activator, since no frame counts.
TEST(SnapshotEarlyCall, StoppedTrafficRunsWithNoActivator)
{
	EXPECT_EQ(kSnapEarlyExpired, ComputeEarlyCallFate(false, false, false, false, 0, 0));
}

// [Kaori-Chani] A joiner's waits for the first snapshot, then as any other, its wait counted.
TEST(SnapshotEarlyCall, AJoinersWaitsForTheTraffic)
{
	const unsigned int J = kSnapEarlyJoinTics;
	EXPECT_EQ(kSnapEarlyKeep, ComputeEarlyCallFate(false, false, false, true, J - 1, 0));
	EXPECT_EQ(kSnapEarlyExpired, ComputeEarlyCallFate(false, false, false, true, J, 0));
	EXPECT_EQ(kSnapEarlyKeep, ComputeEarlyCallFate(false, false, true, true, J, F - 1));
	EXPECT_EQ(kSnapEarlyExpired, ComputeEarlyCallFate(false, false, true, true, J, F));
	EXPECT_EQ(kSnapEarlyFound, ComputeEarlyCallFate(true, false, false, true, J, 0));
}

// [Kaori-Chani] Neither bound alone expires a call: a tic burst or a stalled stream waits on.
TEST(SnapshotEarlyCall, BothBoundsMustPass)
{
	EXPECT_EQ(kSnapEarlyKeep, ComputeEarlyCallFate(false, false, true, false, 0, 0));
	EXPECT_EQ(kSnapEarlyKeep, ComputeEarlyCallFate(false, false, true, false, T, F - 1));
	EXPECT_EQ(kSnapEarlyKeep, ComputeEarlyCallFate(false, false, true, false, T - 1, F));
	EXPECT_EQ(kSnapEarlyExpired, ComputeEarlyCallFate(false, false, true, false, T, F));
}

// [Kaori-Chani] A keyed call drops only waiting calls of its own key, and an unkeyed one none.
TEST(SnapshotEarlyCall, TheLastCallOfAKeyWins)
{
	EXPECT_TRUE(ComputeEarlyCallSuperseded(1, 1));
	EXPECT_FALSE(ComputeEarlyCallSuperseded(2, 1));
	EXPECT_FALSE(ComputeEarlyCallSuperseded(0, 1));
	EXPECT_FALSE(ComputeEarlyCallSuperseded(0, 0));
	EXPECT_FALSE(ComputeEarlyCallSuperseded(1, 0));
}
