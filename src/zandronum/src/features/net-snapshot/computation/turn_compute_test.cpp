// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include <gtest/gtest.h>

#include <limits.h>
#include <math.h>
#include <string.h>

#include "turn_compute.h"

using namespace zx::netsnapshot;

static const double DEG = 3.14159265358979323846 / 180.0;

// [Kaori-Chani] A record of a mover at 10 units a tic, on the wire's scale, heading `deg`.
static void turntest_Tell(SnapTurnLog& log, double deg, int tic)
{
	ComputeTurnTake(log, (SWORD)floor(4000.0 * cos(deg * DEG) + 0.5),
		(SWORD)floor(4000.0 * sin(deg * DEG) + 0.5), tic);
}

static SnapTurnLog turntest_Log()
{
	SnapTurnLog log;
	memset(&log, 0, sizeof(log));
	return log;
}

static SnapWallPath turntest_Path(double speed, double reach)
{
	SnapWallPath p;
	p.ox = 100.0;
	p.oy = 200.0;
	p.dx = 1.0;
	p.dy = 0.0;
	p.speed = speed;
	p.r = 6.0;
	p.reach = reach;
	p.traceLen = reach + 8.0;
	return p;
}

TEST(SnapshotTurn, ATracersTurnOneTicInFourIsTakenOverTwo)
{
	SnapTurnLog log = turntest_Log();
	double deg = 170.0;
	for (int tic = 100; tic < 140; ++tic)
	{
		deg += ((tic % 4) == 0) ? 16.0 : 0.0;
		turntest_Tell(log, deg, tic);
		if (tic >= 108)
			EXPECT_NEAR(4.0, ComputeTurnRate(log, tic) / DEG, 0.05) << tic;
	}
	EXPECT_EQ(0.0, ComputeTurnRate(log, 145)) << "one turn left in the 8 tics: straight on";
	EXPECT_EQ(0.0, ComputeTurnRate(log, 160));
}

TEST(SnapshotTurn, ASeekersTurnEitherWayIsItsOwn)
{
	for (const double way : { 1.0, -1.0 })
	{
		SnapTurnLog log = turntest_Log();
		for (int tic = 0; tic < 30; ++tic)
			turntest_Tell(log, way * 12.0 * (double)(tic / 2), tic);
		EXPECT_NEAR(way * 6.0, ComputeTurnRate(log, 29) / DEG, 0.05);
	}
}

TEST(SnapshotTurn, OneTurnABounceAndAWobbleAreNoTurn)
{
	SnapTurnLog log = turntest_Log();
	EXPECT_EQ(0.0, ComputeTurnRate(log, 0)) << "nothing told";
	for (int tic = 0; tic < 10; ++tic)
		turntest_Tell(log, (tic < 9) ? 0.0 : 20.0, tic);
	EXPECT_EQ(0.0, ComputeTurnRate(log, 9)) << "grazed a wall";
	turntest_Tell(log, 40.0, 10);
	EXPECT_NEAR(5.0, ComputeTurnRate(log, 10) / DEG, 0.05);
	turntest_Tell(log, 130.0, 11);
	EXPECT_EQ(0.0, ComputeTurnRate(log, 11)) << "bounced off one";

	log = turntest_Log();
	for (int tic = 0; tic < 20; ++tic)
		turntest_Tell(log, (tic % 2) ? 1.0 : 0.0, tic);
	EXPECT_EQ(0.0, ComputeTurnRate(log, 19)) << "a wobble turns nowhere";

	log = turntest_Log();
	for (int tic = 0; tic < 8; ++tic)
		turntest_Tell(log, 10.0 * tic, tic);
	ComputeTurnTake(log, 0, 0, 8);
	EXPECT_EQ(0.0, ComputeTurnRate(log, 8)) << "it stands, or goes straight up";
	turntest_Tell(log, 90.0, 9);
	EXPECT_EQ(0.0, ComputeTurnRate(log, 9)) << "and has no heading to turn from";
}

