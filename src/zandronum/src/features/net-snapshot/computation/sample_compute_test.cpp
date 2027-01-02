// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: sample_compute_test.cpp
//
// Description: Tests for sample_compute: the fraction and curve between two
// dated records, the ages every sample stamps, and each exit a ghost takes --
// held, run on its wire velocity, ballistic under a gravity law, or drawn
// between two records dated ahead of now.
//
//-----------------------------------------------------------------------------

#include "sample_compute.h"
#include "features/net-snapshot/computation/turn_compute.h"
#include <gtest/gtest.h>

#include <math.h>
#include <string.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] FRACUNIT as a double: on 48.16 it is a Fixed, and double * Fixed is deleted,
// so the arithmetic below states that it is deliberately floating point.
static const double SNAPTEST_FU = (double)FRACUNIT;

// [Kaori-Chani] A fixed_t reading is compared to within a unit, as the engine's own arithmetic is.
#define EXPECT_FIXED_NEAR(want, got)	EXPECT_NEAR((double)(want), (double)(got), 1.0)

// [Kaori-Chani] A record at `tic`, arriving at `ms`, at (x, y, z) units moving (vx, vy, vz)
// quarter-units per tic.
static SnapGhostSample sampletest_Record(int tic, unsigned int ms, SDWORD x, SDWORD y, SDWORD z,
	SWORD vx, SWORD vy, SWORD vz, WORD misc)
{
	SnapGhostSample s;
	memset(&s, 0, sizeof(s));
	s.state.classId = 7;
	s.state.qx = x;
	s.state.qy = y;
	s.state.qz = z;
	s.state.qvx = vx;
	s.state.qvy = vy;
	s.state.qvz = vz;
	s.state.qtics = 3;
	s.state.qstate = 12;
	s.state.misc = misc;
	s.wallMS = ms;
	s.serverTic = tic;
	s.gameTic = tic;
	s.posMS = ms;
	s.posTic = tic;
	s.appearTic = tic;
	s.appearToldTic = tic;
	return s;
}

TEST(NetSnapshotSampleCompute, TheAngleAfterATicIsTheNewestRecordsToldByThen)
{
	SnapGhostSample hist[CLENT_GHOST_HISTORY];
	memset(hist, 0, sizeof(hist));
	hist[CLENT_GHOST_HISTORY - 1].angleTic = 380;
	hist[0].angleTic = 384;
	hist[1].angleTic = 384;
	hist[2].angleTic = 386;
	EXPECT_EQ(2u, ComputeAngleRecord(hist, 2, 4, 385)) << "told a tic on, as every end of a tic is";
	EXPECT_EQ(1u, ComputeAngleRecord(hist, 2, 4, 384)) << "one that brought none has the one before";
	EXPECT_EQ(1u, ComputeAngleRecord(hist, 2, 4, 383));
	EXPECT_EQ(CLENT_GHOST_HISTORY - 1u, ComputeAngleRecord(hist, 2, 4, 382)) << "round the ring's start";
	EXPECT_EQ(CLENT_GHOST_HISTORY - 1u, ComputeAngleRecord(hist, 2, 4, 300)) << "the oldest, for one older still";
	EXPECT_EQ(2u, ComputeAngleRecord(hist, 2, 1, 300)) << "the only one";
}

// [Kaori-Chani] A ghost over `hist`, its newest at index `head`, undated and drawn from its
// arrival times.
static SnapSampleGhost sampletest_Ghost(const SnapGhostSample* hist, unsigned int head,
	unsigned int count)
{
	SnapSampleGhost g;
	g.hist = hist;
	g.head = head;
	g.count = count;
	g.enterMS = 0;
	g.eventSeq = 5;
	g.accelZ = 0.0;
	g.velZTic = hist[head].posTic;
	g.bOther = true;
	g.bRidden = false;
	g.bHoming = false;
	g.turn = 0.0;
	g.spawnTic = 0;
	g.newestAt = hist[head].wallMS;
	g.posAt = hist[head].posMS;
	g.bDated = false;
	g.haveTeleport = false;
	g.haveLead = false;
	g.teleportTic = 0;
	g.bFlightOver = false;
	return g;
}

static SnapSampleContext sampletest_Context()
{
	SnapSampleContext c;
	c.clock = NULL;
	c.bHaveServerTic = true;
	c.newestServerTic = 110;
	c.newestGameTic = 112;
	c.missileCapMS = 500;
	c.lawGravity = NULL;
	return c;
}

static bool sampletest_LawYes(unsigned int classId, fixed_t, fixed_t, double& g, bool& bOldZ)
{
	g = 2.0 * SNAPTEST_FU;
	bOldZ = (classId == 8);
	return true;
}

static bool sampletest_LawNo(unsigned int, fixed_t, fixed_t, double&, bool&)
{
	return false;
}

// [Kaori-Chani] The fraction between the two records either side of now. Written so a NaN fails.
TEST(SnapshotSample, TheAheadFractionSitsBetweenTheTwoDates)
{
	static const struct { double older, newer, now, want; } cases[] =
	{
		{ 1000.0, 1028.5, 1000.0, 0.0 },	// at the older
		{ 1000.0, 1028.5, 1014.25, 0.5 },	// halfway
		{ 1000.0, 1028.5, 1028.5, 1.0 },	// at the newer
		{ 1000.0, 1028.5, 990.0, 0.0 },		// before the older: held to it
		{ 1000.0, 1028.5, 1040.0, 1.0 },	// past the newer: held to it
		{ 1000.0, 1000.0, 1000.0, 1.0 },	// one date: the newer
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		EXPECT_TRUE(fabs(ComputeAheadFraction(cases[i].older, cases[i].newer, cases[i].now)
			- cases[i].want) <= 1e-9) << "case " << i;
	}
}

// [Kaori-Chani] Between two records through both velocities; z on a gravity arc is
// 10 + 5t - t*t/2 over 14 tics, which a straight line misses by 18 u at 0.75.
TEST(SnapshotSample, TheCurveRunsThroughBothVelocities)
{
	static const struct { double p0, v0, p1, v1, span, f, want; } cases[] =
	{
		{ 100.0, 7.0, 198.0, 7.0, 14.0, 0.5, 149.0 },	// straight
		{ 10.0, 5.0, -18.0, -9.0, 14.0, 0.75, 7.375 },	// the arc
		{ 10.0, 5.0, -18.0, -9.0, 14.0, 0.0, 10.0 },	// meets the older
		{ 0.0, 10.0, 0.0, -10.0, 2.0, 1.0, 0.0 },		// a bounce meets the newer
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		EXPECT_TRUE(fabs(ComputeHermite(cases[i].p0, cases[i].v0, cases[i].p1, cases[i].v1,
			cases[i].span, cases[i].f) - cases[i].want) <= 1e-9) << "case " << i;
	}
}

TEST(SnapshotSample, FlightJoinsWithinReachOfItsSpeed)
{
	static const struct { double dist, va, vb, span; bool want; } cases[] =
	{
		{ 400.0, 20.0, 20.0, 15.0, true },		// a rocket over 15 tics
		{ 632.0, 20.0, 0.0, 15.0, true },		// the limit
		{ 632.0, 0.0, 20.0, 15.0, true },		// the faster speed is either
		{ 633.0, 0.0, 20.0, 15.0, false },		// past it
		{ 30.0, 0.0, 0.0, 1.0, true },			// at rest, within 32 units
		{ 2000.0, 25.0, 25.0, 2.0, false },		// a teleport
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		EXPECT_EQ(cases[i].want,
			ComputeFlightJoins(cases[i].dist, cases[i].va, cases[i].vb, cases[i].span))
			<< "case " << i;
	}
}

