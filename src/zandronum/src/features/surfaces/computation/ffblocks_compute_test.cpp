// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "gtest/gtest.h"
#include <cstddef>   // [Doruk-Aksoy] NULL
#include "features/surfaces/computation/ffblocks_compute.h"

using namespace zx::surfaces;

namespace {

FFRover Slab(float bottom, float top, bool sides = true, bool inverted = false, int kind = 0)
{
	FFRover r;
	r.top[0] = r.top[1] = top;
	r.bottom[0] = r.bottom[1] = bottom;
	r.renderSides = sides;
	r.invertSides = inverted;
	r.kind = kind;
	return r;
}

// [rc4l] A swimmable translucent slab, and a translucent one that is not swimmable: two kinds that never clip each other.
const int kWater = 3, kGlass = 2;
FFRover Water(float bottom, float top) { return Slab(bottom, top, true, false, kWater); }

} // namespace

TEST(FFBlocks, OneSlabCutsOneBlock)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	const FFRover slabs[1] = { Slab(64.f, 96.f) };
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFBlocks(top, bottom, slabs, 1, out, 8));
	EXPECT_FLOAT_EQ(96.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(64.f, out[0].bottom[0]);
	EXPECT_EQ(0, out[0].rover);
}

TEST(FFBlocks, SlabsAreWalkedTopDown)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	const FFRover slabs[2] = { Slab(160.f, 192.f), Slab(64.f, 96.f) };
	FFBlock out[8];
	ASSERT_EQ(2, ComputeFFBlocks(top, bottom, slabs, 2, out, 8));
	EXPECT_FLOAT_EQ(192.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(96.f, out[1].top[0]);
}

// [rc4l] A slab reaching above what the previous one left is clipped to it, not drawn over it.
TEST(FFBlocks, AnOverlappingSlabIsClippedToTheRunningTop)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	const FFRover slabs[2] = { Slab(128.f, 192.f), Slab(64.f, 160.f) };
	FFBlock out[8];
	ASSERT_EQ(2, ComputeFFBlocks(top, bottom, slabs, 2, out, 8));
	EXPECT_FLOAT_EQ(128.f, out[1].top[0]);   // clipped down from 160 to where the first slab ended
	EXPECT_FLOAT_EQ(64.f, out[1].bottom[0]);
}

// One entirely above the wall contributes nothing -- while nothing has been drawn yet, which is the
// condition GL writes and the reason the renderedSomething flag exists at all.
TEST(FFBlocks, ASlabAboveTheWallIsSkipped)
{
	const float top[2] = { 128.f, 128.f }, bottom[2] = { 0.f, 0.f };
	const FFRover slabs[2] = { Slab(300.f, 400.f), Slab(32.f, 64.f) };
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFBlocks(top, bottom, slabs, 2, out, 8));
	EXPECT_FLOAT_EQ(64.f, out[0].top[0]);
	EXPECT_EQ(1, out[0].rover);
}

TEST(FFBlocks, SlabsThatDrawNoSidesAreSkipped)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	const FFRover slabs[2] = { Slab(160.f, 192.f, false), Slab(64.f, 96.f) };
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFBlocks(top, bottom, slabs, 2, out, 8));
	EXPECT_EQ(1, out[0].rover);
}

// An inverted slab is the FRONT sector's business -- InverseFloors draws it, from the other side.
TEST(FFBlocks, InvertedSlabsBelongToTheOtherPass)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	const FFRover slabs[1] = { Slab(64.f, 96.f, true, true) };
	FFBlock out[8];
	EXPECT_EQ(0, ComputeFFBlocks(top, bottom, slabs, 1, out, 8));
}

// The walk stops once the running top has reached the wall's bottom: everything below is the wall's
// own lower part, already drawn.
TEST(FFBlocks, TheWalkStopsAtTheWallsBottom)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 128.f, 128.f };
	const FFRover slabs[3] = { Slab(160.f, 192.f), Slab(64.f, 128.f), Slab(0.f, 32.f) };
	FFBlock out[8];
	const int n = ComputeFFBlocks(top, bottom, slabs, 3, out, 8);
	EXPECT_LE(n, 2);
	for (int i = 0; i < n; i++) EXPECT_LT(out[i].rover, 2);
}

