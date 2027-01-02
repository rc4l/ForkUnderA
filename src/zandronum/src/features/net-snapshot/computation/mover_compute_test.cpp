// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: mover_compute_test.cpp
//
// Description: Tests for mover_compute: the join's write order over chains, a
// diamond, two-plane links, a cycle and a map with no links, and the mover
// records' names, narrowing flags, turning actions and compare key, and the
// write a GONE meets.
//
//-----------------------------------------------------------------------------

#include "mover_compute.h"
#include <gtest/gtest.h>

#include <string.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] The link types' plane bits, as p_linkedsectors.cpp's LINK_FLOORBITS and
// LINK_CEILINGBITS give them; only their being apart matters here.
#define MOVERTEST_FLOOR		0x03
#define MOVERTEST_CEILING	0x0C

// [Kaori-Chani] No links: index order, nothing driven.
TEST(SnapshotMover, LinkOrderOfAMapWithNoLinksIsIndexOrder)
{
	int order[8];
	BYTE driven[8];
	EXPECT_EQ(0u, ComputeLinkWriteOrder(4, NULL, 0, MOVERTEST_FLOOR, MOVERTEST_CEILING, order, driven));
	for (int i = 0; i < 4; ++i)
	{
		EXPECT_EQ(i, order[i]) << "slot " << i;
		EXPECT_EQ(0, driven[i]) << "slot " << i;
	}
}

// [Kaori-Chani] 3 drives 1 and 1 drives 0, floor and then ceiling, 2 alone: rounds {2, 3}, {1},
// {0}.
TEST(SnapshotMover, LinkOrderWritesADriverBeforeWhatItDrives)
{
	static const SnapLinkEdge chain[] =
	{
		{ 3, 1, MOVERTEST_FLOOR }, { 1, 0, MOVERTEST_CEILING },
	};
	int order[8];
	BYTE driven[8];
	EXPECT_EQ(0u, ComputeLinkWriteOrder(4, chain, 2, MOVERTEST_FLOOR, MOVERTEST_CEILING, order, driven));
	EXPECT_EQ(2, order[0]);
	EXPECT_EQ(3, order[1]);
	EXPECT_EQ(1, order[2]);
	EXPECT_EQ(0, order[3]);
	EXPECT_EQ(2, driven[0]);
	EXPECT_EQ(1, driven[1]);
	EXPECT_EQ(0, driven[2]);
	EXPECT_EQ(0, driven[3]);
}

// [Kaori-Chani] A diamond, 0 driving 1 and 4, 1 driving 2, 2 and 4 driving 3, which waits for 2;
// 4 drives both of 3's planes by one link.
TEST(SnapshotMover, LinkOrderMakesADiamondWaitForItsLastDriver)
{
	static const SnapLinkEdge diamond[] =
	{
		{ 0, 1, MOVERTEST_FLOOR }, { 0, 4, MOVERTEST_FLOOR }, { 1, 2, MOVERTEST_FLOOR },
		{ 2, 3, MOVERTEST_FLOOR }, { 4, 3, MOVERTEST_FLOOR | MOVERTEST_CEILING },
	};
	int order[8];
	BYTE driven[8];
	EXPECT_EQ(0u, ComputeLinkWriteOrder(5, diamond, 5, MOVERTEST_FLOOR, MOVERTEST_CEILING, order, driven));
	EXPECT_EQ(0, order[0]);
	EXPECT_EQ(1, order[1]);
	EXPECT_EQ(4, order[2]);
	EXPECT_EQ(2, order[3]);
	EXPECT_EQ(3, order[4]);
	EXPECT_EQ(3, driven[3]);
	EXPECT_EQ(0, driven[0]);
}

// [Kaori-Chani] A cycle of 1 and 2, which 0 drives too, driving 3: 0 goes first and the rest never
// free, appended in index order and counted.
TEST(SnapshotMover, LinkOrderCountsWhatACycleLeavesUnfreed)
{
	static const SnapLinkEdge cycle[] =
	{
		{ 1, 2, MOVERTEST_FLOOR }, { 2, 1, MOVERTEST_FLOOR }, { 0, 1, MOVERTEST_FLOOR },
		{ 2, 3, MOVERTEST_CEILING },
	};
	int order[8];
	BYTE driven[8];
	EXPECT_EQ(3u, ComputeLinkWriteOrder(4, cycle, 4, MOVERTEST_FLOOR, MOVERTEST_CEILING, order, driven));
	EXPECT_EQ(0, order[0]);
	EXPECT_EQ(1, order[1]);
	EXPECT_EQ(2, order[2]);
	EXPECT_EQ(3, order[3]);
	EXPECT_EQ(2, driven[3]);
}

