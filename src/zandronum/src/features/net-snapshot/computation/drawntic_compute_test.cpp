// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: drawntic_compute_test.cpp
//
// Description: A player's places by tic, the tic a drawn place falls on, the
// value a fill shares, and the move command's byte, from a client's drawing to
// the place a server rewinds to.
//
//-----------------------------------------------------------------------------

#include <math.h>
#include <gtest/gtest.h>
#include <string>

#include "features/net-snapshot/computation/smooth_compute.h"
#include "features/net-snapshot/computation/stand_compute.h"
#include "features/net-snapshot/computation/drawntic_compute.h"

using namespace zx::netsnapshot;

static fixed_t dt_U(double units)
{
	return (fixed_t)(long long)(units * 65536.0);
}

static double dt_D(fixed_t v)
{
	return (double)v / 65536.0;
}

static SnapPastPlace dt_Place(double x, double y = 0.0, double z = 0.0, bool bLanded = false)
{
	SnapPastPlace p;
	p.x = dt_U(x); p.y = dt_U(y); p.z = dt_U(z);
	p.height = dt_U(56.0);
	p.bLanded = bLanded;
	p.ahead[0] = p.x;
	p.ahead[1] = p.y;
	p.ahead[2] = p.z;
	p.hang = 0;
	p.bCorpse = false;
	return p;
}

// [Kaori-Chani] A player running `step` units a tic along x, noted from tic `from` to `to`.
static SnapPast dt_Run(int from, int to, double step)
{
	SnapPast p;
	p.bHave = false;
	for (int t = from; t <= to; ++t)
		ComputePastNote(p, t, dt_Place(step * (t - from)));
	return p;
}

// [Kaori-Chani] Player `player` as a fill drew them at `x`, along their history.
static SnapDrawnEntry dt_Drawn(const SnapPast& p, int player, double x)
{
	SnapDrawnEntry e = SnapDrawnEntry();
	const fixed_t at[3] = { dt_U(x), 0, 0 };
	EXPECT_TRUE(ComputeDrawnPlace(p, at, e));
	e.player = player;
	return e;
}

// [Kaori-Chani] The units a server that holds `p` puts player `player` from `x`, as told.
static double dt_ServerOff(const SnapPast& p, int player, double x, int echo,
	const SnapDrawnTold& told)
{
	SnapPastPlace at;
	EXPECT_TRUE(ComputePastAt(p, echo * 16 - ComputeDrawnBehind(ComputeDrawnToldOf(told, player)),
		at));
	return fabs(dt_D(at.x) - x);
}

TEST(SnapDrawnTic, APlaceIsTakenAtATicAndBetweenTwo)
{
	const SnapPast p = dt_Run(100, 110, 8.0);
	SnapPastPlace at;
	ASSERT_TRUE(ComputePastAt(p, 105 * 16, at));
	EXPECT_DOUBLE_EQ(40.0, dt_D(at.x));
	EXPECT_DOUBLE_EQ(56.0, dt_D(at.height));
	ASSERT_TRUE(ComputePastAt(p, 105 * 16 + 4, at));
	EXPECT_DOUBLE_EQ(42.0, dt_D(at.x));
	ASSERT_TRUE(ComputePastAt(p, 110 * 16, at));
	EXPECT_DOUBLE_EQ(80.0, dt_D(at.x));
	EXPECT_FALSE(ComputePastAt(p, 110 * 16 + 1, at)) << "past the newest";
	EXPECT_FALSE(ComputePastAt(p, 100 * 16 - 1, at)) << "before the oldest";
	EXPECT_FALSE(ComputePastAt(p, 20 * 16, at)) << "further back than it holds";
	EXPECT_FALSE(ComputePastAt(p, -1, at));
	SnapPast none;
	ComputePastReset(none);
	EXPECT_FALSE(ComputePastAt(none, 0, at));
}

TEST(SnapDrawnTic, AHistoryWrapsAndLeavesOutAnOlderNote)
{
	SnapPast p = dt_Run(100, 300, 2.0);
	SnapPastPlace at;
	ASSERT_TRUE(ComputePastAt(p, (300 - SNAP_PAST_TICS + 1) * 16, at));
	EXPECT_DOUBLE_EQ(2.0 * (200 - SNAP_PAST_TICS + 1), dt_D(at.x));
	EXPECT_FALSE(ComputePastAt(p, (300 - SNAP_PAST_TICS) * 16, at));
	EXPECT_FALSE(ComputePastAt(p, (300 - SNAP_PAST_TICS) * 16 + 8, at));
	ComputePastNote(p, 299, dt_Place(-999.0));
	ASSERT_TRUE(ComputePastAt(p, 299 * 16, at));
	EXPECT_DOUBLE_EQ(398.0, dt_D(at.x));
	// [Kaori-Chani] The same tic's again is its later part, and takes over.
	ComputePastNote(p, 300, dt_Place(401.0));
	ASSERT_TRUE(ComputePastAt(p, 300 * 16, at));
	EXPECT_DOUBLE_EQ(401.0, dt_D(at.x));
	ComputePastReset(p);
	EXPECT_FALSE(ComputePastAt(p, 300 * 16, at));
}

