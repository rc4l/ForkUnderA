// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missileprobe_compute_test.cpp
//
// Description: Tests for missileprobe_compute: a missile mirror's stop, Death
// and MF_MISSILE clear, its trail, gravity and turns, the drawn place read
// against a record, the server's turn test, and the lines.
//
//-----------------------------------------------------------------------------

#include "missileprobe_compute.h"
#include <gtest/gtest.h>
#include <string>

using namespace zx::netsnapshot;

// [Kaori-Chani] A map unit's raw value, a plain integer so a double can scale it.
static const long long PT_UNIT = 65536;

// [Kaori-Chani] A record at `tic` moving east at vx units a tic, plain unless the test says.
static SnapProbeRecord probetest_Rec(int tic, double vx)
{
	SnapProbeRecord r;
	r.tic = tic;
	r.clientTic = tic + 100;
	r.v[0] = (fixed_t)(vx * PT_UNIT);
	r.v[1] = 0;
	r.v[2] = 0;
	r.lawG = 0;
	r.inDeath = false;
	r.gravBits = false;
	r.straightBits = true;
	r.classNoGravity = true;
	r.offClassGravity = false;
	r.hasDrawnOff = false;
	r.drawnOff = 0;
	return r;
}

static SnapProbeRecord probetest_Drawn(int tic, double vx, double off)
{
	SnapProbeRecord r = probetest_Rec(tic, vx);
	r.hasDrawnOff = true;
	r.drawnOff = off;
	return r;
}

TEST(ProbeTurned, AChangePastOneStepOnAnyAxisTurns)
{
	const fixed_t last[3] = { 10 * PT_UNIT, 0, 0 };
	const fixed_t sameStep[3] = { 10 * PT_UNIT + 16384, 0, 0 };
	const fixed_t x[3] = { 10 * PT_UNIT + 16385, 0, 0 };
	const fixed_t y[3] = { 10 * PT_UNIT, -20000, 0 };
	const fixed_t z[3] = { 10 * PT_UNIT, 0, 20000 };
	EXPECT_FALSE(ComputeProbeTurned(last, last, 1, 0));
	EXPECT_FALSE(ComputeProbeTurned(last, sameStep, 1, 0));
	EXPECT_TRUE(ComputeProbeTurned(last, x, 1, 0));
	EXPECT_TRUE(ComputeProbeTurned(last, y, 1, 0));
	EXPECT_TRUE(ComputeProbeTurned(last, z, 1, 0));
}

TEST(ProbeTurned, TheLawCarriesZOnOverTheTicsBetween)
{
	const fixed_t last[3] = { PT_UNIT, 0, 0 };
	const fixed_t fell[3] = { PT_UNIT, 0, -3 * PT_UNIT };
	EXPECT_FALSE(ComputeProbeTurned(last, fell, 3, (double)PT_UNIT));
	EXPECT_TRUE(ComputeProbeTurned(last, fell, 1, (double)PT_UNIT));
	// [Kaori-Chani] A gap of no tics is read as one.
	const fixed_t one[3] = { PT_UNIT, 0, -PT_UNIT };
	EXPECT_FALSE(ComputeProbeTurned(last, one, 0, (double)PT_UNIT));
}

TEST(ProbeRecord, AStopIsTheFirstStillRecordAfterAMovingOne)
{
	SnapProbeTrack t;
	SnapProbeTotals tot;
	EXPECT_EQ(0u, ComputeProbeRecord(t, probetest_Rec(1, 0), tot));
	EXPECT_FALSE(t.stopped);
	EXPECT_EQ(0u, ComputeProbeRecord(t, probetest_Rec(2, 10), tot));
	EXPECT_EQ(SNAPPROBE_STOPPED, ComputeProbeRecord(t, probetest_Rec(5, 0), tot));
	EXPECT_EQ(5, t.stopTic);
	EXPECT_EQ(105, t.stopClientTic);
	// [Kaori-Chani] Nothing after the stop is a second stop or a turn.
	EXPECT_EQ(0u, ComputeProbeRecord(t, probetest_Rec(6, 30), tot));
	EXPECT_EQ(0u, ComputeProbeRecord(t, probetest_Rec(7, 0), tot));
	EXPECT_EQ(5, t.stopTic);
	EXPECT_EQ(0u, tot.turns);
	EXPECT_EQ(1u, tot.gravMirrors);
}