TEST(SnapshotSample, TicBucketTakesItsEdges)
{
	static const struct { int tics, want; } cases[] =
	{
		{ 0, 0 }, { 3, 0 }, { 4, 1 }, { 8, 1 }, { 9, 2 }, { 17, 2 }, { 18, 3 }, { 35, 3 },
		{ 36, 4 }, { 4000, 4 },
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
		EXPECT_EQ(cases[i].want, ComputeTicBucket(cases[i].tics)) << cases[i].tics << " tics";
}

// [Kaori-Chani] Two records at rest, the newer entering at 1200.
static void sampletest_Held(SnapGhostSample* h, SnapSampleGhost& g)
{
	memset(h, 0, sizeof(SnapGhostSample) * CLENT_GHOST_HISTORY);
	h[0] = sampletest_Record(100, 1000, 10, 20, 30, 0, 0, 0, 0);
	h[1] = sampletest_Record(104, 1100, 10, 20, 30, 0, 0, 0, 0);
	h[1].appearTic = 101;
	h[1].appearToldTic = 102;
	h[1].state.subPhase = 5;
	h[1].state.subCarry = 0x80;
	g = sampletest_Ghost(h, 1, 2);
	g.enterMS = 1200;
}

// [Kaori-Chani] Before its enter: absent, with its ages and tics already stamped.
TEST(SnapshotSample, ABsentBeforeItsEnterButItsAgesAreStamped)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Held(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	const SnapSampleOut o = ComputeSample(g, c, 1150, p);
	EXPECT_EQ(SNAP_SAMPLE_ABSENT, o.exit);
	EXPECT_EQ(50u, p.ageMS);
	EXPECT_EQ(50u, p.arrivalAgeMS);
	EXPECT_EQ(6, p.ageTics);
	EXPECT_EQ(11, p.appearAgeTics);
	EXPECT_EQ(10, p.appearToldTics);
	EXPECT_EQ(104, p.serverTic);
	EXPECT_EQ(4, p.posGapTics);
	EXPECT_EQ(5u, p.eventSeq);
	EXPECT_EQ(3, p.tics);
	EXPECT_EQ(12, p.stateIdx);
	EXPECT_EQ(5, p.subPhase) << "the newest state's phase and carry, as its tics";
	EXPECT_EQ(0x80, p.subCarry);
	EXPECT_FALSE(p.dated);

	g.bDated = true;
	ComputeSample(g, c, 1150, p);
	EXPECT_TRUE(p.dated);
}

// [Kaori-Chani] The newest position's date past the render time is its lead, and none once
// reached, dated or not.
TEST(SnapshotSample, TheNewestPositionsLeadOnTheRenderTime)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Held(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));
	g.posAt = 1200;
	ComputeSample(g, c, 1150, p);
	EXPECT_EQ(50u, p.posAheadMS) << "a record behind";
	ComputeSample(g, c, 1200, p);
	EXPECT_EQ(0u, p.posAheadMS) << "reached";
	ComputeSample(g, c, 1260, p);
	EXPECT_EQ(0u, p.posAheadMS) << "past";
}

// [Kaori-Chani] Ballistic, wire-velocity and carried samples run past the newest record, the
// rest hold at or before it.
TEST(SnapshotSample, OnlyTheMovingExitsRunPastTheNewestRecord)
{
	EXPECT_TRUE(ComputeSampleRunsPast(SNAP_SAMPLE_EXTRAP));
	EXPECT_TRUE(ComputeSampleRunsPast(SNAP_SAMPLE_EXTRAPVEL));
	EXPECT_TRUE(ComputeSampleRunsPast(SNAP_SAMPLE_CARRIED));
	EXPECT_FALSE(ComputeSampleRunsPast(SNAP_SAMPLE_AHEAD));
	EXPECT_FALSE(ComputeSampleRunsPast(SNAP_SAMPLE_HELDNEW));
	EXPECT_FALSE(ComputeSampleRunsPast(SNAP_SAMPLE_HELDMOVE));
	EXPECT_FALSE(ComputeSampleRunsPast(SNAP_SAMPLE_HELD));
	EXPECT_FALSE(ComputeSampleRunsPast(SNAP_SAMPLE_ABSENT));
}

// [Kaori-Chani] Only a held exit's pose serves another moment, and only from its ghost's enter.
TEST(SnapshotSample, AHeldPoseServesAnyMomentFromItsEnter)
{
	EXPECT_TRUE(ComputeHeldSampleKeeps(SNAP_SAMPLE_HELD, 1000, 900));
	EXPECT_TRUE(ComputeHeldSampleKeeps(SNAP_SAMPLE_HELDMOVE, 1000, 1000));
	EXPECT_TRUE(ComputeHeldSampleKeeps(SNAP_SAMPLE_HELDNEW, 1000, 900));
	EXPECT_FALSE(ComputeHeldSampleKeeps(SNAP_SAMPLE_HELD, 899, 900)) << "before its enter";
	EXPECT_FALSE(ComputeHeldSampleKeeps(SNAP_SAMPLE_EXTRAP, 1000, 900));
	EXPECT_FALSE(ComputeHeldSampleKeeps(SNAP_SAMPLE_EXTRAPVEL, 1000, 900));
	EXPECT_FALSE(ComputeHeldSampleKeeps(SNAP_SAMPLE_CARRIED, 1000, 900));
	EXPECT_FALSE(ComputeHeldSampleKeeps(SNAP_SAMPLE_AHEAD, 1000, 900));
	EXPECT_FALSE(ComputeHeldSampleKeeps(SNAP_SAMPLE_ABSENT, 1000, 900));
}

TEST(SnapshotSample, DrawnFromTheMomentItEntered)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Held(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));
	EXPECT_EQ(SNAP_SAMPLE_HELD, ComputeSample(g, c, 1200, p).exit);
}

// [Kaori-Chani] Held at rest, then moving; dated ages come from the caller, and render times
// before them read 0.
TEST(SnapshotSample, HeldAtRestThenMoving)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Held(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	g.enterMS = 0;
	g.newestAt = 1300;
	SnapSampleOut o = ComputeSample(g, c, 1200, p);
	EXPECT_EQ(SNAP_SAMPLE_HELD, o.exit);
	EXPECT_EQ(0u, p.ageMS);
	EXPECT_EQ(100u, p.arrivalAgeMS);
	EXPECT_EQ(10 * FRACUNIT, p.x);
	EXPECT_FALSE(p.extrapolated);

	h[1].state.qx = 14;
	g.newestAt = h[1].wallMS;
	o = ComputeSample(g, c, 1200, p);
	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, o.exit);
	EXPECT_EQ(14 * FRACUNIT, p.x);
}

// [Kaori-Chani] Moving in y alone, then in z alone, is moving too; and two records on one
// arrival give no velocity to call movement.
TEST(SnapshotSample, MovingInOneAxisAloneStillCountsAsMoving)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Held(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));
	g.enterMS = 0;

	h[1].state.qy = 21;
	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, ComputeSample(g, c, 1200, p).exit) << "y alone";
	h[1].state.qy = 20;
	h[1].state.qz = 29;
	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, ComputeSample(g, c, 1200, p).exit) << "z alone";
	h[1].state.qz = 30;
	h[1].state.qx = 14;

	h[1].wallMS = h[0].wallMS;
	EXPECT_EQ(SNAP_SAMPLE_HELD, ComputeSample(g, c, 1200, p).exit) << "both on one arrival";
}

// [Kaori-Chani] One sample holds whatever it is, and its position gap stays 1.
TEST(SnapshotSample, OneSampleHoldsWhateverItIs)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Held(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));
	g.enterMS = 0;
	g.count = 1;

	const SnapSampleOut o = ComputeSample(g, c, 1200, p);
	EXPECT_EQ(SNAP_SAMPLE_HELDNEW, o.exit);
	EXPECT_EQ(1, p.posGapTics);
}