TEST(SnapDrawnTic, AMissedSnapshotIsBridged)
{
	SnapPast p = dt_Run(100, 103, 8.0);
	ComputePastNote(p, 107, dt_Place(56.0));
	SnapPastPlace at;
	ASSERT_TRUE(ComputePastAt(p, 105 * 16, at));
	EXPECT_DOUBLE_EQ(40.0, dt_D(at.x));
	const fixed_t drawn[3] = { dt_U(48.0), 0, 0 };
	SnapDrawnEntry e;
	ASSERT_TRUE(ComputeDrawnPlace(p, drawn, e));
	EXPECT_DOUBLE_EQ(106.0, e.tic);
	EXPECT_DOUBLE_EQ(8.0, e.step);
}

TEST(SnapDrawnTic, OnlyATeleportIsDrawnWhereItLands)
{
	SnapPast p = dt_Run(100, 105, 8.0);
	ComputePastNote(p, 106, dt_Place(50.0, 0.0, 0.0, true));
	SnapPastPlace at;
	ASSERT_TRUE(ComputePastAt(p, 105 * 16 + 1, at));
	EXPECT_DOUBLE_EQ(50.0, dt_D(at.x));
	// [Kaori-Chani] A second note of the tic it landed on has it land still.
	ComputePastNote(p, 106, dt_Place(50.0));
	ASSERT_TRUE(ComputePastAt(p, 105 * 16 + 1, at));
	EXPECT_DOUBLE_EQ(50.0, dt_D(at.x));
	EXPECT_TRUE(ComputePastLanded(p, 106));
	EXPECT_FALSE(ComputePastLanded(p, 105)) << "before the teleport";
	EXPECT_FALSE(ComputePastLanded(p, 107)) << "a tic not held";
	ComputePastNote(p, 107, dt_Place(900.0));
	EXPECT_FALSE(ComputePastLanded(p, 107)) << "a far step nothing told as a teleport";
	EXPECT_FALSE(ComputePastLanded(SnapPast(), 0));
	ASSERT_TRUE(ComputePastAt(p, 106 * 16 + 8, at));
	EXPECT_DOUBLE_EQ(475.0, dt_D(at.x)) << "so it is slid, as its mirror is";
	ComputePastNote(p, 112, dt_Place(1000.0));
	ASSERT_TRUE(ComputePastAt(p, 107 * 16 + 40, at));
	EXPECT_DOUBLE_EQ(950.0, dt_D(at.x));
	// [Kaori-Chani] One just landed has no step to be read along, however they ran before.
	p = dt_Run(100, 105, 8.0);
	ComputePastNote(p, 106, dt_Place(500.0, 0.0, 0.0, true));
	const fixed_t drawn[3] = { dt_U(500.0), 0, 0 };
	SnapDrawnEntry e;
	ASSERT_TRUE(ComputeDrawnPlace(p, drawn, e));
	EXPECT_DOUBLE_EQ(106.0, e.tic);
	EXPECT_DOUBLE_EQ(0.0, e.step);
}

// [Kaori-Chani] The slide and the rewind go by one rule, so a shot at a player at 40 units a tic is
// traced to where each frame of the slide drew them.
// [Kaori-Chani] One who hangs has their heights the other way up, so none is taken between the two.
TEST(SnapDrawnTic, OneWhoTurnsOverIsDrawnThereAtOnce)
{
	SnapPast p = dt_Run(100, 104, 8.0);
	EXPECT_EQ(fixed_t(0), ComputePastHangAt(p, 104, dt_U(56.0)));
	SnapPastPlace hung = dt_Place(40.0, 0.0, -256.0);
	hung.hang = dt_U(56.0);
	hung.ahead[0] = dt_U(48.0);
	ComputePastNote(p, 105, hung);
	EXPECT_EQ(dt_U(30.0), ComputePastHangAt(p, 105, dt_U(30.0))) << "a living one's body's";
	EXPECT_EQ(fixed_t(0), ComputePastHangAt(p, 104, dt_U(30.0))) << "not yet hung there";
	EXPECT_EQ(dt_U(30.0), ComputePastHangAt(p, 90, dt_U(30.0))) << "the newest where none is held";
	EXPECT_TRUE(ComputePastLanded(p, 105));
	SnapPastPlace at;
	ASSERT_TRUE(ComputePastAt(p, 104 * SNAP_DRAWN_STEPS + 4, at));
	EXPECT_EQ(at.z, hung.z);
	EXPECT_EQ(at.ahead[0], hung.x) << "and no further on";
	hung.x = dt_U(48.0);
	ComputePastNote(p, 106, hung);
	EXPECT_FALSE(ComputePastLanded(p, 106));
	ComputePastNote(p, 107, dt_Place(56.0));
	EXPECT_TRUE(ComputePastLanded(p, 107));
	EXPECT_EQ(fixed_t(0), ComputePastHangAt(p, 107, dt_U(30.0)));
	ComputePastReset(p);
	EXPECT_EQ(fixed_t(0), ComputePastHangAt(p, 107, dt_U(30.0)));
}

