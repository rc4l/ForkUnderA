// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/heightsplit_compute.h"

#include <algorithm>
#include <vector>

using namespace zx::hwrender;

namespace {

const BlendEye kEye = { 0.f, 0.f, 100.f };

float DistSq(float x, float y, float z) { return x * x + y * y + (z - kEye.z) * (z - kEye.z); }

BlendSpan Plane(float h, float x1, float x2, float y1, float y2)
{
	BlendSpan s = { h, h, true };
	s.area = { x1, x2, y1, y2 };
	s.dist = DistSq((x1 + x2) / 2, (y1 + y2) / 2, h);
	return s;
}

BlendSpan Lined(float lo, float hi, float x1, float y1, float x2, float y2, bool wall)
{
	BlendSpan s = { lo, hi, wall, true };
	s.area = { std::min(x1, x2), std::max(x1, x2), std::min(y1, y2), std::max(y1, y2) };
	s.line = { x1, y1, x2, y2 };
	s.dist = DistSq((x1 + x2) / 2, (y1 + y2) / 2, (lo + hi) / 2);
	s.lined = true; s.wall = wall;
	return s;
}

bool Needs(const BlendSpan &plane, const BlendSpan &other, const BlendEye &eye = kEye)
{
	const BlendSpan spans[2] = { plane, other };
	const BlendView views[2] = { ComputeBlendView(plane, eye), ComputeBlendView(other, eye) };
	return ComputePlaneNeedsSplit(spans, views, 0, 1, eye);
}

// [Doruk-Aksoy] A glass block's top, 100 to 150 ahead of the eye, under its height.
const BlendSpan Top() { return Plane(50.f, 100.f, 150.f, -25.f, 25.f); }

}

TEST(HeightSplit, WhatStandsClearOfAPlaneGoesByDistance)
{
	EXPECT_FALSE(Needs(Top(), Lined(0.f, 90.f, 300.f, -20.f, 300.f, 20.f, false))) << "a tree behind it";
	EXPECT_FALSE(Needs(Top(), Lined(0.f, 90.f, 60.f, -20.f, 60.f, 20.f, false))) << "a tree before it";
	EXPECT_FALSE(Needs(Top(), Lined(0.f, 90.f, 120.f, 200.f, 120.f, 240.f, false))) << "a tree off to the side";
}

TEST(HeightSplit, ABlocksOwnWallsGoByTheSideOfThemItsTopIsOn)
{
	EXPECT_FALSE(Needs(Top(), Lined(0.f, 90.f, 100.f, -25.f, 100.f, 25.f, true))) << "the front";
	EXPECT_FALSE(Needs(Top(), Lined(0.f, 90.f, 150.f, -25.f, 150.f, 25.f, true))) << "the back";
	EXPECT_FALSE(Needs(Top(), Lined(0.f, 90.f, 100.f, 25.f, 150.f, 25.f, true))) << "a side";
}

TEST(HeightSplit, WhatStandsInAPlaneSplitsThePass)
{
	EXPECT_TRUE(Needs(Top(), Lined(0.f, 90.f, 125.f, -10.f, 125.f, 10.f, false)));
	EXPECT_TRUE(Needs(Top(), Lined(0.f, 90.f, 90.f, -40.f, 160.f, 40.f, true)));
	EXPECT_TRUE(Needs(Top(), Lined(0.f, 90.f, 125.f, 0.f, 125.f, 0.f, false))) << "a line of no length";
	BlendSpan mark = Lined(0.f, 90.f, 125.f, -10.f, 125.f, 10.f, false);
	mark.apart = true;
	EXPECT_FALSE(Needs(Top(), mark)) << "drawn in a stage of its own";
}

