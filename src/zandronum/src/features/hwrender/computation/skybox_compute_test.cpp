// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include <cmath>

#include "features/hwrender/computation/skybox_compute.h"

using namespace zx::hwrender;

namespace {

// [rc4l] One box's geometry, filled by ComputeSkyBoxGeometry.
struct Box
{
	SkyBoxCorner corners[kSkyBoxMaxCorners];
	SkyBoxRun runs[kSkyBoxMaxRuns];
	int cornerCount = 0, runCount = 0;
	Box(bool sixFace, bool flipTop, float stretch) { runCount = ComputeSkyBoxGeometry(sixFace, flipTop, stretch, corners, &cornerCount, runs); }
};

void ExpectCorner(const SkyBoxCorner &c, float x, float y, float z, float u, float v)
{
	EXPECT_FLOAT_EQ(x, c.x); EXPECT_FLOAT_EQ(y, c.y); EXPECT_FLOAT_EQ(z, c.z);
	EXPECT_FLOAT_EQ(u, c.u); EXPECT_FLOAT_EQ(v, c.v);
}

} // namespace

TEST(SkyBoxGeometry, SixFacesDrawFourWallsThenTopAndBottomEachFromItsOwnFace)
{
	const Box b(true, false, 1.f);
	ASSERT_EQ(6, b.runCount);
	EXPECT_EQ(kSkyBoxMaxCorners, b.cornerCount);
	for (int i = 0; i < 6; i++)
	{
		EXPECT_EQ(i, b.runs[i].face);
		EXPECT_EQ(i * 6, b.runs[i].first);
		EXPECT_EQ(6, b.runs[i].count);
	}
}

TEST(SkyBoxGeometry, ThreeFacesWrapTheFirstAroundAllFourWallsInQuarters)
{
	const Box b(false, false, 1.f);
	ASSERT_EQ(3, b.runCount);
	EXPECT_EQ(0, b.runs[0].face); EXPECT_EQ(0, b.runs[0].first); EXPECT_EQ(24, b.runs[0].count);
	EXPECT_EQ(1, b.runs[1].face); EXPECT_EQ(24, b.runs[1].first);
	EXPECT_EQ(2, b.runs[2].face); EXPECT_EQ(30, b.runs[2].first);
	// [rc4l] Wall f's left corners sit at U f/4 and its right ones at (f+1)/4.
	for (int f = 0; f < 4; f++)
	{
		EXPECT_FLOAT_EQ(f * 0.25f, b.corners[f * 6 + 0].u);
		EXPECT_FLOAT_EQ(f * 0.25f + 0.25f, b.corners[f * 6 + 1].u);
	}
}

TEST(SkyBoxGeometry, NorthWallIsRenderBoxsStripSplitIntoTwoTriangles)
{
	const Box b(true, false, 1.f);
	// [rc4l] UZDoom's hw_skydome.cpp north face, ptr[10..13], drawn as (0,1,2) and (2,1,3).
	ExpectCorner(b.corners[0], 128.f, 128.f, -128.f, 0.f, 0.f);
	ExpectCorner(b.corners[1], -128.f, 128.f, -128.f, 1.f, 0.f);
	ExpectCorner(b.corners[2], 128.f, -128.f, -128.f, 0.f, 1.f);
	ExpectCorner(b.corners[3], 128.f, -128.f, -128.f, 0.f, 1.f);
	ExpectCorner(b.corners[4], -128.f, 128.f, -128.f, 1.f, 0.f);
	ExpectCorner(b.corners[5], -128.f, -128.f, -128.f, 1.f, 1.f);
}

TEST(SkyBoxGeometry, HeightsUndoTheMapsPixelStretchSoTheCubeStaysTrue)
{
	const Box b(true, false, 1.2f);
	for (int i = 0; i < b.cornerCount; i++)
	{
		EXPECT_FLOAT_EQ(128.f / 1.2f, std::fabs(b.corners[i].y)) << "corner " << i;
		EXPECT_FLOAT_EQ(128.f, std::fabs(b.corners[i].x)) << "corner " << i;
		EXPECT_FLOAT_EQ(128.f, std::fabs(b.corners[i].z)) << "corner " << i;
	}
}

TEST(SkyBoxGeometry, NoStretchGivenKeepsTheCubeUnscaled)
{
	const Box zero(true, false, 0.f), negative(false, false, -1.f);
	for (int i = 0; i < zero.cornerCount; i++) EXPECT_FLOAT_EQ(128.f, std::fabs(zero.corners[i].y));
	for (int i = 0; i < negative.cornerCount; i++) EXPECT_FLOAT_EQ(128.f, std::fabs(negative.corners[i].y));
}

TEST(SkyBoxGeometry, FlipTopTurnsTheTopFacesVAndLeavesTheBottomAlone)
{
	const Box plain(true, false, 1.f), flipped(true, true, 1.f);
	const int top = plain.runs[4].first, bottom = plain.runs[5].first;
	for (int i = 0; i < 6; i++)
	{
		EXPECT_FLOAT_EQ(1.f - plain.corners[top + i].v, flipped.corners[top + i].v) << "top corner " << i;
		EXPECT_FLOAT_EQ(plain.corners[top + i].u, flipped.corners[top + i].u) << "top corner " << i;
		EXPECT_FLOAT_EQ(plain.corners[bottom + i].v, flipped.corners[bottom + i].v) << "bottom corner " << i;
	}
	// [rc4l] Unflipped, the top's north edge (z -128) takes V 0, as RenderBox's FaceStart(5) has it.
	ExpectCorner(plain.corners[top], 128.f, 128.f, -128.f, 0.f, 0.f);
	ExpectCorner(plain.corners[bottom], 128.f, -128.f, -128.f, 0.f, 0.f);
}