// [Kaori-Chani] A record has any corpse a quarter as tall as it stood, 14 of 56, but ice stands the
// body up again and a class may name a death height, so its place is turned back by the record's.
TEST(SnapDrawnTic, AHungCorpseIsRewoundToWhereItsRecordHasIt)
{
	const double ceiling = 200.0;
	for (const double body : { 14.0, 56.0, 20.0, 8.0 })
	{
		// [Kaori-Chani] They run along the ceiling, die at 105 and slide on, the body's top on it.
		SnapPast p;
		p.bHave = false;
		for (int tic = 100; tic <= 110; ++tic)
		{
			const bool bCorpse = (tic >= 105);
			const double hang = bCorpse ? 14.0 : 56.0, height = bCorpse ? body : 56.0;
			SnapPastPlace at = dt_Place(8.0 * (tic - 100));
			at.z = at.ahead[2] = ComputeStandTurn(dt_U(ceiling - height), dt_U(hang));
			at.height = dt_U(height);
			at.hang = dt_U(hang);
			at.bCorpse = bCorpse;
			ComputePastNote(p, tic, at);
			EXPECT_FALSE(ComputePastLanded(p, tic)) << body << " at " << tic;
		}
		for (int tic = 103; tic <= 110; ++tic)
		{
			const double height = (tic >= 105) ? body : 56.0;
			const fixed_t z = dt_U(ceiling - height);
			SnapPastPlace put;
			ASSERT_TRUE(ComputePastAt(p, tic * SNAP_DRAWN_STEPS, put));
			EXPECT_EQ(z, ComputeStandTurn(put.z, ComputePastHang(put, put.height)))
				<< body << " at " << tic;
			// [Kaori-Chani] And a client finds the tic it drew them on, the newest a corpse or not.
			const fixed_t drawn[3] = { dt_U(8.0 * (tic - 100)), 0,
				ComputeStandTurn(z, ComputePastHangAt(p, tic, dt_U(height))) };
			SnapDrawnEntry e = SnapDrawnEntry();
			ASSERT_TRUE(ComputeDrawnPlace(p, drawn, e));
			EXPECT_NEAR((double)tic, e.tic, 0.001) << body;
		}
	}
}

TEST(SnapDrawnTic, AFastPlayerIsRewoundToWhereTheirSlideDrewThem)
{
	const SnapPast p = dt_Run(100, 110, 40.0);
	const fixed_t want[3] = { dt_U(400.0), 0, 0 };
	fixed_t pos[3] = { dt_U(360.0), 0, 0 }, prev[3] = { 0, 0, 0 };
	ComputeSlideFrame(true, true, want, 1, pos, prev, true);
	for (int k = 0; k <= 16; ++k)
	{
		const fixed_t drawn[3] = { prev[0] + (pos[0] - prev[0]) * k / 16, 0, 0 };
		EXPECT_DOUBLE_EQ(360.0 + 2.5 * k, dt_D(drawn[0])) << k;
		SnapDrawnEntry e;
		ASSERT_TRUE(ComputeDrawnPlace(p, drawn, e));
		EXPECT_DOUBLE_EQ(109.0 + k / 16.0, e.tic) << k;
		SnapPastPlace at;
		ASSERT_TRUE(ComputePastAt(p, 109 * 16 + k, at));
		EXPECT_DOUBLE_EQ(dt_D(drawn[0]), dt_D(at.x)) << k;
	}
}

TEST(SnapDrawnTic, ADrawnPlaceFallsOnItsTic)
{
	const SnapPast p = dt_Run(100, 110, 8.0);
	SnapDrawnEntry e;
	const fixed_t mid[3] = { dt_U(74.0), 0, 0 };
	ASSERT_TRUE(ComputeDrawnPlace(p, mid, e));
	EXPECT_DOUBLE_EQ(109.25, e.tic);
	EXPECT_DOUBLE_EQ(8.0, e.step);
	const fixed_t older[3] = { dt_U(60.0), 0, 0 };
	ASSERT_TRUE(ComputeDrawnPlace(p, older, e));
	EXPECT_DOUBLE_EQ(107.5, e.tic);
	const fixed_t past[3] = { dt_U(90.0), 0, 0 };
	ASSERT_TRUE(ComputeDrawnPlace(p, past, e));
	EXPECT_DOUBLE_EQ(110.0, e.tic);
	SnapPast none;
	ComputePastReset(none);
	EXPECT_FALSE(ComputeDrawnPlace(none, mid, e));
}

TEST(SnapDrawnTic, OneWhoStandsHasTheNewestTicAndOneStartingTheLast)
{
	SnapPast p = dt_Run(100, 110, 0.0);
	const fixed_t here[3] = { 0, 0, 0 };
	SnapDrawnEntry e;
	ASSERT_TRUE(ComputeDrawnPlace(p, here, e));
	EXPECT_DOUBLE_EQ(110.0, e.tic);
	EXPECT_DOUBLE_EQ(0.0, e.step);
	EXPECT_EQ(&p, e.past);
	EXPECT_EQ(here[0], e.at[0]);
	ComputePastNote(p, 111, dt_Place(6.0));
	const fixed_t half[3] = { dt_U(3.0), 0, 0 };
	ASSERT_TRUE(ComputeDrawnPlace(p, half, e));
	EXPECT_DOUBLE_EQ(110.5, e.tic);
	EXPECT_DOUBLE_EQ(6.0, e.step);
}

TEST(SnapDrawnTic, AFillTakesTheTicThatPutsItsPlayersTheFewestUnitsOff)
{
	SnapDrawnFit fit;
	EXPECT_FALSE(ComputeDrawnFit(NULL, 0, fit));
	const SnapDrawnEntry still[1] = { { 110.0, 0.0 } };
	EXPECT_FALSE(ComputeDrawnFit(still, 1, fit)) << "none moving";
	const SnapDrawnEntry one[1] = { { 109.5, 8.0 } };
	ASSERT_TRUE(ComputeDrawnFit(one, 1, fit));
	EXPECT_DOUBLE_EQ(109.5, fit.tic);
	EXPECT_DOUBLE_EQ(0.0, fit.apart);
	EXPECT_DOUBLE_EQ(0.0, fit.offUnits);
	EXPECT_EQ(1u, fit.movers);
	const SnapDrawnEntry e[5] = { { 90.0, 0.0 }, { 110.0, 1.0 }, { 109.5, 8.0 }, { 109.25, 2.0 },
		{ 112.0, 0.0 } };
	ASSERT_TRUE(ComputeDrawnFit(e, 5, fit));
	EXPECT_EQ(3u, fit.movers) << "the two who stand aren't fitted";
	EXPECT_DOUBLE_EQ(109.5, fit.tic) << "the runner's, not the creeper's";
	EXPECT_DOUBLE_EQ(0.75, fit.apart);
	EXPECT_DOUBLE_EQ(0.5, fit.offUnits);
}

