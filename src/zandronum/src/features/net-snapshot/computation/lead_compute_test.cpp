// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: lead_compute_test.cpp
//
// Description: When a player is guessed a tic on from their record, when two and when
// on it, their height, the openings they go through, the way they go along
// walls, and the height they come to.
//
//-----------------------------------------------------------------------------

#include <math.h>
#include <gtest/gtest.h>

#include "features/net-snapshot/format.h"
#include "features/net-snapshot/computation/lead_compute.h"

using namespace zx::netsnapshot;

// [MGOOOOOO] By a tic of 50 ms.
TEST(SnapLead, TheShareOfTheNextStepIsTheTimePastTheLanding)
{
	EXPECT_DOUBLE_EQ(0.0, ComputeLeadShare(1000, 990, 20)) << "still on its way";
	EXPECT_DOUBLE_EQ(0.0, ComputeLeadShare(1000, 1000, 20));
	EXPECT_DOUBLE_EQ(0.5, ComputeLeadShare(1000, 1025, 20));
	EXPECT_DOUBLE_EQ(1.0, ComputeLeadShare(1000, 1050, 20));
	EXPECT_DOUBLE_EQ(1.0, ComputeLeadShare(1000, 5000, 20)) << "a late record has nobody run on";
	EXPECT_DOUBLE_EQ(0.5, ComputeLeadShare(4294967290u, 19, 20)) << "over the clock's turn";
}

static fixed_t ld_U(double units)
{
	return (fixed_t)(long long)(units * 65536.0);
}

static double ld_D(fixed_t v)
{
	return (double)v / 65536.0;
}

// [Kaori-Chani] A player told at (x, y, 0) on `tic` with a velocity.
static SnapLeadTold ld_Told(int tic, double x, double y, double vx, double vy = 0.0,
	double vz = 0.0)
{
	SnapLeadTold t = SnapLeadTold();
	t.tic = tic;
	t.at[0] = ld_U(x);
	t.at[1] = ld_U(y);
	t.vel[0] = ld_U(vx);
	t.vel[1] = ld_U(vy);
	t.vel[2] = ld_U(vz);
	return t;
}

TEST(SnapLead, OneWithNoSpeedRestsAndOneWithSpeedTwoTicsStillDoes)
{
	SnapLeadStill s;
	ComputeLeadReset(s);
	EXPECT_TRUE(ComputeLeadRests(s, ld_Told(10, 0.0, 0.0, 0.0)));
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(11, 0.0, 0.0, 8.0))) << "starting off";
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(12, 8.0, 0.0, 8.0)));
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(13, 8.0, 0.0, 8.0))) << "one tic";
	EXPECT_TRUE(ComputeLeadRests(s, ld_Told(14, 8.0, 0.0, 8.0))) << "two";
	EXPECT_TRUE(ComputeLeadRests(s, ld_Told(15, 8.0, 0.0, 8.0)));
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(16, 16.0, 0.0, 8.0))) << "on again";
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(17, 16.0, 0.0, 0.0, 0.0, -1.0))) << "falling";
}

TEST(SnapLead, ATicsLaterPartAndALostTicCountAsTheServersDo)
{
	SnapLeadStill s;
	ComputeLeadReset(s);
	ComputeLeadRests(s, ld_Told(10, 0.0, 0.0, 8.0));
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(11, 0.0, 0.0, 8.0)));
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(11, 0.0, 0.0, 8.0))) << "the same tic again";
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(11, 8.0, 0.0, 8.0))) << "its later part moved them";
	EXPECT_TRUE(ComputeLeadRests(s, ld_Told(13, 8.0, 0.0, 8.0))) << "the lost 12 between";
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(5, 8.0, 0.0, 8.0))) << "a new stream's tics";
	EXPECT_FALSE(ComputeLeadRests(s, ld_Told(6, 8.0, 0.0, 8.0)));
	EXPECT_TRUE(ComputeLeadRests(s, ld_Told(7, 8.0, 0.0, 8.0)));
}

TEST(SnapLead, AGuessIsTheRecordOrAVelocityOnFromTheHeightDrawn)
{
	SnapLeadTold t = ld_Told(10, 100.0, 50.0, 8.25, -4.5, 2.0);
	t.at[2] = ld_U(24.0);
	t.z = ld_U(24.25);
	const SnapLeadPlace stays = ComputeLeadStays(t), free = ComputeLeadFree(t);
	EXPECT_EQ(10, stays.tic);
	EXPECT_DOUBLE_EQ(100.0, ld_D(stays.at[0]));
	EXPECT_DOUBLE_EQ(24.25, ld_D(stays.at[2]));
	EXPECT_FALSE(stays.bMoved);
	EXPECT_EQ(10, free.tic);
	EXPECT_DOUBLE_EQ(108.25, ld_D(free.at[0]));
	EXPECT_DOUBLE_EQ(45.5, ld_D(free.at[1]));
	EXPECT_DOUBLE_EQ(26.25, ld_D(free.at[2]));
	EXPECT_TRUE(free.bMoved);
	EXPECT_FALSE(free.bStands);
}

