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

// [Doruk-Aksoy] Entries put by lanes and listed after leave the table and its list as setting them one by one does.
TEST(LiftCompute, EntriesPutAndThenNotedMatchThoseSet)
{
	LiftTable set, put;
	for (int i = 0; i < 4; i++) { ComputeAllocLift(set); ComputeAllocLift(put); }
	ComputeLiftsSent(set);
	ComputeLiftsSent(put);
	std::vector<unsigned> changed;
	for (int slot : { 2, 0, 2, 9, -1 })
	{
		const LiftEntry e = ComputeFlatLift(1.f, 5.f);
		ComputeSetLift(set, slot, e);
		if (ComputePutLift(put, slot, e)) changed.push_back((unsigned)slot);
	}
	EXPECT_TRUE(put.writes.empty());   // [Doruk-Aksoy] nothing is listed until it is noted
	ComputeNoteLifts(put, changed);
	EXPECT_EQ(put.writes, (std::vector<unsigned>{ 2u, 0u }));
	EXPECT_EQ(put.writes, set.writes);
	EXPECT_EQ(put.values, set.values);
	put.writes.assign(kMaxLiftWrites, 0u);
	ComputeNoteLifts(put, changed);
	EXPECT_TRUE(put.whole);
	EXPECT_TRUE(put.writes.empty());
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

// [Doruk-Aksoy] The ranking holds while the heights keep their order and their ties, and breaks the moment two cross, meet or part.
TEST(LiftCompute, TheOrderBreaksOnlyWhenTwoHeightsCrossMeetOrPart)
{
	const float closed[4] = { 0.f, 128.f, 0.f, 0.f };
	const float opening[4] = { 0.f, 128.f, 0.f, 8.f };
	const float higher[4] = { 0.f, 128.f, 0.f, 64.f };
	const float through[4] = { 0.f, 128.f, 0.f, 160.f };
	const float level[4] = { 0.f, 128.f, 0.f, 128.f };
	LiftOrder o;
	ASSERT_TRUE(ComputeLiftOrderOf(opening, 4, o));
	EXPECT_TRUE(ComputeLiftOrderHolds(o, opening, 4));
	EXPECT_TRUE(ComputeLiftOrderHolds(o, higher, 4));
	EXPECT_FALSE(ComputeLiftOrderHolds(o, closed, 4));
	EXPECT_FALSE(ComputeLiftOrderHolds(o, level, 4));
	EXPECT_FALSE(ComputeLiftOrderHolds(o, through, 4));
	EXPECT_FALSE(ComputeLiftOrderHolds(o, higher, 3));
	ASSERT_TRUE(ComputeLiftOrderOf(closed, 4, o));
	EXPECT_TRUE(ComputeLiftOrderHolds(o, closed, 4));
	EXPECT_FALSE(ComputeLiftOrderHolds(o, opening, 4));
	EXPECT_EQ(ComputeWallLiftPlane(higher, 4, 64.f), 3);
	EXPECT_EQ(ComputeWallLiftPlane(closed, 4, 0.f), 0);
	EXPECT_EQ(ComputeWallLiftPlane(higher, 4, 65.f), -1);
}

// [Doruk-Aksoy] A 3D floor's two planes ranked among the sectors' hold while the slab rises between them, and break as its top reaches the ceiling.
TEST(LiftCompute, ASlabRisingBetweenThePlanesKeepsTheOrder)
{
	float h[6] = { 0.f, 256.f, 0.f, 256.f, 64.f, 32.f };
	LiftOrder o;
	ASSERT_TRUE(ComputeLiftOrderOf(h, 6, o));
	h[4] = 200.f; h[5] = 168.f;
	EXPECT_TRUE(ComputeLiftOrderHolds(o, h, 6));
	h[4] = 256.f;
	EXPECT_FALSE(ComputeLiftOrderHolds(o, h, 6));
	float many[kMaxLiftPlanes + 1] = {};
	EXPECT_FALSE(ComputeLiftOrderOf(many, kMaxLiftPlanes + 1, o));
	EXPECT_EQ(o.n, 0);
	EXPECT_FALSE(ComputeLiftOrderOf(many, -1, o));
	ASSERT_TRUE(ComputeLiftOrderOf(many, kMaxLiftPlanes, o));
	EXPECT_TRUE(ComputeLiftOrderHolds(o, many, kMaxLiftPlanes));
}

// [Doruk-Aksoy] The shape mix tells apart the same values in another order, so a 3D floor list reordered is not taken for the one baked.
TEST(LiftCompute, TheShapeMixHangsOnOrder)
{
	const unsigned long long ab = ComputeLiftShapeMix(ComputeLiftShapeMix(1ull, 2ull), 3ull);
	const unsigned long long ba = ComputeLiftShapeMix(ComputeLiftShapeMix(1ull, 3ull), 2ull);
	EXPECT_NE(ab, ba);
	EXPECT_EQ(ab, ComputeLiftShapeMix(ComputeLiftShapeMix(1ull, 2ull), 3ull));
}

// [Doruk-Aksoy] A piece whose ends or anchor stand on no plane, or whose texture has no height, is not lifted.
TEST(LiftCompute, APartOffThePlanesIsNotLifted)
{
	const float h[4] = { 0.f, 128.f, 64.f, 128.f };
	WallPartLift b;
	EXPECT_FALSE(ComputeWallPartBake(h, 4, 64.f, 0.f, 64.f, 0.f, 0.f, false, b));
	EXPECT_FALSE(ComputeWallPartBake(h, 4, 63.f, 0.f, 63.f, 0.f, 64.f, false, b));
	EXPECT_FALSE(ComputeWallPartBake(h, 4, 64.f, 1.f, 64.f, 0.f, 64.f, false, b));
	EXPECT_FALSE(ComputeWallPartBake(h, 4, 64.f, 0.f, 70.f, 0.f, 64.f, false, b));
	ASSERT_TRUE(ComputeWallPartBake(h, 4, 64.f, 0.f, 64.f, 0.5f, 64.f, true, b));
	EXPECT_EQ(b.topPlane, 2);
	EXPECT_EQ(b.bottomPlane, 0);
	EXPECT_EQ(b.anchorPlane, 2);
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
			ASSERT_TRUE(ComputeWallPartBake(baked, 4, 40.f, 0.f, 40.f, vTop, th, shift != 0, b));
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

// [Doruk-Aksoy] A light band cut from a part keeps the part's texture: its v follows the part's top, whole-texture shift included, while its own ends follow the band's planes.
TEST(LiftCompute, ABandKeepsItsPartsTexture)
{
	using zx::surfaces::ComputeWallV;
	const float th = 64.f;
	// [Doruk-Aksoy] Planes: room floor, room ceiling, pit floor, pit ceiling, then the slab's bottom that cuts the band.
	const float baked[5] = { 0.f, 256.f, -128.f, 256.f, -40.5f }, now[5] = { 0.f, 256.f, -128.f, 256.f, -90.25f };
	const float texTop = 0.f;
	float vPart = ComputeWallV(0.f, texTop, th);
	vPart -= std::floor(vPart);
	const float vBandTop = vPart + (0.f - -40.5f) / th;
	WallPartLift b;
	ASSERT_TRUE(ComputeWallPartBake(baked, 5, -40.5f, -128.f, 0.f, vPart, th, true, b));
	EXPECT_EQ(b.topPlane, 4);
	EXPECT_EQ(b.anchorPlane, 0);
	const LiftEntry e = ComputeWallPartLift(b, now, texTop);
	EXPECT_EQ(ComputeLiftedY(e, -40.5f), -90.25f);
	EXPECT_EQ(ComputeLiftedY(e, -128.f), -128.f);
	// [Doruk-Aksoy] The part did not move, so the band's top shows the texture a bake at -90.25 gives the part there.
	EXPECT_NEAR(ComputeLiftedV(e, -40.5f, vBandTop), vPart + 90.25f / th, 1e-5f);
	EXPECT_NEAR(ComputeLiftedV(e, -128.f, vPart + 128.f / th), vPart + 128.f / th, 1e-5f);
}

// [Doruk-Aksoy] A 3D floor's face hangs from its slab's texture height, so a slab rising with its face keeps the same texels on it.
TEST(LiftCompute, ARisingSlabsFaceKeepsItsTexels)
{
	using zx::surfaces::ComputeWallV;
	const float th = 32.f;
	const float baked[6] = { 0.f, 256.f, 0.f, 256.f, 96.f, 64.f }, now[6] = { 0.f, 256.f, 0.f, 256.f, 150.f, 118.f };
	const float vTop = ComputeWallV(96.f, 96.f + 5.f, th);
	WallPartLift b;
	ASSERT_TRUE(ComputeWallPartBake(baked, 6, 96.f, 64.f, 96.f, vTop, th, false, b));
	const LiftEntry e = ComputeWallPartLift(b, now, 150.f + 5.f);
	EXPECT_EQ(ComputeLiftedY(e, 64.f), 118.f);
	EXPECT_NEAR(ComputeLiftedV(e, 96.f, vTop), vTop, 1e-5f);
	EXPECT_NEAR(ComputeLiftedV(e, 64.f, vTop + 1.f), vTop + 1.f, 1e-5f);
}

// [Doruk-Aksoy] A plain wall lifts whichever plane moves; one that glows waits on its front's planes and one with a gradient on either side's.
TEST(LiftCompute, OnlyAGlowOrAGradientHoldsAWallsPlanesStill)
{
	const float was[4] = { 0.f, 128.f, 32.f, 256.f }, frontMoved[4] = { 8.f, 128.f, 32.f, 256.f }, backMoved[4] = { 0.f, 128.f, 40.f, 256.f };
	EXPECT_TRUE(ComputeBoundPlanesHeld(was, frontMoved, ComputeBoundPlanes(false, false)));
	EXPECT_FALSE(ComputeBoundPlanesHeld(was, frontMoved, ComputeBoundPlanes(true, false)));
	EXPECT_TRUE(ComputeBoundPlanesHeld(was, backMoved, ComputeBoundPlanes(true, false)));
	EXPECT_FALSE(ComputeBoundPlanesHeld(was, backMoved, ComputeBoundPlanes(true, true)));
	EXPECT_FALSE(ComputeBoundPlanesHeld(was, frontMoved, ComputeBoundPlanes(false, true)));
	EXPECT_TRUE(ComputeBoundPlanesHeld(was, was, 4));
}

// [Doruk-Aksoy] A lift whose wall's edges stay hidden, NT2F's: neither end of the piece moves and its texture still rides the plane it hangs from.
TEST(LiftCompute, ATextureRidesALiftWhoseEdgesAreHidden)
{
	// [Doruk-Aksoy] A lower under a front ceiling at 128, hung from a back floor going 160 to 200.
	const float baked[4] = { 0.f, 128.f, 160.f, 384.f }, now[4] = { 0.f, 128.f, 200.f, 384.f };
	WallPartLift b;
	ASSERT_TRUE(ComputeWallPartBake(baked, 4, 128.f, 0.f, 128.f, 32.f / 128.f, 128.f, false, b));
	const LiftEntry e = ComputeWallPartLift(b, now, 200.f);
	for (float y : { 0.f, 64.f, 128.f })
	{
		EXPECT_EQ(ComputeLiftedY(e, y), y);
		EXPECT_NEAR(ComputeLiftedV(e, y, (160.f - y) / 128.f), (200.f - y) / 128.f, 1e-6f);
	}
}

// [Doruk-Aksoy] A wall settles once it has stood still for a while, across the millisecond clock's wrap too.
TEST(LiftCompute, AWallSettlesAfterStandingStill)
{
	EXPECT_FALSE(ComputeLiftSettles(1000u, 1000u + kLiftSettleMs - 1u));
	EXPECT_TRUE(ComputeLiftSettles(1000u, 1000u + kLiftSettleMs));
	EXPECT_TRUE(ComputeLiftSettles(0xFFFFFFF0u, kLiftSettleMs));
}

// [Doruk-Aksoy] A translucent flat or wall the shader lifts sorts and layers where it is drawn, not where it was baked.
TEST(LiftCompute, ALiftedTranslucentPieceSortsWhereItIsDrawn)
{
	LiftTable t;
	const int flat = ComputeAllocLift(t), wall = ComputeAllocLift(t);
	ComputeSetLift(t, flat, ComputeFlatLift(0.f, 40.f));
	ComputeSetLift(t, wall, LiftEntry{ 0.f, 64.f, 0.f, 96.f, 0.f, 0.f });
	float c = 64.f, lo = 60.f, hi = 70.f;
	ComputeLiftedSortSpan(t, flat, c, lo, hi);
	EXPECT_EQ(c, 104.f); EXPECT_EQ(lo, 100.f); EXPECT_EQ(hi, 110.f);
	c = 32.f; lo = 0.f; hi = 64.f;
	ComputeLiftedSortSpan(t, wall, c, lo, hi);
	EXPECT_FLOAT_EQ(c, 48.f); EXPECT_EQ(lo, 0.f); EXPECT_EQ(hi, 96.f);
	// [Doruk-Aksoy] A piece with no entry, or one past the table, keeps its baked span.
	c = 1.f; lo = 2.f; hi = 3.f;
	ComputeLiftedSortSpan(t, -1, c, lo, hi);
	ComputeLiftedSortSpan(t, 7, c, lo, hi);
	EXPECT_EQ(c, 1.f); EXPECT_EQ(lo, 2.f); EXPECT_EQ(hi, 3.f);
}

TEST(LiftCompute, ADrawnHeightIsFoundWhereItWasBaked)
{
	LiftTable t;
	const int flat = ComputeAllocLift(t), wall = ComputeAllocLift(t);
	ComputeSetLift(t, flat, ComputeFlatLift(0.f, 40.f));
	ComputeSetLift(t, wall, LiftEntry{ 0.f, 64.f, 0.f, 96.f, 0.f, 0.f });
	EXPECT_EQ(64.f, ComputeBakedY(t, flat, 104.f));
	EXPECT_FLOAT_EQ(32.f, ComputeBakedY(t, wall, 48.f));
	EXPECT_EQ(64.f, ComputeBakedY(t, wall, 96.f));
	// [Doruk-Aksoy] With no entry, or one past the table, it is where it is drawn.
	EXPECT_EQ(5.f, ComputeBakedY(t, -1, 5.f));
	EXPECT_EQ(5.f, ComputeBakedY(t, 7, 5.f));
}