TEST(SnapshotTurn, ItsLegsJoinAndFollowTheTurnsTics)
{
	int from = 0, to = 0, last = 0;
	const int ends[] = { 1, 2, 4, 8, 12, 16 };
	for (int j = 0; j < 6; ++j)
	{
		ComputeTurnLeg(j, from, to);
		EXPECT_EQ(last, from);
		EXPECT_EQ(ends[j], to);
		last = to;
	}
	// [Kaori-Chani] A server's moves, then turns, so tic k goes on the heading turned k - 1 times.
	const double turn = 6.0 * DEG;
	double sx = 0.0, sy = 0.0, x = 0.0, y = 0.0;
	for (int k = 1; k <= 65; ++k)
	{
		sx += 10.0 * cos(turn * (k - 1));
		sy += 10.0 * sin(turn * (k - 1));
		ComputeTurnedBy(10.0, 0.0, turn, (double)k, x, y);
		EXPECT_LT(hypot(x - sx, y - sy), 3.0) << k;
	}
	ComputeTurnedBy(10.0, -4.0, 0.0, 65.0, x, y);
	EXPECT_EQ(650.0, x);
	EXPECT_EQ(-260.0, y);
	ComputeTurnedBy(10.0, 0.0, turn, 0.0, x, y);
	EXPECT_EQ(0.0, x);
}

TEST(SnapshotTurn, APathsLegsLieWhereItsMissileIsDrawn)
{
	const double turn = -5.0 * DEG;
	const SnapWallPath p = turntest_Path(10.0, 215.0);
	SnapLegWalk w = ComputeLegsOf(p, turn);
	SnapPathLeg leg;
	double end = 0.0;
	int legs = 0, last = 0;
	for (; ComputeNextLeg(w, leg); ++legs)
	{
		EXPECT_DOUBLE_EQ(end, leg.from);
		EXPECT_DOUBLE_EQ(8.0, leg.path.traceLen - leg.path.reach);
		for (const double s : { 0.0, 0.5, 1.0 })
		{
			double x = 0.0, y = 0.0;
			ComputeTurnedBy(10.0, 0.0, turn, (leg.from + leg.path.reach * s) / 10.0, x, y);
			EXPECT_NEAR(100.0 + x, leg.path.ox + leg.path.dx * leg.path.reach * s, 1e-9);
			EXPECT_NEAR(200.0 + y, leg.path.oy + leg.path.dy * leg.path.reach * s, 1e-9);
			EXPECT_NEAR(leg.from + leg.path.reach * s,
				ComputeTurnedAlong(p, turn, 100.0 + x, 200.0 + y), 1e-6);
		}
		const SnapWallPath back = ComputeLegBack(leg);
		EXPECT_NEAR(leg.path.ox, back.ox + back.dx * leg.from, 1e-9);
		EXPECT_DOUBLE_EQ(leg.from + leg.path.reach, back.reach);
		EXPECT_DOUBLE_EQ(leg.from + leg.path.traceLen, back.traceLen);
		end = leg.from + leg.path.reach;
		last = leg.toTic;
	}
	EXPECT_EQ(8, legs);
	EXPECT_DOUBLE_EQ(215.0, end) << "the last is cut at the reach";
	EXPECT_EQ(INT_MAX, last) << "any tic past there is the last leg's";

	w = ComputeLegsOf(p, 0.0);
	ASSERT_TRUE(ComputeNextLeg(w, leg));
	EXPECT_EQ(0, memcmp(&p, &leg.path, sizeof(p))) << "one that flies straight is all one leg";
	EXPECT_EQ(INT_MAX, leg.toTic);
	EXPECT_FALSE(ComputeNextLeg(w, leg));
	EXPECT_DOUBLE_EQ(50.0, ComputeTurnedAlong(p, 0.0, 150.0, 230.0)) << "beside it";
	EXPECT_DOUBLE_EQ(0.0, ComputeTurnedAlong(p, 0.0, 0.0, 200.0)) << "behind it";
}

