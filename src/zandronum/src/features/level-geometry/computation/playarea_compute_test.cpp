// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-geometry/computation/playarea_compute.h"

#include <gtest/gtest.h>

#include <vector>

using namespace zx::levelgeometry;

namespace {

// [Doruk-Aksoy] A line from a floor at 0 under a ceiling at 128 to a floor at `floor` under one at `ceiling`.
CrossingFacts To(double floor, double ceiling)
{
	return CrossingFacts{ false, false, false, { Heights{ 0, 128, floor, ceiling } } };
}

const Step kOpen = { true, 0 }, kShut = { false, 0 };

Step Climb(double height)
{
	return Step{ true, height };
}

} // namespace

TEST(PlayArea, AStepIsTheRiseAndADropIsNone)
{
	EXPECT_TRUE(ComputeStep(To(24, 128)).passable);
	EXPECT_EQ(ComputeStep(To(24, 128)).climb, 24);
	EXPECT_TRUE(ComputeStep(To(-512, 128)).passable);
	EXPECT_EQ(ComputeStep(To(-512, 128)).climb, 0);
}

TEST(PlayArea, AGapTooLowIsNoWay)
{
	EXPECT_TRUE(ComputeStep(To(0, 56)).passable);
	EXPECT_FALSE(ComputeStep(To(0, 55)).passable);
	EXPECT_FALSE(ComputeStep(To(100, 400)).passable);
}

TEST(PlayArea, ASlopedLineIsCrossedWhereItIsEasiest)
{
	CrossingFacts f = To(40, 128);
	f.at.push_back(Heights{ 0, 128, 8, 128 });
	f.at.push_back(Heights{ 0, 128, 16, 128 });
	f.at.push_back(Heights{ 0, 128, 0, 10 });
	EXPECT_EQ(ComputeStep(f).climb, 8);
}

TEST(PlayArea, LinesThatOpenAndSectorsThatMoveLetPlayersBy)
{
	CrossingFacts f = To(0, 128);
	f.blocks = true;
	EXPECT_FALSE(ComputeStep(f).passable);
	f.canUnblock = true;
	EXPECT_TRUE(ComputeStep(f).passable);
	CrossingFacts door = To(0, 0);
	EXPECT_FALSE(ComputeStep(door).passable);
	door.moves = true;
	EXPECT_TRUE(ComputeStep(door).passable);
	EXPECT_EQ(ComputeStep(door).climb, 0);
}

TEST(PlayArea, SectorsAreReachedJoinedOrNeither)
{
	// [Doruk-Aksoy] 0 starts, 1 is up a stair, 2 past a window, 3 beyond it, 4 a closet that only leads out, 5 on its own.
	const std::vector<PlayArea> a = ComputePlayArea(6, { { 0, 1, Climb(24) }, { 1, 2, kShut }, { 2, 1, kShut }, { 2, 3, kOpen }, { 3, 2, kOpen },
		{ 4, 0, kOpen } }, { 0 });
	EXPECT_EQ(a[0].state, kPlayReached);
	EXPECT_EQ(a[1].state, kPlayReached);
	EXPECT_EQ(a[1].climb, 24);
	EXPECT_EQ(a[2].state, kPlayJoined);
	EXPECT_EQ(a[3].state, kPlayJoined);
	EXPECT_EQ(a[4].state, kPlayNone);
	EXPECT_EQ(a[5].state, kPlayNone);
}

TEST(PlayArea, TheClimbIsTheEasiestWaysTallestStep)
{
	// [Doruk-Aksoy] 3 is a 100-unit ledge from 0, or stairs of 24 and 16 by 1 and 2; two starts reach 0 once.
	const std::vector<PlayArea> a = ComputePlayArea(4, { { 0, 3, Climb(100) }, { 0, 1, Climb(24) }, { 1, 2, Climb(16) }, { 2, 3, Climb(8) }, { 3, 0, kOpen } },
		{ 0, 0 });
	EXPECT_EQ(a[3].climb, 24);
	EXPECT_TRUE(ComputeInPlay(a[3], 24));
	EXPECT_FALSE(ComputeInPlay(a[3], 23));
	EXPECT_TRUE(ComputePlayArea(2, {}, {})[1].state == kPlayNone);
	EXPECT_FALSE(ComputeInPlay(PlayArea{ kPlayJoined, 0 }, 100));
}

TEST(PlayArea, TeleportersNameTheirDestinations)
{
	const int args[5] = { 1, 2, 3, 4, 5 };
	EXPECT_EQ(ComputeTeleport(kTeleport, args).tid, 1);
	EXPECT_EQ(ComputeTeleport(kTeleport, args).tag, 2);
	EXPECT_EQ(ComputeTeleport(kTeleportNoStop, args).tag, 2);
	EXPECT_EQ(ComputeTeleport(kTeleportNoFog, args).tag, 3);
	EXPECT_EQ(ComputeTeleport(kTeleportLine, args).lineId, 2);
	EXPECT_EQ(ComputeTeleport(kTeleportLine, args).tid, 0);
	EXPECT_FALSE(ComputeTeleport(80, args).teleports);
}

TEST(PlayArea, MoversAreTheSpecialsThatMoveFloorsAndCeilings)
{
	EXPECT_TRUE(ComputeIsMover(10));
	EXPECT_TRUE(ComputeIsMover(276));
	EXPECT_FALSE(ComputeIsMover(9));
	EXPECT_FALSE(ComputeIsMover(kTeleport));
	EXPECT_FALSE(ComputeIsMover(112));
}

TEST(PlayArea, APlayersUntaggedDoorOrLiftMovesTheSectorBehindIt)
{
	EXPECT_TRUE(ComputeMovesBack(12, 0, true));
	EXPECT_TRUE(ComputeMovesBack(62, 0, true));
	EXPECT_TRUE(ComputeMovesBack(284, 0, true));
	EXPECT_FALSE(ComputeMovesBack(12, 7, true));
	EXPECT_FALSE(ComputeMovesBack(12, 0, false));
	EXPECT_FALSE(ComputeMovesBack(0, 0, true));
	EXPECT_FALSE(ComputeMovesBack(kTeleport, 0, true));
	EXPECT_FALSE(ComputeMovesBack(243, 0, true));
}
