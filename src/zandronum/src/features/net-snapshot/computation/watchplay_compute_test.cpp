// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: watchplay_compute_test.cpp
//
// Description: The remote players' records played on one tic, on a clean link
// and a jittered one, where legacy's own buffer plays its commands, over a lost
// record, a landing, a command's move, a stall and a skip ahead; run on from
// where the next is late, and that tic given back; and that no frame draws
// anyone further back than a shot at them is rewound.
//
//-----------------------------------------------------------------------------

#include <vector>
#include <gtest/gtest.h>

#include "features/net-client/computation/movedrain_compute.h"
#include "features/net-snapshot/computation/drawntic_compute.h"
#include "features/net-snapshot/computation/watchplay_compute.h"

using namespace zx::netsnapshot;

static const unsigned int RATE = 35;

// [Kaori-Chani] A player running 8 units a tic north, their eye 41 above their feet, whose second
// guesses are 4 east of their firsts, so that a place shows which drew it.
static SnapWatchRecord wp_Record(int tic, bool bView = true, bool bLanded = false)
{
	SnapWatchRecord r = SnapWatchRecord();
	r.tic = tic;
	r.at[1] = (fixed_t)((long long)tic * 8 * 65536);
	r.told[1] = r.at[1] - (fixed_t)(long long)(8 * 65536);
	r.ahead[0] = (fixed_t)(long long)(4 * 65536);
	r.ahead[1] = r.at[1] + (fixed_t)(long long)(8 * 65536);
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

// [Kaori-Chani] The shared tic and one player on it, as a client's packets and tics drive them.
struct WpClient
{
	SnapPlay	play = SnapPlay();
	SnapWatch	w;
	int			tic = 0;

	explicit WpClient(int first)
	{
		ComputeWatchReset(w);
		Note(wp_Record(first));
	}
	void Note(const SnapWatchRecord& r)
	{
		const int last = play.bHave ? play.newest : r.tic;
		ComputePlayNote(play, r.tic);
		ComputeWatchNote(w, r, last);
	}
	// [Kaori-Chani] A snapshot they weren't in.
	void Without(int serverTic)
	{
		ComputePlayNote(play, serverTic);
	}
	void Tic()
	{
		ComputePlayTic(play, ++tic, RATE);
		ComputeWatchStep(w, play);
	}
};

static double wp_Y(const SnapWatchRecord& r)
{
	return (double)r.at[1] / 65536.0;
}

// [Kaori-Chani] Where they are drawn, in the tics of a record north and the units of a guess east.
static void wp_Drawn(const WpClient& c, double tics, double east, int line)
{
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(c.w, out)) << line;
	EXPECT_DOUBLE_EQ(tics * 8.0, wp_Y(out)) << line;
	EXPECT_DOUBLE_EQ(east, (double)out.at[0] / 65536.0) << line;
}

TEST(SnapshotWatchPlay, NothingHeldShowsNothing)
{
	SnapPlay p = SnapPlay();
	SnapWatch w;
	SnapWatchRecord out;
	ComputeWatchReset(w);
	ComputePlayTic(p, 1, RATE);
	ComputeWatchStep(w, p);
	ComputeWatchMoved(w);
	EXPECT_FALSE(p.bHave);
	EXPECT_FALSE(w.bMoved);
	EXPECT_FALSE(ComputeWatchShown(w, out));
	EXPECT_FALSE(ComputeWatchNewest(w, out));
	ComputeWatchNote(w, wp_Record(7), 6);
	ComputeWatchNote(w, wp_Record(8), 7);
	ASSERT_TRUE(ComputeWatchNewest(w, out));
	EXPECT_EQ(8, out.tic) << "not shown yet";
}

