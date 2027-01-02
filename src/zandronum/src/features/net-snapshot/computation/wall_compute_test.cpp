// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: wall_compute_test.cpp
//
// Description: Tests for wall_compute: the box sweep against a line, a path's
// reach and trace from a pose, where that path first touches a line,
// PIT_CheckLine's flags with P_TryMove's opening, and the actors a projectile
// stops at.
//
//-----------------------------------------------------------------------------

#include "wall_compute.h"
#include <gtest/gtest.h>

#include <math.h>
#include <string.h>

#include "doomdef.h"		// TICRATE
#include "features/net-snapshot/format.h"

using namespace zx::netsnapshot;

// [Kaori-Chani] A rocket's box 10 degrees off a wall at x = 100.
static const double WALLTEST_RAD = 10.0 * 3.14159265358979 / 180.0;

TEST(SnapshotWall, SweepTouchesALongWall)
{
	const double sn = sin(WALLTEST_RAD), cs = cos(WALLTEST_RAD);
	double s = 0.0;
	EXPECT_TRUE(ComputeSweepLine(0.0, 0.0, sn, cs, 11.0, 100.0, -1000.0, 100.0, 1000.0, s));
	EXPECT_NEAR(89.0 / sn, s, 0.01);
}

TEST(SnapshotWall, SweepPassesAJamb)
{
	const double sn = sin(WALLTEST_RAD), cs = cos(WALLTEST_RAD);
	double s = 0.0;
	EXPECT_FALSE(ComputeSweepLine(0.0, 0.0, sn, cs, 11.0, 100.0, -1000.0, 100.0, 0.0, s));
}

TEST(SnapshotWall, SweepTakesASegmentsEdgeAndMissesPastIt)
{
	double s = 0.0;
	EXPECT_TRUE(ComputeSweepLine(0.0, 0.0, 1.0, 0.0, 11.0, 100.0, 5.0, 100.0, 50.0, s));
	EXPECT_NEAR(89.0, s, 0.01);
	EXPECT_FALSE(ComputeSweepLine(0.0, 0.0, 1.0, 0.0, 11.0, 100.0, 20.0, 100.0, 50.0, s));
}

// [Kaori-Chani] The same segment drawn the other way, and one of no length.
TEST(SnapshotWall, SweepIgnoresSegmentDirectionAndRejectsZeroLength)
{
	double s = 0.0;
	EXPECT_TRUE(ComputeSweepLine(0.0, 0.0, 1.0, 0.0, 11.0, 100.0, 50.0, 100.0, 5.0, s));
	EXPECT_NEAR(89.0, s, 0.01);
	EXPECT_FALSE(ComputeSweepLine(0.0, 0.0, 1.0, 0.0, 11.0, 100.0, 5.0, 100.0, 5.0, s));
}

TEST(SnapshotWall, SweepTouchesASlantedWallEitherWayRound)
{
	double s = 0.0;
	EXPECT_TRUE(ComputeSweepLine(0.0, 0.0, 1.0, 0.0, 11.0, 150.0, -50.0, 100.0, 50.0, s));
	EXPECT_TRUE(ComputeSweepLine(0.0, 0.0, 1.0, 0.0, 11.0, 100.0, 50.0, 150.0, -50.0, s));
}

TEST(SnapshotWall, AStandingBodyHasNoPath)
{
	SnapWallPath p;
	EXPECT_FALSE(ComputeWallPath(0, 0, 500, 16 * FRACUNIT, 0, 0, p));
}

// [Kaori-Chani] 3, 4 units a tic is 5 a tic; 500 ms is 17.5 tics.
TEST(SnapshotWall, APathMeasuresItsSpeedDirectionReachAndTrace)
{
	SnapWallPath p;
	ASSERT_TRUE(ComputeWallPath(3 * FRACUNIT, 4 * FRACUNIT, 500, 16 * FRACUNIT,
		10 * FRACUNIT, -10 * FRACUNIT, p));
	EXPECT_NEAR(5.0, p.speed, 1e-9);
	EXPECT_NEAR(0.6, p.dx, 1e-9);
	EXPECT_NEAR(0.8, p.dy, 1e-9);
	EXPECT_NEAR(87.5, p.reach, 1e-9);
	EXPECT_NEAR(87.5 + 16.0 * 1.41421356, p.traceLen, 1e-9);
	EXPECT_EQ(16.0, p.r);
	EXPECT_EQ(10.0, p.ox);
	EXPECT_EQ(-10.0, p.oy);
}

TEST(SnapshotWall, TheLinesTreatABodyAsAProjectileOnlyWhenItIsOne)
{
	EXPECT_TRUE(ComputeWallProjectile(true, false, true, 0));
	EXPECT_TRUE(ComputeWallProjectile(false, true, true, 0));
	EXPECT_TRUE(ComputeWallProjectile(false, false, false, SNAP_MISC_BALLISTIC));
	EXPECT_FALSE(ComputeWallProjectile(false, false, true, SNAP_MISC_BALLISTIC));
	EXPECT_FALSE(ComputeWallProjectile(false, false, false, 0));
}

// [MGOOOOOO] A burrowing class's mirror goes through unless the server's stops at a face ahead, where it stops as any other mirror; a class that does not burrow never does.
TEST(SnapshotWall, AMirrorBurrowsOnlyWhereTheServersMissileDoes)
{
	EXPECT_TRUE(ComputeMirrorBurrows(true, false));
	EXPECT_FALSE(ComputeMirrorBurrows(true, true));
	EXPECT_FALSE(ComputeMirrorBurrows(false, false));
	EXPECT_FALSE(ComputeMirrorBurrows(false, true));
}

// [Kaori-Chani] 7 units a tic for 400 ms reaches 98 units, a box of half-width 10.
static SnapWallPath walltest_Path()
{
	SnapWallPath p;
	ComputeWallPath(7 * FRACUNIT, 0, 400, 10 * FRACUNIT, 0, 0, p);
	return p;
}

// [Kaori-Chani] A wall at x = 50 is touched at 40, its opening point level with the centre, the
// height on its arc.
TEST(SnapshotWall, ContactTouchesAWallAndTakesTheHeightOnItsArc)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	ASSERT_TRUE(ComputeWallContact(p, 50.0, -100.0, 0.0, 200.0, -1.0, 8.0, 2.0, -1.0, c));
	EXPECT_NEAR(40.0, c.s, 1e-6);
	EXPECT_NEAR(50.0, c.px, 1e-9);
	EXPECT_NEAR(0.0, c.py, 1e-9);
	EXPECT_NEAR(40.0, c.cx, 1e-6);
	EXPECT_NEAR(0.0, c.cy, 1e-9);
	const double t = 40.0 / 7.0;
	EXPECT_NEAR(8.0 + 2.0 * t - 0.5 * t * t, c.z, 1e-6);
}

// [Kaori-Chani] No nearer than a line already found, or past the reach, or no line at all.
TEST(SnapshotWall, ContactIgnoresWhatIsNoNearerOrOutOfReach)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	EXPECT_FALSE(ComputeWallContact(p, 50.0, -100.0, 0.0, 200.0, 40.0, 0.0, 0.0, 0.0, c));
	EXPECT_TRUE(ComputeWallContact(p, 50.0, -100.0, 0.0, 200.0, 41.0, 0.0, 0.0, 0.0, c));
	EXPECT_FALSE(ComputeWallContact(p, 200.0, -100.0, 0.0, 200.0, -1.0, 0.0, 0.0, 0.0, c));
	EXPECT_FALSE(ComputeWallContact(p, 50.0, 0.0, 0.0, 0.0, -1.0, 0.0, 0.0, 0.0, c));
}