TEST(ProbeRecord, DeathIsTheFirstRecordNamingIt)
{
	SnapProbeTrack t;
	SnapProbeTotals tot;
	SnapProbeRecord r = probetest_Rec(4, 10);
	r.inDeath = true;
	ComputeProbeRecord(t, r, tot);
	r.tic = 9;
	ComputeProbeRecord(t, r, tot);
	EXPECT_EQ(4, t.deathTic);
	EXPECT_EQ(104, t.deathClientTic);
}

TEST(ProbeRecord, GravityIsCountedOncePerMirror)
{
	SnapProbeTrack t;
	SnapProbeTotals tot;
	SnapProbeRecord r = probetest_Rec(1, 10);
	r.offClassGravity = true;
	r.gravBits = true;
	r.straightBits = false;
	ComputeProbeRecord(t, r, tot);
	ComputeProbeRecord(t, r, tot);
	EXPECT_EQ(1u, tot.gravMirrors);
	EXPECT_EQ(1u, tot.gravOffClass);
	EXPECT_EQ(1u, tot.gravLawBits);
	EXPECT_EQ(1u, tot.gravLawGrav);
	// [Kaori-Chani] Straight bits on a class with gravity are off the law too.
	SnapProbeTrack u, w;
	SnapProbeRecord s = probetest_Rec(1, 10);
	s.classNoGravity = false;
	ComputeProbeRecord(u, s, tot);
	EXPECT_EQ(2u, tot.gravLawBits);
	EXPECT_EQ(1u, tot.gravLawGrav);
	s.straightBits = false;
	s.gravBits = true;
	ComputeProbeRecord(w, s, tot);
	EXPECT_EQ(2u, tot.gravLawBits);
	EXPECT_EQ(3u, tot.gravMirrors);
}

TEST(ProbeRecord, FlightRecordsAreReadAgainstTheDrawnPlace)
{
	SnapProbeTrack t;
	SnapProbeTotals tot;
	// [Kaori-Chani] The first moving record has no flight before it to read.
	ComputeProbeRecord(t, probetest_Drawn(1, 10, 9), tot);
	EXPECT_EQ(0u, tot.straightN);
	ComputeProbeRecord(t, probetest_Drawn(2, 10, 2), tot);
	ComputeProbeRecord(t, probetest_Drawn(3, 10, 1), tot);
	ComputeProbeRecord(t, probetest_Rec(4, 10), tot);
	EXPECT_EQ(2u, tot.straightN);
	EXPECT_DOUBLE_EQ(3.0, tot.straightSum);
	EXPECT_EQ(2u, tot.onN);
	EXPECT_DOUBLE_EQ(2.0, tot.onMax);
	SnapProbeRecord off = probetest_Drawn(5, 10, 6);
	off.offClassGravity = true;
	ComputeProbeRecord(t, off, tot);
	off.tic = 6;
	off.drawnOff = 4;
	ComputeProbeRecord(t, off, tot);
	EXPECT_EQ(2u, tot.offN);
	EXPECT_DOUBLE_EQ(10.0, tot.offSum);
	EXPECT_DOUBLE_EQ(6.0, tot.offMax);
}

TEST(ProbeRecord, AFlightIsReadByTheBitsOfTheRecordBeforeIt)
{
	SnapProbeTrack t;
	SnapProbeTotals tot;
	SnapProbeRecord grav = probetest_Drawn(1, 10, 0);
	grav.gravBits = true;
	grav.straightBits = false;
	ComputeProbeRecord(t, grav, tot);
	// [Kaori-Chani] Agreeing bits now, but the flight up to them was drawn by gravity on none.
	ComputeProbeRecord(t, probetest_Drawn(2, 10, 40), tot);
	ComputeProbeRecord(t, probetest_Drawn(3, 10, 2), tot);
	SnapProbeRecord st = probetest_Drawn(4, 10, 6);
	st.classNoGravity = false;
	ComputeProbeRecord(t, st, tot);
	st.tic = 5;
	st.drawnOff = 8;
	ComputeProbeRecord(t, st, tot);
	EXPECT_EQ(1u, tot.lawN[SNAPPROBE_LAW_GRAV]);
	EXPECT_DOUBLE_EQ(40.0, tot.lawMax[SNAPPROBE_LAW_GRAV]);
	EXPECT_EQ(2u, tot.lawN[SNAPPROBE_LAW_AGREE]);
	EXPECT_DOUBLE_EQ(8.0, tot.lawSum[SNAPPROBE_LAW_AGREE]);
	EXPECT_DOUBLE_EQ(6.0, tot.lawMax[SNAPPROBE_LAW_AGREE]);
	EXPECT_EQ(1u, tot.lawN[SNAPPROBE_LAW_STRAIGHT]);
	EXPECT_DOUBLE_EQ(8.0, tot.lawMax[SNAPPROBE_LAW_STRAIGHT]);
}