// [Kaori-Chani] No server tic yet, or tics not past the record's: no age in tics; a gap past
// 255 tics reads 255.
TEST(SnapshotSample, AgesInTicsNeedAServerTicAndCapAt255)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Held(h, g);
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));
	g.enterMS = 0;

	SnapSampleContext n = sampletest_Context();
	n.bHaveServerTic = false;
	h[0].posTic = -400;
	ComputeSample(g, n, 1200, p);
	EXPECT_EQ(0, p.ageTics);
	EXPECT_EQ(0, p.appearAgeTics);
	EXPECT_EQ(255, p.posGapTics);

	n.bHaveServerTic = true;
	n.newestServerTic = 104;
	n.newestGameTic = 101;
	h[0].posTic = 103;
	ComputeSample(g, n, 1200, p);
	EXPECT_EQ(0, p.ageTics);
	EXPECT_EQ(0, p.appearAgeTics);
	EXPECT_EQ(1, p.posGapTics);

	h[0].posTic = 102;
	ComputeSample(g, n, 1200, p);
	EXPECT_EQ(2, p.posGapTics);
}

// [Kaori-Chani] A steering missile at (100, 200, 300) moving 2, -1, 1 units a tic.
static void sampletest_Vel(SnapGhostSample* h, SnapSampleGhost& g)
{
	memset(h, 0, sizeof(SnapGhostSample) * CLENT_GHOST_HISTORY);
	h[0] = sampletest_Record(100, 1000, 0, 0, 0, 0, 0, 0, SNAP_MISC_STEERING);
	h[1] = sampletest_Record(104, 1100, 100, 200, 300, 8, -4, 4, SNAP_MISC_STEERING);
	g = sampletest_Ghost(h, 1, 2);
	g.accelZ = -1.0 * SNAPTEST_FU;
}

// [Kaori-Chani] 2 tics on (70 ms): x by 2 * 2 units, y by 2 * -1, z with the measured
// acceleration while it moves in z.
TEST(SnapshotSample, AMissileRunsOnItsWireVelocity)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Vel(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;

	const SnapSampleOut o = ComputeSample(g, c, 1170, p);
	const double t = 70.0 * TICRATE / 1000.0;
	EXPECT_EQ(SNAP_SAMPLE_EXTRAPVEL, o.exit);
	EXPECT_FALSE(o.bVelCapped);
	EXPECT_FALSE(o.bVelCell);
	EXPECT_TRUE(p.extrapolated);
	EXPECT_EQ(CLENT_VELEXTRAP_MS, p.exCapMS);
	EXPECT_FIXED_NEAR((100 + 2.0 * t) * SNAPTEST_FU, p.x);
	EXPECT_FIXED_NEAR((200 - 1.0 * t) * SNAPTEST_FU, p.y);
	EXPECT_FIXED_NEAR((300 + 1.0 * t) * SNAPTEST_FU - 0.5 * SNAPTEST_FU * t * t, p.z);
	EXPECT_EQ(100 * FRACUNIT, p.ox);
	EXPECT_EQ(-1.0 * SNAPTEST_FU, p.exAccelZ);
}

// [Kaori-Chani] Past CLENT_VELEXTRAP_MS it stops there; level in z, no acceleration.
TEST(SnapshotSample, TheWireVelocityRunStopsAtItsCap)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Vel(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;

	h[1].state.qvz = 0;
	const SnapSampleOut o = ComputeSample(g, c, 1100 + 400, p);
	const double tc = CLENT_VELEXTRAP_MS * TICRATE / 1000.0;
	EXPECT_TRUE(o.bVelCapped);
	EXPECT_FIXED_NEAR((100 + 2.0 * tc) * SNAPTEST_FU, p.x);
	EXPECT_EQ(0.0, p.exAccelZ);
}

// [Kaori-Chani] A homing missile goes on straight as far as a ballistic one, its last turn's change
// of z no fall, and with that turned off stops where any other does.
TEST(SnapshotSample, AHomingMissileIsCarriedAsFarAsABallisticOne)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Vel(h, g);
	g.bHoming = true;
	SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;

	SnapSampleOut o = ComputeSample(g, c, 1100 + 400, p);
	double t = 400.0 * TICRATE / 1000.0;
	EXPECT_EQ(SNAP_SAMPLE_EXTRAPVEL, o.exit);
	EXPECT_FALSE(o.bVelCapped);
	EXPECT_FIXED_NEAR((100 + 2.0 * t) * SNAPTEST_FU, p.x);
	EXPECT_FIXED_NEAR((300 + 1.0 * t) * SNAPTEST_FU, p.z);
	EXPECT_EQ(0.0, p.exAccelZ);
	EXPECT_EQ(500u, p.exCapMS);

	o = ComputeSample(g, c, 1100 + 900, p);
	t = 500.0 * TICRATE / 1000.0;
	EXPECT_TRUE(o.bVelCapped);
	EXPECT_FIXED_NEAR((100 + 2.0 * t) * SNAPTEST_FU, p.x);

	EXPECT_EQ(500u, ComputeVelocityCapMS(true, 500));
	EXPECT_EQ((unsigned int)CLENT_VELEXTRAP_MS, ComputeVelocityCapMS(true, 0)) << "off";
	EXPECT_EQ((unsigned int)CLENT_VELEXTRAP_MS, ComputeVelocityCapMS(false, 500))
		<< "a charge";
}

// [Kaori-Chani] One told turning goes on along its turn, its angle with it, for as long, and tells
// the wall clamp both; one with x and y of an older record is held to their cell, unturned.
TEST(SnapshotSample, AHomingMissileThatTurnsIsCarriedAlongItsTurn)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Vel(h, g);
	g.bHoming = true;
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	ComputeSample(g, c, 1100 + 400, p);
	const angle_t told = p.angle;
	EXPECT_EQ(0.0, p.exTurn);

	g.turn = 0.1;
	const SnapSampleOut o = ComputeSample(g, c, 1100 + 400, p);
	EXPECT_FALSE(o.bVelCapped);
	EXPECT_EQ(500u, p.exCapMS);
	EXPECT_EQ(0.1, p.exTurn);
	EXPECT_DOUBLE_EQ(400.0 * TICRATE / 1000.0, p.exTics);
	EXPECT_EQ(ComputeTurnedAngle(0.1, p.exTics), p.angle - told);
	double x = 0.0, y = 0.0;
	ComputeTurnedBy((double)p.vx, (double)p.vy, 0.1, p.exTics, x, y);
	EXPECT_FIXED_NEAR((double)p.ox + x, p.x);
	EXPECT_FIXED_NEAR((double)p.oy + y, p.y);

	h[g.head].posMS = h[g.head].wallMS - 1;
	EXPECT_TRUE(ComputeSample(g, c, 1100 + 400, p).bVelCell);
	EXPECT_EQ(0.0, p.exTurn);
	EXPECT_EQ(told, p.angle);
}

// [Kaori-Chani] x/y older than the record: run on from them over their own clock, within half a
// unit of their cell either way.
TEST(SnapshotSample, AnOlderPositionIsKeptInsideItsRoundingCell)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Vel(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;

	h[1].state.qvz = 0;
	h[1].posMS = 1050;
	g.posAt = 1050;
	SnapSampleOut o = ComputeSample(g, c, 1100 + 400, p);
	EXPECT_TRUE(o.bVelCell);
	EXPECT_TRUE(o.bVelCellEdge);
	EXPECT_EQ(100 * FRACUNIT + FRACUNIT / 2, p.x);
	EXPECT_EQ(200 * FRACUNIT - FRACUNIT / 2, p.y);
	EXPECT_EQ(0u, p.exCapMS);

	h[1].state.qvx = -8;
	h[1].state.qvy = 4;
	o = ComputeSample(g, c, 1055, p);
	EXPECT_TRUE(o.bVelCell);
	EXPECT_FALSE(o.bVelCellEdge);
	EXPECT_FIXED_NEAR(100.0 * SNAPTEST_FU - 2.0 * SNAPTEST_FU * (5.0 * TICRATE / 1000.0), p.x);
	EXPECT_FIXED_NEAR(200.0 * SNAPTEST_FU + 1.0 * SNAPTEST_FU * (5.0 * TICRATE / 1000.0), p.y);

	o = ComputeSample(g, c, 1100 + 400, p);
	EXPECT_TRUE(o.bVelCellEdge);
	EXPECT_EQ(100 * FRACUNIT - FRACUNIT / 2, p.x);
	EXPECT_EQ(200 * FRACUNIT + FRACUNIT / 2, p.y);
}