// [Kaori-Chani] A wall beside the start is met on the curve, and one straight ahead is not.
TEST(SnapshotTurn, ACurveMeetsTheWallItTurnsToAndNotTheOneAhead)
{
	const SnapWallPath p = turntest_Path(10.0, 300.0);
	const auto first = [&](double turn, double x1, double y1, double lx, double ly)
	{
		SnapLegWalk w = ComputeLegsOf(p, turn);
		SnapPathLeg leg;
		while (ComputeNextLeg(w, leg))
		{
			SnapWallContact c;
			if (ComputeWallContact(leg.path, x1, y1, lx, ly, -1.0, 0.0, 0.0, 0.0, c))
				return leg.from + c.s;
		}
		return -1.0;
	};
	const double turn = 6.0 * DEG;
	EXPECT_NEAR(194.0, first(0.0, 300.0, 0.0, 0.0, 400.0), 1e-6);
	EXPECT_EQ(-1.0, first(turn, 300.0, 0.0, 0.0, 400.0)) << "it turns off well short";
	EXPECT_EQ(-1.0, first(0.0, 0.0, 300.0, 400.0, 0.0));
	const double met = first(turn, 0.0, 300.0, 400.0, 0.0);
	ASSERT_GT(met, 0.0);
	double x = 0.0, y = 0.0;
	ComputeTurnedBy(10.0, 0.0, turn, met / 10.0, x, y);
	EXPECT_NEAR(300.0 - 6.0, 200.0 + y, 1e-6) << "its box touches the wall there";
}

TEST(SnapshotTurn, AnActorItStartsInsideIsPassed)
{
	const SnapWallPath p = turntest_Path(10.0, 100.0);
	EXPECT_TRUE(ComputeStartsInside(p, 110.0, 190.0, 16.0));
	EXPECT_FALSE(ComputeStartsInside(p, 123.0, 200.0, 16.0));
	EXPECT_FALSE(ComputeStartsInside(p, 100.0, 177.0, 16.0));
}

TEST(SnapshotTurn, APlacePastItsStopIsHeldThereOnTheCurve)
{
	const double turn = 6.0 * DEG;
	const fixed_t from[3] = { (fixed_t)6553600, (fixed_t)13107200, (fixed_t)3276800 };
	const fixed_t vel[3] = { (fixed_t)655360, (fixed_t)0, (fixed_t)131072 };
	fixed_t at[3] = { (fixed_t)1, (fixed_t)2, (fixed_t)3 };
	EXPECT_FALSE(ComputeTurnedClamp(-1.0f, from, vel, turn, 80.0, at));
	EXPECT_FALSE(ComputeTurnedClamp(80.0f, from, vel, turn, 80.0, at));
	EXPECT_EQ((fixed_t)1, at[0]) << "short of it, left as it was";
	ASSERT_TRUE(ComputeTurnedClamp(60.0f, from, vel, turn, 80.0, at));
	double x = 0.0, y = 0.0;
	ComputeTurnedBy(10.0, 0.0, turn, 6.0, x, y);
	EXPECT_NEAR(100.0 + x, (double)at[0] / 65536.0, 1e-3);
	EXPECT_NEAR(200.0 + y, (double)at[1] / 65536.0, 1e-3);
	EXPECT_NEAR(62.0, (double)at[2] / 65536.0, 1e-3);
}

TEST(SnapshotTurn, ItsAngleTurnsWithIt)
{
	EXPECT_NEAR((double)ANGLE_90, (double)ComputeTurnedAngle(6.0 * DEG, 15.0), 64.0);
	EXPECT_NEAR((double)ANGLE_270, (double)ComputeTurnedAngle(-6.0 * DEG, 15.0), 64.0);
	EXPECT_NEAR((double)ANGLE_90, (double)ComputeTurnedAngle(6.0 * DEG, 75.0), 512.0)
		<< "round once";
	EXPECT_EQ((angle_t)0, ComputeTurnedAngle(0.0, 15.0));
}