TEST(ProbeRecord, ATurnIsCountedAndTheRecordsAfterItAreReadApart)
{
	SnapProbeTrack t;
	SnapProbeTotals tot;
	ComputeProbeRecord(t, probetest_Rec(1, 10), tot);
	EXPECT_EQ(SNAPPROBE_TURNED, ComputeProbeRecord(t, probetest_Drawn(2, 12, 30), tot));
	EXPECT_EQ(SNAPPROBE_TURNED, ComputeProbeRecord(t, probetest_Rec(3, 14), tot));
	EXPECT_EQ(2u, tot.turns);
	EXPECT_EQ(1u, tot.turnMirrors);
	EXPECT_EQ(2u, t.turns);
	// [Kaori-Chani] A turn's own record isn't read; those after it are, apart from straight flight.
	EXPECT_EQ(0u, tot.turnN);
	ComputeProbeRecord(t, probetest_Drawn(4, 14, 5), tot);
	ComputeProbeRecord(t, probetest_Drawn(5, 14, 3), tot);
	EXPECT_EQ(2u, tot.turnN);
	EXPECT_DOUBLE_EQ(8.0, tot.turnSum);
	EXPECT_DOUBLE_EQ(5.0, tot.turnMax);
	EXPECT_EQ(0u, tot.straightN);
}

TEST(ProbeMarks, DeathAndTheClearAreTakenOnce)
{
	SnapProbeTrack t;
	ComputeProbeDeathSet(t, SNAPPROBE_ROUTE_RECORD, SNAPPROBE_V_SEED);
	ComputeProbeDeathSet(t, SNAPPROBE_ROUTE_EVENT, SNAPPROBE_V_JUMP);
	EXPECT_EQ(SNAPPROBE_ROUTE_RECORD, t.route);
	EXPECT_EQ(SNAPPROBE_V_SEED, t.verdict);
	ComputeProbeMissileClear(t, 12);
	ComputeProbeMissileClear(t, 15);
	EXPECT_EQ(12, t.clearTic);
}

TEST(ProbeMarks, ATrailCountsOnlyFromTheStopUntilDeath)
{
	SnapProbeTrack t;
	EXPECT_FALSE(ComputeProbeTrailSpawn(t, false));
	t.stopped = true;
	EXPECT_TRUE(ComputeProbeTrailSpawn(t, false));
	EXPECT_FALSE(ComputeProbeTrailSpawn(t, true));
	EXPECT_EQ(1u, t.trail);
}

TEST(ProbeEarly, TheCaseFollowsTheDecisionAndTheRingComesLast)
{
	EXPECT_EQ(SNAPPROBE_EARLY_HELD, ComputeProbeEarlyCase(false, true, true, false, false, false));
	EXPECT_EQ(SNAPPROBE_EARLY_EMPTY, ComputeProbeEarlyCase(true, true, true, false, false, false));
	EXPECT_EQ(SNAPPROBE_EARLY_RESEEDED,
		ComputeProbeEarlyCase(true, true, false, false, false, false));
	// [Kaori-Chani] Anything besides the ring that let it spawn comes first.
	EXPECT_EQ(SNAPPROBE_EARLY_EXPLAINED,
		ComputeProbeEarlyCase(true, false, true, false, false, false));
	EXPECT_EQ(SNAPPROBE_EARLY_EXPLAINED,
		ComputeProbeEarlyCase(true, true, true, true, false, false));
	EXPECT_EQ(SNAPPROBE_EARLY_EXPLAINED,
		ComputeProbeEarlyCase(true, true, false, false, true, false));
	EXPECT_EQ(SNAPPROBE_EARLY_EXPLAINED,
		ComputeProbeEarlyCase(true, true, true, false, false, true));
}

