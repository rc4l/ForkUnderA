// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include <gtest/gtest.h>

#include "drawntic_compute.h"
#include "missilerun_compute.h"

using namespace zx::netsnapshot;

// [Kaori-Chani] A shooter on 100 ms, who drew the others `back` sixteenths before tic 1000.
static SnapRunPlan run_Plan(int back, int most = 34, int ping = 100, int waited = 0)
{
	return ComputeRunPlan(1000, 16000 - back, ping, waited, most);
}

TEST(MissileRun, StepsAreTheToldTics)
{
	EXPECT_EQ(SNAP_DRAWN_STEPS, SNAP_RUN_STEPS);
}

TEST(MissileRun, TheTicsAreTheNearestWholeAHalfDown)
{
	EXPECT_EQ(5, run_Plan(80).tics);
	EXPECT_EQ(5, run_Plan(88).tics) << "5 and a half";
	EXPECT_EQ(6, run_Plan(89).tics);
	EXPECT_EQ(5, run_Plan(73).tics);
	EXPECT_EQ(0, run_Plan(8).tics);
	EXPECT_EQ(1, run_Plan(9).tics);
	EXPECT_EQ(0, run_Plan(0).tics);
	EXPECT_EQ(0, run_Plan(-32).tics) << "drawn past the tic now, on a short link";
	EXPECT_FALSE(run_Plan(88).bCut);
	EXPECT_EQ(0, run_Plan(88).floor16) << "nothing held";
}

TEST(MissileRun, ATicToldPastThePingTheWaitAndTheBuffersIsHeld)
{
	// [Kaori-Chani] 100 ms is 3.5 tics, so 4, and 7 for the buffers.
	EXPECT_FALSE(run_Plan(11 * 16).bCut);
	EXPECT_EQ(11, run_Plan(11 * 16).tics);
	const SnapRunPlan cut = run_Plan((11 * 16) + 1);
	EXPECT_TRUE(cut.bCut);
	EXPECT_EQ(11, cut.tics);
	EXPECT_EQ(16000 - (11 * 16), cut.floor16);
	EXPECT_FALSE(run_Plan(13 * 16, 34, 100, 2).bCut) << "two tics it waited here";
	EXPECT_TRUE(run_Plan((13 * 16) + 1, 34, 100, 2).bCut);
	EXPECT_EQ(7, run_Plan(30 * 16, 34, 0).tics);
	EXPECT_EQ(7, run_Plan(30 * 16, 34, -5, -3).tics) << "neither takes any away";
}

TEST(MissileRun, TheMostAllowedCapsWithoutACut)
{
	const SnapRunPlan p = run_Plan(6 * 16, 4);
	EXPECT_EQ(4, p.tics);
	EXPECT_FALSE(p.bCut);
	EXPECT_EQ(16000 - 64, p.floor16);
	EXPECT_EQ(0, run_Plan(6 * 16, 0).tics);
	EXPECT_EQ(0, run_Plan(6 * 16, -1).tics);
}

TEST(MissileRun, EachStepMeetsPlayersATicOnFromWhereTheyWereDrawn)
{
	const SnapRunPlan p = run_Plan(84);
	ASSERT_EQ(5, p.tics);
	EXPECT_EQ(15916, ComputeRunPlayerTic(p, 1000, 15916, 0)) << "the muzzle's own";
	EXPECT_EQ(15932, ComputeRunPlayerTic(p, 1000, 15916, 1));
	EXPECT_EQ(15996, ComputeRunPlayerTic(p, 1000, 15916, 5));
	EXPECT_EQ(16000, ComputeRunPlayerTic(p, 1000, 15930, 5)) << "never past the tic now";
	const SnapRunPlan capped = run_Plan(6 * 16, 4);
	EXPECT_EQ(15936, ComputeRunPlayerTic(capped, 1000, 15904, 0));
	EXPECT_EQ(16000, ComputeRunPlayerTic(capped, 1000, 15904, 4));
}

TEST(MissileRun, EachStepMeetsThePlanesATicOnFromTheEcho)
{
	const SnapRunPlan p = run_Plan(84);
	EXPECT_EQ(996, ComputeRunPlaneTic(p, 1000, 996, 0));
	EXPECT_EQ(999, ComputeRunPlaneTic(p, 1000, 996, 3));
	EXPECT_EQ(1000, ComputeRunPlaneTic(p, 1000, 996, 5));
	EXPECT_EQ(996, ComputeRunPlaneTic(run_Plan(6 * 16, 4), 1000, 994, 0)) << "held as they are";
}

TEST(MissileRun, TheExtraTicsAreTheOnesBeforeThisOne)
{
	EXPECT_EQ(995, ComputeRunFiredTic(1000, 5));
	EXPECT_EQ(995, ComputeRunStepTic(1000, 5, 1)) << "as a missile ticks in the tic it is fired in";
	EXPECT_EQ(999, ComputeRunStepTic(1000, 5, 5));
}

