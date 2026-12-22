// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-traces/computation/tracesize_compute.h"

#include <cmath>

#include <gtest/gtest.h>

#include "features/hitshape/computation/hitshape_compute.h"

using namespace zx::acstraces;

namespace {

const double kEps = 1e-6;

// [Doruk-Aksoy] A level trace 200 long heading +x from 100 short of the actor's centre, `side` units off its line.
PadTrace Level(double side, double pad, double padZ = 0.0, double z = 32.0)
{
	return PadTrace{ -100.0, side, z, 200.0, 0.0, 0.0, pad, padZ };
}

const PadBox kImp = { 20.0, 4, 0.0, 56.0 };

} // namespace

TEST(TraceSlabSpan, LevelLineIsEverywhereOrNowhere)
{
	const PadSpan in = ComputeSlabSpan(5.0, 0.0, 0.0, 10.0);
	EXPECT_TRUE(in.hit);
	EXPECT_TRUE(std::isinf(in.enter) && in.enter < 0.0);
	EXPECT_TRUE(std::isinf(in.exit) && in.exit > 0.0);
	EXPECT_FALSE(ComputeSlabSpan(11.0, 0.0, 0.0, 10.0).hit);
	EXPECT_FALSE(ComputeSlabSpan(-1.0, 0.0, 0.0, 10.0).hit);
}

TEST(TraceSlabSpan, RisingAndFallingLinesEnterAtTheNearPlane)
{
	const PadSpan up = ComputeSlabSpan(-10.0, 20.0, 0.0, 10.0);
	EXPECT_NEAR(0.5, up.enter, kEps);
	EXPECT_NEAR(1.0, up.exit, kEps);
	const PadSpan down = ComputeSlabSpan(20.0, -20.0, 0.0, 10.0);
	EXPECT_NEAR(0.5, down.enter, kEps);
	EXPECT_NEAR(1.0, down.exit, kEps);
}

TEST(TracePaddedSpan, NoPadIsTheHitShapeItself)
{
	const zx::hitshape::HitSpan plain = zx::hitshape::ComputeHitRaySpan(-100.0, 5.0, 200.0, 0.0, 20.0, 8);
	const PadSpan same = ComputePaddedSpan(-100.0, 5.0, 200.0, 0.0, 20.0, 8, 0.0);
	EXPECT_EQ(plain.hit, same.hit);
	EXPECT_NEAR(plain.enter, same.enter, kEps);
	EXPECT_NEAR(plain.exit, same.exit, kEps);
	EXPECT_FALSE(ComputePaddedSpan(-100.0, 25.0, 200.0, 0.0, 20.0, 4, 0.0).hit);
}

TEST(TracePaddedSpan, ThePadWidensTheBoxOnEachSide)
{
	// [Doruk-Aksoy] Level with the box the band ahead of its near face is entered 32 short of the centre, 12 before the face.
	const PadSpan level = ComputePaddedSpan(-100.0, 0.0, 200.0, 0.0, 20.0, 4, 12.0);
	ASSERT_TRUE(level.hit);
	EXPECT_NEAR(68.0 / 200.0, level.enter, kEps);
	EXPECT_NEAR(132.0 / 200.0, level.exit, kEps);
	// [Doruk-Aksoy] Beside the box the band along its side reaches 12 out, and the corner disc rounds it off.
	const PadSpan side = ComputePaddedSpan(-100.0, 26.0, 200.0, 0.0, 20.0, 4, 12.0);
	ASSERT_TRUE(side.hit);
	EXPECT_NEAR((100.0 - 20.0 - std::sqrt(144.0 - 36.0)) / 200.0, side.enter, kEps);
	const PadSpan below = ComputePaddedSpan(-100.0, -32.0, 200.0, 0.0, 20.0, 4, 12.0);
	ASSERT_TRUE(below.hit);
	EXPECT_NEAR(80.0 / 200.0, below.enter, kEps);
	EXPECT_FALSE(ComputePaddedSpan(-100.0, 32.5, 200.0, 0.0, 20.0, 4, 12.0).hit);
}