TEST(ProbeEarly, OnlyTheFirstFramesCaseIsKept)
{
	SnapProbeTrack t;
	EXPECT_EQ(SNAPPROBE_EARLY_UNSEEN, t.early);
	ComputeProbeEarly(t, SNAPPROBE_EARLY_UNTESTED);
	ComputeProbeEarly(t, SNAPPROBE_EARLY_HELD);
	EXPECT_EQ(SNAPPROBE_EARLY_UNTESTED, t.early);
}

TEST(ProbeMarks, AStopSettlesAfterItsTics)
{
	SnapProbeTrack t;
	EXPECT_FALSE(ComputeProbeSettled(t, 1000));
	t.stopped = true;
	t.stopClientTic = 100;
	EXPECT_FALSE(ComputeProbeSettled(t, 100 + SNAP_PROBE_SETTLE_TICS - 1));
	EXPECT_TRUE(ComputeProbeSettled(t, 100 + SNAP_PROBE_SETTLE_TICS));
}

TEST(ProbeFinish, AMirrorThatNeverStoppedAddsNothing)
{
	SnapProbeTrack t;
	SnapProbeTotals tot;
	EXPECT_FALSE(ComputeProbeFinish(t, tot));
	EXPECT_EQ(0u, tot.stops);
}

TEST(ProbeFinish, DeathWithTheStopEarnsNoLine)
{
	SnapProbeTrack t;
	SnapProbeTotals tot;
	t.stopped = true;
	t.stopTic = 10;
	t.deathTic = 10;
	t.clearTic = 10;
	t.route = SNAPPROBE_ROUTE_EVENT;
	t.verdict = SNAPPROBE_V_JUMP;
	EXPECT_FALSE(ComputeProbeFinish(t, tot));
	t.deathTic = 9;
	t.clearTic = 8;
	EXPECT_FALSE(ComputeProbeFinish(t, tot));
	EXPECT_EQ(2u, tot.stops);
	EXPECT_EQ(2u, tot.deathWith);
	EXPECT_EQ(2u, tot.route[SNAPPROBE_ROUTE_EVENT]);
	EXPECT_EQ(2u, tot.verdict[SNAPPROBE_V_JUMP]);
	EXPECT_EQ(1u, tot.clearWith);
	EXPECT_EQ(1u, tot.clearBefore);
	EXPECT_EQ(2u, tot.earlyStops[SNAPPROBE_EARLY_UNSEEN]);
	EXPECT_EQ(0u, tot.earlyTrails[SNAPPROBE_EARLY_UNSEEN]);
}

TEST(ProbeFinish, ALateOrMissingDeathOrATrailEarnsALine)
{
	SnapProbeTrack t;
	SnapProbeTotals tot;
	t.stopped = true;
	t.stopTic = 10;
	t.deathTic = 16;
	t.clearTic = 12;
	EXPECT_TRUE(ComputeProbeFinish(t, tot));
	t.deathTic = 12;
	EXPECT_TRUE(ComputeProbeFinish(t, tot));
	EXPECT_EQ(2u, tot.deathAfter);
	EXPECT_EQ(8u, tot.afterSum);
	EXPECT_EQ(6u, tot.afterMax);
	EXPECT_EQ(2u, tot.clearAfter);
	t.deathTic = -1;
	t.clearTic = -1;
	EXPECT_TRUE(ComputeProbeFinish(t, tot));
	EXPECT_EQ(1u, tot.deathNever);
	EXPECT_EQ(1u, tot.clearNever);
	EXPECT_EQ(3u, tot.route[SNAPPROBE_ROUTE_NONE]);
	t.deathTic = 10;
	t.trail = 3;
	t.early = SNAPPROBE_EARLY_RESEEDED;
	EXPECT_TRUE(ComputeProbeFinish(t, tot));
	EXPECT_EQ(1u, tot.trailMirrors);
	EXPECT_EQ(3u, tot.trailSpawns);
	EXPECT_EQ(1u, tot.earlyStops[SNAPPROBE_EARLY_RESEEDED]);
	EXPECT_EQ(1u, tot.earlyTrails[SNAPPROBE_EARLY_RESEEDED]);
	EXPECT_EQ(3u, tot.earlySpawns[SNAPPROBE_EARLY_RESEEDED]);
	EXPECT_EQ(3u, tot.earlyStops[SNAPPROBE_EARLY_UNSEEN]);
}

