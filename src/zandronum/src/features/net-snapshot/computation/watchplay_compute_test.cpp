// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: watchplay_compute_test.cpp
//
// Description: A watched player's records played one a tic on a clean link and
// a jittered one, where legacy's own buffer plays its commands, over a lost
// record, a teleport, a command's move, a clear, a stall and a wrap.
//
//-----------------------------------------------------------------------------

#include <vector>
#include <gtest/gtest.h>

#include "features/net-client/computation/movedrain_compute.h"
#include "features/net-snapshot/computation/watchplay_compute.h"

using namespace zx::netsnapshot;

static const unsigned int RATE = 35;

// [Kaori-Chani] A player running 8 units a tic north, their eye 41 above their feet.
static SnapWatchRecord wp_Record(int tic, bool bView = true, bool bLanded = false)
{
	SnapWatchRecord r = SnapWatchRecord();
	r.tic = r.recordTic = tic;
	r.at[1] = (fixed_t)(long long)(tic * 8 * 65536);
	r.vel[1] = (fixed_t)(long long)(8 * 65536);
	r.angle = (angle_t)tic * 0x01000000u;
	r.misc = (WORD)tic;
	r.bLanded = bLanded;
	r.bView = bView;
	r.view.viewZ = tic * 100;
	r.view.pitch = tic * -10;
	r.view.bob = tic * 6;
	r.view.buttons = tic;
	return r;
}

static SnapWatch wp_From(int tic)
{
	SnapWatch w;
	ComputeWatchReset(w, 3);
	ComputeWatchNote(w, wp_Record(tic));
	return w;
}

static double wp_Y(const SnapWatchRecord& r)
{
	return (double)r.at[1] / 65536.0;
}

TEST(SnapshotWatchPlay, NothingHeldShowsNothing)
{
	SnapWatch w;
	SnapWatchRecord out;
	ComputeWatchReset(w, 5);
	EXPECT_EQ(5, w.player);
	ComputeWatchPlay(w, 1, RATE);
	ComputeWatchMoved(w);
	EXPECT_FALSE(w.bMoved);
	EXPECT_FALSE(ComputeWatchShown(w, out));
}

TEST(SnapshotWatchPlay, AFirstRecordIsPlayedAtOnce)
{
	const SnapWatch w = wp_From(100);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(w, out));
	EXPECT_EQ(100, w.played);
	EXPECT_EQ(800.0, wp_Y(out));
}

TEST(SnapshotWatchPlay, ACleanLinkIsPlayedAsItComes)
{
	SnapWatch w = wp_From(100);
	for (int k = 1; k < 200; ++k)
	{
		ComputeWatchNote(w, wp_Record(100 + k));
		ComputeWatchPlay(w, k, RATE);
		EXPECT_EQ(100 + k, w.played);
		EXPECT_FALSE(w.bLands);
	}
}

TEST(SnapshotWatchPlay, ASpareWaitsUntilRecordsComeSteadily)
{
	SnapWatch w = wp_From(100);
	int newest = 100, tic = 0;
	ComputeWatchPlay(w, ++tic, RATE);	// none came
	for (int k = 0; k < 2; ++k)			// then two at once
		ComputeWatchNote(w, wp_Record(++newest));
	ComputeWatchPlay(w, ++tic, RATE);
	EXPECT_EQ(newest - 1, w.played);
	for (unsigned int k = 2; k < RATE; ++k)
	{
		ComputeWatchNote(w, wp_Record(++newest));
		ComputeWatchPlay(w, ++tic, RATE);
		EXPECT_EQ(newest - 1, w.played);
	}
	ComputeWatchNote(w, wp_Record(++newest));
	ComputeWatchPlay(w, ++tic, RATE);
	EXPECT_EQ(newest, w.played);
}

