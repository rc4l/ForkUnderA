// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/levelmesh/computation/lift_compute.h"
#include "features/surfaces/computation/walluv_compute.h"

#include <cmath>

using namespace zx::levelmesh;

// [Doruk-Aksoy] A flat rises by its plane's move, every vertex landing exactly on the height now.
TEST(LiftCompute, AFlatLandsExactlyOnItsPlaneNow)
{
	const LiftEntry e = ComputeFlatLift(64.f, 101.3f);
	EXPECT_EQ(ComputeLiftedY(e, 64.f), 101.3f);
	EXPECT_EQ(ComputeLiftedV(e, 64.f, 0.25f), 0.25f);
}

// [Doruk-Aksoy] An entry whose span did not move leaves every vertex exactly where it was baked, seam splits too.
TEST(LiftCompute, AnUnmovedEntryLeavesEveryVertexAlone)
{
	const LiftEntry e = { 0.f, 128.f, 0.f, 128.f, 0.f, 0.f };
	EXPECT_EQ(ComputeLiftedY(e, 37.1f), 37.1f);
	EXPECT_EQ(ComputeLiftedY(ComputeFlatLift(5.f, 5.f), 5.f), 5.f);
}

// [Doruk-Aksoy] A wall's ends go exactly to the planes now, so the floor beside it meets it without a crack, and a seam split between goes in proportion.
TEST(LiftCompute, AWallsEndsLandOnThePlanesAndASplitBetweenFollows)
{
	const LiftEntry e = { 0.f, 64.f, 0.f, 96.f, 0.f, 0.f };
	EXPECT_EQ(ComputeLiftedY(e, 64.f), 96.f);
	EXPECT_EQ(ComputeLiftedY(e, 0.f), 0.f);
	EXPECT_FLOAT_EQ(ComputeLiftedY(e, 32.f), 48.f);
	EXPECT_EQ(ComputeLiftedY(e, 70.f), 96.f);
	EXPECT_EQ(ComputeLiftedY(e, -2.f), 0.f);
}

// [Doruk-Aksoy] Allocation hands out entries in order, set lists what changed, and the cap or a long frame sends the whole table.
TEST(LiftCompute, TheTableListsOnlyWhatChangedAndSendsWholeWhenOwed)
{
	LiftTable t;
	EXPECT_EQ(ComputeAllocLift(t), 0);
	EXPECT_TRUE(t.writes.empty());   // [Doruk-Aksoy] owed whole, so nothing is listed
	ComputeLiftsSent(t);
	EXPECT_EQ(ComputeAllocLift(t), 1);
	ASSERT_EQ(t.writes.size(), 1u);
	ComputeLiftsSent(t);
	ComputeSetLift(t, 1, ComputeFlatLift(2.f, 3.f));
	ComputeSetLift(t, 1, ComputeFlatLift(2.f, 3.f));
	ASSERT_EQ(t.writes.size(), 1u);
	EXPECT_EQ(t.values[1 * kLiftFloats + 2], 3.f);
	ComputeSetLift(t, 7, ComputeFlatLift(2.f, 3.f));
	ComputeSetLift(t, -1, ComputeFlatLift(2.f, 3.f));
	EXPECT_EQ(t.writes.size(), 1u);
	ComputeLiftsSent(t);
	t.whole = true;
	ComputeSetLift(t, 0, ComputeFlatLift(1.f, 4.f));
	EXPECT_TRUE(t.writes.empty());
	ComputeLiftsSent(t);
	t.writes.assign(kMaxLiftWrites, 0u);
	ComputeSetLift(t, 0, ComputeFlatLift(1.f, 5.f));
	EXPECT_TRUE(t.whole);
	EXPECT_TRUE(t.writes.empty());
	ComputeFreeLift(t, 1);
	ComputeFreeLift(t, 9);
	ComputeFreeLift(t, -1);
	EXPECT_EQ(ComputeAllocLift(t), 1);   // [Doruk-Aksoy] the one given back, and only it
	EXPECT_EQ(ComputeAllocLift(t), 2);
	ComputeFreeLift(t, 0);
	ComputeClearLifts(t);
	EXPECT_TRUE(t.values.empty());
	EXPECT_TRUE(t.spare.empty());
	EXPECT_TRUE(t.whole);
	t.values.assign((size_t)kMaxLifts * kLiftFloats, 0.f);
	EXPECT_EQ(ComputeAllocLift(t), -1);
}

// [Doruk-Aksoy] An entry is away while it moves its vertices or their v, and back once its spans meet again.
TEST(LiftCompute, AnEntryIsAwayUntilItsSpansMeetAgain)
{
	LiftTable t;
	ComputeAllocLift(t);
	EXPECT_FALSE(ComputeLiftAway(t, 0));
	ComputeSetLift(t, 0, ComputeFlatLift(128.f, 127.f));
	EXPECT_TRUE(ComputeLiftAway(t, 0));
	LiftEntry top = ComputeFlatLift(128.f, 128.f);
	top.nowTop = 130.f;
	ComputeSetLift(t, 0, top);
	EXPECT_TRUE(ComputeLiftAway(t, 0));
	LiftEntry v = ComputeFlatLift(128.f, 128.f);
	v.vConst = 1.f;
	ComputeSetLift(t, 0, v);
	EXPECT_TRUE(ComputeLiftAway(t, 0));
	ComputeSetLift(t, 0, ComputeFlatLift(128.f, 128.f));
	EXPECT_FALSE(ComputeLiftAway(t, 0));
	EXPECT_FALSE(ComputeLiftAway(t, 1));
	EXPECT_FALSE(ComputeLiftAway(t, -1));
}