TEST(SnapDrawnTic, TheByteTellsTheSixteenthsBackFromTheEcho)
{
	const struct { int echo; double drawn; int behind; } c[] = {
		{ 110, 110.0, 0 },
		{ 110, 109.75, 4 },
		{ 110, 109.0, 16 },
		{ 110, 108.96, 17 },	// the nearest sixteenth
		{ 110, 108.0, 32 },
		{ 110, 106.5, 56 },
		{ 110, 96.125, 222 },	// as far as it tells
		{ 110, 96.0, 222 },
		{ 110, 20.0, 222 },
		{ 110, 110.5, -8 },		// drawn on a snapshot past the echo
		{ 110, 111.0, -16 },
		{ 110, 112.0, -32 },
		{ 110, 112.5, -32 },	// and past what it tells
	};
	for (unsigned int k = 0; k < sizeof(c) / sizeof(c[0]); ++k)
	{
		const BYTE told = ComputeDrawnByte(c[k].echo, c[k].drawn);
		EXPECT_NE(0, told) << k;
		EXPECT_EQ(c[k].behind, ComputeDrawnBehind(told)) << k;
	}
	EXPECT_EQ(0, ComputeDrawnBehind(0));
	EXPECT_EQ(SNAP_DRAWN_MOST - SNAP_DRAWN_AHEAD, ComputeDrawnBehind(255));
}

// [Kaori-Chani] Where a tic's first fill drew on snapshot 108 and the echo is 110: later fills draw
// players on newer snapshots, 1 and 2 tics nearer, and the smoothing holds others 2 and 3 further.
// The byte once told them about that first fill, by a tic either way at most.
TEST(SnapDrawnTic, AByteReachesTicsNearerAndFurtherThanTheFirstFill)
{
	const SnapPast p = dt_Run(90, 110, 13.0);
	const double about[] = { 1.0, 1.8, 2.0, 0.0, -1.0, -2.0, -3.0 };
	for (unsigned int k = 0; k < sizeof(about) / sizeof(about[0]); ++k)
	{
		const double x = 13.0 * (18.0 + about[k]);
		const SnapDrawnEntry e[1] = { dt_Drawn(p, 5, x) };
		EXPECT_NEAR(108.0 + about[k], e[0].tic, 1e-5) << about[k];
		const SnapDrawnTold told = ComputeDrawnTell(110, e[0].tic, e, 1);
		EXPECT_EQ(0u, ComputeDrawnOwn(told)) << about[k];
		EXPECT_LE(dt_ServerOff(p, 5, x, 110, told), 13.0 / 32.0 + 0.001) << about[k];
		SnapDrawnStats s = SnapDrawnStats();
		ComputeDrawnCountTold(s, e, 1, 110, told);
		EXPECT_EQ(0u, s.clamped) << about[k];
		EXPECT_LE(s.toldOffMax, 13.0 / 32.0 + 0.001) << about[k];
	}
}

TEST(SnapDrawnTic, AByteIsTakenWithTheEchoTheClientStandsAt)
{
	EXPECT_TRUE(ComputeDrawnTakes(700, 700));
	EXPECT_FALSE(ComputeDrawnTakes(699, 700)) << "a late one's, or a tic the server refused";
}

// [Kaori-Chani] A client's drawing told and rewound to: every fraction of a run at 13 units a tic,
// up to seven tics behind, lands within the byte's half step of where it was drawn.
TEST(SnapDrawnTic, AServerRewindsToWhereTheClientDrew)
{
	const SnapPast p = dt_Run(100, 120, 13.0);
	for (int k = 0; k <= 224; ++k)
	{
		const double drawnTic = 113.0 + k / 32.0;
		const fixed_t drawn[3] = { dt_U(13.0 * (drawnTic - 100.0)), 0, 0 };
		SnapDrawnEntry e;
		ASSERT_TRUE(ComputeDrawnPlace(p, drawn, e));
		const BYTE told = ComputeDrawnByte(120, e.tic);
		SnapPastPlace at;
		ASSERT_TRUE(ComputePastAt(p, 120 * 16 - ComputeDrawnBehind(told), at));
		EXPECT_NEAR(dt_D(drawn[0]), dt_D(at.x), 13.0 / 32.0 + 0.001) << k;
	}
}