TEST(ProbeDrawnOff, BetweenTwoPlacesItIsInterpolated)
{
	const SnapProbeDrawn d[3] = { { 9.0, 0, 0, 0 }, { 11.0, 20 * PT_UNIT, 0, 0 },
		{ 30.0, 0, 0, 0 } };
	double off = -1;
	EXPECT_TRUE(ComputeProbeDrawnOff(d, 3, 10, 10 * PT_UNIT, 0, 0, off));
	EXPECT_DOUBLE_EQ(0.0, off);
	EXPECT_TRUE(ComputeProbeDrawnOff(d, 3, 10, 13 * PT_UNIT, 4 * PT_UNIT, 0, off));
	EXPECT_DOUBLE_EQ(5.0, off);
	// [Kaori-Chani] A place drawn for the tic itself is read as it is.
	const SnapProbeDrawn same[1] = { { 7.0, 0, 0, 2 * PT_UNIT } };
	EXPECT_TRUE(ComputeProbeDrawnOff(same, 1, 7, 0, 0, 0, off));
	EXPECT_DOUBLE_EQ(2.0, off);
}

TEST(ProbeDrawnOff, WithoutAPairTheNearerWithinATicIsRead)
{
	double off = -1;
	EXPECT_FALSE(ComputeProbeDrawnOff(NULL, 0, 10, 0, 0, 0, off));
	const SnapProbeDrawn before[1] = { { 9.5, 3 * PT_UNIT, 0, 0 } };
	EXPECT_TRUE(ComputeProbeDrawnOff(before, 1, 10, 0, 0, 0, off));
	EXPECT_DOUBLE_EQ(3.0, off);
	const SnapProbeDrawn after[1] = { { 10.5, 0, 4 * PT_UNIT, 0 } };
	EXPECT_TRUE(ComputeProbeDrawnOff(after, 1, 10, 0, 0, 0, off));
	EXPECT_DOUBLE_EQ(4.0, off);
	const SnapProbeDrawn far[1] = { { 12.0, 0, 0, 0 } };
	EXPECT_FALSE(ComputeProbeDrawnOff(far, 1, 10, 0, 0, 0, off));
	// [Kaori-Chani] Too far apart to interpolate, so the nearer side, the later here.
	const SnapProbeDrawn wide[2] = { { 6.0, 0, 0, 0 }, { 10.75, PT_UNIT, 0, 0 } };
	EXPECT_TRUE(ComputeProbeDrawnOff(wide, 2, 10, 0, 0, 0, off));
	EXPECT_DOUBLE_EQ(1.0, off);
	const SnapProbeDrawn wide2[2] = { { 9.5, 2 * PT_UNIT, 0, 0 }, { 13.0, PT_UNIT, 0, 0 } };
	EXPECT_TRUE(ComputeProbeDrawnOff(wide2, 2, 10, 0, 0, 0, off));
	EXPECT_DOUBLE_EQ(2.0, off);
}

TEST(ProbeDrawnKeep, PlacesAreKeptHalfATicApartTheOldestOut)
{
	SnapProbeDrawn ring[SNAP_PROBE_DRAWN];
	unsigned int n = 0;
	ComputeProbeDrawnKeep(ring, n, { 10.0, 1, 0, 0 });
	ComputeProbeDrawnKeep(ring, n, { 10.25, 2, 0, 0 });
	EXPECT_EQ(1u, n);
	EXPECT_EQ(fixed_t(2), ring[0].x);
	for (unsigned int k = 1; k <= SNAP_PROBE_DRAWN; ++k)
		ComputeProbeDrawnKeep(ring, n, { 10.25 + 0.5 * k, (fixed_t)(long long)(k + 2), 0, 0 });
	EXPECT_EQ((unsigned int)SNAP_PROBE_DRAWN, n);
	EXPECT_DOUBLE_EQ(10.75, ring[0].tic);
	EXPECT_EQ(fixed_t((long long)SNAP_PROBE_DRAWN + 2), ring[SNAP_PROBE_DRAWN - 1].x);
}