TEST(MissileRun, AMuzzlesDistanceIsToldInHalfUnits)
{
	EXPECT_EQ(3, ComputeFlightQuant(0x18000));
	EXPECT_EQ(3, ComputeFlightQuant(0x18000 + 0x3FFF));
	EXPECT_EQ(4, ComputeFlightQuant(0x18000 + 0x4000));
	EXPECT_EQ(-3, ComputeFlightQuant(-0x18000 - 0x3FFF));
	EXPECT_EQ(-4, ComputeFlightQuant(-0x18000 - 0x4000));
	EXPECT_EQ(32767, ComputeFlightQuant(0x7FFFFFFFFFLL));
	EXPECT_EQ(-32767, ComputeFlightQuant(-0x7FFFFFFFFFLL));
	EXPECT_EQ(0x18000, ComputeFlightRaw(3));
	EXPECT_EQ(-0x18000, ComputeFlightRaw(-3));
}

TEST(MissileRun, AFlightIsToldToNowOrToItsEnd)
{
	EXPECT_EQ(6, ComputeFlightTics(995, 1000, -1, 35)) << "five extra tics and its own";
	EXPECT_EQ(3, ComputeFlightTics(995, 1000, 997, 35));
	EXPECT_EQ(6, ComputeFlightTics(995, 1000, 1003, 35));
	EXPECT_EQ(36, ComputeFlightTics(965, 1000, -1, 35));
	EXPECT_EQ(0, ComputeFlightTics(964, 1000, -1, 35));
	EXPECT_EQ(0, ComputeFlightTics(1001, 1000, -1, 35));
}

// [MGOOOOOO] The random cut of a first stay rides in the bits the tics leave, none for a stay that is random itself or endless.
TEST(MissileRun, AFlightTellsHowFarItsFirstStayWasCut)
{
	EXPECT_EQ(3, ComputeFlightCut(4, 0, 1));
	EXPECT_EQ(0, ComputeFlightCut(4, 0, 4));
	EXPECT_EQ(3, ComputeFlightCut(9, 0, 1)) << "no more than a random start takes";
	EXPECT_EQ(0, ComputeFlightCut(4, 3, 1));
	EXPECT_EQ(0, ComputeFlightCut(-1, 0, -1));
	EXPECT_EQ(0, ComputeFlightCut(1, 0, 5));
	for (int cut = 0; cut < 4; ++cut)
	{
		EXPECT_EQ(35, ComputeFlightPackedTics(ComputeFlightPack(35, cut)));
		EXPECT_EQ(cut, ComputeFlightPackedCut(ComputeFlightPack(35, cut)));
	}
	EXPECT_EQ(0, ComputeFlightPackedTics(ComputeFlightPack(0, 3))) << "one that didn't fly tells its cut alone";
	EXPECT_EQ(3, ComputeFlightPackedCut(ComputeFlightPack(0, 3)));
	EXPECT_EQ(0, (int)ComputeFlightPack(0, 0)) << "and nothing where there is none";
	EXPECT_EQ(6, (int)ComputeFlightPack(6, 0)) << "as an older server's";
}

TEST(MissileRun, TheWayFromTheMuzzleIsEven)
{
	EXPECT_DOUBLE_EQ(100.0, ComputeFlightAt(100.0, 220.0, 0, 6));
	EXPECT_DOUBLE_EQ(120.0, ComputeFlightAt(100.0, 220.0, 1, 6));
	EXPECT_DOUBLE_EQ(220.0, ComputeFlightAt(100.0, 220.0, 6, 6));
	EXPECT_DOUBLE_EQ(220.0, ComputeFlightAt(100.0, 220.0, 8, 6));
	EXPECT_DOUBLE_EQ(100.0, ComputeFlightAt(100.0, 220.0, -2, 6));
	EXPECT_DOUBLE_EQ(220.0, ComputeFlightAt(100.0, 220.0, 0, 0));
}

TEST(MissileRun, AMirrorSlidesHalfTheWayATic)
{
	const double lag = -100.0 * 65536.0;
	EXPECT_DOUBLE_EQ(lag, ComputeFlightSlide(lag, 0.0, false)) << "first drawn at the muzzle";
	EXPECT_DOUBLE_EQ(lag, ComputeFlightSlide(lag, -0.5, false));
	EXPECT_DOUBLE_EQ(lag / 2.0, ComputeFlightSlide(lag, 1.0, false));
	EXPECT_DOUBLE_EQ(lag / 8.0, ComputeFlightSlide(lag, 3.0, false));
	EXPECT_DOUBLE_EQ(0.0, ComputeFlightSlide(lag, 8.0, false)) << "under half a unit";
	EXPECT_DOUBLE_EQ(lag / 2.0, ComputeFlightSlide(lag, 0.5, true)) << "one that hit, in a tic";
	EXPECT_DOUBLE_EQ(0.0, ComputeFlightSlide(lag, 1.0, true));
	EXPECT_DOUBLE_EQ(0.0, ComputeFlightSlide(lag, 2.0, true));
}

TEST(MissileRun, ASlidesSmokeCoversItsAdvance)
{
	EXPECT_EQ(5, ComputeFlightSmokeTics(100.0, 20.0, 1, 32));
	EXPECT_EQ(1, ComputeFlightSmokeTics(20.0, 20.0, 0, 32));
	EXPECT_EQ(3, ComputeFlightSmokeTics(20.0, 20.0, 3, 32)) << "never fewer than went by";
	EXPECT_EQ(32, ComputeFlightSmokeTics(9000.0, 20.0, 1, 32));
	EXPECT_EQ(2, ComputeFlightSmokeTics(9000.0, 0.0, 2, 32)) << "with no speed to go by";
	EXPECT_EQ(8, ComputeFlightSmokeTics(9000.0, 0.0, 12, 8));
}