TEST(SnapDrawnTic, TheFillsAreCountedAndPrinted)
{
	SnapDrawnStats s = SnapDrawnStats();
	char text[512];
	ComputeDrawnText(s, text, sizeof(text));
	EXPECT_NE(std::string::npos,
		std::string(text).find("players: 0 commands with one moving, 0.000"));
	const SnapDrawnFit alone = { 109.5, 0.0, 0.0, 1 }, far = { 109.0, 0.5, 4.0, 2 };
	const SnapDrawnFit near = { 109.0, 0.25, 2.0, 3 };
	ComputeDrawnCount(s, alone, 110);
	ComputeDrawnCount(s, far, 110);
	ComputeDrawnCount(s, near, 110);
	ComputeDrawnText(s, text, sizeof(text));
	EXPECT_EQ(std::string("drawn players: 3 commands with one moving, 0.833 tics behind the newest"
		" snapshot on average | 2 with two or more, 0.375 tics apart on average and 0.500 at most,"
		" one value 4.00 u off at most | 0 commands told it, with 0.000 players told apart on"
		" average and 0 at most, 0 past the byte's reach, 0 on a tic drawn ahead, 0.00 u off at"
		" most as told"), text);
}

// [Kaori-Chani] A runner drawn half a tic back beside one starting from rest, drawn three and a
// half back: the runner's tic, which suits both best, puts the other a whole step off, and with
// their own told too each is where they were drawn, to the byte's rounding.
TEST(SnapDrawnTic, EachPlayerIsToldTheirOwnTicWhereOneForAllIsWrong)
{
	const SnapPast runner = dt_Run(90, 110, 13.0);
	SnapPast starter = dt_Run(90, 106, 0.0);
	for (int tic = 107; tic <= 110; ++tic)
		ComputePastNote(starter, tic, dt_Place(6.0));
	const double at[2] = { 13.0 * 19.5, 3.0 };
	const SnapDrawnEntry e[2] = { dt_Drawn(runner, 1, at[0]), dt_Drawn(starter, 2, at[1]) };
	EXPECT_DOUBLE_EQ(106.5, e[1].tic);
	SnapDrawnFit fit;
	ASSERT_TRUE(ComputeDrawnFit(e, 2, fit));
	EXPECT_DOUBLE_EQ(109.5, fit.tic);
	SnapDrawnTold shared = SnapDrawnTold();
	shared.all = ComputeDrawnByte(110, fit.tic);
	EXPECT_DOUBLE_EQ(3.0, dt_ServerOff(starter, 2, at[1], 110, shared));
	const SnapDrawnTold told = ComputeDrawnTell(110, fit.tic, e, 2);
	EXPECT_EQ(shared.all, told.all);
	EXPECT_EQ(1u, ComputeDrawnOwn(told));
	EXPECT_EQ(told.all, ComputeDrawnToldOf(told, 1));
	EXPECT_EQ(ComputeDrawnByte(110, 106.5), ComputeDrawnToldOf(told, 2));
	EXPECT_LE(dt_ServerOff(runner, 1, at[0], 110, told), 13.0 / 32.0);
	EXPECT_LE(dt_ServerOff(starter, 2, at[1], 110, told), 6.0 / 32.0);

	SnapDrawnStats s = SnapDrawnStats();
	ComputeDrawnCountTold(s, e, 2, 110, shared);
	EXPECT_DOUBLE_EQ(3.0, s.toldOffMax);
	EXPECT_EQ(0u, s.own);
	s = SnapDrawnStats();
	ComputeDrawnCountTold(s, e, 2, 110, told);
	ComputeDrawnCountTold(s, e, 1, 110, shared);
	EXPECT_LE(s.toldOffMax, 13.0 / 32.0);
	EXPECT_EQ(2u, s.told);
	EXPECT_EQ(1u, s.own);
	EXPECT_EQ(1u, s.ownMax);
	char text[512];
	ComputeDrawnText(s, text, sizeof(text));
	EXPECT_NE(std::string::npos, std::string(text).find(
		"| 2 commands told it, with 0.500 players told apart on average and 1 at most, 0 past"));
}

// [Kaori-Chani] One whose tic is another's but whose place is right on both is not told apart, and
// one who stopped, landed or came into view after the shared tic is, though they stand.
TEST(SnapDrawnTic, OneWhoStandsIsToldApartOnlyWhereTheSharedTicIsBeforeTheyStopped)
{
	const SnapPast still = dt_Run(90, 110, 0.0);
	SnapPast stopped = dt_Run(90, 107, 8.0), landed = dt_Run(90, 109, 0.0), seen;
	for (int tic = 108; tic <= 110; ++tic)
		ComputePastNote(stopped, tic, dt_Place(8.0 * 17.0));
	ComputePastNote(landed, 110, dt_Place(400.0, 0.0, 0.0, true));
	seen.bHave = false;
	ComputePastNote(seen, 110, dt_Place(50.0));
	const SnapDrawnEntry e[4] = { dt_Drawn(still, 1, 0.0), dt_Drawn(stopped, 2, 136.0),
		dt_Drawn(landed, 3, 400.0), dt_Drawn(seen, 4, 50.0) };
	const SnapDrawnTold late = ComputeDrawnTell(110, 109.5, e, 4);
	EXPECT_EQ(1u, ComputeDrawnOwn(late));
	EXPECT_NE(0, late.own[4]) << "one the server may have had elsewhere";
	const SnapDrawnTold early = ComputeDrawnTell(110, 106.5, e, 4);
	EXPECT_EQ(3u, ComputeDrawnOwn(early));
	EXPECT_EQ(0, early.own[1]);
	EXPECT_DOUBLE_EQ(0.0, dt_ServerOff(stopped, 2, 136.0, 110, early));
	EXPECT_DOUBLE_EQ(0.0, dt_ServerOff(landed, 3, 400.0, 110, early));
	SnapDrawnStats s = SnapDrawnStats();
	ComputeDrawnCountTold(s, e, 1, 110, late);
	EXPECT_EQ(1u, s.told) << "one told apart counts, though none moves";
	ComputeDrawnCountTold(s, e, 1, 110, ComputeDrawnTell(110, 109.5, e, 1));
	ComputeDrawnCountTold(s, NULL, 0, 110, ComputeDrawnTell(110, 110.0, NULL, 0));
	EXPECT_EQ(1u, s.told) << "none moving and none told apart";
}