TEST(HeightSplit, AWidePlanesMiddleMayBeFartherThanWhatItHides)
{
	// [Doruk-Aksoy] The shelf's middle is 1000 off to the side, the tree behind its near end nearer than that.
	const BlendSpan shelf = Plane(50.f, 100.f, 150.f, -25.f, 2025.f);
	EXPECT_TRUE(Needs(shelf, Lined(0.f, 90.f, 300.f, -20.f, 300.f, 20.f, false)));
	EXPECT_TRUE(Needs(shelf, Lined(0.f, 90.f, 300.f, -20.f, 300.f, 20.f, true))) << "a wall that does not cover that middle";
	EXPECT_FALSE(Needs(shelf, Lined(60.f, 90.f, 300.f, -20.f, 300.f, 20.f, false))) << "over the plane, so never seen through it";
	EXPECT_FALSE(Needs(shelf, Lined(0.f, 90.f, 300.f, -20.f, 300.f, 2500.f, true))) << "a wall that covers it places it";
	// [Doruk-Aksoy] And a far wall before the near end of a plane, its middle nearer than the wall's.
	BlendSpan low = Lined(0.f, 90.f, 95.f, -20.f, 95.f, 20.f, false);
	low.dist = 1e6f;
	EXPECT_TRUE(Needs(Top(), low));
	low.hi = 40.f;
	EXPECT_FALSE(Needs(Top(), low)) << "under the plane and before it, so never in front of it";
}

TEST(HeightSplit, PlanesAreSplitOnlyWhenTheirMiddlesAreMisleading)
{
	EXPECT_FALSE(Needs(Top(), Plane(50.f, 110.f, 140.f, -5.f, 5.f))) << "level with it";
	EXPECT_FALSE(Needs(Top(), Plane(0.f, 100.f, 150.f, -25.f, 25.f))) << "its own underside";
	EXPECT_FALSE(Needs(Top(), Plane(200.f, 100.f, 150.f, -25.f, 25.f))) << "a ceiling over the eye";
	EXPECT_FALSE(Needs(Top(), Plane(20.f, 150.f, 200.f, -25.f, 25.f))) << "a lower one beyond";
	BlendSpan pool = Plane(0.f, 30.f, 200.f, -500.f, 500.f);
	pool.dist = 1.f;
	EXPECT_TRUE(Needs(pool, Top()));
	EXPECT_FALSE(Needs(Top(), pool)) << "one of the two heights is enough";
}

TEST(HeightSplit, ACornersTopLiesOnOneSideOfTheWallAcrossItsSquare)
{
	// [Doruk-Aksoy] The half of the block nearer the eye, whose slanted wall runs from corner to corner of its square.
	const BlendSpan wall = Lined(0.f, 90.f, 100.f, 25.f, 150.f, -25.f, true);
	EXPECT_TRUE(Needs(Top(), wall)) << "its square alone is crossed";
	const float corners[3][4] = { { 100.f, 50.f, -25.f, 0.f }, { 150.f, 50.f, -25.f, 0.f }, { 100.f, 50.f, 25.f, 0.f } };
	BlendSpan half = Top();
	half.corners = corners[0]; half.cornerCount = 3; half.stride = 4;
	EXPECT_EQ(1, ComputeNearerOfPlane(half, wall, kEye));
	half.dist = 1.f;
	EXPECT_FALSE(Needs(half, wall));
}

TEST(HeightSplit, AnEyeUnderAPlaneTurnsItRound)
{
	const BlendEye under = { 0.f, 0.f, 10.f };
	BlendSpan lamp = Lined(60.f, 90.f, 300.f, -20.f, 300.f, 20.f, false), pit = Lined(0.f, 40.f, 300.f, -20.f, 300.f, 20.f, false);
	lamp.dist = pit.dist = 1.f;
	EXPECT_TRUE(Needs(Top(), lamp, under));
	EXPECT_FALSE(Needs(Top(), pit, under));
}