TEST(SnapshotWatchPlay, AFirstRecordIsShownAtOnce)
{
	WpClient c(100);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_EQ(800.0, wp_Y(out));
	c.Tic();
	EXPECT_EQ(100, c.w.shown);
	EXPECT_TRUE(c.w.bLands);
	EXPECT_EQ(0, c.play.lead) << "the first is late to nothing";
	c.Tic();
	EXPECT_FALSE(c.w.bLands);
}

TEST(SnapshotWatchPlay, ACleanLinkIsPlayedAsItComes)
{
	WpClient c(100);
	c.Tic();
	for (int k = 1; k < 200; ++k)
	{
		c.Note(wp_Record(100 + k));
		c.Tic();
		EXPECT_EQ(100 + k, c.play.played);
		EXPECT_EQ(100 + k, c.w.shown);
		EXPECT_FALSE(c.w.bLands);
		EXPECT_EQ(0, c.w.lead);
		wp_Drawn(c, 100 + k, 0.0, __LINE__);
	}
	EXPECT_EQ(0u, c.play.ahead.bits) << "and nobody is ever drawn ahead";
}

// [Kaori-Chani] Two tics with none, then one late, the next in time and the rest: drawn on by a tic
// and no more, over the late one's by half and to its end, each step forward.
TEST(SnapshotWatchPlay, AGapIsRunOnOverAndItsTicGivenBackByHalves)
{
	WpClient c(100);
	c.Tic();
	c.Note(wp_Record(101));
	c.Tic();
	wp_Drawn(c, 101, 0.0, __LINE__);
	for (int k = 0; k < 2; ++k)
	{
		c.Tic();
		EXPECT_EQ(101, c.w.shown) << "their weapon waits for a record";
		EXPECT_EQ(SNAP_PLAY_AHEAD, c.w.lead);
		wp_Drawn(c, 102, 4.0, __LINE__);
		SnapWatchRecord out;
		ASSERT_TRUE(ComputeWatchShown(c.w, out));
		EXPECT_FALSE(out.bView) << "which was applied as it came";
		EXPECT_EQ(101u * 0x01000000u, out.angle);
	}
	EXPECT_TRUE(ComputeAheadIs(c.play.ahead, 103)) << "101's place, a tic on from it, being 102's";
	c.Note(wp_Record(102));
	c.Tic();
	EXPECT_EQ(102, c.w.shown);
	wp_Drawn(c, 102.5, 4.0, __LINE__);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_TRUE(out.bView);
	EXPECT_EQ(10200, out.view.viewZ);
	c.Note(wp_Record(103));
	c.Tic();
	EXPECT_EQ(103, c.w.shown);
	wp_Drawn(c, 103, 4.0, __LINE__);
	c.Note(wp_Record(104));
	c.Tic();
	wp_Drawn(c, 104, 0.0, __LINE__);
	EXPECT_FALSE(c.w.bLate);
}

TEST(SnapshotWatchPlay, AGapEndedByTwoGivesNothingBack)
{
	WpClient c(100);
	c.Tic();
	c.Tic();
	wp_Drawn(c, 101, 4.0, __LINE__);
	c.Note(wp_Record(101));
	c.Note(wp_Record(102));
	c.Tic();
	EXPECT_EQ(102, c.w.shown);
	wp_Drawn(c, 102, 0.0, __LINE__);
	// [Kaori-Chani] And one whose next is late too goes on to the end of its tic all the same.
	c.Tic();
	c.Note(wp_Record(103));
	c.Tic();
	wp_Drawn(c, 103.5, 4.0, __LINE__);
	c.Tic();
	EXPECT_EQ(103, c.w.shown);
	wp_Drawn(c, 104, 4.0, __LINE__);
	c.Tic();
	wp_Drawn(c, 104, 4.0, __LINE__);
}