// [Kaori-Chani] A player, a body (no missile bit), or a ghost at rest, does not take this exit:
// the body is held at its newest record.
TEST(SnapshotSample, APlayerBodyOrRestingGhostIsHeldInstead)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Vel(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;

	g.bOther = false;
	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, ComputeSample(g, c, 1200, p).exit) << "a player";
	g.bOther = true;

	h[1].state.misc = 0;
	const SnapSampleOut o = ComputeSample(g, c, 1200, p);
	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, o.exit) << "a body";
	EXPECT_FALSE(p.extrapolated);
	EXPECT_EQ(100 * FRACUNIT, p.x);
	EXPECT_EQ(200 * FRACUNIT, p.y);
}

TEST(SnapshotSample, MovingInZAloneStillRunsOnItsVelocity)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Vel(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;

	h[1].state.qvx = h[1].state.qvy = 0;
	h[1].state.qvz = 4;
	EXPECT_EQ(SNAP_SAMPLE_EXTRAPVEL, ComputeSample(g, c, 1200, p).exit);

	h[1].state.qvz = 0;
	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, ComputeSample(g, c, 1200, p).exit) << "at rest";
}

// [Kaori-Chani] A ballistic missile at 10 units a tic in x.
static void sampletest_Ballistic(SnapGhostSample* h, SnapSampleGhost& g)
{
	memset(h, 0, sizeof(SnapGhostSample) * CLENT_GHOST_HISTORY);
	h[0] = sampletest_Record(100, 1000, 0, 0, 1000, 40, 0, 0, SNAP_MISC_BALLISTIC);
	h[1] = sampletest_Record(104, 1100, 40, 0, 1000, 40, 0, 0, SNAP_MISC_BALLISTIC);
	g = sampletest_Ghost(h, 1, 2);
	g.bOther = false;
}

// [Kaori-Chani] 140 ms is 4.9 tics at 10 units a tic.
TEST(SnapshotSample, ABallisticMissileRunsToItsCap)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Ballistic(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;

	SnapSampleOut o = ComputeSample(g, c, 1240, p);
	const double t = 140.0 * TICRATE / 1000.0;
	EXPECT_EQ(SNAP_SAMPLE_EXTRAP, o.exit);
	EXPECT_FALSE(o.bCapped);
	EXPECT_EQ(SNAP_AHEAD_NONE, o.ahead);
	EXPECT_EQ(SNAP_LAW_NONE, o.law);
	EXPECT_FIXED_NEAR((40 + 10.0 * t) * SNAPTEST_FU, p.x);
	EXPECT_EQ(40 * FRACUNIT, p.ox);
	EXPECT_EQ(500u, p.exCapMS);
	EXPECT_EQ(0.0, p.exAccelZ);
	EXPECT_TRUE(p.extrapolated);

	const double tc = 500.0 * TICRATE / 1000.0;
	o = ComputeSample(g, c, 1100 + 900, p);
	EXPECT_TRUE(o.bCapped);
	EXPECT_FIXED_NEAR((40 + 10.0 * tc) * SNAPTEST_FU, p.x);

	o = ComputeSample(g, c, 1100 + 500, p);
	EXPECT_FALSE(o.bCapped) << "exactly at the cap";
	EXPECT_FIXED_NEAR((40 + 10.0 * tc) * SNAPTEST_FU, p.x);
}

// [Kaori-Chani] The server sends a missile's place again the tic after its wait, so a client that
// lost two in a row is carried to the next, however a cut fell on them (a wait before it, 30 tics
// of it, and a wait after a send it lost last), whatever an older archived setting says.
TEST(SnapshotSample, AMissileIsCarriedPastTwoLostRefreshes)
{
	const unsigned int refresh = SNAP_BALLISTIC_MAX_TICS + 1;
	const unsigned int least = ComputeMissileCapMS(500);
	EXPECT_EQ(1858u, least);
	EXPECT_GT(least * TICRATE, (SNAP_BALLISTIC_MAX_TICS + 2 * refresh + refresh) * 1000);
	EXPECT_EQ(least, ComputeMissileCapMS(1));
	EXPECT_EQ(least, ComputeMissileCapMS(1429));
	EXPECT_EQ(1900u, ComputeMissileCapMS(1900));
	EXPECT_EQ(0u, ComputeMissileCapMS(0)) << "off";
	EXPECT_EQ(0u, ComputeMissileCapMS(-1));
}

// [Kaori-Chani] No lookup, then one that does not answer, take the measured acceleration.
TEST(SnapshotSample, GravityFallsBackToTheMeasuredAcceleration)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Ballistic(h, g);
	SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	const double t = 140.0 * TICRATE / 1000.0;

	h[1].state.misc = (WORD)(SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
	h[1].state.qvz = 8;
	g.accelZ = -1.0 * SNAPTEST_FU;

	SnapSampleOut o = ComputeSample(g, c, 1240, p);
	EXPECT_EQ(SNAP_LAW_NOFN, o.law);
	EXPECT_EQ(-1.0 * SNAPTEST_FU, p.exAccelZ);
	EXPECT_FIXED_NEAR(1000.0 * SNAPTEST_FU + 2.0 * SNAPTEST_FU * t - 0.5 * SNAPTEST_FU * t * t, p.z);

	c.lawGravity = sampletest_LawNo;
	o = ComputeSample(g, c, 1240, p);
	EXPECT_EQ(SNAP_LAW_NOFN, o.law) << "a lookup that does not answer";
}

// [Kaori-Chani] A lookup that answers takes its law from the velocity's tic, and the old-z class
// takes the other half tic.
TEST(SnapshotSample, GravityUsesTheLawWhenTheLookupAnswers)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Ballistic(h, g);
	SnapSampleContext law = sampletest_Context();
	SnapGhostPose p;
	const double t = 140.0 * TICRATE / 1000.0;

	h[1].state.misc = (WORD)(SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
	h[1].state.qvz = 8;
	g.accelZ = -1.0 * SNAPTEST_FU;
	law.lawGravity = sampletest_LawYes;
	g.velZTic = 103;

	SnapSampleOut o = ComputeSample(g, law, 1240, p);
	const double vz0 = 2.0 * SNAPTEST_FU - 2.0 * SNAPTEST_FU;
	EXPECT_EQ(SNAP_LAW_USED, o.law);
	EXPECT_EQ(2.0 * SNAPTEST_FU, o.lawG);
	EXPECT_EQ(-2.0 * SNAPTEST_FU, p.exAccelZ);
	EXPECT_FIXED_NEAR(1000.0 * SNAPTEST_FU + vz0 * t - SNAPTEST_FU * t * (t - 1.0), p.z);

	h[1].state.classId = 8;
	o = ComputeSample(g, law, 1240, p);
	EXPECT_FIXED_NEAR(1000.0 * SNAPTEST_FU + vz0 * t - SNAPTEST_FU * t * (t + 1.0), p.z);
}

// [Kaori-Chani] Four records on a 28.5 ms/tic clock, dated 285, 313.5 and 342 (h[3] carries
// h[2]'s position).
static void sampletest_Ahead(SnapGhostSample* h, SnapSampleGhost& g, SnapClockModel& clock,
	SnapSampleContext& a)
{
	clock.baseMS = 0;
	clock.baseTic = 0;
	clock.intercept = 0.0;
	clock.slope = 28.5;
	a = sampletest_Context();
	a.clock = &clock;

	memset(h, 0, sizeof(SnapGhostSample) * CLENT_GHOST_HISTORY);
	h[0] = sampletest_Record(10, 1000, 0, 0, 0, 40, 0, 0, SNAP_MISC_BALLISTIC);
	h[1] = sampletest_Record(11, 1010, 10, 0, 0, 40, 0, 0, SNAP_MISC_BALLISTIC);
	h[2] = sampletest_Record(12, 1020, 20, 0, 0, 40, 0, 0, SNAP_MISC_BALLISTIC);
	h[3] = h[2];
	h[3].wallMS = 1030;
	g = sampletest_Ghost(h, 3, 4);
	g.bDated = true;
	g.posAt = 342;
	g.newestAt = 342;
}