// [Kaori-Chani] A link type with neither plane's bits orders without driving.
TEST(SnapshotMover, LinkOrderOfALinkTouchingNeitherPlaneDrivesNothing)
{
	static const SnapLinkEdge neither[] = { { 1, 0, 0x10 } };
	int order[8];
	BYTE driven[8];
	EXPECT_EQ(0u, ComputeLinkWriteOrder(2, neither, 1, MOVERTEST_FLOOR, MOVERTEST_CEILING, order, driven));
	EXPECT_EQ(1, order[0]);
	EXPECT_EQ(0, order[1]);
	EXPECT_EQ(0, driven[0]);
}

// [Kaori-Chani] Every class has a name, and one past them reads "?".
TEST(SnapshotMover, EveryMoverClassHasAName)
{
	static const char* const names[SNAPMV_COUNT] =
	{
		"plat", "floor", "elevator", "pillar", "ceiling", "door", "animdoor", "poly",
	};
	for (BYTE c = 0; c < SNAPMV_COUNT; ++c)
	{
		ASSERT_NE(nullptr, names[c]) << "class " << (int)c;
		EXPECT_STREQ(names[c], ComputeMoverClassName(c)) << "class " << (int)c;
	}
	EXPECT_STREQ("?", ComputeMoverClassName(SNAPMV_COUNT));
	EXPECT_STREQ("?", ComputeMoverClassName(255));
}

TEST(SnapshotMover, NarrowingFlagsFollowTheDrivenPlanes)
{
	EXPECT_EQ(0, ComputeMoverNoFlags(0));
	EXPECT_EQ(SNAPMVF_NOFLOOR, ComputeMoverNoFlags(SNAPMV_PLANE_FLOOR));
	EXPECT_EQ(SNAPMVF_NOCEILING, ComputeMoverNoFlags(SNAPMV_PLANE_CEILING));
	EXPECT_EQ(SNAPMVF_NOFLOOR | SNAPMVF_NOCEILING, ComputeMoverNoFlags(SNAPMV_PLANE_BOTH));
}

TEST(SnapshotMover, OnlyRotateAndSwingTurnAPolyobject)
{
	EXPECT_TRUE(ComputePolyTurns(SNAPPO_ROTATE));
	EXPECT_TRUE(ComputePolyTurns(SNAPPO_SWING));
	EXPECT_FALSE(ComputePolyTurns(SNAPPO_MOVE));
	EXPECT_FALSE(ComputePolyTurns(SNAPPO_MOVETO));
	EXPECT_FALSE(ComputePolyTurns(SNAPPO_SLIDE));
}

// [Kaori-Chani] The key clears the phases and keeps the count and each entry's kind, generation,
// angle, direction, targets, total, wait and close. The kept fields are compared against a copy
// taken before the call rather than against a fill pattern, so the test does not pin any field's
// width: xTarget and yTarget are fixed_t, which is eight bytes here and was four before.
TEST(SnapshotMover, ThePolyCompareKeyClearsThePhasesAndKeepsTheRest)
{
	SnapMoverPoly s;
	memset(&s, 0x5A, sizeof(s));
	s.count = 3;
	const SnapMoverPoly before = s;

	ComputePolyCompareKey(s);

	EXPECT_EQ(0, s.x);
	EXPECT_EQ(0, s.y);
	EXPECT_EQ(0, s.angle);
	EXPECT_EQ(3u, s.count);
	for (unsigned int i = 0; i < SNAPPO_MAXENTRIES; ++i)
	{
		const SnapPolyEntry& e = s.e[i];
		const SnapPolyEntry& b = before.e[i];
		// [Kaori-Chani] Cleared: the phases a comparison must ignore.
		EXPECT_EQ(0, e.speed) << "entry " << i;
		EXPECT_EQ(0, e.dist) << "entry " << i;
		EXPECT_EQ(0, e.tics) << "entry " << i;
		EXPECT_EQ(0, e.xSpeed) << "entry " << i;
		EXPECT_EQ(0, e.ySpeed) << "entry " << i;
		// [Kaori-Chani] Kept exactly as they came in.
		EXPECT_EQ(b.kind, e.kind) << "entry " << i;
		EXPECT_EQ(b.gen, e.gen) << "entry " << i;
		EXPECT_EQ(b.angle, e.angle) << "entry " << i;
		EXPECT_EQ(b.direction, e.direction) << "entry " << i;
		EXPECT_EQ(b.xTarget, e.xTarget) << "entry " << i;
		EXPECT_EQ(b.yTarget, e.yTarget) << "entry " << i;
		EXPECT_EQ(b.totalDist, e.totalDist) << "entry " << i;
		EXPECT_EQ(b.waitTics, e.waitTics) << "entry " << i;
		EXPECT_EQ(b.close, e.close) << "entry " << i;
	}
}