TEST(SnapshotWatchPlay, MoreThanOneSpareIsPlayedTwoATic)
{
	SnapWatch w = wp_From(100);
	for (int k = 101; k <= 105; ++k)
		ComputeWatchNote(w, wp_Record(k));
	ComputeWatchPlay(w, 1, RATE);
	EXPECT_EQ(102, w.played);
	ComputeWatchPlay(w, 2, RATE);
	EXPECT_EQ(104, w.played);
	ComputeWatchPlay(w, 3, RATE);
	EXPECT_EQ(105, w.played);
	ComputeWatchPlay(w, 4, RATE);
	EXPECT_EQ(105, w.played);
}

// [Kaori-Chani] Legacy's own drain over the same arrivals, which the plays must match tic for tic.
TEST(SnapshotWatchPlay, ItPlaysWhatLegacysBufferPlays)
{
	SnapWatch w = wp_From(0);
	std::vector<int> buffer;
	unsigned int arrivals = 0, seed = 12345;
	int newest = 0, drained = 0, owed = 0;
	for (int tic = 1; tic < 5000; ++tic)
	{
		seed = seed * 1103515245u + 12345u;
		// [Kaori-Chani] One a tic on the whole, at times steady, at times held back.
		++owed;
		const bool bHeld = ((tic / 100) % 3 != 0) && (((seed >> 16) % 3) == 0) && (owed < 4);
		const int came = bHeld ? 0 : owed;
		owed -= came;
		for (int k = 0; k < came; ++k)
		{
			ComputeWatchNote(w, wp_Record(++newest));
			buffer.push_back(newest);
		}
		arrivals = zx::netclient::ComputeConsistentArrivals(arrivals, came ? tic : 0, tic);
		const std::vector<int> order = zx::netclient::ComputeMoveDrainOrder(
			{ { true, (unsigned int)buffer.size(), arrivals } }, RATE);
		for (size_t k = 0; k < order.size(); ++k)
		{
			drained = buffer.front();
			buffer.erase(buffer.begin());
		}
		ComputeWatchPlay(w, tic, RATE);
		ASSERT_EQ(drained, w.played) << "tic " << tic;
	}
}

TEST(SnapshotWatchPlay, ALostTicIsDrawnBetweenItsNeighbours)
{
	SnapWatch w = wp_From(100);
	ComputeWatchPlay(w, 1, RATE);		// 101 is lost
	EXPECT_EQ(100, w.played);
	ComputeWatchNote(w, wp_Record(102));
	ComputeWatchPlay(w, 2, RATE);
	EXPECT_EQ(101, w.played);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(w, out));
	EXPECT_EQ(101, out.tic);
	EXPECT_EQ(808.0, wp_Y(out));
	EXPECT_EQ(101u * 0x01000000u, out.angle);
	EXPECT_EQ((WORD)100, out.misc);
	ASSERT_TRUE(out.bView);
	EXPECT_EQ(10100, out.view.viewZ);
	EXPECT_EQ(-1010, out.view.pitch);
	EXPECT_EQ(606, out.view.bob);
	EXPECT_EQ(100, out.view.buttons);
	ComputeWatchNote(w, wp_Record(103));
	ComputeWatchPlay(w, 3, RATE);
	ASSERT_TRUE(ComputeWatchShown(w, out));
	EXPECT_EQ(816.0, wp_Y(out));
}

TEST(SnapshotWatchPlay, AnAngleTurnsTheShortWayOverALostTic)
{
	SnapWatch w = wp_From(100);
	SnapWatchRecord r = wp_Record(100);
	r.angle = 0x02000000u;
	ComputeWatchNote(w, r);
	r = wp_Record(102);
	r.angle = 0xFE000000u;
	ComputeWatchNote(w, r);
	ComputeWatchPlay(w, 1, RATE);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(w, out));
	EXPECT_EQ(0u, out.angle);
}

TEST(SnapshotWatchPlay, ALostTicBesideOneWithNoViewHasNone)
{
	SnapWatch w = wp_From(100);
	ComputeWatchNote(w, wp_Record(102, false));
	ComputeWatchPlay(w, 1, RATE);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(w, out));
	EXPECT_EQ(808.0, wp_Y(out));
	EXPECT_FALSE(out.bView);
}