// [Kaori-Chani] A segment whose end the box clips beside its centre is touched where the box meets
// it, its opening point clamped to that end whichever way the segment runs, and one beside, never.
TEST(SnapshotWall, ContactClampsTheOpeningPointToTheSegment)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	ASSERT_TRUE(ComputeWallContact(p, 50.0, 5.0, 0.0, 20.0, -1.0, 0.0, 0.0, 0.0, c));
	EXPECT_NEAR(40.0, c.s, 1e-6);
	EXPECT_NEAR(5.0, c.py, 1e-9);
	ASSERT_TRUE(ComputeWallContact(p, 50.0, 25.0, 0.0, -20.0, -1.0, 0.0, 0.0, 0.0, c));
	EXPECT_NEAR(40.0, c.s, 1e-6);
	EXPECT_NEAR(5.0, c.py, 1e-9);
	EXPECT_FALSE(ComputeWallContact(p, 50.0, 20.0, 0.0, 20.0, -1.0, 0.0, 0.0, 0.0, c));
}

// [Kaori-Chani] A zero radius leaves the box no interval, so the centre's crossing stands in,
// within the segment and the trace.
TEST(SnapshotWall, AZeroRadiusTouchesWhereItsCentreCrosses)
{
	SnapWallPath p;
	ASSERT_TRUE(ComputeWallPath(7 * FRACUNIT, 0, 400, 0, 0, 0, p));
	SnapWallContact c;
	ASSERT_TRUE(ComputeWallContact(p, 50.0, -100.0, 0.0, 200.0, -1.0, 0.0, 0.0, 0.0, c));
	EXPECT_NEAR(50.0, c.s, 1e-9);
	EXPECT_FALSE(ComputeWallContact(p, 50.0, 20.0, 0.0, 20.0, -1.0, 0.0, 0.0, 0.0, c));
	double s = 0.0;
	EXPECT_FALSE(ComputeCentreCrossing(p, 0.0, 10.0, 100.0, 0.0, s)) << "parallel";
	EXPECT_FALSE(ComputeCentreCrossing(p, 50.0, 10.0, 0.0, 20.0, s)) << "short of its start";
	EXPECT_FALSE(ComputeCentreCrossing(p, 50.0, -30.0, 0.0, 20.0, s)) << "past its end";
	EXPECT_FALSE(ComputeCentreCrossing(p, -50.0, -100.0, 0.0, 200.0, s)) << "behind the path";
	EXPECT_FALSE(ComputeCentreCrossing(p, 150.0, -100.0, 0.0, 200.0, s)) << "past the trace";
}

// [Kaori-Chani] A stretch's swept box is its two ends widened by the radius, whichever way it runs,
// the trace's end cutting a stretch that runs past it.
TEST(SnapshotWall, TheSweptBoxHoldsAStretchWidenedByTheRadius)
{
	const SnapWallPath p = walltest_Path();
	double l = 0.0, b = 0.0, r = 0.0, t = 0.0;
	ComputeSweptBox(p, 20.0, 60.0, l, b, r, t);
	EXPECT_NEAR(10.0, l, 1e-9);
	EXPECT_NEAR(70.0, r, 1e-9);
	EXPECT_NEAR(-10.0, b, 1e-9);
	EXPECT_NEAR(10.0, t, 1e-9);
	ComputeSweptBox(p, 100.0, 228.0, l, b, r, t);
	EXPECT_NEAR(90.0, l, 1e-9);
	EXPECT_NEAR(p.traceLen + 10.0, r, 1e-9);
	SnapWallPath q;
	ASSERT_TRUE(ComputeWallPath(-3 * FRACUNIT, -4 * FRACUNIT, 400, 5 * FRACUNIT, 100 * FRACUNIT,
		50 * FRACUNIT, q));
	ComputeSweptBox(q, 0.0, q.traceLen, l, b, r, t);
	EXPECT_NEAR(100.0 - 0.6 * q.traceLen - 5.0, l, 1e-9);
	EXPECT_NEAR(105.0, r, 1e-9);
	EXPECT_NEAR(50.0 - 0.8 * q.traceLen - 5.0, b, 1e-9);
	EXPECT_NEAR(55.0, t, 1e-9);
}

// [Kaori-Chani] A sweep's plane box is its widened path's out to the trace, or to the last tic
// step's end where a fast short path's runs further, a unit wider each way.
TEST(SnapshotWall, ATracesPlaneBoxHoldsItsWidenedPathAndLastStep)
{
	SnapWallPath p;
	ASSERT_TRUE(ComputeWallPath(10 * FRACUNIT, 0 * FRACUNIT, 200, 11 * FRACUNIT, 0 * FRACUNIT,
		0 * FRACUNIT, p));
	int64_t box[4];
	ComputeTraceBox(p, 1.0, box);
	EXPECT_EQ(-13 * 65536, box[0]);
	EXPECT_EQ(-13 * 65536, box[1]);
	EXPECT_NEAR((70.0 + 12.0 * 1.41421356 + 13.0) * 65536.0, (double)box[2], 1.0);
	EXPECT_EQ(13 * 65536, box[3]);
	ASSERT_TRUE(ComputeWallPath(50 * FRACUNIT, 0 * FRACUNIT, 29, 4 * FRACUNIT, 0 * FRACUNIT,
		0 * FRACUNIT, p));
	ComputeTraceBox(p, 0.0, box);
	EXPECT_NEAR((p.reach + 50.0 + 5.0) * 65536.0, (double)box[2], 1.0) << "the last step's end";
}

// [Kaori-Chani] The nearer stop of the two, either one standing alone, and none for neither.
TEST(SnapshotWall, TheNearerOfALineAndAnActorStops)
{
	EXPECT_EQ(5.0f, ComputeNearerStop(-1.0f, 5.0f));
	EXPECT_EQ(5.0f, ComputeNearerStop(5.0f, -1.0f));
	EXPECT_EQ(-1.0f, ComputeNearerStop(-1.0f, -1.0f));
	EXPECT_EQ(3.0f, ComputeNearerStop(5.0f, 3.0f));
	EXPECT_EQ(3.0f, ComputeNearerStop(3.0f, 5.0f));
}

// [Kaori-Chani] A step carrying the box onto a plane touches it where the gap closes, at its end if
// it ends there, and none does that stays clear, starts past it or lands past the reach.
TEST(SnapshotWall, APlaneIsTouchedWhereTheStepsGapCloses)
{
	const SnapWallPath p = walltest_Path();
	const int64_t F = 65536;
	EXPECT_NEAR(17.5, ComputePlaneStop(p, 3, 4 * F, -4 * F), 1e-4);
	EXPECT_NEAR(21.0, ComputePlaneStop(p, 3, 5 * F, 0), 1e-9);
	EXPECT_NEAR(98.0, ComputePlaneStop(p, 14, 5 * F, 0), 1e-9);
	EXPECT_EQ(-1.0, ComputePlaneStop(p, 15, 5 * F, 0));
	EXPECT_EQ(-1.0, ComputePlaneStop(p, 3, 5 * F, F));
	EXPECT_EQ(-1.0, ComputePlaneStop(p, 3, -F, -2 * F));
	EXPECT_EQ(-1.0, ComputePlaneStop(p, 3, 0, 0));
}