TEST(TracePaddedSpan, CornersAreRoundNotSquare)
{
	// [Doruk-Aksoy] A 45 degree line 12.5 from the corner (20, 20) misses a pad of 12 that a square corner would reach.
	const double off = 20.0 * std::sqrt(2.0) + 12.5;
	const double ox = -100.0, oy = -100.0 + off * std::sqrt(2.0);
	EXPECT_FALSE(ComputePaddedSpan(ox, oy, 300.0, 300.0, 20.0, 4, 12.0).hit);
	EXPECT_TRUE(ComputePaddedSpan(ox, oy, 300.0, 300.0, 20.0, 4, 13.0).hit);
}

TEST(TracePaddedSpan, PolygonShapesGrowByThePadToo)
{
	// [Doruk-Aksoy] An octagon's flat side faces +y at 20, so a level line 31 up is 11 from it.
	EXPECT_TRUE(ComputePaddedSpan(-100.0, 31.0, 200.0, 0.0, 20.0, 8, 12.0).hit);
	EXPECT_FALSE(ComputePaddedSpan(-100.0, 33.0, 200.0, 0.0, 20.0, 8, 12.0).hit);
}

TEST(TracePaddedSpan, AShapelessActorIsADiscOfThePad)
{
	EXPECT_TRUE(ComputePaddedSpan(-100.0, 11.0, 200.0, 0.0, 0.0, 4, 12.0).hit);
	EXPECT_FALSE(ComputePaddedSpan(-100.0, 13.0, 200.0, 0.0, 0.0, 4, 12.0).hit);
	// [Doruk-Aksoy] A trace straight up is inside or outside the shape everywhere.
	EXPECT_TRUE(ComputePaddedSpan(5.0, 5.0, 0.0, 0.0, 0.0, 4, 12.0).hit);
	EXPECT_FALSE(ComputePaddedSpan(20.0, 0.0, 0.0, 0.0, 0.0, 4, 12.0).hit);
}

TEST(TraceSegmentShapeGap, CrossingIsZeroAndBesideIsTheDistance)
{
	EXPECT_EQ(0.0, ComputeSegmentShapeGap(-100.0, 0.0, 200.0, 0.0, 20.0, 4));
	EXPECT_NEAR(10.0, ComputeSegmentShapeGap(-100.0, 30.0, 200.0, 0.0, 20.0, 4), kEps);
	// [Doruk-Aksoy] A segment that stops short is as far as its end.
	EXPECT_NEAR(30.0, ComputeSegmentShapeGap(-100.0, 0.0, 50.0, 0.0, 20.0, 4), kEps);
	// [Doruk-Aksoy] Past a corner the corner is the nearest point.
	const double off = 20.0 * std::sqrt(2.0) + 7.0;
	EXPECT_NEAR(7.0, ComputeSegmentShapeGap(-100.0, -100.0 + off * std::sqrt(2.0), 300.0, 300.0, 20.0, 4), kEps);
	EXPECT_NEAR(9.0, ComputeSegmentShapeGap(-100.0, 9.0, 200.0, 0.0, 0.0, 4), kEps);
}

TEST(TraceSegmentSlabGap, BelowAboveAndAcross)
{
	EXPECT_NEAR(5.0, ComputeSegmentSlabGap(-10.0, 5.0, 0.0, 10.0), kEps);
	EXPECT_NEAR(3.0, ComputeSegmentSlabGap(20.0, -7.0, 0.0, 10.0), kEps);
	EXPECT_EQ(0.0, ComputeSegmentSlabGap(-10.0, 30.0, 0.0, 10.0));
}

