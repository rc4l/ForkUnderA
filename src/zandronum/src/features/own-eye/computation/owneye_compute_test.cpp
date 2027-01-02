// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/own-eye/computation/owneye_compute.h"

#include "features/warp/computation/warp_compute.h"

#include <gtest/gtest.h>

#include <cstdint>

using namespace zx::owneye;

namespace {

const int64_t kUnit = 65536;
const uint32_t kQuarter = 0x40000000u;

Place At(int64_t x, int64_t y, int64_t z = 0, uint32_t angle = 0)
{
	Place p;
	p.x = x * kUnit; p.y = y * kUnit; p.z = z * kUnit; p.angle = angle;
	return p;
}

} // namespace

TEST(OwnEyeTrack, StepGoesOnFromWhatWasShown)
{
	const Track t = ComputeTrackStep({ At(0, 0), At(10, 0) }, At(20, 5), false);
	EXPECT_EQ(t.from.x, 10 * kUnit);
	EXPECT_EQ(t.to.x, 20 * kUnit);
	EXPECT_EQ(t.to.y, 5 * kUnit);
}

TEST(OwnEyeTrack, AJumpIsNotSlidOver)
{
	const Track t = ComputeTrackStep({ At(0, 0), At(10, 0) }, At(2000, 5), true);
	EXPECT_EQ(t.from.x, 2000 * kUnit);
	EXPECT_EQ(t.to.x, 2000 * kUnit);
}

TEST(OwnEyeTrack, HeldStandsAtTheLastEndWithTheGivenFacing)
{
	const Track t = ComputeTrackHeld({ At(0, 0), At(10, 3, 1, 7) }, 99, -5);
	for (const Place &p : { t.from, t.to })
	{
		EXPECT_EQ(p.x, 10 * kUnit);
		EXPECT_EQ(p.y, 3 * kUnit);
		EXPECT_EQ(p.z, 1 * kUnit);
		EXPECT_EQ(p.angle, 99u);
		EXPECT_EQ(p.pitch, -5);
	}
}

TEST(OwnEyeCarried, AWarpOntoTheBodyTurnsWithItUnlessItsOffsetIsTheWorlds)
{
	EXPECT_EQ(ComputeWarpCarried(0, true, kNotCarried), kCarriedTurning);
	EXPECT_EQ(ComputeWarpCarried(zx::warp::kAbsoluteOffset, true, kNotCarried), kCarried);
	EXPECT_EQ(ComputeWarpCarried(zx::warp::kAbsoluteAngle, true, kNotCarried), kCarried);
	EXPECT_EQ(ComputeWarpCarried(zx::warp::kUseCallerAngle, true, kNotCarried), kCarried);
}

TEST(OwnEyeCarried, AWarpOntoSomethingElseGoesAsThatDoes)
{
	EXPECT_EQ(ComputeWarpCarried(0, false, kNotCarried), kNotCarried);
	EXPECT_EQ(ComputeWarpCarried(0, false, kCarried), kCarried);
	EXPECT_EQ(ComputeWarpCarried(zx::warp::kAbsoluteAngle, false, kCarriedTurning), kCarriedTurning);
}

TEST(OwnEyeCarried, AWarpToAPlaceOrATestCarriesNothing)
{
	EXPECT_EQ(ComputeWarpCarried(zx::warp::kAbsolutePosition, true, kCarried), kNotCarried);
	EXPECT_EQ(ComputeWarpCarried(zx::warp::kTestOnly, true, kCarried), kNotCarried);
}

TEST(OwnEyeCarried, TheNoteHoldsForItsTicAndTheSlackAfter)
{
	const uint32_t note = ComputeCarriedNote(100, kCarriedTurning);
	EXPECT_EQ(ComputeCarriedAt(note, 100, 0), kCarriedTurning);
	EXPECT_EQ(ComputeCarriedAt(note, 101, 0), kNotCarried);
	EXPECT_EQ(ComputeCarriedAt(note, 104, kCarriedTics), kCarriedTurning);
	EXPECT_EQ(ComputeCarriedAt(note, 105, kCarriedTics), kNotCarried);
	EXPECT_EQ(ComputeCarriedAt(note, 99, kCarriedTics), kNotCarried) << "a note from a later tic is another level's";
}

TEST(OwnEyeCarried, NoNoteIsNeverCarried)
{
	EXPECT_EQ(ComputeCarriedNote(100, kNotCarried), 0u);
	EXPECT_EQ(ComputeCarriedAt(0, 0, kCarriedTics), kNotCarried);
	EXPECT_EQ(ComputeCarriedAt(ComputeCarriedNote(0, kCarried), 0, 0), kCarried) << "the first tic's note is still one";
}