// [Kaori-Chani] Three and then four waiting after a gap: the late ones are played past at once.
TEST(SnapshotWatchPlay, ABurstAfterAGapIsCaughtUpFromWhereTheyWereDrawn)
{
	WpClient c(100);
	c.Tic();
	c.Tic();
	for (int k = 101; k <= 104; ++k)
		c.Note(wp_Record(k));
	c.Tic();
	wp_Drawn(c, 103, 0.0, __LINE__);
	c.Tic();
	wp_Drawn(c, 104, 0.0, __LINE__);
	c.Tic();
	for (int k = 105; k <= 120; ++k)
		c.Note(wp_Record(k));
	c.Tic();
	EXPECT_EQ(120 - SNAP_PLAY_BACK, c.w.shown);
	EXPECT_EQ(0, c.play.lead);
	EXPECT_TRUE(c.w.bLands);
}

// [Kaori-Chani] One who lands is there at once and goes no further on: by the late record itself,
// by the next one, and with the next one late.
TEST(SnapshotWatchPlay, OneWhoLandsAfterAGapIsThereAtOnce)
{
	const int lands[3] = { 101, 102, 102 };
	for (int run = 0; run < 3; ++run)
	{
		WpClient c(100);
		c.Tic();
		c.Tic();
		for (int k = 101; k <= 102; ++k)
		{
			c.Note(wp_Record(k, true, k == lands[run]));
			c.Tic();
			if (k >= lands[run])
				wp_Drawn(c, k, 0.0, __LINE__ + run);
			EXPECT_EQ(k == lands[run], c.w.bLands) << run;
			if (k == lands[run])
				break;
		}
		if (run == 2)
		{
			c.Tic();
			EXPECT_EQ(SNAP_PLAY_AHEAD, c.w.lead);
			wp_Drawn(c, 102, 0.0, __LINE__);
		}
	}
}

TEST(SnapshotWatchPlay, OneShownPastThePlayedTicOrStandingIsNotDrawnAhead)
{
	WpClient c(100);
	for (int k = 101; k <= 103; ++k)
		c.Note(wp_Record(k, true, k == 103));
	c.Tic();
	EXPECT_EQ(102, c.play.played);
	EXPECT_EQ(103, c.w.shown);
	EXPECT_EQ(0, c.w.lead);
	EXPECT_FALSE(c.w.bLate);
	SnapWatchRecord r = wp_Record(104), out;
	r.bStands = true;
	c.Note(r);
	c.Tic();
	c.Tic();
	c.Tic();
	EXPECT_EQ(SNAP_PLAY_AHEAD, c.w.lead);
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_FALSE(out.bStands) << "off a ledge by their second guess";
	r = wp_Record(105);
	r.bAheadStands = true;
	c.Note(r);
	c.Tic();
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_FALSE(out.bStands) << "between a guess that stands and one that doesn't";
	c.Tic();
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_TRUE(out.bStands);
}

// [Kaori-Chani] A second of clean records, then a minute of jitter: how many tics nobody moves on,
// which with nothing drawn ahead are about one in fourteen, and never one of a clean second's.
TEST(SnapshotWatchPlay, NobodyStandsStillOnAJitteredLink)
{
	WpClient c(0);
	const double ticMS = 1000.0 / RATE;
	unsigned int seed = 4242;
	int next = 1, still = 0, gaps = 0;
	double due = ticMS, last = 0.0, was = 0.0;
	c.Tic();
	for (int tic = 1; tic < 35 * 61; ++tic)
	{
		for (; due <= tic * ticMS + 7.0; due = last)
		{
			c.Note(wp_Record(next++));
			seed = seed * 1103515245u + 12345u;
			const double held = (next > 35) ? ((seed >> 16) % 1000) * 0.06 : 0.0;
			last = (next * ticMS + held > last) ? next * ticMS + held : last;
		}
		c.Tic();
		SnapWatchRecord out;
		ASSERT_TRUE(ComputeWatchShown(c.w, out));
		still += (wp_Y(out) - was < 0.8) ? 1 : 0;
		gaps += (c.play.lead == SNAP_PLAY_AHEAD) ? 1 : 0;
		EXPECT_TRUE((tic > 34) || (c.play.lead == 0)) << tic;
		was = wp_Y(out);
	}
	EXPECT_GT(gaps, 35 * 60 / 20);
	EXPECT_LE(still, 35 * 60 / 200);
}