// A sloped slab keeps each end at its own height, which is why the pair is passed rather than one
// number -- the same reason the light bands take a pair.
TEST(FFBlocks, ASlopedSlabKeepsBothEnds)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	FFRover s = Slab(64.f, 96.f);
	s.top[1] = 160.f; s.bottom[1] = 120.f;
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFBlocks(top, bottom, &s, 1, out, 8));
	EXPECT_FLOAT_EQ(96.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(160.f, out[0].top[1]);
	EXPECT_FLOAT_EQ(120.f, out[0].bottom[1]);
}

TEST(FFBlocks, TheOutputIsBounded)
{
	const float top[2] = { 1024.f, 1024.f }, bottom[2] = { 0.f, 0.f };
	FFRover slabs[10];
	for (int i = 0; i < 10; i++) slabs[i] = Slab(900.f - i * 100.f, 950.f - i * 100.f);
	FFBlock out[3];
	EXPECT_LE(ComputeFFBlocks(top, bottom, slabs, 10, out, 3), 3);
}

// [rc4l] wdiexsec's dock: its water (-154..-80) meets the pool's (-194..-80), which covers it, so GL draws no wall at the seam and we drew a blue box.
TEST(FFBlocks, WaterMeetingDeeperWaterOfItsKindDrawsNoWall)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { -154.f, -154.f };
	const FFRover dock[1] = { Water(-154.f, -80.f) };
	const FFRover pool[1] = { Water(-194.f, -80.f) };
	FFBlock out[8];
	EXPECT_EQ(0, ComputeFFBlocks(top, bottom, dock, 1, out, 8, pool, 1));
	EXPECT_EQ(1, ComputeFFBlocks(top, bottom, dock, 1, out, 8));
}

// [rc4l] From the dock's side the pool's water is left only below the dock's own, under the floor.
TEST(FFBlocks, ShallowerWaterOnTheNearSideLeavesThePartBelowIt)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { -154.f, -154.f };
	const FFRover pool[1] = { Water(-194.f, -80.f) };
	const FFRover dock[1] = { Water(-170.f, -80.f) };
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFBlocks(top, bottom, pool, 1, out, 8, dock, 1));
	EXPECT_FLOAT_EQ(-170.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(-194.f, out[0].bottom[1]);
	EXPECT_EQ(0, out[0].rover);
}

TEST(FFBlocks, ASolidSlabIsNeverClipped)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { -154.f, -154.f };
	const FFRover deck[1] = { Slab(-64.f, -42.f) };
	const FFRover near[1] = { Slab(-64.f, -42.f) };
	FFBlock out[8];
	EXPECT_EQ(1, ComputeFFBlocks(top, bottom, deck, 1, out, 8, near, 1));
}

TEST(FFBlocks, OnlyTheSameKindClips)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { -154.f, -154.f };
	const FFRover water[1] = { Water(-154.f, -80.f) };
	const FFRover near[2] = { Slab(-200.f, -60.f, true, false, kGlass), Slab(-200.f, -60.f, false, false, kWater) };
	FFBlock out[8];
	EXPECT_EQ(1, ComputeFFBlocks(top, bottom, water, 1, out, 8, near, 2));
}

TEST(FFBlocks, ANearSlabInsideTheBlockSplitsIt)
{
	const float top[2] = { -80.f, -80.f }, bottom[2] = { -154.f, -154.f };
	const FFRover near[1] = { Water(-120.f, -100.f) };
	FFBlock out[8];
	ASSERT_EQ(2, ComputeFFClip(top, bottom, kWater, near, 1, 4, out, 8));
	EXPECT_FLOAT_EQ(-80.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(-100.f, out[0].bottom[0]);
	EXPECT_FLOAT_EQ(-120.f, out[1].top[0]);
	EXPECT_FLOAT_EQ(-154.f, out[1].bottom[0]);
	EXPECT_EQ(4, out[1].rover);
}

TEST(FFBlocks, ANearSlabInsideReachingTheBottomLeavesOnlyThePartAbove)
{
	const float top[2] = { -80.f, -80.f }, bottom[2] = { -154.f, -154.f };
	const FFRover near[1] = { Water(-160.f, -100.f) };
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFClip(top, bottom, kWater, near, 1, 0, out, 8));
	EXPECT_FLOAT_EQ(-100.f, out[0].bottom[0]);
}