TEST(FlightTurn, AStraightOrFallingFlightNeverTurns)
{
	SnapTurnTrack t;
	EXPECT_EQ(SNAPTURN_NONE, ComputeFlightTurn(t, 10 * PT_UNIT, 0, 0));
	EXPECT_EQ(SNAPTURN_NONE, ComputeFlightTurn(t, 10 * PT_UNIT, 0, 0));
	SnapTurnTrack g;
	for (int k = 0; k < 6; ++k)
		EXPECT_EQ(SNAPTURN_NONE, ComputeFlightTurn(g, PT_UNIT, 0, -k * PT_UNIT));
	EXPECT_FALSE(g.turned);
}

TEST(FlightTurn, AChangeTurnsAndTheFirstIsMarked)
{
	SnapTurnTrack t;
	ComputeFlightTurn(t, 10 * PT_UNIT, 0, 0);
	EXPECT_EQ(SNAPTURN_FIRST, ComputeFlightTurn(t, 9 * PT_UNIT, 1, 0));
	EXPECT_EQ(SNAPTURN_TURN, ComputeFlightTurn(t, 9 * PT_UNIT, 2, 0));
	// [Kaori-Chani] Stopping forgets the last velocity, so the next flight starts afresh.
	EXPECT_EQ(SNAPTURN_NONE, ComputeFlightTurn(t, 0, 0, 0));
	EXPECT_EQ(SNAPTURN_NONE, ComputeFlightTurn(t, PT_UNIT, 0, 0));
	EXPECT_TRUE(t.turned);
}

TEST(FlightTurn, ABounceCountsOnce)
{
	SnapTurnTrack t;
	ComputeFlightTurn(t, PT_UNIT, 0, -2 * PT_UNIT);
	ComputeFlightTurn(t, PT_UNIT, 0, -3 * PT_UNIT);
	ComputeFlightTurn(t, PT_UNIT, 0, -4 * PT_UNIT);
	EXPECT_EQ(SNAPTURN_FIRST, ComputeFlightTurn(t, PT_UNIT, 0, 4 * PT_UNIT));
	EXPECT_EQ(SNAPTURN_NONE, ComputeFlightTurn(t, PT_UNIT, 0, 3 * PT_UNIT));
	EXPECT_EQ(SNAPTURN_NONE, ComputeFlightTurn(t, PT_UNIT, 0, 2 * PT_UNIT));
}

TEST(ProbeText, TheStopsLineCarriesEveryCount)
{
	SnapProbeTotals tot;
	tot.stops = 412;
	tot.deathWith = 380;
	tot.deathAfter = 25;
	tot.afterSum = 45;
	tot.afterMax = 6;
	tot.deathNever = 7;
	tot.route[SNAPPROBE_ROUTE_EVENT] = 290;
	tot.verdict[SNAPPROBE_V_JUMP] = 301;
	tot.clearWith = 395;
	tot.trailMirrors = 12;
	tot.trailSpawns = 31;
	tot.earlyStops[SNAPPROBE_EARLY_HELD] = 300;
	tot.earlyStops[SNAPPROBE_EARLY_EMPTY] = 9;
	tot.earlyTrails[SNAPPROBE_EARLY_EMPTY] = 8;
	tot.earlySpawns[SNAPPROBE_EARLY_EMPTY] = 20;
	tot.earlyStops[SNAPPROBE_EARLY_UNSEEN] = 103;
	tot.earlyTrails[SNAPPROBE_EARLY_UNSEEN] = 4;
	tot.earlySpawns[SNAPPROBE_EARLY_UNSEEN] = 11;
	char text[1024];
	ComputeProbeStopsText(tot, " BaronBall 9", text, sizeof(text));
	const std::string s(text);
	EXPECT_EQ(0u, s.find("[snap] missile stops: 412 | Death with the stop 380, after it 25"
		" (avg 1.8, max 6 tics), never 7 | by event 290, record 0, hard resync 0, unset 0"
		" | verdict jump 301, seed 0,"));
	EXPECT_NE(std::string::npos, s.find("| MF_MISSILE clear with the stop 395, before 0, after 0"));
	EXPECT_NE(std::string::npos,
		s.find("| trail at the stop 12 mirrors, 31 spawns | early test at Death,"
		" stops/trailing/spawns: held 300/0/0, empty ring 9/8/20, re-seeded 0/0/0, explained 0/0/0,"
		" untested 0/0/0, unseen 103/4/11 | top: BaronBall 9"));
	SnapProbeTotals none;
	ComputeProbeStopsText(none, " none", text, sizeof(text));
	EXPECT_NE(std::string::npos, std::string(text).find("(avg 0.0, max 0 tics)"));
}