// [Kaori-Chani] At 300 it is between tics 10 and 11, a little over half way.
TEST(SnapshotSample, APositionDatedAheadIsDrawnBetweenThePairEitherSide)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	SnapClockModel clock;
	SnapSampleContext a;
	sampletest_Ahead(h, g, clock, a);
	SnapGhostPose p;

	const SnapSampleOut o = ComputeSample(g, a, 300, p);
	const double f = (300.0 - 285.0) / 28.5;
	EXPECT_EQ(SNAP_SAMPLE_AHEAD, o.exit);
	EXPECT_EQ(SNAP_AHEAD_INTERP, o.ahead);
	EXPECT_FIXED_NEAR(ComputeHermite(0.0, 10.0 * SNAPTEST_FU, 10.0 * SNAPTEST_FU, 10.0 * SNAPTEST_FU,
		1.0, f), p.x);
	EXPECT_EQ(p.x, p.ox);
	EXPECT_EQ(0u, p.exCapMS);
	EXPECT_TRUE(p.extrapolated);
}

// [Kaori-Chani] Tic 10 far from tic 11, as a teleport: held on the extrap exit.
TEST(SnapshotSample, AJumpBetweenTheDatedPairHoldsOnTheExtrapExit)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	SnapClockModel clock;
	SnapSampleContext a;
	sampletest_Ahead(h, g, clock, a);
	SnapGhostPose p;

	h[0].state.qx = -5000;
	const SnapSampleOut o = ComputeSample(g, a, 300, p);
	EXPECT_EQ(SNAP_SAMPLE_EXTRAP, o.exit);
	EXPECT_EQ(SNAP_AHEAD_JUMP, o.ahead);
}

// [Kaori-Chani] A dated pair across a teleport holds rather than flying between, and the pose says
// whether its newest position reached the teleport and whether the step into it crossed it.
TEST(SnapshotSample, ATeleportBetweenTheDatedPairHolds)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	SnapClockModel clock;
	SnapSampleContext a;
	sampletest_Ahead(h, g, clock, a);
	SnapGhostPose p;

	g.haveTeleport = true;
	g.teleportTic = 11;
	EXPECT_EQ(SNAP_AHEAD_JUMP, ComputeSample(g, a, 300, p).ahead);
	EXPECT_EQ(11, p.teleportTic);
	EXPECT_TRUE(p.teleported);
	EXPECT_FALSE(p.teleportStep) << "tic 12's step is from tic 11, the teleport's own";

	g.teleportTic = 12;
	EXPECT_EQ(SNAP_AHEAD_INTERP, ComputeSample(g, a, 300, p).ahead);
	EXPECT_TRUE(p.teleported);
	EXPECT_TRUE(p.teleportStep) << "past tic 12's repeat, the step from tic 11 crosses it";

	g.teleportTic = 13;
	EXPECT_EQ(SNAP_AHEAD_INTERP, ComputeSample(g, a, 300, p).ahead);
	EXPECT_FALSE(p.teleported);
	EXPECT_FALSE(p.teleportStep);

	g.haveTeleport = false;
	g.teleportTic = 11;
	EXPECT_EQ(SNAP_AHEAD_INTERP, ComputeSample(g, a, 300, p).ahead);
	EXPECT_FALSE(p.teleported);

	g.haveTeleport = true;
	g.count = 1;
	g.head = 0;
	ComputeSample(g, a, 300, p);
	EXPECT_FALSE(p.teleportStep) << "one sample has no step";
}

TEST(SnapshotSample, NothingDatedAtOrBeforeNowIsTheFirstCase)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	SnapClockModel clock;
	SnapSampleContext a;
	sampletest_Ahead(h, g, clock, a);
	SnapGhostPose p;

	const SnapSampleOut o = ComputeSample(g, a, 200, p);
	EXPECT_EQ(SNAP_SAMPLE_EXTRAP, o.exit);
	EXPECT_EQ(SNAP_AHEAD_FIRST, o.ahead);
}

// [Kaori-Chani] Dated, but not after now; or undated: no attempt.
TEST(SnapshotSample, NoAttemptWhenNothingIsDatedAhead)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	SnapClockModel clock;
	SnapSampleContext a;
	sampletest_Ahead(h, g, clock, a);
	SnapGhostPose p;

	EXPECT_EQ(SNAP_AHEAD_NONE, ComputeSample(g, a, 400, p).ahead) << "now past the newest date";
	EXPECT_EQ(SNAP_AHEAD_NONE, ComputeSample(g, a, 342, p).ahead) << "now at the newest date";
	g.bDated = false;
	EXPECT_EQ(SNAP_AHEAD_NONE, ComputeSample(g, a, 300, p).ahead) << "undated";
}

// [Doruk-Aksoy] A missile spawned exactly flies at 1.375 a tic, which the wire rounds to 1.5: the client keeps 1.375 until the server's step moves off it.
TEST(SnapSample, HeldVelocityKeepsTheExactOneTheStepAgreesWith)
{
	const fixed_t exact = fixed_t::FromRaw(90112);	// 1.375
	const fixed_t wire = DequantVel(QuantVel(exact));
	EXPECT_NE(wire, exact);
	EXPECT_EQ(ComputeHeldVelocity(exact, wire), exact);
	EXPECT_EQ(ComputeHeldVelocity(fixed_t::FromRaw(0), DequantVel(0)), fixed_t::FromRaw(0));
}

TEST(SnapSample, HeldVelocityTakesTheWiresOnceTheStepMoves)
{
	const fixed_t exact = fixed_t::FromRaw(90112);
	const fixed_t turned = DequantVel(-6);
	EXPECT_EQ(ComputeHeldVelocity(exact, turned), turned);
	EXPECT_EQ(ComputeHeldVelocity(fixed_t::FromRaw(0), DequantVel(1)), DequantVel(1));
}

// [Kaori-Chani] A legacy command's exact velocity is kept as above, but a stop is a stop, where the
// rule above would leave a pawn the last eighth of a unit its friction hadn't taken.
TEST(SnapSample, PawnVelocityStopsWithTheWire)
{
	const fixed_t exact = fixed_t::FromRaw(90112);
	const fixed_t left = fixed_t::FromRaw(6000);
	EXPECT_EQ(ComputePawnVelocity(exact, DequantVel(QuantVel(exact))), exact);
	EXPECT_EQ(ComputePawnVelocity(exact, DequantVel(33)), DequantVel(33));
	EXPECT_EQ(ComputeHeldVelocity(left, DequantVel(0)), left);
	EXPECT_EQ(ComputePawnVelocity(left, DequantVel(0)), fixed_t::FromRaw(0));
}

// [Doruk-Aksoy] Three records a conveyor carried a thing through, a unit a tic east, the newest at tic 102 arriving at 1100.
static void sampletest_Carried(SnapGhostSample* h, SnapSampleGhost& g)
{
	memset(h, 0, sizeof(SnapGhostSample) * CLENT_GHOST_HISTORY);
	h[0] = sampletest_Record(100, 1040, 10, 20, 30, 3, 0, 0, 0);
	h[1] = sampletest_Record(101, 1070, 11, 20, 30, 3, 0, 0, 0);
	h[2] = sampletest_Record(102, 1100, 12, 20, 30, 3, 0, 0, 0);
	g = sampletest_Ghost(h, 2, 3);
}