TEST(SnapshotWatchPlay, ALaterHalfOfATicKeepsTheFirstsViewAndLanding)
{
	SnapWatch w = wp_From(100);
	ComputeWatchNote(w, wp_Record(101, true, true));
	SnapWatchRecord half = wp_Record(101, false);
	half.at[1] = 0;
	half.view = SnapWatchView();
	ComputeWatchNote(w, half);
	ComputeWatchNote(w, wp_Record(99));		// an older one is let go
	EXPECT_EQ(101, w.newest);
	ComputeWatchPlay(w, 1, RATE);
	EXPECT_TRUE(w.bLands);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(w, out));
	EXPECT_EQ(0.0, wp_Y(out));
	ASSERT_TRUE(out.bView);
	EXPECT_EQ(10100, out.view.viewZ);
}

TEST(SnapshotWatchPlay, ATeleportSkipsWhatWaitedBeforeIt)
{
	SnapWatch w = wp_From(100);
	for (int k = 101; k <= 107; ++k)
		ComputeWatchNote(w, wp_Record(k, true, (k == 102) || (k == 105)));
	ComputeWatchPlay(w, 1, RATE);
	EXPECT_EQ(105, w.played);
	EXPECT_TRUE(w.bLands);
	ComputeWatchPlay(w, 2, RATE);
	EXPECT_EQ(106, w.played);
	EXPECT_FALSE(w.bLands);
}

TEST(SnapshotWatchPlay, ACommandsMoveStandsTillANewerRecordComes)
{
	SnapWatch w = wp_From(100);
	for (int k = 101; k <= 103; ++k)
		ComputeWatchNote(w, wp_Record(k));
	ComputeWatchMoved(w);
	SnapWatchRecord out;
	for (int tic = 1; tic < 4; ++tic)
	{
		ComputeWatchPlay(w, tic, RATE);
		EXPECT_FALSE(ComputeWatchShown(w, out));
		EXPECT_FALSE(w.bLands);
	}
	ComputeWatchNote(w, wp_Record(104));
	ComputeWatchPlay(w, 4, RATE);
	EXPECT_TRUE(w.bLands);
	ASSERT_TRUE(ComputeWatchShown(w, out));
	EXPECT_EQ(104, out.tic);
}

TEST(SnapshotWatchPlay, AClearPlaysAllThatWaits)
{
	SnapWatch w = wp_From(100);
	for (int k = 101; k <= 104; ++k)
		ComputeWatchNote(w, wp_Record(k));
	ComputeWatchClear(w);
	EXPECT_EQ(104, w.played);
	ComputeWatchPlay(w, 1, RATE);
	EXPECT_EQ(104, w.played);
}

TEST(SnapshotWatchPlay, AStallLongerThanTheTicsHeldGoesOnToTheOldest)
{
	SnapWatch w = wp_From(100);
	for (int k = 101; k <= 140; ++k)
		ComputeWatchNote(w, wp_Record(k));
	ComputeWatchPlay(w, 1, RATE);
	EXPECT_EQ(140 - SNAP_WATCH_TICS + 1, w.played);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(w, out));
	EXPECT_EQ(w.played, out.tic);
}

TEST(SnapshotWatchPlay, ALostTicWithNoneHeldBeforeItTakesTheNext)
{
	SnapWatch w = wp_From(100);
	for (int k = 103; k <= 118; ++k)
	{
		if (k != 104)
			ComputeWatchNote(w, wp_Record(k));
	}
	// [Kaori-Chani] 118's slot was 102's and 103's is the oldest held, so nothing lies before 104.
	w.at[103 % SNAP_WATCH_TICS].tic = 0;
	w.played = 104;
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(w, out));
	EXPECT_EQ(105, out.tic);
}

TEST(SnapshotWatchPlay, AGapWithNothingAfterItShowsNothing)
{
	SnapWatch w = wp_From(100);
	w.at[100 % SNAP_WATCH_TICS].tic = 0;
	SnapWatchRecord out;
	EXPECT_FALSE(ComputeWatchShown(w, out));
}