TEST(SnapshotWatchPlay, ASpareWaitsUntilRecordsComeSteadily)
{
	WpClient c(100);
	int newest = 100;
	c.Tic();
	for (int k = 0; k < 2; ++k)		// two at once
		c.Note(wp_Record(++newest));
	c.Tic();
	EXPECT_EQ(newest - 1, c.w.shown);
	for (unsigned int k = 2; k < RATE; ++k)
	{
		c.Note(wp_Record(++newest));
		c.Tic();
		EXPECT_EQ(newest - 1, c.w.shown);
	}
	c.Note(wp_Record(++newest));
	c.Tic();
	EXPECT_EQ(newest, c.w.shown);
}

TEST(SnapshotWatchPlay, MoreThanOneSpareIsPlayedTwoATic)
{
	WpClient c(100);
	for (int k = 101; k <= 105; ++k)
		c.Note(wp_Record(k));
	const int want[4] = { 102, 104, 105, 105 };
	for (int k = 0; k < 4; ++k)
	{
		c.Tic();
		EXPECT_EQ(want[k], c.w.shown);
	}
}

// [Kaori-Chani] Legacy's own drain of what waits past where they are drawn, over the same arrivals,
// which the plays must match tic for tic, but for the half of a tic given back.
TEST(SnapshotWatchPlay, ItPlaysWhatLegacysBufferPlays)
{
	WpClient c(0);
	c.Tic();
	unsigned int arrivals = 0, seed = 12345;
	int newest = 0, owed = 0, played = 0;
	for (int tic = 1; tic < 5000; ++tic)
	{
		seed = seed * 1103515245u + 12345u;
		// [Kaori-Chani] One a tic on the whole, at times steady, at times held back.
		++owed;
		const bool bHeld = ((tic / 100) % 3 != 0) && (((seed >> 16) % 3) == 0) && (owed < 4);
		const int came = bHeld ? 0 : owed;
		owed -= came;
		for (int k = 0; k < came; ++k)
			c.Note(wp_Record(++newest));
		arrivals = zx::netclient::ComputeConsistentArrivals(arrivals, came ? tic : 0, tic);
		const int from = c.play.played + c.play.lead / SNAP_PLAY_AHEAD;
		const std::vector<int> order = zx::netclient::ComputeMoveDrainOrder(
			{ { true, (unsigned int)((newest > from) ? newest - from : 0), arrivals } }, RATE);
		const bool bHalf = (c.play.lead == SNAP_PLAY_AHEAD / 2);
		c.Tic();
		if (bHalf || (c.play.lead != 0))
			continue;
		ASSERT_EQ(from + (int)order.size(), c.play.played) << "tic " << tic;
		++played;
	}
	EXPECT_GT(played, 3000);
}

TEST(SnapshotWatchPlay, ALostTicIsDrawnBetweenItsNeighbours)
{
	WpClient c(100);
	c.Tic();
	EXPECT_EQ(100, c.w.shown);
	c.Note(wp_Record(102));		// 101 is lost
	EXPECT_EQ(100, c.w.from) << "a lost snapshot is not a player away";
	c.Tic();
	EXPECT_EQ(101, c.w.shown);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_EQ(101, out.tic);
	EXPECT_EQ(808.0, wp_Y(out));
	EXPECT_EQ(800.0, (double)out.told[1] / 65536.0) << "and where they were told";
	EXPECT_EQ(101u * 0x01000000u, out.angle);
	EXPECT_EQ((WORD)100, out.misc);
	ASSERT_TRUE(out.bView);
	EXPECT_EQ(10100, out.view.viewZ);
	EXPECT_EQ(-1010, out.view.pitch);
	EXPECT_EQ(606, out.view.bob);
	EXPECT_EQ(100, out.view.buttons);
	c.Note(wp_Record(103));
	c.Tic();
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_EQ(816.0, wp_Y(out));
}