// [Doruk-Aksoy] The report: E1M7's conveyor drew things stalling a tic and jumping two as records arrived unevenly.
TEST(SnapshotSample, ACarriedThingGoesOnAtItsRateBetweenRecords)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Carried(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	const SnapSampleOut o = ComputeSample(g, c, 1100 + 2000 / TICRATE, p);
	EXPECT_EQ(SNAP_SAMPLE_CARRIED, o.exit);
	EXPECT_FALSE(o.bVelCapped);
	EXPECT_NEAR((12 + (double)(2000 / TICRATE) * TICRATE / 1000.0) * SNAPTEST_FU, (double)p.x, 2.0);
	EXPECT_FIXED_NEAR(20 * SNAPTEST_FU, p.y);
	EXPECT_FIXED_NEAR(30 * SNAPTEST_FU, p.z);
	EXPECT_FALSE(p.extrapolated);
}

TEST(SnapshotSample, ACarriedThingStopsAtTheVelocityCap)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Carried(h, g);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	const SnapSampleOut o = ComputeSample(g, c, 1100 + 1000, p);
	EXPECT_EQ(SNAP_SAMPLE_CARRIED, o.exit);
	EXPECT_TRUE(o.bVelCapped);
	EXPECT_NEAR((12 + (double)CLENT_VELEXTRAP_MS * TICRATE / 1000.0) * SNAPTEST_FU, (double)p.x, 2.0);
}

TEST(SnapshotSample, AThingThatStoppedOnTheConveyorIsHeld)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Carried(h, g);
	h[1].state.qx = 14;
	h[2].state.qx = 14;
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	EXPECT_EQ(SNAP_SAMPLE_HELD, ComputeSample(g, c, 1150, p).exit);
}

TEST(SnapshotSample, OnlyAThingWithAWireVelocityIsCarried)
{
	// [Doruk-Aksoy] A walker reports none and steps on its own, so it keeps being held.
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Carried(h, g);
	h[2].state.qvx = 0;
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, ComputeSample(g, c, 1150, p).exit);
	h[2].state.qvy = 2;
	EXPECT_EQ(SNAP_SAMPLE_CARRIED, ComputeSample(g, c, 1150, p).exit) << "y velocity alone";
}

TEST(SnapshotSample, APlayersMirrorIsNotCarried)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Carried(h, g);
	g.bOther = false;
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, ComputeSample(g, c, 1150, p).exit);
}

// [Kaori-Chani] A thing something rides is held at its newest record as its rider is, so
// netsticky's drill, stuck to a walker moving 2 units a tic by velocity, doesn't trail it.
TEST(SnapshotSample, AThingSomethingRidesIsNotCarried)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Carried(h, g);
	g.bRidden = true;
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, ComputeSample(g, c, 1150, p).exit);
	EXPECT_FIXED_NEAR(12 * SNAPTEST_FU, p.x);
}

TEST(SnapshotSample, SteadyRateNeedsThreePositionsOnThreeTics)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	double vx = 0.0, vy = 0.0;

	sampletest_Carried(h, g);
	ASSERT_TRUE(ComputeSteadyRate(g, vx, vy));
	EXPECT_DOUBLE_EQ(SNAPTEST_FU, vx);
	EXPECT_DOUBLE_EQ(0.0, vy);

	g.count = 2;
	EXPECT_FALSE(ComputeSteadyRate(g, vx, vy)) << "two records";

	sampletest_Carried(h, g);
	h[1].posTic = 102;
	EXPECT_FALSE(ComputeSteadyRate(g, vx, vy)) << "the newest two on one tic";

	sampletest_Carried(h, g);
	h[0].posTic = 101;
	EXPECT_FALSE(ComputeSteadyRate(g, vx, vy)) << "the oldest two on one tic";
}

TEST(SnapshotSample, SteadyRateIsFalseAtRestOrOffItsLine)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	double vx = 0.0, vy = 0.0;

	sampletest_Carried(h, g);
	h[1].state.qx = 10;
	h[2].state.qx = 10;
	EXPECT_FALSE(ComputeSteadyRate(g, vx, vy)) << "at rest";

	sampletest_Carried(h, g);
	h[1].state.qx = 13;
	EXPECT_FALSE(ComputeSteadyRate(g, vx, vy)) << "off the line in x";

	sampletest_Carried(h, g);
	h[1].state.qy = 22;
	EXPECT_FALSE(ComputeSteadyRate(g, vx, vy)) << "off the line in y";

	sampletest_Carried(h, g);
	h[0].state.qx = 9;
	h[2].state.qx = 13;
	h[1].state.qx = 12;
	EXPECT_TRUE(ComputeSteadyRate(g, vx, vy)) << "a rounding quantum off the line";
	EXPECT_DOUBLE_EQ(2.0 * SNAPTEST_FU, vx);
}

TEST(SnapshotSample, ACarriedThingAcrossTheRingsWrapStillReadsItsOrder)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	memset(h, 0, sizeof(h));
	h[CLENT_GHOST_HISTORY - 1] = sampletest_Record(100, 1040, 10, 20, 30, 3, 0, 0, 0);
	h[0] = sampletest_Record(101, 1100, 11, 20, 30, 3, 0, 0, 0);
	h[1] = sampletest_Record(102, 1100, 12, 20, 30, 3, 0, 0, 0);
	g = sampletest_Ghost(h, 1, 3);
	double vx = 0.0, vy = 0.0;
	EXPECT_TRUE(ComputeSteadyRate(g, vx, vy));
	EXPECT_DOUBLE_EQ(SNAPTEST_FU, vx);
}

// [Kaori-Chani] A thing the server says is ridden is held as one its own count has, as a late
// joiner's drill whose stick came before its mirror (c44d7).
TEST(SnapshotSample, AThingTheServerSaysIsRiddenIsNotCarried)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Carried(h, g);
	h[2].state.misc = SNAPMISC_RIDDEN;
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, ComputeSample(g, c, 1150, p).exit);
	EXPECT_FIXED_NEAR(12 * SNAPTEST_FU, p.x);
}

// [Kaori-Chani] A pose's spawn age is the tics from its actor's spawn to the newest game tic, none
// for one spawned since or with no server tic (c44d7).
TEST(SnapshotSample, APoseCarriesItsActorsSpawnAge)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	SnapSampleGhost g;
	sampletest_Carried(h, g);
	SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));

	g.spawnTic = 100;
	ComputeSample(g, c, 1150, p);
	EXPECT_EQ(12u, p.spawnAgeTics);
	g.spawnTic = 112;
	ComputeSample(g, c, 1150, p);
	EXPECT_EQ(0u, p.spawnAgeTics) << "spawned on the newest tic";
	g.spawnTic = 100;
	c.bHaveServerTic = false;
	ComputeSample(g, c, 1150, p);
	EXPECT_EQ(0u, p.spawnAgeTics) << "no server tic";
}

// [MGOOOOOO] A step told on 4110 that comes after the height of 4111 still counts, unless an event placed the actor later.
TEST(SnapshotSample, ALateRecordsPlaceIsDrawnUnlessAnEventPlacedItSince)
{
	const DWORD groups = SNAPGRP_POS | SNAPGRP_POSZ | SNAPGRP_ANG;
	EXPECT_EQ(groups, ComputeLateShown(groups, 4110, 4100));
	EXPECT_EQ(groups, ComputeLateShown(groups, 4110, 4110)) << "the event's own tic";
	EXPECT_EQ((DWORD)SNAPGRP_ANG, ComputeLateShown(groups, 4110, 4111));
}