// [Kaori-Chani] The second tic is the first's guess over again, from where that came to and at the
// height it came to, and none for one dead, or on a record that hasn't moved.
TEST(SnapLead, ASecondTicGoesOnFromTheFirstUnlessTheyAreDeadOrStill)
{
	SnapLeadStill s;
	ComputeLeadReset(s);
	SnapLeadTold t = ld_Told(10, 100.0, 50.0, 8.0, 0.0, -4.0);
	const fixed_t wall = ld_U(112.0);
	const auto guess = [wall](const SnapLeadTold& from)
	{
		SnapLeadPlace p = ComputeLeadFree(from);
		p.at[0] = (p.at[0] > wall) ? wall : p.at[0];
		p.bStands = (p.at[2] == ld_U(-8.0));
		return p;
	};
	ComputeLeadRests(s, t);
	EXPECT_TRUE(ComputeLeadGoesOn(s, t));
	SnapLeadPlace out = guess(t);
	EXPECT_EQ(out.at[0] + 0, ld_U(108.0));
	EXPECT_EQ(ComputeLeadFree(t).at[0], ComputeLeadFree(t).ahead[0]) << "none till it is asked for";
	EXPECT_EQ(ld_U(100.0), ComputeLeadStays(t).ahead[0]);
	ComputeLeadAhead(s, t, out, guess);
	EXPECT_DOUBLE_EQ(108.0, ld_D(out.at[0]));
	EXPECT_DOUBLE_EQ(112.0, ld_D(out.ahead[0])) << "stopped where the guess stops them";
	EXPECT_DOUBLE_EQ(50.0, ld_D(out.ahead[1]));
	EXPECT_DOUBLE_EQ(-8.0, ld_D(out.ahead[2]));
	EXPECT_FALSE(out.bStands);
	EXPECT_TRUE(out.bAheadStands);
	t.misc = SNAPMISC_CORPSE;
	EXPECT_FALSE(ComputeLeadGoesOn(s, t));
	out = guess(t);
	ComputeLeadAhead(s, t, out, guess);
	EXPECT_DOUBLE_EQ(108.0, ld_D(out.ahead[0])) << "a corpse";
	EXPECT_FALSE(out.bAheadStands);
	t.misc = 0;
	t.tic = 11;
	EXPECT_FALSE(ComputeLeadRests(s, t)) << "one tic still";
	EXPECT_FALSE(ComputeLeadGoesOn(s, t));
}

TEST(SnapLead, AHeightIsTheRecordsCrouchAndACorpsesAQuarter)
{
	const fixed_t full = ld_U(56.0);
	EXPECT_DOUBLE_EQ(56.0, ld_D(ComputeLeadHeight(full, 0)));
	EXPECT_DOUBLE_EQ(28.0, ld_D(ComputeLeadHeight(full, SNAPMISC_CROUCH_MASK)));
	const double part = ld_D(ComputeLeadHeight(full, (WORD)(5 << SNAPMISC_CROUCH_SHIFT)));
	EXPECT_NEAR(56.0 * 5.0 / 6.0, part, 0.01);
	EXPECT_DOUBLE_EQ(14.0, ld_D(ComputeLeadHeight(full, SNAPMISC_CORPSE)));
}