// [Kaori-Chani] A drawn place off the path told: the nearest tic is no better than the shared one,
// so the byte isn't spent.
TEST(SnapDrawnTic, OneNoTicPutsRightIsNotToldApart)
{
	SnapPast p = dt_Run(90, 110, 0.0);
	SnapDrawnEntry e = dt_Drawn(p, 1, 30.0);
	e.tic = 104.0;
	EXPECT_EQ(0u, ComputeDrawnOwn(ComputeDrawnTell(110, 110.0, &e, 1)));
}

TEST(SnapDrawnTic, ACommandPastTheBytesReachIsCounted)
{
	const SnapPast p = dt_Run(90, 110, 12.0);
	const SnapDrawnEntry e[1] = { dt_Drawn(p, 1, 12.0 * 18.0) };
	EXPECT_DOUBLE_EQ(108.0, e[0].tic);
	SnapDrawnStats s = SnapDrawnStats();
	ComputeDrawnCountTold(s, e, 1, 121, ComputeDrawnTell(121, 108.0, e, 1));
	EXPECT_EQ(0u, s.clamped) << "13 tics";
	EXPECT_DOUBLE_EQ(0.0, s.toldOffMax);
	ComputeDrawnCountTold(s, e, 1, 123, ComputeDrawnTell(123, 108.0, e, 1));
	EXPECT_EQ(1u, s.clamped);
	EXPECT_DOUBLE_EQ(12.0 * 1.125, s.toldOffMax) << "13.875 tics told of 15";
	ComputeDrawnCountTold(s, e, 1, 106, ComputeDrawnTell(106, 108.0, e, 1));
	EXPECT_EQ(1u, s.clamped) << "drawn two tics past the echo";
	ComputeDrawnCountTold(s, e, 1, 105, ComputeDrawnTell(105, 108.0, e, 1));
	EXPECT_EQ(4u, s.told);
	EXPECT_EQ(2u, s.clamped) << "and three";
}

TEST(SnapDrawnTic, TheTicsDrawnAheadAreKeptAndTold)
{
	SnapAhead a = SnapAhead();
	EXPECT_FALSE(ComputeAheadIs(a, 0));
	EXPECT_EQ(0, ComputeAheadWord(a, 100));
	for (int tic : { 90, 100, 103, 101, 60 })
		ComputeAheadNote(a, tic);
	for (int tic = 55; tic < 110; ++tic)
	{
		EXPECT_EQ((tic == 90) || (tic == 100) || (tic == 101) || (tic == 103),
			ComputeAheadIs(a, tic)) << tic;		// 60 is too far back to keep
	}
	const WORD word = ComputeAheadWord(a, 102);
	EXPECT_EQ((1 << 1) | (1 << 3) | (1 << 4) | (1 << 14), word);
	const SnapAhead told = ComputeAheadOf(102, word);
	for (int tic = 104; tic > 104 - SNAP_AHEAD_TICS; --tic)
		EXPECT_EQ(ComputeAheadIs(a, tic), ComputeAheadIs(told, tic)) << tic;
	ComputeAheadNote(a, 200);
	EXPECT_TRUE(ComputeAheadIs(a, 200));
	EXPECT_FALSE(ComputeAheadIs(a, 103)) << "far past the last";
}

// [Kaori-Chani] A player running 8 a tic whose every record's second guess is a unit north of the
// next's first, so a place by the wrong one shows.
static SnapPast dt_Ahead(int from, int to)
{
	SnapPast p;
	p.bHave = false;
	for (int t = from; t <= to; ++t)
	{
		SnapPastPlace at = dt_Place(8.0 * (t - from));
		at.ahead[0] = at.x + dt_U(8.0);
		at.ahead[1] = dt_U(4.0);
		ComputePastNote(p, t, at);
	}
	return p;
}