TEST(TracePaddedMeet, TheCentreLineThroughTheBoxIsDirect)
{
	const PadMeet m = ComputePaddedMeet(Level(5.0, 12.0), kImp);
	ASSERT_TRUE(m.hit);
	EXPECT_TRUE(m.direct);
	EXPECT_NEAR(68.0 / 200.0, m.frac, kEps);
	EXPECT_EQ(0.0, m.gap);
	EXPECT_EQ(0.0, m.gapZ);
}

TEST(TracePaddedMeet, ThePadAloneReachesAnActorBeside)
{
	const PadMeet m = ComputePaddedMeet(Level(28.0, 12.0), kImp);
	ASSERT_TRUE(m.hit);
	EXPECT_FALSE(m.direct);
	EXPECT_NEAR(8.0, m.gap, kEps);
	EXPECT_EQ(0.0, m.gapZ);
	EXPECT_FALSE(ComputePaddedMeet(Level(33.0, 12.0), kImp).hit);
	EXPECT_FALSE(ComputePaddedMeet(Level(28.0, 0.0), kImp).hit);
}

TEST(TracePaddedMeet, TheHalfHeightReachesAboveAndBelow)
{
	// [Doruk-Aksoy] A line 40 above the box's top is reached by a half-height of 48, not 24.
	const PadMeet over = ComputePaddedMeet(Level(0.0, 0.0, 48.0, 96.0), kImp);
	ASSERT_TRUE(over.hit);
	EXPECT_FALSE(over.direct);
	EXPECT_EQ(0.0, over.gap);
	EXPECT_NEAR(40.0, over.gapZ, kEps);
	EXPECT_FALSE(ComputePaddedMeet(Level(0.0, 0.0, 24.0, 96.0), kImp).hit);
}

TEST(TracePaddedMeet, AnActorAtTheStartIsMetThere)
{
	const PadMeet m = ComputePaddedMeet(PadTrace{ 10.0, 0.0, 32.0, 200.0, 0.0, 0.0, 12.0, 0.0 }, kImp);
	ASSERT_TRUE(m.hit);
	EXPECT_EQ(0.0, m.frac);
	// [Doruk-Aksoy] A box wholly behind the start beyond the pad is not met, nor one past the end.
	EXPECT_FALSE(ComputePaddedMeet(PadTrace{ 40.0, 0.0, 32.0, 200.0, 0.0, 0.0, 12.0, 0.0 }, kImp).hit);
	EXPECT_FALSE(ComputePaddedMeet(PadTrace{ -300.0, 0.0, 32.0, 200.0, 0.0, 0.0, 12.0, 0.0 }, kImp).hit);
}

TEST(TracePaddedMeet, AFallingTraceIsMetWhereItComesDownToTheGrownTop)
{
	// [Doruk-Aksoy] It crosses the grown box across the ground from t 0.34 but only comes down to 56 + 8 at t 0.5.
	const PadMeet m = ComputePaddedMeet(PadTrace{ -100.0, 0.0, 164.0, 200.0, 0.0, -200.0, 12.0, 8.0 }, kImp);
	ASSERT_TRUE(m.hit);
	EXPECT_NEAR(0.5, m.frac, kEps);
	EXPECT_TRUE(m.direct);
}

TEST(TracePaddedMeet, AGrazeGivesBothGaps)
{
	const PadMeet m = ComputePaddedMeet(Level(26.0, 12.0, 16.0, 64.0), kImp);
	ASSERT_TRUE(m.hit);
	EXPECT_FALSE(m.direct);
	EXPECT_NEAR(6.0, m.gap, kEps);
	EXPECT_NEAR(8.0, m.gapZ, kEps);
}

TEST(TracePaddedBlockRuns, ALevelSegmentCoversTheRowsItsPadReaches)
{
	// [Doruk-Aksoy] A blockmap of 128 from the origin, a segment along y 120 from x 10 to 300 with a pad of 16.
	const std::vector<BlockRun> runs = ComputePaddedBlockRuns(10.0, 120.0, 290.0, 0.0, 16.0, 0.0, 0.0, 128.0, 8, 8);
	ASSERT_EQ(3u, runs.size());
	for (int i = 0; i < 3; ++i)
	{
		EXPECT_EQ(i, runs[i].bx);
		EXPECT_EQ(0, runs[i].by0);
		EXPECT_EQ(1, runs[i].by1);
	}
}