TEST(SnapshotWatchPlay, AnAngleTurnsTheShortWayOverALostTic)
{
	WpClient c(100);
	SnapWatchRecord r = wp_Record(100);
	r.angle = 0x02000000u;
	r.pitch = 0xFF000000u;
	r.bStands = true;
	c.Note(r);
	r = wp_Record(102);
	r.angle = 0xFE000000u;
	r.pitch = 0x03000000u;
	c.Note(r);
	c.Tic();
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_EQ(0u, out.angle);
	EXPECT_EQ(0x01000000u, out.pitch);
	EXPECT_FALSE(out.bStands) << "and stands only where both sides do";
}

TEST(SnapshotWatchPlay, ALostTicBesideOneWithNoViewHasNone)
{
	WpClient c(100);
	c.Note(wp_Record(102, false));
	c.Tic();
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_EQ(808.0, wp_Y(out));
	EXPECT_FALSE(out.bView);
}

TEST(SnapshotWatchPlay, ALaterHalfOfATicKeepsTheFirstsViewAndLanding)
{
	WpClient c(100);
	c.Note(wp_Record(101, true, true));
	SnapWatchRecord half = wp_Record(101, false);
	half.at[1] = 0;
	half.view = SnapWatchView();
	c.Note(half);
	c.Note(wp_Record(99));		// an older one is let go
	EXPECT_EQ(101, c.play.newest);
	EXPECT_EQ(101, c.w.newest);
	c.Tic();
	EXPECT_TRUE(c.w.bLands);
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_EQ(0.0, wp_Y(out));
	ASSERT_TRUE(out.bView);
	EXPECT_EQ(10100, out.view.viewZ);
}

// [Kaori-Chani] One who lands is there at once and stays, the tic all share going on as it did.
TEST(SnapshotWatchPlay, ATeleportSkipsWhatWaitedBeforeItForThatPlayerAlone)
{
	WpClient c(100);
	for (int k = 101; k <= 105; ++k)
		c.Note(wp_Record(k, true, (k == 102) || (k == 104)));
	const int want[4] = { 104, 104, 105, 105 }, played[4] = { 102, 104, 105, 105 };
	for (int k = 0; k < 4; ++k)
	{
		c.Tic();
		EXPECT_EQ(want[k], c.w.shown);
		EXPECT_EQ(played[k], c.play.played);
		EXPECT_EQ(k == 0, c.w.bLands);
	}
}

TEST(SnapshotWatchPlay, ACommandsMoveStandsTillANewerRecordComes)
{
	WpClient c(100);
	for (int k = 101; k <= 103; ++k)
		c.Note(wp_Record(k));
	ComputeWatchMoved(c.w);
	SnapWatchRecord out;
	for (int k = 1; k < 3; ++k)
	{
		c.Tic();
		EXPECT_FALSE(ComputeWatchShown(c.w, out));
		EXPECT_FALSE(c.w.bLands);
	}
	c.Note(wp_Record(104));
	c.Note(wp_Record(105));
	EXPECT_FALSE(ComputeWatchShown(c.w, out));
	c.Tic();
	EXPECT_TRUE(c.w.bLands);
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_EQ(104, out.tic);
	c.Tic();
	EXPECT_EQ(105, c.w.shown);
	EXPECT_FALSE(c.w.bLands);
}

TEST(SnapshotWatchPlay, OneAwayForASnapshotStartsAgain)
{
	WpClient c(100);
	c.Tic();
	c.Note(wp_Record(101));
	c.Tic();
	c.Without(102);
	c.Note(wp_Record(103));
	EXPECT_EQ(103, c.w.from);
	c.Tic();
	EXPECT_EQ(102, c.play.played);
	EXPECT_EQ(103, c.w.shown);
	EXPECT_TRUE(c.w.bLands);
}

