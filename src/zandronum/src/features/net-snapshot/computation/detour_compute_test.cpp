// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "detour_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

namespace {

// [Doruk-Aksoy] A state: its tics, the next state (NULL ends), and whether a mirror runs its action.
struct DetourState { int tics; const DetourState* next; bool runs; };

bool detourtest_Runs(const DetourState* entry)
{
	return ComputeDetourRuns(entry,
		[](const DetourState* p) { return p->tics; },
		[](const DetourState* p) { return p->next; },
		[](const DetourState* p) { return p->runs; });
}

} // namespace

// [Doruk-Aksoy] A switchable's Active: zero tics, back through Spawn's zero-tic spawner, to the lit frame.
TEST(SnapshotDetour, AZeroTicChainThatSpawnsBeforeItsTimedStateRuns)
{
	DetourState spawn = { 0, NULL, false }, spawner = { 0, NULL, true }, lit = { 2, NULL, false }, active = { 0, NULL, false };
	spawn.next = &spawner;
	spawner.next = &lit;
	lit.next = &spawner;
	active.next = &spawn;
	EXPECT_TRUE(detourtest_Runs(&active));
	EXPECT_TRUE(detourtest_Runs(&spawner)) << "entered on the spawner itself";
	EXPECT_FALSE(detourtest_Runs(&lit)) << "a timed entry is no detour";
}

TEST(SnapshotDetour, AChainWithoutAMirrorActionBeforeItsTimedStateDoesNotRun)
{
	DetourState active = { 0, NULL, false }, lit = { 2, NULL, false }, late = { 0, NULL, true };
	active.next = &lit;
	lit.next = &late;
	late.next = &lit;
	EXPECT_FALSE(detourtest_Runs(&active));
}

// [Doruk-Aksoy] A chain that ends, and a zero-tic loop with nothing to run, stop the walk.
TEST(SnapshotDetour, AnEndingOrLoopingChainStopsTheWalk)
{
	const DetourState ends = { 0, NULL, false };
	EXPECT_FALSE(detourtest_Runs(&ends));
	DetourState a = { 0, NULL, false }, b = { 0, NULL, false };
	a.next = &b;
	b.next = &a;
	EXPECT_FALSE(detourtest_Runs(&a));
	EXPECT_FALSE(detourtest_Runs(NULL));
}

TEST(SnapshotDetour, AServerNotesOnlyAnOutsideFirstZeroTicSetStateNoLegacyCommandTells)
{
	EXPECT_TRUE(ComputeDetourNoted(true, false, false, true));
	EXPECT_FALSE(ComputeDetourNoted(false, false, false, true)) << "a legacy command tells the client";
	EXPECT_FALSE(ComputeDetourNoted(true, true, false, true)) << "the actor's own tick, which the mirror runs itself";
	EXPECT_FALSE(ComputeDetourNoted(true, false, true, true)) << "the tic's first stands";
	EXPECT_FALSE(ComputeDetourNoted(true, false, false, false)) << "a timed state is no detour";
}

TEST(SnapshotDetour, AClientIsSentADetourOnlyWithoutABranchOnAnEntityItHolds)
{
	EXPECT_TRUE(ComputeDetourSends(true, false, true, true));
	EXPECT_FALSE(ComputeDetourSends(false, false, true, true));
	EXPECT_FALSE(ComputeDetourSends(true, true, true, true)) << "the branch's jump runs the spawners";
	EXPECT_FALSE(ComputeDetourSends(true, false, false, true)) << "an entity the client does not hold";
	EXPECT_FALSE(ComputeDetourSends(true, false, true, false)) << "past the cull";
}

TEST(SnapshotDetour, AMirrorRunsADetourOnceThoughCopiesArrive)
{
	EXPECT_TRUE(ComputeDetourApplies(120, false, 0));
	EXPECT_TRUE(ComputeDetourApplies(120, true, 100));
	EXPECT_FALSE(ComputeDetourApplies(120, true, 120));
}