// [rc4l] Slabs are held top down, so the first one wholly below the block ends the clipping, as GL's goto done does.
TEST(FFBlocks, NearSlabsAboveAreSkippedAndOneBelowEndsTheClip)
{
	const float top[2] = { -80.f, -80.f }, bottom[2] = { -154.f, -154.f };
	const FFRover near[3] = { Water(-40.f, 0.f), Water(-300.f, -200.f), Water(-400.f, -60.f) };
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFClip(top, bottom, kWater, near, 3, 0, out, 8));
	EXPECT_FLOAT_EQ(-80.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(-154.f, out[0].bottom[0]);
}

// [rc4l] GL leaves a slab crossing the block's edge (one end in, one out) alone rather than split it, and so does this.
TEST(FFBlocks, ACrossingNearSlabIsLeftAlone)
{
	const float top[2] = { -80.f, -80.f }, bottom[2] = { -154.f, -154.f };
	FFRover crossTop = Water(-120.f, -60.f);
	crossTop.top[1] = -90.f;
	FFRover crossBottom = Water(-120.f, -60.f);
	crossBottom.bottom[1] = -170.f;
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFClip(top, bottom, kWater, &crossTop, 1, 0, out, 8));
	EXPECT_FLOAT_EQ(-80.f, out[0].top[0]);
	ASSERT_EQ(1, ComputeFFClip(top, bottom, kWater, &crossBottom, 1, 0, out, 8));
	EXPECT_FLOAT_EQ(-80.f, out[0].top[0]);
}

TEST(FFBlocks, TheClipIsBoundedAndDropsEmptyBlocks)
{
	const float top[2] = { -80.f, -80.f }, bottom[2] = { -154.f, -154.f };
	const FFRover near[1] = { Water(-120.f, -100.f) };
	FFBlock out[1];
	EXPECT_EQ(1, ComputeFFClip(top, bottom, kWater, near, 1, 0, out, 1));
	const float upsideDown[2] = { -200.f, -200.f };
	EXPECT_EQ(0, ComputeFFClip(upsideDown, bottom, kWater, near, 0, 0, out, 1));
}

namespace {

FFRover Sloped(float topL, float topR, float botL, float botR)
{
	FFRover r = Water(botL, topL);
	r.top[1] = topR;
	r.bottom[1] = botR;
	return r;
}

} // namespace

// [rc4l] Every test GL makes needs both ends, so a slab that passes at one end and fails at the other is judged as failing.
TEST(FFBlocks, SlopedNearSlabsAreJudgedAtBothEnds)
{
	const float top[2] = { -80.f, -80.f }, bottom[2] = { -154.f, -154.f };
	FFBlock out[8];

	const FFRover belowAtOneEnd = Sloped(-160.f, -100.f, -200.f, -200.f);
	ASSERT_EQ(1, ComputeFFClip(top, bottom, kWater, &belowAtOneEnd, 1, 0, out, 8));
	EXPECT_FLOAT_EQ(-160.f, out[0].bottom[0]);
	EXPECT_FLOAT_EQ(-100.f, out[0].bottom[1]);

	const FFRover aboveAtOneEnd = Sloped(0.f, 0.f, -60.f, -100.f);
	ASSERT_EQ(1, ComputeFFClip(top, bottom, kWater, &aboveAtOneEnd, 1, 0, out, 8));
	EXPECT_FLOAT_EQ(-100.f, out[0].top[1]);

	const FFRover reachesTheBottomAtOneEnd = Sloped(0.f, 0.f, -170.f, -120.f);
	ASSERT_EQ(1, ComputeFFClip(top, bottom, kWater, &reachesTheBottomAtOneEnd, 1, 0, out, 8));
	EXPECT_FLOAT_EQ(-80.f, out[0].top[0]);

	const FFRover insideAtOneEnd = Sloped(-90.f, -60.f, -120.f, -120.f);
	ASSERT_EQ(1, ComputeFFClip(top, bottom, kWater, &insideAtOneEnd, 1, 0, out, 8));
	EXPECT_FLOAT_EQ(-80.f, out[0].top[0]);

	const FFRover insideToTheBottomAtOneEnd = Sloped(-100.f, -100.f, -160.f, -120.f);
	ASSERT_EQ(2, ComputeFFClip(top, bottom, kWater, &insideToTheBottomAtOneEnd, 1, 0, out, 8));
	EXPECT_FLOAT_EQ(-160.f, out[1].top[0]);
	EXPECT_FLOAT_EQ(-120.f, out[1].top[1]);
}