TEST(HeightSplit, TheNearerIsFoundFromEverySide)
{
	const BlendSpan plane = Plane(0.f, -10.f, 10.f, -10.f, 10.f);
	const BlendSpan east = Lined(0, 1, 20, -5, 20, 5, false), west = Lined(0, 1, -20, -5, -20, 5, false), north = Lined(0, 1, -5, 20, 5, 20, false),
		south = Lined(0, 1, -5, -20, 5, -20, false), slant = Lined(0, 1, 0, 25, 25, 0, false), turned = Lined(0, 1, 25, 0, 0, 25, false);
	EXPECT_EQ(1, ComputeNearerOfPlane(plane, east, { -50, 0, 0 }));
	EXPECT_EQ(-1, ComputeNearerOfPlane(plane, east, { 50, 0, 0 }));
	EXPECT_EQ(1, ComputeNearerOfPlane(plane, west, { 50, 0, 0 }));
	EXPECT_EQ(-1, ComputeNearerOfPlane(plane, west, { -50, 0, 0 }));
	EXPECT_EQ(1, ComputeNearerOfPlane(plane, north, { 0, -50, 0 }));
	EXPECT_EQ(-1, ComputeNearerOfPlane(plane, south, { 0, -50, 0 }));
	for (const BlendSpan &s : { slant, turned })
	{
		EXPECT_EQ(1, ComputeNearerOfPlane(plane, s, { -50, -50, 0 }));
		EXPECT_EQ(-1, ComputeNearerOfPlane(plane, s, { 50, 50, 0 }));
	}
	EXPECT_EQ(0, ComputeNearerOfPlane(plane, Lined(0, 1, 0, 15, 15, 0, false), { 50, 50, 0 }));
}

TEST(HeightSplit, AViewTooWideOrTooCloseMeetsEverything)
{
	EXPECT_TRUE(ComputeBlendView(Plane(0.f, -10.f, 10.f, -10.f, 10.f), kEye).all) << "over it";
	EXPECT_TRUE(ComputeBlendView(Lined(0.f, 90.f, 5.f, -100.f, 5.f, 100.f, true), kEye).all) << "close against it";
	EXPECT_TRUE(ComputeBlendView(Lined(0.f, 90.f, 0.5f, 0.f, 50.f, 0.f, true), kEye).all) << "at its end";
	EXPECT_TRUE(ComputeBlendView(Lined(0.f, 90.f, -5.f, 1.f, 100.f, 1.f, true), kEye).all) << "beside it";
	const BlendView ahead = ComputeBlendView(Top(), kEye), side = ComputeBlendView(Plane(0.f, 0.f, 20.f, 200.f, 220.f), kEye), next = ComputeBlendView(Plane(0.f, 100.f, 150.f, 25.f, 75.f), kEye);
	EXPECT_FALSE(ahead.all);
	EXPECT_TRUE(ComputeViewsMeet(ahead, ahead));
	EXPECT_FALSE(ComputeViewsMeet(ahead, side));
	EXPECT_FALSE(ComputeViewsMeet(side, ahead));
	EXPECT_FALSE(ComputeViewsMeet(ComputeBlendView(Plane(0.f, 100.f, 150.f, 50.f, 75.f), kEye), ComputeBlendView(Plane(0.f, 100.f, 150.f, -75.f, -50.f), kEye)));
	EXPECT_TRUE(ComputeViewsMeet(ahead, next)) << "blocks side by side hide a little of each other";
}

TEST(HeightSplit, AHeightSplitsOnceAnyPlaneAtItDoesOrTheLookingRunsOut)
{
	const BlendSpan spans[4] = { Top(), Plane(50.f, 200.f, 250.f, -25.f, 25.f), Lined(0.f, 90.f, 225.f, -10.f, 225.f, 10.f, false), Plane(50.f, -10.f, 10.f, -10.f, 10.f) };
	BlendView views[4];
	for (int i = 0; i < 4; i++) views[i] = ComputeBlendView(spans[i], kEye);
	size_t pairs = 100;
	EXPECT_FALSE(ComputeHeightSplits(spans, views, 3, { 0 }, kEye, pairs));
	EXPECT_EQ(97u, pairs);
	EXPECT_TRUE(ComputeHeightSplits(spans, views, 3, { 0, 1 }, kEye, pairs));
	EXPECT_TRUE(ComputeHeightSplits(spans, views, 4, { 3 }, kEye, pairs)) << "the eye over the plane";
	pairs = 2;
	EXPECT_TRUE(ComputeHeightSplits(spans, views, 3, { 0 }, kEye, pairs));
}