TEST(SnapshotWatchPlay, AStallSkipsAheadAndNobodySlidesOverIt)
{
	WpClient c(100);
	c.Tic();
	for (int k = 101; k <= 114; ++k)
		c.Note(wp_Record(k));
	c.Tic();
	EXPECT_EQ(114 - SNAP_PLAY_BACK, c.w.shown);
	EXPECT_TRUE(c.w.bLands);
	c.Tic();
	EXPECT_EQ(114 - SNAP_PLAY_BACK + 2, c.w.shown);
	EXPECT_FALSE(c.w.bLands);
}

// [Kaori-Chani] A record in the history a shot is rewound by, under the tic after its own.
static void wp_Note(SnapPast& past, int tic)
{
	const SnapWatchRecord r = wp_Record(tic);
	const SnapPastPlace place = { r.at[0], r.at[1], r.at[2], 0, false,
		{ r.ahead[0], r.ahead[1], r.ahead[2] }, 0, false };
	ComputePastNote(past, tic + 1, place);
}

// [Kaori-Chani] Where a frame starts its slide from must be on the path a shot's tic is looked for
// on once one more snapshot has come, or the shot is rewound to another place.
TEST(SnapshotWatchPlay, NoFrameDrawsAPlayerFurtherBackThanAShotIsRewound)
{
	const int spreads[4] = { 20, 60, 100, 200 }, stalls[4] = { 0, 150, 400, 1000 };
	const double ticMS = 1000.0 / RATE;
	unsigned int seed = 777;
	int worst = 0;
	for (int run = 0; run < 16; ++run)
	{
		WpClient c(0);
		SnapPast past;
		ComputePastReset(past);
		wp_Note(past, 0);
		c.Tic();
		int next = 1;
		double was = 1.0;
		fixed_t from[3] = { 0, 0, 0 };
		double last = 0.0, due = ticMS;
		for (int tic = 1; tic < 35 * 60; ++tic)
		{
			for (; due <= tic * ticMS + 7.0; )
			{
				wp_Note(past, next);
				c.Note(wp_Record(next++));
				seed = seed * 1103515245u + 12345u;
				due = next * ticMS + ((seed >> 16) % 1000) * spreads[run % 4] / 1000.0;
				const double held = (int)(next * ticMS / 5000.0) * 5000.0 + stalls[run / 4];
				due = (due < held) ? held : due;
				last = due = (due < last) ? last : due;
			}
			c.Tic();
			SnapWatchRecord out;
			ASSERT_TRUE(ComputeWatchShown(c.w, out));
			const double now = c.w.shown + 1 + (double)c.w.lead / SNAP_PLAY_AHEAD;
			const double start = c.w.bLands ? now : was;
			const int back = c.play.newest + 2 - (int)start;
			worst = (back > worst) ? back : worst;
			ASSERT_LE(back, SNAP_DRAWN_BACK) << "run " << run << " tic " << tic;
			for (int end = 0; end < 2; ++end)
			{
				// [Kaori-Chani] Told by the command after one more snapshot, as a server reads it.
				const fixed_t* const at = (end || c.w.bLands) ? out.at : from;
				const int echo = c.play.newest + 1;
				SnapDrawnEntry found = SnapDrawnEntry();
				ASSERT_TRUE(ComputeDrawnPlace(past, at, found, c.play.ahead));
				ASSERT_NEAR(end ? now : start, found.tic, 0.01) << "run " << run << " tic " << tic;
				ASSERT_FALSE(found.bOwnTics);
				const SnapDrawnTold told = ComputeDrawnTell(echo, found.tic, &found, 1,
					c.play.ahead);
				SnapPastPlace put;
				ASSERT_TRUE(ComputePastAt(past, echo * SNAP_DRAWN_STEPS
					- ComputeDrawnBehind(told.all), put, ComputeDrawnAheadOf(told, echo, 0)));
				ASSERT_NEAR((double)at[0], (double)put.x, 1000.0) << run << " tic " << tic;
				ASSERT_NEAR((double)at[1], (double)put.y, 1000.0) << run << " tic " << tic;
			}
			was = now;
			for (int a = 0; a < 3; ++a)
				from[a] = out.at[a];
		}
	}
	EXPECT_EQ(SNAP_DRAWN_BACK, worst) << "the runs never reached the limit";
}