// [Kaori-Chani] A shot whose Death began on 4110, the record with its place captured on 4111.
TEST(SnapshotSample, ADeadMissileIsAtItsDeathsPlaceFromItsStart)
{
	const SnapEntityState dead = sampletest_Record(4111, 0, 422, 380, 32, 0, 0, 0, 0).state;
	EXPECT_EQ(4111, ComputeDeadPlaceTic(true, dead, 4110, 4111, 4110)) << "its first tic";
	EXPECT_EQ(4109, ComputeDeadPlaceTic(true, dead, 4110, 4111, 4109)) << "still flying";
	EXPECT_EQ(4113, ComputeDeadPlaceTic(true, dead, 4110, 4111, 4113)) << "past its place's";
	EXPECT_EQ(4110, ComputeDeadPlaceTic(false, dead, 4110, 4111, 4110)) << "never a missile";
	const SnapEntityState moves[] = {
		sampletest_Record(4111, 0, 422, 380, 32, -16, 0, 0, 0).state,
		sampletest_Record(4111, 0, 422, 380, 32, 0, -16, 0, 0).state,
		sampletest_Record(4111, 0, 422, 380, 32, 0, 0, -16, 0).state,
		sampletest_Record(4111, 0, 422, 380, 32, 0, 0, 0, SNAP_MISC_BALLISTIC).state };
	for (int k = 0; k < 4; ++k)
		EXPECT_EQ(4110, ComputeDeadPlaceTic(true, moves[k], 4110, 4111, 4110)) << "moves " << k;
}

// [Kaori-Chani] Part K's ball B at x 462, 442 and its death's 422: a step sits on the line between,
// past the newest along its velocity, before the oldest back along that one's (c44d16).
TEST(SnapshotSample, AStepsPlaceIsOnTheRecordedPathForItsTic)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	h[0] = sampletest_Record(4101, 0, 462, 380, 32, -16, 0, 0, SNAP_MISC_BALLISTIC);
	h[1] = sampletest_Record(4106, 0, 442, 380, 32, -16, 0, 0, SNAP_MISC_BALLISTIC);
	h[2] = h[1];
	h[2].gameTic = 4108;
	h[3] = sampletest_Record(4111, 0, 422, 380, 32, 0, 0, 0, 0);
	const SnapSampleGhost g = sampletest_Ghost(h, 3, 4);
	fixed_t x, y, z;
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 4109, x, y, z));
	EXPECT_EQ(DequantPos(430), x);
	EXPECT_EQ(DequantPos(380), y);
	EXPECT_EQ(DequantPos(32), z);
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 4103, x, y, z));
	EXPECT_EQ(DequantPos(454), x) << "between the older two";
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 4114, x, y, z));
	EXPECT_EQ(DequantPos(422), x) << "stopped at its death";
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 4098, x, y, z));
	EXPECT_EQ(DequantPos(474), x) << "back along the oldest's -4 a tic";
	const SnapSampleGhost one = sampletest_Ghost(h, 1, 1);
	ASSERT_TRUE(ComputeGhostPathAt(one, NULL, 4108, x, y, z));
	EXPECT_EQ(DequantPos(434), x) << "a new mirror's seed alone, on along it";
	ASSERT_TRUE(ComputeGhostPathAt(one, NULL, 4103, x, y, z));
	EXPECT_EQ(DequantPos(454), x) << "and back, as its spawn replay's steps run";
	EXPECT_FALSE(ComputeGhostPathAt(sampletest_Ghost(h, 0, 0), NULL, 4108, x, y, z));
}

// [Kaori-Chani] A death told on its velocity's tic or after ends a missile's flight, an older one
// or a newer velocity leaves it, and a body has none to end.
TEST(SnapshotSample, ADeathEndsAMissilesFlightUntilANewerVelocity)
{
	EXPECT_TRUE(ComputeFlightOver(true, 110, 104, SNAP_MISC_BALLISTIC));
	EXPECT_TRUE(ComputeFlightOver(true, 110, 110, SNAP_MISC_STEERING));
	EXPECT_FALSE(ComputeFlightOver(true, 110, 111, SNAP_MISC_BALLISTIC));
	EXPECT_FALSE(ComputeFlightOver(false, 110, 104, SNAP_MISC_BALLISTIC));
	EXPECT_FALSE(ComputeFlightOver(true, 110, 104, SNAPMISC_CORPSE));
}

// [Kaori-Chani] A missile at 25 units a tic, 100 ms past its newest place: in flight it is drawn
// 3.5 tics on, and once its flight is over, there, still, no missile and with no smoke of its own.
TEST(SnapshotSample, AFlightThatIsOverIsHeldWhereTheDeathWas)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	h[0] = sampletest_Record(100, 1000, 300, 0, 32, 100, 0, 0, SNAP_MISC_BALLISTIC);
	h[1] = sampletest_Record(104, 1100, 400, 0, 32, 100, 0, 0,
		SNAP_MISC_BALLISTIC | SNAPMISC_FLOORCLIP);
	h[1].state.effects = PackEffects(SNAP_FX_ROCKET | SNAP_FX_GRENADE | SNAP_FX_VISIBILITYPULSE);
	SnapSampleGhost g = sampletest_Ghost(h, 1, 2);
	const SnapSampleContext c = sampletest_Context();
	SnapGhostPose p;
	memset(&p, 0, sizeof(p));
	EXPECT_EQ(SNAP_SAMPLE_EXTRAP, ComputeSample(g, c, 1200, p).exit);
	EXPECT_LT(DequantPos(480), p.x);
	EXPECT_EQ(h[1].state.effects, p.effects);
	fixed_t x, y, z;
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 106, x, y, z));
	EXPECT_EQ(DequantPos(450), x);

	g.bFlightOver = true;
	EXPECT_EQ(SNAP_SAMPLE_HELDMOVE, ComputeSample(g, c, 1200, p).exit);
	EXPECT_EQ(DequantPos(400), p.x);
	EXPECT_EQ(0, (int)p.vx.Raw());
	EXPECT_FALSE(p.extrapolated);
	EXPECT_EQ(SNAPMISC_FLOORCLIP, p.misc) << "its other bits kept";
	EXPECT_EQ(PackEffects(SNAP_FX_VISIBILITYPULSE), p.effects);
	EXPECT_TRUE(MissileFlagged(h[1].state.misc)) << "the ghost's own state is left";
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 106, x, y, z));
	EXPECT_EQ(DequantPos(400), x) << "there from then on";
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 102, x, y, z));
	EXPECT_EQ(DequantPos(350), x) << "and on its path before";
}

// [Kaori-Chani] One that stood 40 tics and then moved 128 units, as records from tics 100 and 140
// tell it, with the frames of `lost` to 139 lost: its x on `tic`.
static fixed_t sampletest_StoodAt(int tic, int lost, SWORD vx)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	h[0] = sampletest_Record(100, 1000, 0, 0, 0, vx, 0, 0, 0);
	h[1] = sampletest_Record(140, 2143, 128, 0, 0, vx, 0, 0, 0);
	SnapHeard heard;
	const SnapDatagramMark first = { 1, true, true };
	ComputeHeardStart(heard, first, 100);
	for (int t = 101; t <= 140; ++t)
	{
		const SnapDatagramMark mark = { (unsigned int)(t - 99), true, true };
		if ((t < lost) || (t == 140))
			ComputeHeardTake(heard, mark, t);
	}
	const SnapSampleGhost g = sampletest_Ghost(h, 1, 2);
	fixed_t x, y, z;
	EXPECT_TRUE(ComputeGhostPathAt(g, &heard, tic, x, y, z));
	return x;
}

// [Kaori-Chani] A tic that came whole with no new place for an actor says it hadn't moved, so the
// line to its next one starts at the last such; a mover's record may have waited its turn.
TEST(SnapshotSample, OneThatStoodStillIsThereUntilATicThatMayHaveMovedIt)
{
	EXPECT_EQ(DequantPos(0), sampletest_StoodAt(138, 140, 0)) << "122 aside by the line alone";
	EXPECT_EQ(DequantPos(0), sampletest_StoodAt(139, 140, 0));
	EXPECT_EQ(DequantPos(128), sampletest_StoodAt(140, 140, 0));
	EXPECT_EQ(DequantPos(0), sampletest_StoodAt(136, 137, 0)) << "the last heard";
	EXPECT_EQ(DequantPos(32), sampletest_StoodAt(137, 137, 0)) << "over the four not told";
	EXPECT_EQ(DequantPos(64), sampletest_StoodAt(120, 140, 1)) << "on its way, at 3.2 a tic";
}

