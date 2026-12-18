// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "uvreapply_compute.h"
#include <gtest/gtest.h>

#include <vector>

using namespace zx::netsnapshot;

namespace {
// [Kaori-Chani] A log with a run on each of `tics`, in order.
SnapUvLog uvreapplytest_Log(const std::vector<int>& tics)
{
	SnapUvLog log;
	ComputeUvLogClear(log);
	for (size_t i = 0; i < tics.size(); ++i)
		ComputeUvLogAdd(log, tics[i]);
	return log;
}

// [Kaori-Chani] The tics a replay of a set true at `toldTic` runs again, oldest first.
std::vector<int> uvreapplytest_Replayed(SnapUvLog& log, int toldTic, bool* pShort = NULL)
{
	SnapUvReplay r;
	ComputeUvReplay(log, toldTic, r);
	std::vector<int> tics;
	for (unsigned int i = 0; i < r.count; ++i)
		tics.push_back(log.tic[r.slot[i]]);
	if (pShort != NULL)
		*pShort = r.bShort;
	return tics;
}
}

// [Kaori-Chani] A set true at a tic runs again only the mirror's runs after it, and the runs at or
// before it leave the log, so a later set never runs them.
TEST(SnapshotUvReapply, ASetRunsAgainOnlyTheRunsAfterItsTic)
{
	SnapUvLog log = uvreapplytest_Log({ 100, 110, 120 });
	EXPECT_EQ(std::vector<int>({ 110, 120 }), uvreapplytest_Replayed(log, 100));
	EXPECT_EQ(2u, log.count);
	EXPECT_EQ(std::vector<int>({ 120 }), uvreapplytest_Replayed(log, 115));
	EXPECT_EQ(1u, log.count);
	EXPECT_EQ(std::vector<int>(), uvreapplytest_Replayed(log, 120));
	EXPECT_EQ(0u, log.count);
	EXPECT_EQ(std::vector<int>(), uvreapplytest_Replayed(log, 130));
}

// [Kaori-Chani] A run of the same tic as the set is in its value, so it isn't run again.
TEST(SnapshotUvReapply, ARunOnTheSetsOwnTicIsInItsValue)
{
	SnapUvLog log = uvreapplytest_Log({ 100, 100, 101 });
	EXPECT_EQ(std::vector<int>({ 101 }), uvreapplytest_Replayed(log, 100));
}

// [Kaori-Chani] A set from before every run replays the whole log and drops nothing.
TEST(SnapshotUvReapply, AnOlderSetReplaysTheWholeLog)
{
	SnapUvLog log = uvreapplytest_Log({ 100, 110 });
	bool bShort = true;
	EXPECT_EQ(std::vector<int>({ 100, 110 }), uvreapplytest_Replayed(log, 90, &bShort));
	EXPECT_FALSE(bShort);
	EXPECT_EQ(2u, log.count);
}

// [Kaori-Chani] A run a resync put behind a later one stays in place, run again only by a set
// older than it.
TEST(SnapshotUvReapply, ARunOutOfOrderRunsOnlyPastTheSet)
{
	SnapUvLog log = uvreapplytest_Log({ 100, 120, 105 });
	EXPECT_EQ(std::vector<int>({ 120, 105 }), uvreapplytest_Replayed(log, 100));
	EXPECT_EQ(std::vector<int>({ 120 }), uvreapplytest_Replayed(log, 110));
	EXPECT_EQ(2u, log.count);
	EXPECT_EQ(std::vector<int>(), uvreapplytest_Replayed(log, 120));
	EXPECT_EQ(0u, log.count);
}

// [Kaori-Chani] A full log drops its oldest run for a new one, every slot reused in turn.
TEST(SnapshotUvReapply, AFullLogDropsItsOldestRun)
{
	std::vector<int> tics;
	for (int i = 0; i < (int)SNAP_UV_LOG_MAX; ++i)
		tics.push_back(100 + i);
	SnapUvLog log = uvreapplytest_Log(tics);
	EXPECT_FALSE(log.bLost);
	const unsigned int slot = ComputeUvLogAdd(log, 200);
	EXPECT_EQ(0u, slot);
	EXPECT_EQ(SNAP_UV_LOG_MAX, log.count);
	EXPECT_EQ(1u, log.first);
	EXPECT_TRUE(log.bLost);
	EXPECT_EQ(100, log.lostTic);
	EXPECT_EQ(1u, ComputeUvLogAdd(log, 201));
	EXPECT_EQ(101, log.lostTic);
}

// [Kaori-Chani] A set from before a dropped run replays short, and once a set is past the dropped
// tic the log is whole again.
TEST(SnapshotUvReapply, ASetFromBeforeADroppedRunReplaysShort)
{
	std::vector<int> tics;
	for (int i = 0; i < (int)SNAP_UV_LOG_MAX + 2; ++i)
		tics.push_back(100 + i);
	SnapUvLog log = uvreapplytest_Log(tics);
	EXPECT_EQ(101, log.lostTic);
	bool bShort = false;
	EXPECT_EQ(SNAP_UV_LOG_MAX, uvreapplytest_Replayed(log, 99, &bShort).size());
	EXPECT_TRUE(bShort);
	EXPECT_TRUE(log.bLost);
	EXPECT_EQ(SNAP_UV_LOG_MAX - 1, uvreapplytest_Replayed(log, 102, &bShort).size());
	EXPECT_FALSE(bShort);
	EXPECT_FALSE(log.bLost);
}

// [Kaori-Chani] A dropped run older than the newest dropped keeps the newest as the mark, as a
// resync's run out of order can be.
TEST(SnapshotUvReapply, TheNewestDroppedTicIsKept)
{
	std::vector<int> tics;
	tics.push_back(150);
	for (int i = 1; i < (int)SNAP_UV_LOG_MAX; ++i)
		tics.push_back(100 + i);
	SnapUvLog log = uvreapplytest_Log(tics);
	ComputeUvLogAdd(log, 200);
	ComputeUvLogAdd(log, 201);
	EXPECT_EQ(150, log.lostTic);
}

// [Kaori-Chani] A set waits while the mirror's clock is short of its tic, and applies on it.
TEST(SnapshotUvReapply, ASetWaitsForTheMirrorsClock)
{
	EXPECT_TRUE(ComputeUvHolds(101, 100));
	EXPECT_FALSE(ComputeUvHolds(100, 100));
	EXPECT_FALSE(ComputeUvHolds(99, 100));
}

// [Kaori-Chani] A setter runs with no set taken, and after one only on a later tic than its.
TEST(SnapshotUvReapply, ASetterRunsOnlyPastTheLastSet)
{
	EXPECT_TRUE(ComputeUvRuns(false, 200, 100));
	EXPECT_FALSE(ComputeUvRuns(true, 200, 199));
	EXPECT_FALSE(ComputeUvRuns(true, 200, 200));
	EXPECT_TRUE(ComputeUvRuns(true, 200, 201));
}