// [Doruk-Aksoy] SSNX MAP01's waterfall: a swimmable slab from the floor up in the middle of a room with none, whose sides vanished once the player stood in it.
static FFRover Swim(float bottom, float top)
{
	FFRover r = Water(bottom, top);
	r.allSides = true;
	return r;
}

TEST(FFBlocks, WaterShowsItsSidesFromInside)
{
	const float top[2] = { 639.f, 639.f }, bottom[2] = { 0.f, 0.f };
	const FFRover water[1] = { Swim(0.f, 599.f) };
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFBlocks(top, bottom, NULL, 0, out, 8, water, 1));
	EXPECT_TRUE(out[0].inner);
	EXPECT_EQ(0, out[0].rover);
	EXPECT_FLOAT_EQ(599.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(0.f, out[0].bottom[1]);
	// [Doruk-Aksoy] And from outside, once, as the back sector's.
	ASSERT_EQ(1, ComputeFFBlocks(top, bottom, water, 1, out, 8));
	EXPECT_FALSE(out[0].inner);
}

// [Doruk-Aksoy] A slab with neither FF_ALLSIDES nor FF_INVERTSIDES shows nothing from inside, an inverted one shows only that.
TEST(FFBlocks, OnlyInwardSidesAreDrawnFromInside)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	FFBlock out[8];
	const FFRover outward[1] = { Slab(64.f, 96.f) }, inverted[1] = { Slab(64.f, 96.f, true, true) };
	EXPECT_EQ(0, ComputeFFBlocks(top, bottom, NULL, 0, out, 8, outward, 1));
	EXPECT_EQ(1, ComputeFFBlocks(top, bottom, NULL, 0, out, 8, inverted, 1));
	FFRover sideless = Swim(64.f, 96.f);
	sideless.renderSides = false;
	EXPECT_EQ(0, ComputeFFBlocks(top, bottom, NULL, 0, out, 8, &sideless, 1));
}

// [Doruk-Aksoy] The near side's faces fill the gap above the back's slab and the one below it, clipped to each.
TEST(FFBlocks, InwardFacesFillTheGapsRoundTheBackSlab)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	const FFRover ledge[1] = { Slab(100.f, 140.f) }, water[1] = { Swim(-50.f, 200.f) };
	FFBlock out[8];
	ASSERT_EQ(3, ComputeFFBlocks(top, bottom, ledge, 1, out, 8, water, 1));
	EXPECT_TRUE(out[0].inner);
	EXPECT_FLOAT_EQ(200.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(140.f, out[0].bottom[0]);
	EXPECT_FALSE(out[1].inner);
	EXPECT_TRUE(out[2].inner);
	EXPECT_FLOAT_EQ(100.f, out[2].top[0]);
	EXPECT_FLOAT_EQ(0.f, out[2].bottom[0]);
}

// [Doruk-Aksoy] Water meeting water of its height shows no wall from either side.
TEST(FFBlocks, WaterMeetingWaterShowsNoInwardWall)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	const FFRover a[1] = { Swim(0.f, 100.f) }, b[1] = { Swim(0.f, 100.f) };
	FFBlock out[8];
	EXPECT_EQ(0, ComputeFFBlocks(top, bottom, a, 1, out, 8, b, 1));
}

// [Doruk-Aksoy] A back slab sunk wholly under the wall ends nothing, so the water before it still shows.
TEST(FFBlocks, ABackSlabUnderTheFloorDoesNotHideInwardFaces)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	const FFRover sunk[1] = { Slab(-64.f, -32.f) }, water[1] = { Swim(0.f, 100.f) };
	FFBlock out[8];
	ASSERT_EQ(1, ComputeFFBlocks(top, bottom, sunk, 1, out, 8, water, 1));
	EXPECT_TRUE(out[0].inner);
	EXPECT_FLOAT_EQ(100.f, out[0].top[0]);
}