// [Kaori-Chani] A line the box already overlaps is touched at once where the centre crosses it,
// and passed where it never does, as one running beside the path or a corner left behind.
TEST(SnapshotWall, ContactWithAnOverlappedLineIsImmediate)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	ASSERT_TRUE(ComputeWallContact(p, 2.0, -100.0, 0.0, 200.0, -1.0, 0.0, 0.0, 0.0, c));
	EXPECT_EQ(0.0, c.s);
	ASSERT_TRUE(ComputeWallContact(p, 9.5, -100.0, 0.0, 200.0, -1.0, 0.0, 0.0, 0.0, c));
	EXPECT_EQ(0.0, c.s);
	EXPECT_FALSE(ComputeWallContact(p, -100.0, 8.0, 400.0, 0.0, -1.0, 0.0, 0.0, 0.0, c));
	EXPECT_FALSE(ComputeWallContact(p, 5.0, 5.0, 0.0, 40.0, -1.0, 0.0, 0.0, 0.0, c));
}

// [Kaori-Chani] One touched exactly at the reach still counts.
TEST(SnapshotWall, ContactExactlyAtTheReachCounts)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	ASSERT_TRUE(ComputeWallContact(p, 108.0, -100.0, 0.0, 200.0, -1.0, 0.0, 0.0, 0.0, c));
	EXPECT_NEAR(98.0, c.s, 1e-6);
}

// [Kaori-Chani] A body: what blocks it, monsters-only and floaters' lines, and a railing raising
// the opening. The body's flags carry from one step to the next, as the engine's would.
TEST(SnapshotWall, LineFlagsBlockABody)
{
	SnapBodyFlags b;
	memset(&b, 0, sizeof(b));
	b.height = 56.0;
	b.maxStep = 24.0;
	SnapLineFlags l;
	bool bRail = true;

	memset(&l, 0, sizeof(l));
	EXPECT_FALSE(ComputeLineFlagsBlock(l, b, false, bRail)) << "a plain line";
	EXPECT_FALSE(bRail) << "a plain line raises no railing";

	l.bBlocking = true;
	EXPECT_TRUE(ComputeLineFlagsBlock(l, b, false, bRail)) << "a blocking line";

	memset(&l, 0, sizeof(l));
	l.bBlockEverything = true;
	EXPECT_TRUE(ComputeLineFlagsBlock(l, b, false, bRail)) << "block everything";

	memset(&l, 0, sizeof(l));
	l.bBlockMonsters = true;
	EXPECT_TRUE(ComputeLineFlagsBlock(l, b, false, bRail)) << "block monsters";
	b.bNoBlockMonst = true;
	EXPECT_FALSE(ComputeLineFlagsBlock(l, b, false, bRail)) << "block monsters, but not this one";

	memset(&l, 0, sizeof(l));
	l.bBlockFloaters = true;
	EXPECT_FALSE(ComputeLineFlagsBlock(l, b, false, bRail)) << "block floaters, not a floater";
	b.bFloat = true;
	EXPECT_TRUE(ComputeLineFlagsBlock(l, b, false, bRail)) << "block floaters, a floater";

	memset(&l, 0, sizeof(l));
	EXPECT_FALSE(ComputeLineFlagsBlock(l, b, false, bRail));
	l.bRailing = true;
	l.bBlocking = true;
	EXPECT_FALSE(ComputeLineFlagsBlock(l, b, false, bRail)) << "a railing does not block";
	EXPECT_TRUE(bRail) << "a railing raises the opening";
}

// [Kaori-Chani] A projectile passes what does not name projectiles or everything. The body is as
// the flag walk above leaves it at this point: a floater that monsters' lines do not stop.
TEST(SnapshotWall, LineFlagsBlockAProjectile)
{
	SnapBodyFlags b;
	memset(&b, 0, sizeof(b));
	b.height = 56.0;
	b.maxStep = 24.0;
	b.bFloat = true;
	b.bNoBlockMonst = false;
	SnapLineFlags l;
	bool bRail = true;

	memset(&l, 0, sizeof(l));
	l.bBlocking = true;
	l.bBlockMonsters = true;
	EXPECT_FALSE(ComputeLineFlagsBlock(l, b, true, bRail)) << "blocking and monsters, a projectile";
	l.bBlockProjectile = true;
	EXPECT_TRUE(ComputeLineFlagsBlock(l, b, true, bRail));

	memset(&l, 0, sizeof(l));
	l.bBlockProjectile = true;
	EXPECT_TRUE(ComputeLineFlagsBlock(l, b, true, bRail));

	memset(&l, 0, sizeof(l));
	l.bBlockEverything = true;
	EXPECT_TRUE(ComputeLineFlagsBlock(l, b, true, bRail));
}

// [Kaori-Chani] The opening: too short, a head above, and each kind's steps.
TEST(SnapshotWall, TheOpeningBlocksByHeightAndStep)
{
	SnapBodyFlags b;
	memset(&b, 0, sizeof(b));
	b.height = 56.0;
	b.maxStep = 24.0;

	EXPECT_TRUE(ComputeOpeningBlocks(b, 100.0, 50.0, 50.0)) << "too short an opening";
	EXPECT_FALSE(ComputeOpeningBlocks(b, 106.0, 50.0, 50.0));
	EXPECT_TRUE(ComputeOpeningBlocks(b, 100.0, 0.0, 50.0)) << "a head above the opening";
	EXPECT_FALSE(ComputeOpeningBlocks(b, 106.0, 0.0, 50.0));

	b.bCeilingHugger = true;
	EXPECT_FALSE(ComputeOpeningBlocks(b, 100.0, 0.0, 50.0)) << "a ceiling hugger";
	b.bCeilingHugger = false;

	EXPECT_FALSE(ComputeOpeningBlocks(b, 200.0, 24.0, 0.0)) << "a step it can take";
	EXPECT_TRUE(ComputeOpeningBlocks(b, 200.0, 25.0, 0.0)) << "a step too high";

	b.bMissile = true;
	EXPECT_TRUE(ComputeOpeningBlocks(b, 200.0, 1.0, 0.0)) << "a missile takes no step";
	EXPECT_FALSE(ComputeOpeningBlocks(b, 200.0, 0.0, 0.0));

	b.bStepMissile = true;
	EXPECT_FALSE(ComputeOpeningBlocks(b, 200.0, 24.0, 0.0)) << "a stepping missile";
	EXPECT_TRUE(ComputeOpeningBlocks(b, 200.0, 25.0, 0.0));

	b.bFloorHugger = true;
	EXPECT_FALSE(ComputeOpeningBlocks(b, 200.0, 100.0, 0.0)) << "a floor hugger takes any step";
}

// [Kaori-Chani] A barrel: shootable and solid, before any flag says otherwise.
static SnapThingHit walltest_Barrel()
{
	SnapThingHit h;
	memset(&h, 0, sizeof(h));
	h.bSolid = true;
	h.bShootable = true;
	return h;
}

// [Kaori-Chani] A shootable or solid actor stops it, and one that is only a pickup does not.
TEST(SnapshotWall, AProjectileStopsAtWhatIsShootableOrSolid)
{
	SnapThingHit h = walltest_Barrel();
	EXPECT_TRUE(ComputeThingStops(h));
	h.bSolid = false;
	EXPECT_TRUE(ComputeThingStops(h));
	h.bShootable = false;
	h.bSolid = true;
	EXPECT_TRUE(ComputeThingStops(h));
	h.bSolid = false;
	EXPECT_FALSE(ComputeThingStops(h));
}