// [Doruk-Aksoy] The order tells apart every way the four heights can stand, ties included, and nothing else.
TEST(LiftCompute, TheOrderChangesOnlyWhenTwoHeightsCrossOrMeet)
{
	const float closed[4] = { 0.f, 128.f, 0.f, 0.f };
	const float opening[4] = { 0.f, 128.f, 0.f, 8.f };
	const float higher[4] = { 0.f, 128.f, 0.f, 64.f };
	const float through[4] = { 0.f, 128.f, 0.f, 160.f };
	const float level[4] = { 0.f, 128.f, 0.f, 128.f };
	EXPECT_NE(ComputeWallLiftOrder(closed), ComputeWallLiftOrder(opening));
	EXPECT_EQ(ComputeWallLiftOrder(opening), ComputeWallLiftOrder(higher));
	EXPECT_NE(ComputeWallLiftOrder(higher), ComputeWallLiftOrder(level));
	EXPECT_NE(ComputeWallLiftOrder(level), ComputeWallLiftOrder(through));
	EXPECT_EQ(ComputeWallLiftPlane(higher, 64.f), 3);
	EXPECT_EQ(ComputeWallLiftPlane(closed, 0.f), 0);
	EXPECT_EQ(ComputeWallLiftPlane(higher, 65.f), -1);
}

// [Doruk-Aksoy] A part whose ends stand on no plane, or whose texture has no height, is not lifted.
TEST(LiftCompute, APartOffThePlanesIsNotLifted)
{
	const float h[4] = { 0.f, 128.f, 64.f, 128.f };
	WallPartLift b;
	EXPECT_FALSE(ComputeWallPartBake(h, 64.f, 0.f, 0.f, 0.f, false, b));
	EXPECT_FALSE(ComputeWallPartBake(h, 63.f, 0.f, 0.f, 64.f, false, b));
	EXPECT_FALSE(ComputeWallPartBake(h, 64.f, 1.f, 0.f, 64.f, false, b));
	ASSERT_TRUE(ComputeWallPartBake(h, 64.f, 0.f, 0.5f, 64.f, true, b));
	EXPECT_EQ(b.topPlane, 2);
	EXPECT_EQ(b.bottomPlane, 0);
}

// [Doruk-Aksoy] A lifted lower takes the v a bake at the new height gives at both ends, hung from a top that moved or one that held, with whole textures shifted off or not.
TEST(LiftCompute, ALiftedWallTakesTheVABakeWouldGiveIt)
{
	using zx::surfaces::ComputeWallV;
	const float th = 64.f;
	const float baked[4] = { 0.f, 256.f, 40.f, 256.f }, now[4] = { 0.f, 256.f, 73.5f, 256.f };
	for (int shift = 0; shift < 2; shift++)
		for (int moves = 0; moves < 2; moves++)
		{
			const float texTop = moves ? 40.f + 3.f : 200.f, texTopNow = moves ? 73.5f + 3.f : 200.f;
			float vTop = ComputeWallV(40.f, texTop, th);
			if (shift) vTop -= std::floor(vTop);
			WallPartLift b;
			ASSERT_TRUE(ComputeWallPartBake(baked, 40.f, 0.f, vTop, th, shift != 0, b));
			const LiftEntry e = ComputeWallPartLift(b, now, texTopNow);
			float vTopNow = ComputeWallV(73.5f, texTopNow, th);
			if (shift) vTopNow -= std::floor(vTopNow);
			const float vBottomNow = vTopNow + (73.5f - 0.f) / th;
			const float vBottomBaked = vTop + (40.f - 0.f) / th;
			EXPECT_EQ(ComputeLiftedY(e, 40.f), 73.5f);
			EXPECT_EQ(ComputeLiftedY(e, 0.f), 0.f);
			EXPECT_NEAR(ComputeLiftedV(e, 40.f, vTop), vTopNow, 1e-5f);
			EXPECT_NEAR(ComputeLiftedV(e, 0.f, vBottomBaked), vBottomNow, 1e-5f);
		}
}

// [Doruk-Aksoy] A wall settles once it has stood still for a while, across the millisecond clock's wrap too.
TEST(LiftCompute, AWallSettlesAfterStandingStill)
{
	EXPECT_FALSE(ComputeLiftSettles(1000u, 1000u + kLiftSettleMs - 1u));
	EXPECT_TRUE(ComputeLiftSettles(1000u, 1000u + kLiftSettleMs));
	EXPECT_TRUE(ComputeLiftSettles(0xFFFFFFF0u, kLiftSettleMs));
}
