// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/crowd_compute.h"

#include <gtest/gtest.h>

#include <vector>

namespace {

using namespace zx::smartchase;

TEST(SmartChaseCrowd, StuckTicsAddUpWithinACellOfOneSpot)
{
	Anchor anchor;
	EXPECT_FALSE(ComputeStaysNear(anchor, 1000, 1000, 50));
	EXPECT_EQ(anchor.stuck, 0);
	EXPECT_TRUE(ComputeStaysNear(anchor, 1000 + kCell - 1, 1000, 53));
	EXPECT_TRUE(ComputeStaysNear(anchor, 1000, 1000 - kCell + 1, 57));
	EXPECT_EQ(anchor.stuck, 7);
	EXPECT_EQ(anchor.x, 1000);
}

TEST(SmartChaseCrowd, TimeSpentOnSomethingElseHardlyCounts)
{
	Anchor anchor;
	ComputeStaysNear(anchor, 0, 0, 0);
	EXPECT_TRUE(ComputeStaysNear(anchor, 0, 0, 500));
	EXPECT_EQ(anchor.stuck, 8);
}

TEST(SmartChaseCrowd, ACellAwayTheSpotMovesAndTheCountStartsOver)
{
	Anchor anchor;
	ComputeStaysNear(anchor, 0, 0, 0);
	ComputeStaysNear(anchor, 0, 0, 4);
	EXPECT_FALSE(ComputeStaysNear(anchor, 0, kCell, 8));
	EXPECT_EQ(anchor.stuck, 0);
	EXPECT_EQ(anchor.y, kCell);
	EXPECT_EQ(anchor.tic, 8);
}

const int kMe = 0, kYou = 0;

Sight Seen() { return Sight{ 10, 20, 30, &kMe, 100, 0x06, false }; }

TEST(SmartChaseCrowd, AWaitGoesOnWhileNothingChanges)
{
	EXPECT_TRUE(ComputeStillWaits(Seen(), Seen(), 99, 100));
	EXPECT_FALSE(ComputeStillWaits(Seen(), Seen(), 100, 100));
}

TEST(SmartChaseCrowd, HealthWonOrAWayLostEndsNoWait)
{
	Sight now = Seen();
	now.health = 120;
	now.dirs = 0x02;
	EXPECT_TRUE(ComputeStillWaits(Seen(), now, 0, 100));
}

TEST(SmartChaseCrowd, AnyOtherChangeEndsAWait)
{
	std::vector<Sight> changed(7, Seen());
	changed[0].x++;
	changed[1].y--;
	changed[2].ahead++;
	changed[3].target = &kYou;
	changed[4].health--;
	changed[5].dirs |= 0x80;
	changed[6].close = true;
	for (const Sight &now : changed)
		EXPECT_FALSE(ComputeStillWaits(Seen(), now, 0, 100)) << (&now - changed.data());
}

TEST(SmartChaseCrowd, BesideMeasuresFromEdgeToEdgeOnBothAxes)
{
	EXPECT_TRUE(ComputeBeside(50, -71, 40, 32));
	EXPECT_FALSE(ComputeBeside(50, -72, 40, 32));
	EXPECT_FALSE(ComputeBeside(-72, 0, 40, 32));
}

TEST(SmartChaseCrowd, AnyMonsterAheadMovingShows)
{
	const uint64_t seen = ComputeSeen(ComputeSeen(0, 100, 200), 300, 400);
	EXPECT_EQ(seen, ComputeSeen(ComputeSeen(0, 100, 200), 300, 400));
	EXPECT_NE(seen, ComputeSeen(ComputeSeen(0, 108, 200), 300, 400));
	EXPECT_NE(seen, ComputeSeen(ComputeSeen(0, 100, 200), 300, 392));
	// Two that move apart by as much show too.
	EXPECT_NE(seen, ComputeSeen(ComputeSeen(0, 92, 200), 308, 400));
}

TEST(SmartChaseCrowd, TheNearerGoesFirstAndATieIsSettledOneWay)
{
	EXPECT_TRUE(ComputeGoesFirst({ 10, 90, 7 }, { 12, 5, 3 }));
	EXPECT_FALSE(ComputeGoesFirst({ 12, 5, 3 }, { 10, 90, 7 }));
	EXPECT_TRUE(ComputeGoesFirst({ 10, 29, 7 }, { 10, 47, 3 }));
	EXPECT_FALSE(ComputeGoesFirst({ 10, 47, 3 }, { 10, 29, 7 }));
	EXPECT_TRUE(ComputeGoesFirst({ 10, 29, 3 }, { 10, 29, 7 }));
	EXPECT_FALSE(ComputeGoesFirst({ 10, 29, 7 }, { 10, 29, 3 }));
}

TEST(SmartChaseCrowd, ItClearsAWantedPlaceByTheShortestShiftNoWallShuts)
{
	// Beside a doorway: 111 up from the middle one's wanted place, both 64 wide to a side.
	const Shift shift = ComputeShift(4, 111, 128, 0xff);
	ASSERT_EQ(shift.count, 4);
	EXPECT_EQ(shift.dirs[0], 2);
	EXPECT_EQ(shift.far[0], 17);
	EXPECT_EQ(shift.dirs[1], 0);
	EXPECT_EQ(shift.far[1], 124);
	EXPECT_EQ(shift.dirs[2], 4);
	EXPECT_EQ(shift.dirs[3], 6);
	EXPECT_EQ(shift.far[3], 239);
	const Shift walled = ComputeShift(4, 111, 128, 0xff & ~0x14u);
	ASSERT_EQ(walled.count, 2);
	EXPECT_EQ(walled.dirs[0], 0);
	EXPECT_EQ(walled.dirs[1], 6);
}

TEST(SmartChaseCrowd, NoShiftLeadsThroughThePlaceItClears)
{
	// [Doruk-Aksoy] A jam seen in a closet: 1 unit short to the east, where another stood, so the way west and back east went on for good.
	const Shift shift = ComputeShift(95 * kUnit, 48 * kUnit, 96 * kUnit, 0xff);
	ASSERT_EQ(shift.count, 2);
	EXPECT_EQ(shift.dirs[0], 0);
	EXPECT_EQ(shift.far[0], 1 * kUnit);
	EXPECT_EQ(shift.dirs[1], 2);
	// [Doruk-Aksoy] Right at the middle a step passes it, so both ways are good.
	EXPECT_EQ(ComputeShift(8 * kUnit, 48 * kUnit, 96 * kUnit, 0x11).count, 2);
	EXPECT_EQ(ComputeShift(9 * kUnit, 48 * kUnit, 96 * kUnit, 0x11).count, 1);
}

TEST(SmartChaseCrowd, AWayThatIsClearAlreadyAsksForNoShift)
{
	EXPECT_EQ(ComputeShift(0, 128, 128, 0x04).count, 0);
}

TEST(SmartChaseCrowd, RoomIsTheGapToTheNextOneThatWay)
{
	EXPECT_EQ(ComputeRoomTo(2, 5, 114, 112), 2);
	EXPECT_EQ(ComputeRoomTo(6, 5, -120, 112), 8);
	EXPECT_EQ(ComputeRoomTo(0, 100, 0, 112), 0);
	EXPECT_EQ(ComputeRoomTo(4, 200, 0, 112), 0);
}

} // namespace