// [Kaori-Chani] Drawn over a gap: 111 by the record before's second tic, and 112 by its own again.
// Each frame between is told, and rewound to where it was; told without the word it is not.
TEST(SnapDrawnTic, AShotAtATicDrawnAheadIsRewoundToTheGuessThatDrewIt)
{
	const SnapPast p = dt_Ahead(100, 110);
	SnapAhead ahead = SnapAhead();
	SnapPastPlace at;
	EXPECT_FALSE(ComputePastAt(p, 111 * 16, at, ahead));
	ComputeAheadNote(ahead, 111);
	ASSERT_TRUE(ComputePastAt(p, 111 * 16, at, ahead));
	EXPECT_DOUBLE_EQ(88.0, dt_D(at.x));
	EXPECT_DOUBLE_EQ(4.0, dt_D(at.y));
	EXPECT_DOUBLE_EQ(56.0, dt_D(at.height));
	EXPECT_FALSE(ComputePastAt(p, 111 * 16 + 1, at, ahead));
	const SnapPast server = dt_Ahead(100, 114);
	double worst = 0.0;
	for (int k = 0; k <= 32; ++k)
	{
		const bool bLate = (k > 16);
		const SnapPast client = dt_Ahead(100, bLate ? 112 : 110);
		const fixed_t drawn[3] = { dt_U(80.0 + k / 2.0), dt_U(bLate ? 8.0 - k / 4.0 : k / 4.0), 0 };
		SnapDrawnEntry e;
		ASSERT_TRUE(ComputeDrawnPlace(client, drawn, e, ahead));
		e.player = 1;
		EXPECT_NEAR(110.0 + k / 16.0, e.tic, 1e-5) << k;
		EXPECT_FALSE(e.bOwnTics) << k;
		const int echo = bLate ? 111 : 109;
		SnapDrawnTold told = ComputeDrawnTell(echo, e.tic, &e, 1, ahead);
		EXPECT_EQ(0u, ComputeDrawnOwn(told)) << k;
		SnapDrawnStats s = SnapDrawnStats();
		ComputeDrawnCountTold(s, &e, 1, echo, told);
		EXPECT_LT(s.toldOffMax, 0.01) << k;
		EXPECT_EQ(((k > 0) && (k < 32)) ? 1u : 0u, s.ahead) << k;
		const int tic16 = echo * 16 - ComputeDrawnBehind(ComputeDrawnToldOf(told, 1));
		ASSERT_TRUE(ComputePastAt(server, tic16, at, ComputeDrawnAheadOf(told, echo, 1)));
		EXPECT_NEAR(dt_D(drawn[0]), dt_D(at.x), 0.01) << k;
		EXPECT_NEAR(dt_D(drawn[1]), dt_D(at.y), 0.01) << k;
		told.ahead = 0;
		ASSERT_TRUE(ComputePastAt(server, tic16, at, ComputeDrawnAheadOf(told, echo, 1)));
		const double off = fabs(dt_D(drawn[1]) - dt_D(at.y));
		worst = (off > worst) ? off : worst;
	}
	EXPECT_NEAR(4.0, worst, 0.01) << "the word made no difference";
}

// [Kaori-Chani] One who landed as the others were drawn ahead is where they landed, off the tics
// the rest share, and is told of by their own; their second tic is no further.
TEST(SnapDrawnTic, OneWhoLandedOnATicDrawnAheadIsToldByTheirOwnRecords)
{
	SnapPast p = dt_Ahead(100, 110);
	SnapPastPlace land = dt_Place(700.0, 0.0, 0.0, true);
	land.ahead[0] = dt_U(708.0);
	ComputePastNote(p, 111, land);
	SnapAhead ahead = SnapAhead();
	ComputeAheadNote(ahead, 111);
	SnapPastPlace at;
	ASSERT_TRUE(ComputePastAt(p, 111 * 16, at, ahead));
	EXPECT_DOUBLE_EQ(88.0, dt_D(at.x)) << "where the rest have the tic";
	const fixed_t drawn[3] = { dt_U(700.0), 0, 0 };
	SnapDrawnEntry e;
	ASSERT_TRUE(ComputeDrawnPlace(p, drawn, e, ahead));
	e.player = 4;
	EXPECT_TRUE(e.bOwnTics);
	EXPECT_DOUBLE_EQ(111.0, e.tic);
	const SnapDrawnTold told = ComputeDrawnTell(110, 111.0, &e, 1, ahead);
	EXPECT_EQ(told.all, told.own[4]);
	EXPECT_TRUE(told.bOwnTics[4]);
	EXPECT_EQ(0u, ComputeDrawnAheadOf(told, 110, 4).bits);
	EXPECT_NE(0u, ComputeDrawnAheadOf(told, 110, 5).bits);
	EXPECT_NE(0u, ComputeDrawnAheadOf(told, 110, -1).bits);
	EXPECT_NE(0u, ComputeDrawnAheadOf(told, 110, SNAP_DRAWN_PLAYERS).bits);
	ASSERT_TRUE(ComputePastAt(p, 111 * 16, at, ComputeDrawnAheadOf(told, 110, 4)));
	EXPECT_DOUBLE_EQ(700.0, dt_D(at.x));
	// [Kaori-Chani] The next tic drawn ahead too: they are there from its start, and no further on.
	ComputeAheadNote(ahead, 112);
	ASSERT_TRUE(ComputePastAt(p, 111 * 16 + 1, at, ahead));
	EXPECT_DOUBLE_EQ(700.0, dt_D(at.x));
	ASSERT_TRUE(ComputeDrawnPlace(p, drawn, e, ahead));
	EXPECT_FALSE(e.bOwnTics);
	EXPECT_DOUBLE_EQ(112.0, e.tic);
	EXPECT_DOUBLE_EQ(0.0, e.step);
}

TEST(SnapDrawnTic, AnEntryIsKeptOnceForAPlayerOtherThanTheShooter)
{
	SnapDrawnTold t = SnapDrawnTold();
	t.all = 9;
	EXPECT_TRUE(ComputeDrawnKeep(t, 3, 0, 40));
	EXPECT_TRUE(ComputeDrawnKeep(t, 3, SNAP_DRAWN_PLAYERS - 1, 255));
	EXPECT_FALSE(ComputeDrawnKeep(t, 3, 0, 50)) << "told already";
	EXPECT_FALSE(ComputeDrawnKeep(t, 3, 3, 40)) << "the shooter's own";
	EXPECT_FALSE(ComputeDrawnKeep(t, 3, SNAP_DRAWN_PLAYERS, 40));
	EXPECT_FALSE(ComputeDrawnKeep(t, 3, -1, 40));
	EXPECT_FALSE(ComputeDrawnKeep(t, 3, 5, 0)) << "0 tells nothing";
	EXPECT_FALSE(ComputeDrawnKeep(t, 3, 5, -1));
	EXPECT_EQ(2u, ComputeDrawnOwn(t));
	EXPECT_EQ(40, ComputeDrawnToldOf(t, 0));
	EXPECT_EQ(255, ComputeDrawnToldOf(t, SNAP_DRAWN_PLAYERS - 1));
	EXPECT_EQ(9, ComputeDrawnToldOf(t, 5));
	EXPECT_EQ(9, ComputeDrawnToldOf(t, -1));
	EXPECT_EQ(9, ComputeDrawnToldOf(t, SNAP_DRAWN_PLAYERS));
}