// [Kaori-Chani] Itself, a rule the client cannot settle, either side's THRUACTORS, NONSHOOTABLE,
// a ghost to a THRUGHOST missile, and its shooter unless it hits its owner.
TEST(SnapshotWall, AProjectilePassesWhatAFlagOrItsShooterLetsItPass)
{
	bool SnapThingHit::* const passes[] = { &SnapThingHit::bSelf, &SnapThingHit::bMayPass,
		&SnapThingHit::bThruActors, &SnapThingHit::bNonShootable };
	for (bool SnapThingHit::* const f : passes)
	{
		SnapThingHit h = walltest_Barrel();
		h.*f = true;
		EXPECT_FALSE(ComputeThingStops(h));
	}
	SnapThingHit h = walltest_Barrel();
	h.bGhost = true;
	EXPECT_TRUE(ComputeThingStops(h));
	h.bThruGhost = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h = walltest_Barrel();
	h.bShooter = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h.bHitOwner = true;
	EXPECT_TRUE(ComputeThingStops(h));
}

// [Kaori-Chani] +THRUSPECIES passes the missile's own species, and +MTHRUSPECIES its shooter's, or
// any actor while the shooter is unknown.
TEST(SnapshotWall, ASpeciesFlagPassesItsSpecies)
{
	SnapThingHit h = walltest_Barrel();
	h.bThruSpecies = true;
	EXPECT_TRUE(ComputeThingStops(h));
	h.bSameSpecies = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h = walltest_Barrel();
	h.bMThruSpecies = true;
	EXPECT_FALSE(ComputeThingStops(h)) << "the shooter unknown";
	h.bShooterKnown = true;
	EXPECT_TRUE(ComputeThingStops(h)) << "another species, or no shooter";
	h.bShooterSpecies = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h = walltest_Barrel();
	h.bShooterKnown = true;
	h.bSameSpecies = true;
	h.bShooterSpecies = true;
	EXPECT_TRUE(ComputeThingStops(h)) << "neither flag";
}

// [Kaori-Chani] A bouncer off actors and a reflected one turn, a spectral actor stops only a
// spectral missile, and a ripper goes through what it can hurt but not a solid it cannot.
TEST(SnapshotWall, AProjectileThatTurnsOrRipsIsNotStopped)
{
	SnapThingHit h = walltest_Barrel();
	h.bBounceActors = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h = walltest_Barrel();
	h.bReflective = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h = walltest_Barrel();
	h.bSpectral = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h.bSpectralMissile = true;
	EXPECT_TRUE(ComputeThingStops(h));
	h = walltest_Barrel();
	h.bRipper = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h.bShootable = false;
	EXPECT_TRUE(ComputeThingStops(h));
}