TEST(TracePaddedBlockRuns, ADiagonalSegmentCoversABandAlongIt)
{
	const std::vector<BlockRun> runs = ComputePaddedBlockRuns(64.0, 64.0, 512.0, 512.0, 8.0, 0.0, 0.0, 128.0, 8, 8);
	ASSERT_EQ(5u, runs.size());
	EXPECT_EQ(0, runs[0].bx);
	EXPECT_EQ(0, runs[0].by0);
	EXPECT_EQ(1, runs[0].by1);
	EXPECT_EQ(4, runs[4].bx);
	EXPECT_EQ(3, runs[4].by0);
	EXPECT_EQ(4, runs[4].by1);
}

TEST(TracePaddedBlockRuns, AnUprightSegmentIsOneColumnBand)
{
	const std::vector<BlockRun> runs = ComputePaddedBlockRuns(200.0, 10.0, 0.0, 400.0, 100.0, 0.0, 0.0, 128.0, 8, 8);
	ASSERT_EQ(3u, runs.size());
	EXPECT_EQ(0, runs[0].bx);
	EXPECT_EQ(2, runs[2].bx);
	EXPECT_EQ(0, runs[1].by0);
	EXPECT_EQ(3, runs[1].by1);
}

TEST(TracePaddedBlockRuns, BlocksOutsideTheMapAreLeftOut)
{
	EXPECT_TRUE(ComputePaddedBlockRuns(-500.0, 10.0, 100.0, 0.0, 16.0, 0.0, 0.0, 128.0, 8, 8).empty());
	EXPECT_TRUE(ComputePaddedBlockRuns(5000.0, 10.0, 100.0, 0.0, 16.0, 0.0, 0.0, 128.0, 8, 8).empty());
	EXPECT_TRUE(ComputePaddedBlockRuns(10.0, 10.0, 100.0, 0.0, 16.0, 0.0, 0.0, 128.0, 0, 8).empty());
	EXPECT_TRUE(ComputePaddedBlockRuns(10.0, 10.0, 100.0, 0.0, 16.0, 0.0, 0.0, 128.0, 8, 0).empty());
	// [Doruk-Aksoy] A segment that leaves the map's top keeps the columns below it and clamps to the edge.
	const std::vector<BlockRun> high = ComputePaddedBlockRuns(10.0, 5000.0, 100.0, 0.0, 16.0, 0.0, 0.0, 128.0, 8, 8);
	EXPECT_TRUE(high.empty());
	const std::vector<BlockRun> edge = ComputePaddedBlockRuns(-60.0, -60.0, 1200.0, 1200.0, 16.0, 0.0, 0.0, 128.0, 8, 8);
	ASSERT_FALSE(edge.empty());
	EXPECT_EQ(0, edge.front().bx);
	EXPECT_EQ(0, edge.front().by0);
	EXPECT_EQ(7, edge.back().bx);
	EXPECT_EQ(7, edge.back().by1);
}

TEST(TraceSizeValid, NeitherNegativeNorPast256)
{
	EXPECT_TRUE(ComputeTraceSizeValid(0, 0));
	EXPECT_TRUE(ComputeTraceSizeValid(256 << 16, 256 << 16));
	EXPECT_FALSE(ComputeTraceSizeValid(-1, 0));
	EXPECT_FALSE(ComputeTraceSizeValid(0, -1));
	EXPECT_FALSE(ComputeTraceSizeValid((256 << 16) + 1, 0));
	EXPECT_FALSE(ComputeTraceSizeValid(0, (256 << 16) + 1));
}