// [Kaori-Chani] A frame shows the way into the last tic's places, so one at its end is none back.
TEST(SnapDrawnTic, AFrameIsBackByWhatItHadLeftOfItsTicAndTheTicsSince)
{
	EXPECT_EQ(fixed_t(0), ComputeFrameBack(100, 100, FRACUNIT));
	EXPECT_EQ(FRACUNIT, ComputeFrameBack(100, 100, 0));
	EXPECT_EQ(FRACUNIT / 4, ComputeFrameBack(100, 100, 3 * FRACUNIT / 4));
	EXPECT_EQ(3 * FRACUNIT / 2, ComputeFrameBack(100, 99, FRACUNIT / 2));
}

static void dt_Own(SnapOwnPast& p, double x, double y = 0.0, double z = 0.0)
{
	const fixed_t at[3] = { dt_U(x), dt_U(y), dt_U(z) };
	ComputeOwnNote(p, at);
}

// [Kaori-Chani] A shot starts as far back along the shooter's own commands as their frame was, and
// never from before the oldest place held, as one just teleported or spawned has none behind them.
TEST(SnapDrawnTic, AShotStartsWhereTheFrameShowedTheShooter)
{
	SnapOwnPast p = SnapOwnPast();
	fixed_t by[3];
	EXPECT_EQ(0, ComputeOwnReach(p));
	EXPECT_FALSE(ComputeOwnShift(p, 8, by)) << "none held";
	dt_Own(p, 100.0, 40.0, 8.0);
	EXPECT_EQ(0, ComputeOwnReach(p));
	EXPECT_FALSE(ComputeOwnShift(p, 8, by)) << "one held, and no way from it";
	dt_Own(p, 116.0, 32.0, 8.0);
	EXPECT_EQ(16, ComputeOwnReach(p));
	ASSERT_TRUE(ComputeOwnShift(p, 4, by));
	EXPECT_EQ(dt_U(-4.0), by[0]);
	EXPECT_EQ(dt_U(2.0), by[1]);
	EXPECT_EQ(dt_U(0.0), by[2]);
	ASSERT_TRUE(ComputeOwnShift(p, 32, by)) << "past the oldest held";
	EXPECT_EQ(dt_U(-16.0), by[0]);
	dt_Own(p, 116.0, 32.0, 24.0);
	dt_Own(p, 118.0, 32.0, 24.0);
	EXPECT_EQ(SNAP_OWN_MOST, ComputeOwnReach(p)) << "the first place is gone";
	ASSERT_TRUE(ComputeOwnShift(p, 24, by)) << "a tic and a half";
	EXPECT_EQ(dt_U(-2.0), by[0]);
	EXPECT_EQ(dt_U(0.0), by[1]);
	EXPECT_EQ(dt_U(-8.0), by[2]);
	ASSERT_TRUE(ComputeOwnShift(p, SNAP_OWN_MOST, by));
	EXPECT_EQ(dt_U(-16.0), by[2]);
	EXPECT_FALSE(ComputeOwnShift(p, 0, by));
	EXPECT_FALSE(ComputeOwnShift(p, -1, by));
	ComputeOwnReset(p);
	EXPECT_EQ(0, ComputeOwnReach(p));
	EXPECT_FALSE(ComputeOwnShift(p, 16, by)) << "a teleport";
	dt_Own(p, 500.0);
	dt_Own(p, 500.0);
	EXPECT_FALSE(ComputeOwnShift(p, 16, by)) << "standing";
}

TEST(SnapDrawnTic, AFramesByteIsItsNearestStepWithinThePlacesHeld)
{
	EXPECT_EQ(0, ComputeOwnByte(fixed_t(0), SNAP_OWN_MOST));
	EXPECT_EQ(4, ComputeOwnByte(dt_U(0.27), SNAP_OWN_MOST));
	EXPECT_EQ(5, ComputeOwnByte(dt_U(0.3), SNAP_OWN_MOST));
	EXPECT_EQ(32, ComputeOwnByte(dt_U(2.0), SNAP_OWN_MOST));
	EXPECT_EQ(32, ComputeOwnByte(dt_U(9.0), SNAP_OWN_MOST)) << "past two tics";
	EXPECT_EQ(16, ComputeOwnByte(dt_U(1.5), 16)) << "past the places held";
	EXPECT_EQ(0, ComputeOwnByte(dt_U(1.5), 0));
	EXPECT_EQ(0, ComputeOwnByte(dt_U(-1.0), SNAP_OWN_MOST));
	EXPECT_EQ(0, ComputeOwnTaken(-1)) << "past the packet's end";
	EXPECT_EQ(0, ComputeOwnTaken(0));
	EXPECT_EQ(32, ComputeOwnTaken(32));
	EXPECT_EQ(32, ComputeOwnTaken(255)) << "no further than two tics, whatever is told";
}