TEST(SnapshotWatchPlay, ALostTicWithNoneHeldBeforeItTakesTheNext)
{
	WpClient c(100);
	for (int k = 103; k <= 118; ++k)
	{
		if (k != 104)
			c.Note(wp_Record(k));
	}
	// [Kaori-Chani] 118's slot was 102's and 103's is the oldest held, so nothing lies before 104.
	c.w.at[103 % SNAP_WATCH_TICS].tic = 0;
	c.w.shown = 104;
	SnapWatchRecord out;
	ASSERT_TRUE(ComputeWatchShown(c.w, out));
	EXPECT_EQ(105, out.tic);
}

TEST(SnapshotWatchPlay, AGapWithNothingAfterItShowsNothing)
{
	WpClient c(100);
	c.w.at[100 % SNAP_WATCH_TICS].tic = 0;
	SnapWatchRecord out;
	EXPECT_FALSE(ComputeWatchShown(c.w, out));
}

TEST(SnapshotWatchPlay, AStandersHeightIsTheFloorsUnlessItDropsAway)
{
	SnapWatchRecord r = wp_Record(100);
	const fixed_t unit = fixed_t::FromRaw(65536);
	r.at[2] = unit * 64;
	EXPECT_EQ((unit * 64).Raw(), ComputeWatchHeight(r, unit * 70, 2).Raw());
	r.bStands = true;
	EXPECT_EQ((unit * 70).Raw(), ComputeWatchHeight(r, unit * 70, 2).Raw());
	EXPECT_EQ((unit * 40).Raw(), ComputeWatchHeight(r, unit * 40, 2).Raw());
	EXPECT_EQ((unit * 64).Raw(), ComputeWatchHeight(r, unit * 37, 2).Raw());
}

TEST(SnapshotWatchPlay, AFrameShowsATicBetweenItsTwoPlays)
{
	SnapPlay p = SnapPlay();
	p.played = 500;
	EXPECT_DOUBLE_EQ(501.0, ComputePlayShown(p)) << "each place drawn is a tic on from its record";
	p.lead = 1;
	EXPECT_DOUBLE_EQ(501.5, ComputePlayShown(p));

	SnapPlayShown s = SnapPlayShown();
	const fixed_t half = fixed_t::FromRaw(32768), whole = fixed_t::FromRaw(65536);
	EXPECT_DOUBLE_EQ(-1.0, ComputePlayShownAt(s, 72, half, -1.0)) << "no play yet";
	ComputePlayShownNote(s, 70, 501.0);
	EXPECT_DOUBLE_EQ(-1.0, ComputePlayShownAt(s, 72, half, -1.0));
	ComputePlayShownNote(s, 71, 502.0);
	EXPECT_DOUBLE_EQ(501.5, ComputePlayShownAt(s, 72, half, -1.0));
	EXPECT_DOUBLE_EQ(502.0, ComputePlayShownAt(s, 72, whole, -1.0));
	EXPECT_DOUBLE_EQ(-1.0, ComputePlayShownAt(s, 73, half, -1.0)) << "drawn past the last play";
	ComputePlayShownNote(s, 79, 510.0);
	EXPECT_DOUBLE_EQ(-1.0, ComputePlayShownAt(s, 72, half, -1.0)) << "its play's slot is another's";
	EXPECT_DOUBLE_EQ(-1.0, ComputePlayShownAt(s, 80, half, -1.0));
}