// [Kaori-Chani] One that stood from tic 100 and is pushed on 400, less than the half unit a place
// takes to change, `misc` its kind; and, for `moved`, stood 128 aside on 403: its x on `tic`.
static fixed_t sampletest_PushedAt(int tic, WORD misc, bool moved)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	h[0] = sampletest_Record(100, 1000, 0, 0, 0, 0, 0, 0, misc);
	h[1] = sampletest_Record(400, 9571, 0, 0, 0, 1, 0, 0, misc);
	h[1].posTic = 100;
	h[2] = sampletest_Record(403, 9657, 128, 0, 0, 0, 0, 0, misc);
	const SnapSampleGhost g = sampletest_Ghost(h, moved ? 2 : 1, moved ? 3 : 2);
	fixed_t x, y, z;
	EXPECT_TRUE(ComputeGhostPathAt(g, NULL, tic, x, y, z));
	return x;
}

// [Kaori-Chani] A speed told with no new place starts from the tic it is told, the place being the
// same then; but a missile's place is left out where its client works it out from the older one.
TEST(SnapshotSample, ASpeedToldAloneRunsFromItsOwnTic)
{
	EXPECT_EQ(DequantPos(0), sampletest_PushedAt(399, 0, false)) << "74 on by its older place";
	EXPECT_EQ(DequantPos(0), sampletest_PushedAt(400, 0, false));
	EXPECT_EQ(DequantVel(1), sampletest_PushedAt(401, 0, false));
	EXPECT_EQ(DequantPos(0), sampletest_PushedAt(399, 0, true)) << "126 on by the line to 403";
	EXPECT_EQ(DequantPos(0), sampletest_PushedAt(400, 0, true));
	EXPECT_EQ(DequantPos(128), sampletest_PushedAt(403, 0, true));
	EXPECT_EQ(DequantPos(75), sampletest_PushedAt(400, SNAP_MISC_BALLISTIC, false));
}

// [Kaori-Chani] A late record can bring a place older than the tic the one before it was told on,
// so that one holds until the tic before.
TEST(SnapshotSample, AnOlderPlaceBroughtLateLeavesTheOneBeforeItATic)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	h[0] = sampletest_Record(110, 1286, 0, 0, 0, 1, 0, 0, 0);
	h[0].posTic = 100;
	h[1] = sampletest_Record(112, 1343, 32, 0, 0, 0, 0, 0, 0);
	h[1].posTic = 106;
	const SnapSampleGhost g = sampletest_Ghost(h, 1, 2);
	fixed_t x, y, z;
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 105, x, y, z));
	EXPECT_EQ(DequantPos(0), x);
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 106, x, y, z));
	EXPECT_EQ(DequantPos(32), x);
}

// [Kaori-Chani] A place between two records a teleport told of splits is the one on its side of it.
// [MGOOOOOO] A missile's place left out of its records is worked out, a falling one's by the law.
TEST(SnapshotSample, ARecordLeadsItsMissileOn)
{
	const double U = 65536.0;
	double at[3];
	SnapGhostSample was = sampletest_Record(100, 1000, 300, 40, 32, 8, -4, 16, SNAP_MISC_BALLISTIC);
	const double x = (double)DequantPos(300), y = (double)DequantPos(40), z = (double)DequantPos(32);
	const double vx = (double)DequantVel(8), vy = (double)DequantVel(-4), vz = (double)DequantVel(16);
	ComputeLead(was.state, 5, 0, sampletest_LawYes, at);
	EXPECT_EQ(x + 5 * vx, at[0]);
	EXPECT_EQ(y + 5 * vy, at[1]);
	EXPECT_EQ(z + 5 * vz, at[2]) << "a straight one";
	was.state.misc = SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING;
	ComputeLead(was.state, 5, 3, sampletest_LawYes, at);
	EXPECT_EQ(x + 5 * vx, at[0]);
	EXPECT_EQ(z + 5 * (vz - 6 * U) - 20 * U, at[2]) << "fallen by the law";
	ComputeLead(was.state, 5, 3, sampletest_LawNo, at);
	EXPECT_EQ(z + 5 * vz, at[2]) << "a lookup that does not answer";
	ComputeLead(was.state, 5, 3, NULL, at);
	EXPECT_EQ(z + 5 * vz, at[2]);
}

// [MGOOOOOO] One whose places the server leaves out was there on the tic that was told, one that turns or climbs straight up on its record's own.
TEST(SnapshotSample, APlaceIsOfTheTicItWasToldOnWhereNewerOnesAreLeftOut)
{
	SnapGhostSample s = sampletest_Record(100, 1000, 300, 40, 32, 8, -4, 16, SNAP_MISC_BALLISTIC);
	s.gameTic = 109;
	EXPECT_EQ(100, ComputePlacedTic(s));
	s.state.misc = SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING;
	EXPECT_EQ(100, ComputePlacedTic(s));
	s.state.misc = SNAP_MISC_STEERING;
	EXPECT_EQ(109, ComputePlacedTic(s));
	s.gameTic = 99;
	EXPECT_EQ(100, ComputePlacedTic(s)) << "an event's place, newer than its record";
}

// [MGOOOOOO] Up to the tic it ended on a missile was where its record before leads, each tic of it, wherever it ended.
TEST(SnapshotSample, AnEndedMissilesPathIsWhereItsRecordLed)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	h[0] = sampletest_Record(80, 500, 100, 0, 0, 8, 0, 16, SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
	h[1] = sampletest_Record(100, 1000, 300, 0, 32, 8, 0, 16, SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
	h[2] = sampletest_Record(110, 1300, 900, 0, 32, 0, 0, 0, 0);
	SnapSampleGhost g = sampletest_Ghost(h, 2, 3);
	g.haveLead = true;
	g.leadTo = 110;
	g.leadVelTic = 100;
	fixed_t x, y, z;
	for (int tic = 101; tic < 110; ++tic)
	{
		double at[3];
		ComputeLead(h[1].state, tic - 100, 0, sampletest_LawYes, at);
		ASSERT_TRUE(ComputeGhostPathAt(g, NULL, tic, x, y, z, sampletest_LawYes));
		EXPECT_EQ((fixed_t)at[0], x) << tic;
		EXPECT_EQ((fixed_t)at[2], z) << tic;
	}
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 110, x, y, z, sampletest_LawYes));
	EXPECT_EQ(DequantPos(900), x) << "where it ended";
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 100, x, y, z, sampletest_LawYes));
	EXPECT_EQ(DequantPos(300), x) << "where it was told";
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 90, x, y, z, sampletest_LawYes));
	EXPECT_EQ(DequantPos(200), x) << "between two told before";
	g.leadTo = 111;
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 105, x, y, z, sampletest_LawYes));
	EXPECT_EQ(DequantPos(600), x) << "another end's";
	g.leadTo = 110;
	h[1].state.misc = 0;
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 105, x, y, z, sampletest_LawYes));
	EXPECT_EQ(DequantPos(600), x) << "no missile";
}

TEST(SnapshotSample, APathIsNotDrawnAcrossATeleport)
{
	SnapGhostSample h[CLENT_GHOST_HISTORY];
	h[0] = sampletest_Record(100, 1000, 300, 0, 32, 0, 0, 0, 0);
	h[1] = sampletest_Record(104, 1100, 400, 0, 32, 0, 0, 0, 0);
	SnapSampleGhost g = sampletest_Ghost(h, 1, 2);
	fixed_t x, y, z;
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 102, x, y, z));
	EXPECT_EQ(DequantPos(350), x);
	g.haveTeleport = true;
	g.teleportTic = 103;
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 102, x, y, z));
	EXPECT_EQ(DequantPos(300), x);
	ASSERT_TRUE(ComputeGhostPathAt(g, NULL, 103, x, y, z));
	EXPECT_EQ(DequantPos(400), x);
}
