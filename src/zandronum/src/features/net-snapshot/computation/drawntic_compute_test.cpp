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

#include <gtest/gtest.h>
#include <string>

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

TEST(SnapDrawnTic, ATeleportOrAFarStepIsDrawnWhereItLands)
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
	ComputePastNote(p, 107, dt_Place(900.0));
	ASSERT_TRUE(ComputePastAt(p, 106 * 16 + 1, at));
	EXPECT_DOUBLE_EQ(900.0, dt_D(at.x));
	// [Kaori-Chani] Far for one tic is a run's over the four or more it was told in.
	ComputePastNote(p, 112, dt_Place(1000.0));
	ASSERT_TRUE(ComputePastAt(p, 107 * 16 + 40, at));
	EXPECT_DOUBLE_EQ(950.0, dt_D(at.x));
	// [Kaori-Chani] One just landed has no step to be read along, however they ran before.
	p = dt_Run(100, 105, 8.0);
	ComputePastNote(p, 106, dt_Place(500.0));
	const fixed_t drawn[3] = { dt_U(500.0), 0, 0 };
	SnapDrawnEntry e;
	EXPECT_FALSE(ComputeDrawnPlace(p, drawn, e));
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

TEST(SnapDrawnTic, OneWhoStandsHasNoTicAndOneStartingHasTheLast)
{
	SnapPast p = dt_Run(100, 110, 0.0);
	const fixed_t here[3] = { 0, 0, 0 };
	SnapDrawnEntry e;
	EXPECT_FALSE(ComputeDrawnPlace(p, here, e));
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
	const SnapDrawnEntry one[1] = { { 109.5, 8.0 } };
	ASSERT_TRUE(ComputeDrawnFit(one, 1, fit));
	EXPECT_DOUBLE_EQ(109.5, fit.tic);
	EXPECT_DOUBLE_EQ(0.0, fit.apart);
	EXPECT_DOUBLE_EQ(0.0, fit.offUnits);
	const SnapDrawnEntry e[3] = { { 110.0, 1.0 }, { 109.5, 8.0 }, { 109.25, 2.0 } };
	ASSERT_TRUE(ComputeDrawnFit(e, 3, fit));
	EXPECT_DOUBLE_EQ(109.5, fit.tic) << "the runner's, not the creeper's";
	EXPECT_DOUBLE_EQ(0.75, fit.apart);
	EXPECT_DOUBLE_EQ(0.5, fit.offUnits);
}

TEST(SnapDrawnTic, TheByteGivesTheMonstersTicsWholeAndThePlayersAboutThem)
{
	const struct { int echo, first; double drawn; int whole, behind; } c[] = {
		{ 110, 109, 109.0, 1, 16 },		// drawn on the first fill's newest
		{ 110, 109, 109.5, 1, 8 },		// nearer, a later packet's fill part way there
		{ 110, 109, 108.0, 1, 32 },		// a tic further, on the threaded client's one fill
		{ 110, 109, 110.0, 1, 1 },		// as near as it tells
		{ 110, 110, 109.75, 0, 4 },
		{ 110, 110, 110.0, 0, 0 },
		{ 110, 111, 111.0, 0, 0 },		// a snapshot ahead of the echo
		{ 110, 90, 90.0, 7, 128 },		// long without one
		{ 110, 108, 104.0, 2, 48 },
	};
	for (unsigned int k = 0; k < sizeof(c) / sizeof(c[0]); ++k)
	{
		const BYTE told = ComputeDrawnByte(c[k].echo, c[k].first, c[k].drawn);
		EXPECT_NE(0, told) << k;
		EXPECT_EQ(c[k].whole, ComputeDrawnWhole(told)) << k;
		EXPECT_EQ(c[k].behind, ComputeDrawnBehind(told)) << k;
	}
	EXPECT_EQ(0, ComputeDrawnBehind(0));
	EXPECT_EQ(128, ComputeDrawnBehind(255));
}

TEST(SnapDrawnTic, AByteIsTakenWithTheEchoTheClientStandsAt)
{
	EXPECT_TRUE(ComputeDrawnTakes(700, 700));
	EXPECT_FALSE(ComputeDrawnTakes(699, 700)) << "a late one's, or a tic the server refused";
}

// [Kaori-Chani] A client's drawing told and rewound to: every fraction of a run at 13 units a tic
// lands within the byte's half step of where it was drawn.
TEST(SnapDrawnTic, AServerRewindsToWhereTheClientDrew)
{
	const SnapPast p = dt_Run(100, 120, 13.0);
	for (int k = 0; k <= 32; ++k)
	{
		const double drawnTic = 117.0 + k / 32.0;
		const fixed_t drawn[3] = { dt_U(13.0 * (drawnTic - 100.0)), 0, 0 };
		SnapDrawnEntry e;
		ASSERT_TRUE(ComputeDrawnPlace(p, drawn, e));
		const BYTE told = ComputeDrawnByte(120, 119, e.tic);
		SnapPastPlace at;
		ASSERT_TRUE(ComputePastAt(p, 120 * 16 - ComputeDrawnBehind(told), at));
		const double want = (drawnTic < 118.0) ? 13.0 * 18.0 : dt_D(drawn[0]);
		EXPECT_NEAR(want, dt_D(at.x), 13.0 / 32.0 + 0.001) << k;
	}
}

TEST(SnapDrawnTic, TheFillsAreCountedAndPrinted)
{
	SnapDrawnStats s = SnapDrawnStats();
	char text[320];
	ComputeDrawnText(s, text, sizeof(text));
	EXPECT_NE(std::string::npos, std::string(text).find("players: 0 fills with one moving, 0.000"));
	const SnapDrawnFit alone = { 109.5, 0.0, 0.0 }, far = { 109.0, 0.5, 4.0 };
	const SnapDrawnFit near = { 109.0, 0.25, 2.0 };
	ComputeDrawnCount(s, alone, 1, 110);
	ComputeDrawnCount(s, far, 2, 110);
	ComputeDrawnCount(s, near, 3, 110);
	ComputeDrawnText(s, text, sizeof(text));
	EXPECT_EQ(std::string("drawn players: 3 fills with one moving, 0.833 tics behind the newest"
		" snapshot on average | 2 with two or more, 0.375 tics apart on average and 0.500 at most,"
		" one value 4.00 u off at most"), text);
}