TEST(ProbeText, AStopsOwnLineSaysWhatCameAndHow)
{
	SnapProbeTrack t;
	t.stopTic = 50;
	t.stopClientTic = 160;
	t.deathTic = 52;
	t.deathClientTic = 161;
	t.route = SNAPPROBE_ROUTE_RECORD;
	t.verdict = SNAPPROBE_V_SEED;
	t.clearTic = 50;
	t.trail = 3;
	t.early = SNAPPROBE_EARLY_EMPTY;
	t.bornClientTic = 148;
	char text[512];
	ComputeProbeStopText(t, 812, "Rocket", text, sizeof(text));
	EXPECT_STREQ("[snap] missile stop 812 Rocket: zero vel tic 50 client tic 160 | Death tic 52"
		" client tic 161, by record, verdict seed | MF_MISSILE clear tic 50 | trail 3 spawns"
		" | early test empty ring | age at the stop 12 client tics", text);
	t.bornClientTic = -1;
	ComputeProbeStopText(t, 812, "Rocket", text, sizeof(text));
	EXPECT_NE(std::string::npos, std::string(text).find("| age at the stop unknown"));
	t.deathTic = -1;
	t.clearTic = -1;
	ComputeProbeStopText(t, 812, "Rocket", text, sizeof(text));
	EXPECT_NE(std::string::npos, std::string(text).find("| no Death | MF_MISSILE never clear |"));
}

TEST(ProbeText, TheGravityAndSeekerLines)
{
	SnapProbeTotals tot;
	tot.gravMirrors = 96;
	tot.gravOffClass = 4;
	tot.onN = 2;
	tot.onSum = 1.2;
	tot.onMax = 3.1;
	tot.offN = 1;
	tot.offSum = 5.2;
	tot.offMax = 19;
	tot.turnMirrors = 38;
	tot.turns = 210;
	tot.turnN = 2;
	tot.turnSum = 8.2;
	tot.turnMax = 22.5;
	tot.straightN = 2;
	tot.straightSum = 1;
	tot.gravLawBits = 7;
	tot.gravLawGrav = 5;
	tot.lawN[SNAPPROBE_LAW_AGREE] = 4;
	tot.lawSum[SNAPPROBE_LAW_AGREE] = 10;
	tot.lawMax[SNAPPROBE_LAW_AGREE] = 6;
	tot.lawN[SNAPPROBE_LAW_GRAV] = 2;
	tot.lawSum[SNAPPROBE_LAW_GRAV] = 900;
	tot.lawMax[SNAPPROBE_LAW_GRAV] = 820;
	char text[768];
	ComputeProbeGravityText(tot, " none", " MagmaBall 5", text, sizeof(text));
	EXPECT_STREQ("[snap] missile gravity: 96 mirrors | props gravity off the class 4 | law bits"
		" against the class's NOGRAVITY 7 (gravity on none 5, straight on gravity 2) | drawn"
		" place off the server's at a fresh record: on-class avg 0.6 max 3.1, off-class avg 5.2"
		" max 19.0 units; by the bits before it, agreeing avg 2.5 max 6.0, gravity on none avg"
		" 450.0 max 820.0, straight on gravity avg 0.0 max 0.0 | top: none | law top: MagmaBall 5",
		text);
	ComputeProbeSeekersText(tot, " Tracer 38", text, sizeof(text));
	EXPECT_STREQ("[snap] missile seekers: 38 mirrors turned in flight (210 turns) | drawn place"
		" off the server's at a fresh record after a turn: avg 4.1, max 22.5 units, straight"
		" flight avg 0.5 | top: Tracer 38", text);
}

TEST(ProbeText, TheServersTurnsLine)
{
	char text[256];
	ComputeFlightTurnsText(1840, 212, 4457, text, sizeof(text));
	EXPECT_STREQ("[snap] missile turns: 1840 in flight on 212 missiles over 4457 tics"
		" | remainders 6 B each (SNAP_ENTER_VELFRAC_BYTES), 10.8 KB before markers", text);
}