TEST(SnapLead, AWayIsCheckedAUnitAtATimeAndEndsAtTheVelocityExactly)
{
	const SnapLeadTold t = ld_Told(1, 3.0, 0.0, -16.75, 9.25);
	EXPECT_EQ(17, ComputeLeadSteps(t.vel));
	EXPECT_EQ(9, ComputeLeadSteps(ld_Told(1, 0.0, 0.0, 0.0, 9.0).vel));
	EXPECT_EQ(0, ComputeLeadSteps(ld_Told(1, 0.0, 0.0, 0.0, 0.0, 9.0).vel));
	EXPECT_EQ(SNAP_LEAD_STEPS, ComputeLeadSteps(ld_Told(1, 0.0, 0.0, 500.0).vel));
	EXPECT_EQ(t.at[0], ComputeLeadAlong(t.at[0], t.vel[0], 0, 17));
	EXPECT_EQ(t.at[0] + t.vel[0], ComputeLeadAlong(t.at[0], t.vel[0], 17, 17));
	fixed_t x, y;
	ComputeLeadWalk(t, [](fixed_t, fixed_t) { return true; }, x, y);
	EXPECT_EQ(ComputeLeadFree(t).at[0], x);
	EXPECT_EQ(ComputeLeadFree(t).at[1], y);
	ComputeLeadWalk(ld_Told(1, 5.0, 6.0, 0.0, 0.0, 9.0), [](fixed_t, fixed_t) { return false; },
		x, y);
	EXPECT_DOUBLE_EQ(5.0, ld_D(x));
	EXPECT_DOUBLE_EQ(6.0, ld_D(y));
}

TEST(SnapLead, AWallStopsAWayAndIsSlidAlong)
{
	const fixed_t wall = ld_U(110.0), side = ld_U(4.0);
	fixed_t x, y;
	const auto open = [wall](fixed_t nx, fixed_t) { return nx <= wall; };
	ComputeLeadWalk(ld_Told(1, 100.0, 0.0, 24.0), open, x, y);
	EXPECT_DOUBLE_EQ(110.0, ld_D(x));
	EXPECT_DOUBLE_EQ(0.0, ld_D(y));
	ComputeLeadWalk(ld_Told(1, 100.0, 0.0, 24.0, 12.0), open, x, y);
	EXPECT_DOUBLE_EQ(110.0, ld_D(x));
	EXPECT_DOUBLE_EQ(12.0, ld_D(y)) << "the rest of its way along the wall";
	ComputeLeadWalk(ld_Told(1, 100.0, 0.0, 24.0, 12.0), [wall, side](fixed_t nx, fixed_t ny) {
		return (nx <= wall) && (ny <= side); }, x, y);
	EXPECT_DOUBLE_EQ(110.0, ld_D(x)) << "into a corner";
	EXPECT_DOUBLE_EQ(4.0, ld_D(y));
}

TEST(SnapLead, AnOpeningIsStoodUnderSteppedUpToAndReversedTheOtherWayUp)
{
	const fixed_t height = ld_U(56.0), step = ld_U(24.0);
	const auto passes = [height, step](double top, double bottom, double from, bool bReversed,
		double& to)
	{
		fixed_t z = ld_U(from);
		const bool bPasses = ComputeLeadPasses(ld_U(top), ld_U(bottom), height, step, bReversed, z);
		to = ld_D(z);
		return bPasses;
	};
	double z = 0.0;
	EXPECT_FALSE(passes(50.0, 0.0, 0.0, false, z)) << "too low for them";
	EXPECT_FALSE(passes(128.0, 25.0, 0.0, false, z)) << "too high a step";
	EXPECT_FALSE(passes(100.0, 0.0, 50.0, false, z)) << "their head in the air meets it";
	EXPECT_TRUE(passes(128.0, 24.0, 0.0, false, z));
	EXPECT_DOUBLE_EQ(24.0, z);
	EXPECT_TRUE(passes(128.0, -64.0, 0.0, false, z));
	EXPECT_DOUBLE_EQ(0.0, z) << "a ledge is walked off, not dropped from";
	EXPECT_FALSE(passes(103.0, 0.0, 72.0, true, z)) << "a ceiling 25 lower";
	EXPECT_FALSE(passes(128.0, 73.0, 72.0, true, z));
	EXPECT_FALSE(passes(128.0, 71.0, 60.0, true, z)) << "a floor their head meets";
	EXPECT_TRUE(passes(104.0, 0.0, 72.0, true, z));
	EXPECT_DOUBLE_EQ(48.0, z);
	EXPECT_TRUE(passes(160.0, 0.0, 72.0, true, z));
	EXPECT_DOUBLE_EQ(72.0, z);
}

TEST(SnapLead, ACrouchsStepIsLooseByHalfOfOne)
{
	const auto misc = [](int step) { return (WORD)(step << SNAPMISC_CROUCH_SHIFT); };
	EXPECT_DOUBLE_EQ(0.0, ComputeLeadLoose(ld_U(56.0), 0)) << "standing full";
	EXPECT_DOUBLE_EQ(0.0, ComputeLeadLoose(0, misc(3))) << "not hanging";
	EXPECT_DOUBLE_EQ(0.0, ComputeLeadLoose(ld_U(14.0), misc(3) | SNAPMISC_CORPSE));
	// [Kaori-Chani] A step is a thirtieth of the height, and it is given in halves of a unit.
	for (int step = 1; step <= 15; ++step)
	{
		const fixed_t hang = ComputeLeadHeight(ld_U(60.0), misc(step));
		EXPECT_NEAR(2.0, ComputeLeadLoose(hang, misc(step)), 0.001) << step;
	}
}