// [Doruk-Aksoy] The gap's own rules: slabs above it and below it give nothing, one touching its edge gives no empty block, each next one is clipped to the last, and it stops at the bottom and at the room left.
TEST(FFBlocks, TheInverseWalkIsClippedAndBounded)
{
	const float top[2] = { 100.f, 100.f }, bottom[2] = { 20.f, 20.f };
	FFBlock out[8];
	const FFRover outside[3] = { Swim(120.f, 140.f), Swim(100.f, 140.f), Swim(-10.f, 10.f) };
	EXPECT_EQ(0, ComputeFFInverse(top, bottom, outside, 3, out, 8));
	const FFRover stacked[3] = { Swim(60.f, 140.f), Swim(10.f, 80.f), Swim(0.f, 30.f) };
	ASSERT_EQ(2, ComputeFFInverse(top, bottom, stacked, 3, out, 8));
	EXPECT_FLOAT_EQ(100.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(60.f, out[1].top[0]);
	EXPECT_FLOAT_EQ(20.f, out[1].bottom[0]);
	EXPECT_EQ(1, out[1].rover);
	EXPECT_EQ(1, ComputeFFInverse(top, bottom, stacked, 3, out, 1));
	EXPECT_EQ(0, ComputeFFBlocks(top, bottom, stacked, 3, out, 0, stacked, 3));
}

static FFRover SlopedSwim(float topL, float topR, float bottomL, float bottomR)
{
	FFRover r = Swim(0.f, 0.f);
	r.top[0] = topL; r.top[1] = topR;
	r.bottom[0] = bottomL; r.bottom[1] = bottomR;
	return r;
}

// [Doruk-Aksoy] A slope past the gap at one end only is neither above it nor clipped to it, one upside down at an end is dropped, and one closed at an end is a triangle.
TEST(FFBlocks, SlopedInwardFacesAreJudgedAtBothEnds)
{
	const float top[2] = { 100.f, 100.f }, bottom[2] = { 20.f, 20.f };
	FFBlock out[8];
	const FFRover crossing[1] = { SlopedSwim(130.f, 90.f, 10.f, 30.f) };
	ASSERT_EQ(1, ComputeFFInverse(top, bottom, crossing, 1, out, 8));
	EXPECT_FLOAT_EQ(130.f, out[0].top[0]);
	EXPECT_FLOAT_EQ(10.f, out[0].bottom[0]);
	const FFRover above[1] = { SlopedSwim(120.f, 120.f, 110.f, 50.f) };
	EXPECT_EQ(0, ComputeFFInverse(top, bottom, above, 1, out, 8));
	const FFRover twisted[1] = { SlopedSwim(90.f, 40.f, 60.f, 50.f) };
	EXPECT_EQ(0, ComputeFFInverse(top, bottom, twisted, 1, out, 8));
	const FFRover wedge[1] = { SlopedSwim(60.f, 90.f, 60.f, 50.f) };
	EXPECT_EQ(1, ComputeFFInverse(top, bottom, wedge, 1, out, 8));
}

// [Doruk-Aksoy] And so is a back slab: past the floor, the ceiling or the last slab at one end only, it still draws, and what it leaves open at an end is still filled.
TEST(FFBlocks, SlopedBackSlabsAreJudgedAtBothEnds)
{
	const float top[2] = { 100.f, 100.f }, bottom[2] = { 0.f, 0.f };
	FFBlock out[8];
	const FFRover sinking[1] = { SlopedSwim(0.f, 50.f, -20.f, 10.f) }, rising[1] = { SlopedSwim(150.f, 90.f, 110.f, 40.f) }, water[1] = { Swim(0.f, 100.f) };
	EXPECT_EQ(1, ComputeFFBlocks(top, bottom, sinking, 1, out, 8));
	EXPECT_EQ(1, ComputeFFBlocks(top, bottom, rising, 1, out, 8));
	const FFRover under[1] = { SlopedSwim(40.f, 100.f, -10.f, 30.f) };
	EXPECT_EQ(1, ComputeFFBlocks(top, bottom, under, 1, out, 8));
	// [Doruk-Aksoy] A wall of no height has no gap for the water.
	EXPECT_EQ(0, ComputeFFBlocks(bottom, bottom, NULL, 0, out, 8, water, 1));
}

// [Doruk-Aksoy] A slab listed after a lower one, out of its order, lies wholly over what is left and gives no block.
TEST(FFBlocks, ASlabOverTheRunningTopGivesNoBlock)
{
	const float top[2] = { 256.f, 256.f }, bottom[2] = { 0.f, 0.f };
	const FFRover slabs[2] = { Slab(64.f, 96.f), Slab(160.f, 192.f) };
	FFBlock out[8];
	EXPECT_EQ(1, ComputeFFBlocks(top, bottom, slabs, 2, out, 8));
}