TEST(OwnEyeCarried, TheNoteOutlivesTheTicCountersWrap)
{
	const int late = 1 << 30;
	EXPECT_EQ(ComputeCarriedAt(ComputeCarriedNote(late - 1, kCarried), late, 1), kCarried);
	EXPECT_EQ(ComputeCarriedAt(ComputeCarriedNote(late - 1, kCarried), late, 0), kNotCarried);
}

TEST(OwnEyeCarried, AnEndKeepsItsPlaceByTheBody)
{
	const Place e = ComputeCarriedEnd(At(148, 90, 30, 11), At(100, 100, 0), At(110, 95, 8), 0);
	EXPECT_EQ(e.x, 158 * kUnit);
	EXPECT_EQ(e.y, 85 * kUnit);
	EXPECT_EQ(e.z, 38 * kUnit);
	EXPECT_EQ(e.angle, 11u);
}

TEST(OwnEyeCarried, AnEndTurnedGoesRoundTheBody)
{
	const Place e = ComputeCarriedEnd(At(148, 100, 0, 5), At(100, 100), At(200, 200), kQuarter);
	EXPECT_EQ(e.x, 200 * kUnit);
	EXPECT_EQ(e.y, 248 * kUnit);
	EXPECT_EQ(e.angle, kQuarter + 5);
	const Place back = ComputeCarriedEnd(At(148, 100), At(100, 100), At(200, 200), 0u - kQuarter);
	EXPECT_EQ(back.y, 152 * kUnit);
}

TEST(OwnEyeCarried, AStartMadeFromItsEndGoesWithTheFacingOfNow)
{
	const Place body = At(100, 100), moved = At(110, 104);
	EXPECT_EQ(ComputeStartFacing(At(148, 100), At(158, 104), body, moved, 1, 2), 2u);
	EXPECT_EQ(ComputeStartFacing(At(148, 100), At(150, 104), body, moved, 1, 2), 1u) << "it was somewhere else by the body a tic ago";
	EXPECT_EQ(ComputeStartFacing(At(148, 100), At(158, 90), body, moved, 1, 2), 1u);
}

TEST(OwnEyeCarried, OnlyATurningOneFollowsTheEyesTurn)
{
	EXPECT_EQ(ComputeCarriedTurn(kCarriedTurning, 10, 25, 1000), 15u);
	EXPECT_EQ(ComputeCarriedTurn(kCarried, 10, 25, 1000), 1000u);
}

TEST(OwnEyeRelease, TheShiftFadesEvenlyToNothing)
{
	EXPECT_DOUBLE_EQ(ComputeReleaseShare(-1), 1.0);
	EXPECT_DOUBLE_EQ(ComputeReleaseShare(0), 1.0);
	EXPECT_DOUBLE_EQ(ComputeReleaseShare(1), 0.75);
	EXPECT_DOUBLE_EQ(ComputeReleaseShare(kReleaseTics), 0.0);
}

TEST(OwnEyePlaced, OnePlacementIsAJumpAndASecondAPin)
{
	Placements p;
	ComputePlaced(p, 50);
	EXPECT_FALSE(ComputeHeldOff(p, 50));
	ComputePlaced(p, 50);
	EXPECT_FALSE(ComputeHeldOff(p, 50)) << "two in one tic are one";
	ComputePlaced(p, 50 + kPlacedAgainTics);
	EXPECT_TRUE(ComputeHeldOff(p, 53));
	EXPECT_TRUE(ComputeHeldOff(p, 53 + kPlacedHoldTics - 1));
	EXPECT_FALSE(ComputeHeldOff(p, 53 + kPlacedHoldTics));
}

TEST(OwnEyePlaced, PlacementsFarApartHoldNothing)
{
	Placements p;
	ComputePlaced(p, 50);
	ComputePlaced(p, 51 + kPlacedAgainTics);
	EXPECT_FALSE(ComputeHeldOff(p, 55));
}

TEST(OwnEyePlaced, ANewLevelsClockForgetsThePin)
{
	Placements p;
	ComputePlaced(p, 5000);
	ComputePlaced(p, 5001);
	EXPECT_TRUE(ComputeHeldOff(p, 5002));
	EXPECT_FALSE(ComputeHeldOff(p, 3));
	ComputePlaced(p, 3);
	EXPECT_FALSE(ComputeHeldOff(p, 3));
}

TEST(OwnEyeWait, WaitsOnlyForAnEyeThatCameLastTime)
{
	EXPECT_DOUBLE_EQ(ComputeEyeWaitMs(true), kMostEyeWaitMs);
	EXPECT_DOUBLE_EQ(ComputeEyeWaitMs(false), 0.0);
}