// [MGOOOOOO] A wait the record has room for goes as it is, a longer one as the longest, which a client leaves to the server, and none or a negative one as a wait that never ends by itself.
TEST(ToldWait, ALongWaitIsLeftToTheServerRatherThanCut)
{
	EXPECT_EQ(105, ComputeToldWait(105));
	EXPECT_EQ(0, ComputeToldWait(0));
	EXPECT_EQ(32766, ComputeToldWait(32766));
	EXPECT_EQ(SNAPMV_WAIT_LONGEST, ComputeToldWait(65536 + 70)) << "its low bits are 70 tics";
	EXPECT_EQ(SNAPMV_WAIT_LONGEST, ComputeToldWait(2000000000));
	EXPECT_EQ(-1, ComputeToldWait(-40000)) << "its low bits are 25,536 tics";
	EXPECT_TRUE(ComputeWaitUntold(ComputeToldWait(200000)));
	EXPECT_FALSE(ComputeWaitUntold(ComputeToldWait(32766)));
	EXPECT_FALSE(ComputeWaitUntold(ComputeToldWait(-40000)));
}

// [Kaori-Chani] Nothing held gives nothing and leaves d; of two refused writes the newer stays,
// which one GONE takes and a second does not find.
TEST(HeldWrite, ANewerWriteReplacesTheHeldOneAndAGoneTakesItOnce)
{
	SnapHeldWrite held;
	held.bHave = false;
	held.d = (fixed_t)0;
	fixed_t d = (fixed_t)7;
	EXPECT_FALSE(ComputeTakeHeldWrite(held, d));
	EXPECT_EQ(7, (long long)d);

	ComputeHoldWrite(held, (fixed_t)(64 << 16));
	ComputeHoldWrite(held, (fixed_t)(128 << 16));
	EXPECT_TRUE(held.bHave);
	EXPECT_TRUE(ComputeTakeHeldWrite(held, d));
	EXPECT_EQ(128 << 16, (long long)d);
	EXPECT_FALSE(held.bHave);

	d = (fixed_t)7;
	EXPECT_FALSE(ComputeTakeHeldWrite(held, d));
	EXPECT_EQ(7, (long long)d);
}

// [Kaori-Chani] A write folds into a GONE pending on its sector's plane at another height, and not
// into a live slot, another sector's, another plane's, or one already at the written height.
TEST(GoneFold, ABroadcastWriteFoldsIntoAPendingGoneOnItsPlaneOnly)
{
	const fixed_t closed = (fixed_t)0, open = (fixed_t)(128 << 16);
	const BYTE ceil = SNAPMV_PLANE_CEILING, floor = SNAPMV_PLANE_FLOOR;
	EXPECT_TRUE(ComputeWriteFoldsGone(true, 2, ceil, 2, ceil, closed, open));
	EXPECT_TRUE(ComputeWriteFoldsGone(true, 2, SNAPMV_PLANE_BOTH, 2, floor, closed, open))
		<< "a pillar's floor";
	EXPECT_FALSE(ComputeWriteFoldsGone(false, 2, ceil, 2, ceil, closed, open)) << "live";
	EXPECT_FALSE(ComputeWriteFoldsGone(true, 3, ceil, 2, ceil, closed, open)) << "another sector";
	EXPECT_FALSE(ComputeWriteFoldsGone(true, 2, floor, 2, ceil, closed, open)) << "another plane";
	EXPECT_FALSE(ComputeWriteFoldsGone(true, 2, 0, 2, ceil, closed, open))
		<< "a polyobject's, or narrowed off";
	EXPECT_FALSE(ComputeWriteFoldsGone(true, 2, ceil, 2, ceil, open, open)) << "already at it";
}