// [Kaori-Chani] A 16-radius actor at x = 60 is entered at 34 by the 10-radius path, at the height
// its arc has there, and missed by one 26 or more off the line.
TEST(SnapshotWall, AThingIsEnteredWhereTheBoxesMeet)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	ASSERT_TRUE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_NEAR(34.0, c.s, 1e-9);
	EXPECT_NEAR(34.0, c.cx, 1e-9);
	EXPECT_NEAR(0.0, c.cy, 1e-9);
	EXPECT_NEAR(8.0, c.z, 1e-9);
	ASSERT_TRUE(ComputeThingContact(p, 60.0, 25.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_NEAR(34.0, c.s, 1e-9);
	EXPECT_FALSE(ComputeThingContact(p, 60.0, 26.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	ASSERT_TRUE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 2.0, -1.0, c));
	const double t = 34.0 / 7.0;
	EXPECT_NEAR(8.0 + 2.0 * t - 0.5 * t * t, c.z, 1e-6);
}

// [Kaori-Chani] Over the top or under the bottom at the entry, past the reach, no nearer than
// what is already found, or behind the path's origin: none.
TEST(SnapshotWall, AThingOutOfReachOrHeightIsNotEntered)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	EXPECT_FALSE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 0.0, 7.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_FALSE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 9.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_TRUE(ComputeThingContact(p, 120.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_NEAR(94.0, c.s, 1e-9);
	EXPECT_FALSE(ComputeThingContact(p, 130.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_FALSE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 0.0, 56.0, 34.0, 8.0, 0.0, 0.0, c));
	EXPECT_TRUE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 0.0, 56.0, 35.0, 8.0, 0.0, 0.0, c));
	EXPECT_FALSE(ComputeThingContact(p, -60.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_FALSE(ComputeThingContact(p, 60.0, 0.0, -10.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
}

// [Kaori-Chani] A path that starts inside an actor's box, or on its edge, passes it, as a missile
// leaves its shooter; one starting just short of the edge enters it.
TEST(SnapshotWall, AThingThePathStartsInsideIsPassed)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	EXPECT_FALSE(ComputeThingContact(p, 5.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_FALSE(ComputeThingContact(p, 26.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_FALSE(ComputeThingContact(p, 0.0, 22.0, 16.0, 8, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	ASSERT_TRUE(ComputeThingContact(p, 27.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_NEAR(1.0, c.s, 1e-9);
}

// [Kaori-Chani] An octagon's trimmed corner lets the path pass the box's edge, entering at its
// slanted face, and a polygon the path misses is not entered.
TEST(SnapshotWall, APolygonHitShapeIsEnteredAtItsFace)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	ASSERT_TRUE(ComputeThingContact(p, 60.0, 22.0, 16.0, 8, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	// [Kaori-Chani] To within the face normals' 16.16 steps.
	EXPECT_NEAR(60.0 - (26.0 * sqrt(2.0) - 22.0), c.s, 1e-4);
	ASSERT_TRUE(ComputeThingContact(p, 60.0, 0.0, 16.0, 8, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
	EXPECT_NEAR(34.0, c.s, 1e-4);
	EXPECT_FALSE(ComputeThingContact(p, 60.0, 40.0, 16.0, 8, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c));
}

// [Kaori-Chani] A burrowing pair, one body with the missile, one with its shooter unless it hits
// its owner, an ally, and a class overriding SpecialMissileHit all fly on.
TEST(SnapshotWall, AProjectilePassesWhereTheServersMayPass)
{
	SnapThingHit h = walltest_Barrel();
	h.bBurrows = true;
	EXPECT_TRUE(ComputeThingStops(h)) << "one burrower";
	h.bThingBurrows = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h = walltest_Barrel();
	h.bOneBody = true;
	h.bHitOwner = true;
	EXPECT_FALSE(ComputeThingStops(h)) << "its own body, even hitting its owner";
	h = walltest_Barrel();
	h.bShooterKnown = true;
	h.bShooterBody = true;
	h.bInChain = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h.bHitOwner = true;
	EXPECT_TRUE(ComputeThingStops(h));
	h = walltest_Barrel();
	h.bShooterKnown = true;
	h.bInChain = true;
	EXPECT_TRUE(ComputeThingStops(h)) << "in a chain, but not its known shooter's";
	h.bShooterKnown = false;
	EXPECT_FALSE(ComputeThingStops(h)) << "in a chain, and its shooter unknown";
	h = walltest_Barrel();
	h.bAllies = true;
	EXPECT_FALSE(ComputeThingStops(h));
	h = walltest_Barrel();
	h.bSpecialHit = true;
	EXPECT_FALSE(ComputeThingStops(h));
}

// [Kaori-Chani] The three native overrides by name; a descendant's own name is not one of them.
TEST(SnapshotWall, OnlyHexensThreeOverrideTheMissileHit)
{
	EXPECT_TRUE(ComputeOverridesMissileHit("Lightning"));
	EXPECT_TRUE(ComputeOverridesMissileHit("LightningZap"));
	EXPECT_TRUE(ComputeOverridesMissileHit("MageStaffFX2"));
	EXPECT_FALSE(ComputeOverridesMissileHit("LightningFloor"));
	EXPECT_FALSE(ComputeOverridesMissileHit("Rocket"));
	EXPECT_FALSE(ComputeOverridesMissileHit(NULL));
}

// [Kaori-Chani] Shoot-through-allies on in co-op, from shooter to thing, neither on a team.
static SnapAllies walltest_Allies(int shooter, int thing)
{
	SnapAllies a;
	memset(&a, 0, sizeof(a));
	a.bOn = true;
	a.bCoop = true;
	a.shooter = shooter;
	a.thing = thing;
	a.shooterTeam = -1;
	a.thingTeam = -1;
	a.shooterDesignated = -1;
	a.thingDesignated = -1;
	a.shooterFriendPlayer = (shooter >= 0) ? (shooter + 1) : 0;
	a.thingFriendPlayer = (thing >= 0) ? (thing + 1) : 0;
	a.shooterFriendTeam = -1;
	a.thingFriendTeam = -1;
	return a;
}

// [Kaori-Chani] Two players pass as teammates: in co-op, or on one team, and never with the flag
// off, a forced collision, a voodoo doll, one player's own body, or in deathmatch.
TEST(SnapshotWall, ShootThroughAlliesPassesTwoPlayersOnOneSide)
{
	SnapAllies a = walltest_Allies(0, 1);
	EXPECT_TRUE(ComputeAlliesPass(a));
	a.bOn = false;
	EXPECT_FALSE(ComputeAlliesPass(a));
	a = walltest_Allies(0, 1);
	a.bForced = true;
	EXPECT_FALSE(ComputeAlliesPass(a));
	a = walltest_Allies(0, 1);
	a.bDoll = true;
	EXPECT_FALSE(ComputeAlliesPass(a));
	a = walltest_Allies(1, 1);
	EXPECT_FALSE(ComputeAlliesPass(a));
	a = walltest_Allies(0, 1);
	a.bCoop = false;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "deathmatch";
	a.bTeams = true;
	a.shooterTeam = 0;
	a.thingTeam = 0;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "one team";
	a.thingTeam = 1;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "two teams";
	a.shooterTeam = -1;
	a.thingTeam = -1;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "neither on a team";
}

// [Kaori-Chani] A player and a friendly pass as friends in co-op, and outside it only where the
// friend player is that player or its teammate; two non-players never pass.
TEST(SnapshotWall, ShootThroughAlliesPassesAPlayerAndAFriendByItsFriendPlayer)
{
	SnapAllies a = walltest_Allies(-1, -1);
	EXPECT_FALSE(ComputeAlliesPass(a)) << "two non-players";
	a = walltest_Allies(0, -1);
	EXPECT_FALSE(ComputeAlliesPass(a)) << "a co-op player and a monster";
	a.bShooterFriendly = true;
	a.bThingFriendly = true;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "two co-op friendlies";
	a.bCoop = false;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "a deathmatch friendly with no friend player";
	a.thingFriendPlayer = 1;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "the player's own friend";
	a.thingFriendPlayer = 2;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "another player's friend, without teams";
	a.bTeams = true;
	a.shooterTeam = 0;
	a.shooterFriendTeam = 0;
	a.thingDesignated = 1;
	a.thingFriendTeam = 0;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "a teammate's friend, though designated the other team";
	a.thingFriendTeam = 1;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "the other team's friend";
	a.bThingFriendly = false;
	a.thingDesignated = -1;
	a.thingFriendTeam = 0;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "unfriendly, but on the team by its friend player";
}

// [Kaori-Chani] In team play a player and a non-player are teammates by the non-player's designated
// team, else its friend player's, and never with the player on no team.
TEST(SnapshotWall, ShootThroughAlliesPassesAPlayerAndATeammateByItsTeam)
{
	SnapAllies a = walltest_Allies(-1, 0);
	a.bCoop = false;
	a.bTeams = true;
	a.thingTeam = 1;
	a.shooterDesignated = 1;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "designated the player's team";
	a.shooterDesignated = 0;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "designated the other";
	a.shooterDesignated = -1;
	a.shooterFriendTeam = 1;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "none designated, its friend player's";
	a.thingTeam = -1;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "a player on no team";
	a.thingTeam = 1;
	a.bTeams = false;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "no team play";
}

// [Kaori-Chani] A missile with no shooter has no allies, whatever the actor.
TEST(SnapshotWall, ShootThroughAlliesPassesNothingForNoShooter)
{
	SnapAllies a = walltest_Allies(kSnapAllyNone, 0);
	a.bThingFriendly = true;
	EXPECT_FALSE(ComputeAlliesPass(a));
	a = walltest_Allies(kSnapAllyNone, -1);
	a.bTeams = true;
	EXPECT_FALSE(ComputeAlliesPass(a));
}

// [Kaori-Chani] A shooter the client doesn't know passes the actor wherever some shooter could be
// its ally.
TEST(SnapshotWall, ShootThroughAlliesPassesWhereAnUnknownShooterCouldBeAnAlly)
{
	SnapAllies a = walltest_Allies(kSnapAllyUnknown, 0);
	EXPECT_TRUE(ComputeAlliesPass(a)) << "a co-op player";
	a.bCoop = false;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "a deathmatch player";
	a.bThingFriendly = true;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "a friendly one";
	a = walltest_Allies(kSnapAllyUnknown, 0);
	a.bTeams = true;
	a.thingTeam = 2;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "a player on a team";
	a.thingTeam = -1;
	EXPECT_FALSE(ComputeAlliesPass(a)) << "a player on none";
	a = walltest_Allies(kSnapAllyUnknown, -1);
	EXPECT_FALSE(ComputeAlliesPass(a)) << "a co-op monster";
	a.bTeams = true;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "a monster in team play";
	a.bTeams = false;
	a.bThingFriendly = true;
	EXPECT_TRUE(ComputeAlliesPass(a)) << "a friendly monster";
}

// [Kaori-Chani] The band is entered at once from inside it, else at the first edge the height
// crosses in time, on a line or an arc, and never by one that stays outside.
TEST(SnapshotWall, TheBandIsEnteredAtTheFirstEdgeItCrosses)
{
	double t = -1.0;
	ASSERT_TRUE(ComputeBandEntry(2.0, 10.0, 5.0, 0.0, 0.0, 0.0, 10.0, t));
	EXPECT_EQ(2.0, t);
	ASSERT_TRUE(ComputeBandEntry(2.0, 10.0, 20.0, -2.0, 0.0, 0.0, 10.0, t));
	EXPECT_NEAR(5.0, t, 1e-12);
	EXPECT_FALSE(ComputeBandEntry(2.0, 4.0, 20.0, -2.0, 0.0, 0.0, 10.0, t)) << "too late";
	EXPECT_FALSE(ComputeBandEntry(0.0, 10.0, 20.0, 0.0, 0.0, 0.0, 10.0, t)) << "level above it";
	EXPECT_FALSE(ComputeBandEntry(0.0, 10.0, 20.0, 1.0, 1.0, 0.0, 10.0, t)) << "rising away";
	ASSERT_TRUE(ComputeBandEntry(0.0, 10.0, 20.0, 0.0, -2.0, 0.0, 10.0, t));
	EXPECT_NEAR(sqrt(10.0), t, 1e-12);
}

// [Kaori-Chani] A missile under or over an actor where it enters the box stops where its height
// reaches it later in the crossing, if that is within the reach and nearer than what was found.
TEST(SnapshotWall, AThingIsJudgedOverTheWholeCrossing)
{
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	ASSERT_TRUE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 6.0, 56.0, -1.0, 0.0, 1.0, 0.0, c));
	EXPECT_NEAR(42.0, c.s, 1e-9);
	EXPECT_NEAR(42.0, c.cx, 1e-9);
	EXPECT_NEAR(6.0, c.z, 1e-9);
	ASSERT_TRUE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 64.0, -1.0, 0.0, c));
	EXPECT_NEAR(56.0, c.s, 1e-9);
	EXPECT_FALSE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 6.0, 56.0, 40.0, 0.0, 1.0, 0.0, c));
	EXPECT_FALSE(ComputeThingContact(p, 120.0, 0.0, 16.0, 4, 20.0, 56.0, -1.0, 0.0, 1.0, 0.0, c))
		<< "the reach ends the crossing";
	ASSERT_TRUE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 12.0, 56.0, -1.0, 0.0, 3.0, -0.25, c));
	EXPECT_NEAR(7.0 * (24.0 - sqrt(192.0)) / 2.0, c.s, 1e-9);
	EXPECT_NEAR(12.0, c.z, 1e-9);
}

// [Kaori-Chani] Only a missile may be burrowing, a mirror by the wire's bit, any other by its run.
TEST(SnapshotWall, AMissileIsBurrowingByItsRunOrAMirrorsWireBit)
{
	EXPECT_FALSE(ComputeMayBurrow(false, true, true, true));
	EXPECT_TRUE(ComputeMayBurrow(true, true, true, false));
	EXPECT_FALSE(ComputeMayBurrow(true, true, false, true));
	EXPECT_TRUE(ComputeMayBurrow(true, false, false, true));
	EXPECT_FALSE(ComputeMayBurrow(true, false, true, false));
}

// [Kaori-Chani] A new record or tic walks the actors, a stop on a tic not told yet is walked again
// as more are, and one on a tic whose frame was lost holds until its hit's record would have come.
TEST(SnapshotWall, AFrameWalksTheActorsUntilItsStopIsOnATicLost)
{
	SnapThingWalk w = { 100, 104, 102, 500, false };
	EXPECT_TRUE(ComputeThingWalks(w, true, 500, 102, false, 93)) << "a record";
	EXPECT_TRUE(ComputeThingWalks(w, false, 501, 102, false, 93)) << "a tic";
	EXPECT_FALSE(ComputeThingWalks(w, false, 500, 103, false, 94)) << "nothing it would stop at";
	w.bHit = true;
	EXPECT_FALSE(ComputeThingWalks(w, false, 500, 102, false, 93));
	EXPECT_TRUE(ComputeThingWalks(w, false, 500, 103, false, 94)) << "its place then may be told";
	w.newestTic = 104;
	EXPECT_FALSE(ComputeThingWalks(w, false, 501, 111, false, 103)) << "it may have stopped there";
	EXPECT_TRUE(ComputeThingWalks(w, false, 501, 105, true, 96)) << "it came late, with no hit";
	EXPECT_TRUE(ComputeThingWalks(w, false, 501, 112, false, 104)) << "no record says so by now";
	EXPECT_TRUE(ComputeThingWalks(w, true, 501, 105, false, 96));
}

// [Kaori-Chani] The reorder window, three tics and the round trip rounded up, a second's at most.
TEST(SnapshotWall, AStopOnALostTicHoldsForItsResend)
{
	EXPECT_EQ(SNAP_REORDER_WINDOW + SNAP_THINGSTOP_SLACK, ComputeThingHold(0));
	EXPECT_EQ(SNAP_REORDER_WINDOW + SNAP_THINGSTOP_SLACK + 4, ComputeThingHold(100));
	EXPECT_EQ(SNAP_REORDER_WINDOW + SNAP_THINGSTOP_SLACK + 35, ComputeThingHold(5000));
}

// [Kaori-Chani] A path counted from tic 100 at 20 units a tic, drawn 70 along: the steps up to the
// one after the fourth are looked at, but for those settled or too long told.
TEST(SnapshotWall, AWalkLooksAtTheStepsNotSettled)
{
	EXPECT_EQ(0, ComputeStepOf(0.0, 20.0));
	EXPECT_EQ(1, ComputeStepOf(20.0, 20.0));
	EXPECT_EQ(4, ComputeStepOf(70.0, 20.0));
	EXPECT_EQ(0, ComputeStepOf(70.0, 0.0));
	SnapThingWalk w;
	memset(&w, 0, sizeof(w));
	int first = 0;
	EXPECT_EQ(5, ComputeThingSteps(w, 100, 94, 70.0, 20.0, first));
	EXPECT_EQ(1, first);
	w.doneTic = 102;
	ComputeThingSteps(w, 100, 94, 70.0, 20.0, first);
	EXPECT_EQ(3, first);
	ComputeThingSteps(w, 100, 106, 70.0, 20.0, first);
	EXPECT_EQ(106 - 100 + 1, first);
}

// [Kaori-Chani] A walk that stops nowhere settles the steps drawn on tics told, one that stops only
// those short of it, and none takes back what an earlier one settled.
TEST(SnapshotWall, AWalkSettlesTheStepsThatToldTicsJudged)
{
	SnapThingWalk w;
	memset(&w, 0, sizeof(w));
	ComputeThingWalked(w, 100, 102, 500, 70.0, 20.0, 0);
	EXPECT_FALSE(w.bHit);
	EXPECT_EQ(102, w.doneTic);
	EXPECT_EQ(102, w.newestTic);
	EXPECT_EQ(500, w.walkTic);
	ComputeThingWalked(w, 100, 110, 501, 70.0, 20.0, 0);
	EXPECT_EQ(104, w.doneTic) << "the fourth step, as far as it is drawn";
	ComputeThingWalked(w, 100, 110, 501, 130.0, 20.0, 6);
	EXPECT_TRUE(w.bHit);
	EXPECT_EQ(106, w.hitTic);
	EXPECT_EQ(105, w.doneTic);
	ComputeThingWalked(w, 100, 101, 502, 130.0, 20.0, 0);
	EXPECT_EQ(105, w.doneTic);
}

// [Kaori-Chani] The 10-radius path's stretch from 20 to 40: a 16-radius actor within their corners'
// reach and the drift of it may meet it, one further off beside, behind or ahead can't.
TEST(SnapshotWall, AnActorTooFarOffForItsDriftIsNotNear)
{
	const SnapWallPath p = walltest_Path();
	const double far = (26.0 * 1.41421357) + 64.0;
	EXPECT_TRUE(ComputeThingNear(p, 30.0, far - 1.0, 16.0, 20.0, 40.0, 64.0));
	EXPECT_FALSE(ComputeThingNear(p, 30.0, far + 1.0, 16.0, 20.0, 40.0, 64.0));
	EXPECT_FALSE(ComputeThingNear(p, 30.0, -far - 1.0, 16.0, 20.0, 40.0, 64.0));
	EXPECT_FALSE(ComputeThingNear(p, 19.0 - far, 0.0, 16.0, 20.0, 40.0, 64.0));
	EXPECT_FALSE(ComputeThingNear(p, 41.0 + far, 0.0, 16.0, 20.0, 40.0, 64.0));
	EXPECT_TRUE(ComputeThingNear(p, 39.0 + far, 0.0, 16.0, 20.0, 40.0, 64.0));
}

// [Kaori-Chani] An actor whose places lie in a box may meet the stretch from any of them, so each
// place that is near makes the box near, and a box wholly out of its reach isn't.
TEST(SnapshotWall, ABoxOfPlacesIsNearWhereAnyOfThemIs)
{
	const SnapWallPath p = walltest_Path();
	const double reach = 26.0 * 1.41421357;
	EXPECT_TRUE(ComputeBoxNear(p, 30.0, 0.0, 30.0, 0.0, 16.0, 20.0, 40.0));
	EXPECT_TRUE(ComputeBoxNear(p, 30.0, reach - 1.0, 50.0, 300.0, 16.0, 20.0, 40.0));
	EXPECT_FALSE(ComputeBoxNear(p, 30.0, reach + 1.0, 30.0, reach + 1.0, 16.0, 20.0, 40.0));
	EXPECT_FALSE(ComputeBoxNear(p, 300.0, 300.0, 340.0, 340.0, 16.0, 20.0, 40.0));
	for (int k = 0; k < 400; ++k)
	{
		const double x = -120.0 + 17.0 * (k % 20), y = -170.0 + 17.0 * (k / 20);
		if (ComputeThingNear(p, x, y, 16.0, 20.0, 40.0, 0.0))
		{
			EXPECT_TRUE(ComputeBoxNear(p, x, y, x + 90.0, y + 40.0, 16.0, 20.0, 40.0)) << k;
			EXPECT_TRUE(ComputeBoxNear(p, x - 90.0, y - 40.0, x, y, 16.0, 20.0, 40.0)) << k;
		}
	}
}

// [Kaori-Chani] A tic's stretch, from where the last ended to its own end: the 16-radius actor at
// x = 60, entered at 34 and left at 86, stops one inside it and none past it or short of it.
TEST(SnapshotWall, AnActorAlreadyPassedStopsNothing)
{
	const double WU = 65536.0;
	const fixed_t origin[3] = { (fixed_t)(5 * WU), 0, 0 };
	const fixed_t at[3] = { (fixed_t)(5 * WU), (fixed_t)(100 * WU), (fixed_t)(9 * WU) };
	EXPECT_NEAR(100.0, ComputePathAlong(origin, at), 1e-9);
	const SnapWallPath p = walltest_Path();
	SnapWallContact c;
	const auto meets = [&](double since) {
		return ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c, since);
	};
	ASSERT_TRUE(meets(30.0));
	EXPECT_NEAR(34.0, c.s, 1e-9) << "ahead";
	ASSERT_TRUE(meets(50.0));
	EXPECT_NEAR(50.0, c.s, 1e-9) << "on it";
	EXPECT_FALSE(meets(86.0));
	EXPECT_FALSE(meets(93.0));
	EXPECT_FALSE(ComputeThingContact(p, 120.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c,
		101.0)) << "past the reach";
	EXPECT_FALSE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c,
		20.0, 33.0)) << "the next tic's";
	EXPECT_TRUE(ComputeThingContact(p, 60.0, 0.0, 16.0, 4, 0.0, 56.0, -1.0, 8.0, 0.0, 0.0, c,
		20.0, 35.0));
}

// [Kaori-Chani] A full sweep looks aheadTics past the pose's cap, rounded up to whole ms, where
// stops may be reused, and no further where not.
TEST(SnapshotWall, AFullSweepLooksAheadOnlyWhereItsStopsMayBeReused)
{
	EXPECT_EQ(100u, ComputeSweepCapMS(100, 0));
	EXPECT_EQ(100u, ComputeSweepCapMS(100, -1));
	EXPECT_EQ(100u + 143u, ComputeSweepCapMS(100, 5));
	EXPECT_EQ(100u + 29u, ComputeSweepCapMS(100, 1));
}

// [Kaori-Chani] The corridor is the box's sweep to its reach: a line beside it within the
// half-width counts, one past the reach or wholly behind the origin does not.
TEST(SnapshotWall, TheCorridorTouchesALineWithinItsHalfWidthAndReach)
{
	SnapWallPath p;
	p.ox = 0.0; p.oy = 0.0; p.dx = 1.0; p.dy = 0.0;
	p.speed = 10.0; p.r = 18.0; p.reach = 100.0; p.traceLen = 100.0 + 18.0 * 1.41421356;
	EXPECT_TRUE(ComputeCorridorTouches(p, 0.0, 17.0, 50.0, 17.0)) << "beside, inside the margin";
	EXPECT_FALSE(ComputeCorridorTouches(p, 0.0, 19.0, 50.0, 19.0)) << "beside, past it";
	EXPECT_TRUE(ComputeCorridorTouches(p, 60.0, -40.0, 60.0, 40.0)) << "across, ahead";
	EXPECT_TRUE(ComputeCorridorTouches(p, 110.0, -40.0, 110.0, 40.0)) << "across, the box on it";
	EXPECT_FALSE(ComputeCorridorTouches(p, 130.0, -40.0, 130.0, 40.0)) << "across, past the reach";
	EXPECT_TRUE(ComputeCorridorTouches(p, -10.0, -40.0, -10.0, 40.0)) << "behind, the box on it";
	EXPECT_FALSE(ComputeCorridorTouches(p, -30.0, -40.0, -30.0, 40.0)) << "wholly behind";
	EXPECT_FALSE(ComputeCorridorTouches(p, 5.0, 5.0, 5.0, 5.0)) << "zero length";
}

// [Kaori-Chani] Stops are reused only after a sweep whose widened path met nothing, or only the
// solid wall it stops at.
TEST(SnapshotWall, StopsAreReusedOnlyWhereTheWidenedPathMetNothingButItsSolidStop)
{
	EXPECT_TRUE(ComputeCorridorClean(0, false, false));
	EXPECT_TRUE(ComputeCorridorClean(1, true, true));
	EXPECT_FALSE(ComputeCorridorClean(1, true, false)) << "a two-sided stop, its back sector near";
	EXPECT_FALSE(ComputeCorridorClean(1, false, true)) << "a line it doesn't stop at";
	EXPECT_FALSE(ComputeCorridorClean(2, true, true)) << "a corner or a step edge";
}

// [Kaori-Chani] A record carries on where its origin lies whole tics along the swept path within
// the tolerance on each axis, the first such tic counted, and nowhere else.
TEST(SnapshotWall, ARecordCarriesOnWhereItsOriginLiesWholeTicsAlongThePath)
{
	const int64_t U = 65536;
	const int64_t was[3] = { 0, 0, 40 * U };
	const int64_t vel[3] = { 20 * U, 0, -1 * U };
	const int64_t two[3] = { 40 * U + U, U, 38 * U - U };
	EXPECT_EQ(2, ComputeWallContinues(was, two, vel, true, 4, 2 * U));
	EXPECT_EQ(0, ComputeWallContinues(was, two, vel, true, 4, U / 2)) << "past a smaller tolerance";
	EXPECT_EQ(0, ComputeWallContinues(was, two, vel, true, 1, 2 * U)) << "past the sweep's lead";
	EXPECT_EQ(0, ComputeWallContinues(was, two, vel, false, 4, 2 * U)) << "something else changed";
	EXPECT_EQ(0, ComputeWallContinues(was, two, vel, true, 0, 2 * U)) << "an unclean sweep";
	EXPECT_EQ(0, ComputeWallContinues(was, two, vel, true, 4, 0)) << "reuse off";
	const int64_t off[3] = { 40 * U, 3 * U, 38 * U };
	EXPECT_EQ(0, ComputeWallContinues(was, off, vel, true, 4, 2 * U)) << "beside the path";
	const int64_t high[3] = { 40 * U, 0, 41 * U };
	EXPECT_EQ(0, ComputeWallContinues(was, high, vel, true, 4, 2 * U)) << "above it";
	const int64_t slow[3] = { 0, U, 0 };
	const int64_t one[3] = { 0, U, 40 * U };
	EXPECT_EQ(0, ComputeWallContinues(was, one, slow, true, 4, 2 * U)) << "slower than the margin";
	const int64_t back[3] = { -20 * U, 0, 41 * U };
	EXPECT_EQ(0, ComputeWallContinues(was, back, vel, true, 4, 2 * U)) << "behind its origin";
	const int64_t home[3] = { 0, 0, 0 };
	const int64_t west[3] = { -20 * U, -3 * U, 0 };
	const int64_t went[3] = { -40 * U, -6 * U, 0 };
	EXPECT_EQ(2, ComputeWallContinues(home, went, west, true, 4, 2 * U)) << "a path down both axes";
}

// [Kaori-Chani] A reused stop moves back by the path gone, none stays none, and one already
// passed sends the trace to a full sweep.
TEST(SnapshotWall, AReusedStopMovesBackByThePathGoneAndAPassedOneSweeps)
{
	float out = 0.0f;
	EXPECT_TRUE(ComputeStopShift(100.0f, 40.0, out));
	EXPECT_FLOAT_EQ(60.0f, out);
	EXPECT_TRUE(ComputeStopShift(40.0f, 40.0, out));
	EXPECT_FLOAT_EQ(0.0f, out);
	EXPECT_TRUE(ComputeStopShift(-1.0f, 40.0, out));
	EXPECT_FLOAT_EQ(-1.0f, out);
	EXPECT_FALSE(ComputeStopShift(30.0f, 40.0, out));
}

// [Kaori-Chani] A place past its stop is moved back along the path to it, z on the arc at the
// stop's time; one short of it, at it, or with no stop is left.
TEST(SnapshotWall, AStopClampHoldsAPlacePastItsStopOnThePath)
{
	const double WU = 65536.0;
	const fixed_t origin[3] = { (fixed_t)(100 * WU), (fixed_t)(50 * WU), (fixed_t)(10 * WU) };
	const fixed_t vel[3] = { (fixed_t)(6 * WU), (fixed_t)(8 * WU), (fixed_t)(2 * WU) };
	fixed_t at[3] = { (fixed_t)(130 * WU), (fixed_t)(90 * WU), (fixed_t)(20 * WU) };

	EXPECT_TRUE(ComputeStopClamp(25.0f, origin, vel, -1.0 * WU, at));
	EXPECT_EQ((fixed_t)(115 * WU), at[0]);
	EXPECT_EQ((fixed_t)(70 * WU), at[1]);
	EXPECT_EQ((fixed_t)(10 * WU + 2 * WU * 2.5 - 0.5 * WU * 2.5 * 2.5), at[2])
		<< "z on the arc at 2.5 tics";

	fixed_t short_[3] = { (fixed_t)(103 * WU), (fixed_t)(54 * WU), (fixed_t)(11 * WU) };
	EXPECT_FALSE(ComputeStopClamp(25.0f, origin, vel, 0.0, short_));
	EXPECT_EQ((fixed_t)(103 * WU), short_[0]);
	fixed_t on[3] = { (fixed_t)(115 * WU), (fixed_t)(70 * WU), (fixed_t)(11 * WU) };
	EXPECT_FALSE(ComputeStopClamp(25.0f, origin, vel, 0.0, on)) << "at the stop exactly";
	fixed_t none[3] = { (fixed_t)(130 * WU), (fixed_t)(90 * WU), (fixed_t)(20 * WU) };
	EXPECT_FALSE(ComputeStopClamp(-1.0f, origin, vel, 0.0, none));
	EXPECT_EQ((fixed_t)(90 * WU), none[1]);
}

// [Kaori-Chani] A record's first sweep takes 18 tics of a longer cap, or all of it for a mirror
// already near their end.
TEST(SnapshotWall, ARecordsFirstSweepLooksOnlyPastTheNextRecord)
{
	EXPECT_EQ(514u, ComputeSweepFirstMS(1000, 0.0, 20.0));
	EXPECT_EQ(514u, ComputeSweepFirstMS(1000, 339.0, 20.0));
	EXPECT_EQ(1000u, ComputeSweepFirstMS(1000, 341.0, 20.0)) << "within a tic of the end";
	EXPECT_EQ(100u, ComputeSweepFirstMS(100, 0.0, 20.0)) << "a shorter cap";
	EXPECT_EQ(514u, ComputeSweepFirstMS(1000, 0.0, 0.0)) << "standing";
}

// [Kaori-Chani] The rest is swept for a mirror near the end of the first with no stop before it.
TEST(SnapshotWall, TheRestIsSweptOnlyForAMirrorThatNearsIt)
{
	EXPECT_FALSE(ComputeSweepShort(514, 1000, -1.0f, 339.0, 20.0, 1));
	EXPECT_TRUE(ComputeSweepShort(514, 1000, -1.0f, 341.0, 20.0, 1));
	EXPECT_TRUE(ComputeSweepShort(514, 1000, -1.0f, 339.0, 20.0, 2)) << "next seen in two tics";
	EXPECT_FALSE(ComputeSweepShort(514, 1000, 350.0f, 341.0, 20.0, 1)) << "it stops before";
	EXPECT_TRUE(ComputeSweepShort(514, 1000, 380.0f, 341.0, 20.0, 1)) << "an actor's, past the end";
	EXPECT_FALSE(ComputeSweepShort(1000, 1000, -1.0f, 690.0, 20.0, 1)) << "nothing left";
	EXPECT_FALSE(ComputeSweepShort(514, 1000, -1.0f, 0.0, 0.0, 1)) << "standing";
}

// [Kaori-Chani] Past a wall that stops it a sweep goes on only while its box is on that wall.
TEST(SnapshotWall, ASweepEndsWhereItsBoxLeavesTheStopsLine)
{
	SnapWallPath p;
	p.ox = p.oy = 0.0;
	p.dx = 1.0;
	p.dy = 0.0;
	p.speed = 20.0;
	p.r = 10.0;
	p.reach = 700.0;
	p.traceLen = 714.0;
	EXPECT_NEAR(110.0, ComputeStopSearched(p, 90.0, 100.0, 50.0, 100.0, -50.0), 1e-6);
	EXPECT_NEAR(210.0, ComputeStopSearched(p, 90.0, 100.0, -10.0, 200.0, 0.0), 1e-6) << "slanting";
	EXPECT_NEAR(714.0, ComputeStopSearched(p, 90.0, 100.0, -9.0, 5000.0, 9.0), 1e-6) << "along it";
	EXPECT_NEAR(90.0, ComputeStopSearched(p, 90.0, 0.0, 50.0, 10.0, 50.0), 1e-6) << "never on it";
}