// [Kaori-Chani] Their ceiling 200 up is their floor at -200, and falling up to it is down.
TEST(SnapLead, OneWhoHangsIsGuessedByTheirCeiling)
{
	SnapLeadTold t = ld_Told(1, 0.0, 0.0, 8.0, 0.0, 5.0);
	t.hang = ld_U(56.0);
	t.z = ld_U(-190.0);
	EXPECT_EQ(t.hang, ComputeLeadStays(t).hang);
	SnapLeadPlace out = ComputeLeadFree(t);
	EXPECT_DOUBLE_EQ(-195.0, ld_D(out.at[2]));
	EXPECT_EQ(t.hang, out.hang);
	const SnapLeadGround g = { ld_U(-200.0), ld_U(0.0), ld_U(56.0), false };
	ComputeLeadLands(t, t.z, g, out);
	EXPECT_DOUBLE_EQ(-195.0, ld_D(out.at[2]));
	EXPECT_FALSE(out.bStands);
	ComputeLeadLands(t, ld_U(-198.0), g, out);
	EXPECT_DOUBLE_EQ(-200.0, ld_D(out.at[2]));
	EXPECT_TRUE(out.bStands);
	t.vel[2] = ld_U(-8.0);
	ComputeLeadLands(t, ld_U(-200.0), g, out);
	EXPECT_DOUBLE_EQ(-192.0, ld_D(out.at[2])) << "jumping down from it";
	EXPECT_FALSE(out.bStands);
	ComputeLeadLands(t, ld_U(-60.0), g, out);
	EXPECT_DOUBLE_EQ(-56.0, ld_D(out.at[2])) << "their head on the floor";
}

TEST(SnapLead, AGuessFallsToTheFloorRisesToTheCeilingAndKeepsToASlope)
{
	SnapLeadTold t = ld_Told(1, 0.0, 0.0, 8.0);
	SnapLeadGround g = { ld_U(0.0), ld_U(128.0), ld_U(56.0), false };
	SnapLeadPlace out = ComputeLeadFree(t);
	ComputeLeadLands(t, ld_U(0.0), g, out);
	EXPECT_DOUBLE_EQ(0.0, ld_D(out.at[2]));
	EXPECT_TRUE(out.bStands);
	ComputeLeadLands(t, ld_U(24.0), g, out);
	EXPECT_DOUBLE_EQ(24.0, ld_D(out.at[2])) << "off a ledge, and falling from the next tic";
	EXPECT_FALSE(out.bStands);
	t.vel[2] = ld_U(-10.0);
	ComputeLeadLands(t, ld_U(24.0), g, out);
	EXPECT_DOUBLE_EQ(14.0, ld_D(out.at[2]));
	ComputeLeadLands(t, ld_U(6.0), g, out);
	EXPECT_DOUBLE_EQ(0.0, ld_D(out.at[2]));
	EXPECT_TRUE(out.bStands);
	t.vel[2] = ld_U(8.0);
	ComputeLeadLands(t, ld_U(0.0), g, out);
	EXPECT_DOUBLE_EQ(8.0, ld_D(out.at[2]));
	EXPECT_FALSE(out.bStands);
	ComputeLeadLands(t, ld_U(70.0), g, out);
	EXPECT_DOUBLE_EQ(72.0, ld_D(out.at[2]));
	t.vel[2] = 0;
	t.z = ld_U(10.0);
	EXPECT_TRUE(ComputeLeadOnSlope(t, ld_U(10.5), 0.5));
	EXPECT_FALSE(ComputeLeadOnSlope(t, ld_U(12.0), 0.5)) << "in the air over it";
	EXPECT_FALSE(ComputeLeadOnSlope(t, ld_U(10.0), 0.0)) << "a flat floor";
	g.bSlope = true;
	g.floorZ = ld_U(6.0);
	ComputeLeadLands(t, ld_U(10.0), g, out);
	EXPECT_DOUBLE_EQ(6.0, ld_D(out.at[2])) << "down it";
	EXPECT_TRUE(out.bStands);
	t.vel[2] = ld_U(1.0);
	EXPECT_FALSE(ComputeLeadOnSlope(t, ld_U(10.0), 0.5)) << "jumping off it";
}
