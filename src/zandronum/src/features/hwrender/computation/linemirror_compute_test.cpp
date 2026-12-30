// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/hwrender/computation/linemirror_compute.h"

using namespace zx::hwrender;

// [rc4l] A mirror along y = 512 facing south (normal (0, -1), d -512): an eye 212 in front, facing it, sees from 212 behind it, facing back.
TEST(LineMirror, TheEyeIsReflectedAcrossThePlaneAndTurnedAround)
{
	float rx, ry;
	unsigned a;
	ASSERT_TRUE(ComputeMirrorEye(0.f, -1.f, -512.f, 192.f, 300.f, 0x40000000u, rx, ry, a));
	EXPECT_FLOAT_EQ(rx, 192.f);
	EXPECT_FLOAT_EQ(ry, 724.f);
	EXPECT_NEAR((double)a, (double)0xC0000000u, 2e5);   // [rc4l] north becomes south
	// [rc4l] Facing east along the mirror stays east.
	ASSERT_TRUE(ComputeMirrorEye(0.f, -1.f, -512.f, 192.f, 300.f, 0u, rx, ry, a));
	EXPECT_NEAR((double)a, 0.0, 2e5);
}

// [rc4l] An angle that comes out negative is wrapped into the circle, and an eye on or behind the plane sees nothing.
TEST(LineMirror, ANegativeTurnWrapsAndAnEyeBehindSeesNothing)
{
	float rx, ry;
	unsigned a;
	// [rc4l] A mirror facing east along x = 0: facing south-east (315 degrees) turns to -135, wrapped to south-west (225).
	ASSERT_TRUE(ComputeMirrorEye(1.f, 0.f, 0.f, 100.f, 0.f, 0xE0000000u, rx, ry, a));
	EXPECT_FLOAT_EQ(rx, -100.f);
	EXPECT_NEAR((double)a, (double)0xA0000000u, 2e5);
	EXPECT_FALSE(ComputeMirrorEye(1.f, 0.f, 0.f, -5.f, 0.f, 0u, rx, ry, a));
	EXPECT_FALSE(ComputeMirrorEye(1.f, 0.f, 0.f, 0.f, 0.f, 0u, rx, ry, a));
}

// [rc4l] GL draws mirrors to r_mirror_recursions deep and clears the next; with 0 even the first is cleared.
TEST(LineMirror, EachFaceRecordsItsNormalAndItsLine)
{
	float faces[2 * kMirrorFaceFloats] = {};
	faces[3] = 0.f; faces[4] = 0.f; faces[5] = -1.f;
	faces[kMirrorFaceFloats + 3] = 1.f; faces[kMirrorFaceFloats + 4] = 0.f; faces[kMirrorFaceFloats + 5] = 0.f;
	const int lines[2] = { 7, 12 };
	float out[2 * kMirrorPlaneFloats];
	ComputeMirrorPlaneRecords(faces, 2, lines, out);
	const float want[8] = { 0, 0, -1, 7, 1, 0, 0, 12 };
	for (int i = 0; i < 8; i++) EXPECT_FLOAT_EQ(want[i], out[i]) << i;
}

// [rc4l] A reflection inside a reflection names its view by the mirrors from the player out, so the path runs root first.
TEST(LineMirror, ThePathToANodeRunsFromTheRoot)
{
	const int parent[4] = { -1, 0, 1, 0 };
	std::vector<int> path(1, 9);
	ComputeRootPath(2, [&parent](int n) { return parent[n]; }, path);
	ASSERT_EQ(3u, path.size());
	EXPECT_EQ(0, path[0]); EXPECT_EQ(1, path[1]); EXPECT_EQ(2, path[2]);
	ComputeRootPath(-1, [&parent](int n) { return parent[n]; }, path);
	EXPECT_TRUE(path.empty());
}

TEST(LineMirror, MirrorsAreDrawnToTheirRecursionDepth)
{
	EXPECT_TRUE(ComputeMirrorLevelDrawn(1, 4));
	EXPECT_TRUE(ComputeMirrorLevelDrawn(4, 4));
	EXPECT_FALSE(ComputeMirrorLevelDrawn(5, 4));
	EXPECT_FALSE(ComputeMirrorLevelDrawn(1, 0));
}

// [Doruk-Aksoy] SSNX MAP16: 67 mirrors in walled-off rooms, all inside the frustum, each drew the world again at every level until memory ran out.
TEST(LineMirror, AMirrorBehindAWallTakesNoPicture)
{
	EXPECT_EQ(NestedMirror::kNone, ComputeNestedMirror(true, true, false, true));
	EXPECT_EQ(NestedMirror::kPicture, ComputeNestedMirror(true, true, true, true));
	EXPECT_EQ(NestedMirror::kPicture, ComputeNestedMirror(true, true, true, false));   // [Doruk-Aksoy] the walk is the authority once it ran
}

// [Doruk-Aksoy] SSNX MAP16's tower: its east mirror at x = 8760 reflects an eye west of its west mirror at x = 8376, which stood black before the whole reflection.
TEST(LineMirror, AWallBetweenTheGlassAndTheReflectedEyeIsLeftOut)
{
	EXPECT_TRUE(ComputeBehindMirror(1.f, 0.f, 8760.f, 8376.f, -3584.f, 8376.f, -3840.f));
	EXPECT_TRUE(ComputeBehindMirror(1.f, 0.f, 8760.f, 8760.f, 0.f, 8376.f, 0.f));   // [Doruk-Aksoy] touching the glass from behind
	EXPECT_FALSE(ComputeBehindMirror(1.f, 0.f, 8760.f, 9856.f, -3328.f, 9856.f, -3413.f));
	EXPECT_FALSE(ComputeBehindMirror(1.f, 0.f, 8760.f, 8376.f, 0.f, 9856.f, 0.f));   // [Doruk-Aksoy] crossing the plane
	EXPECT_FALSE(ComputeBehindMirror(1.f, 0.f, 8760.f, 9856.f, 0.f, 8376.f, 0.f));
}

TEST(LineMirror, AMirrorPastTheLastLevelOrWithNoWalkIsBlack)
{
	EXPECT_EQ(NestedMirror::kBlack, ComputeNestedMirror(false, true, false, true));
	EXPECT_EQ(NestedMirror::kNone, ComputeNestedMirror(false, true, false, false));
	EXPECT_EQ(NestedMirror::kBlack, ComputeNestedMirror(true, false, false, true));
	EXPECT_EQ(NestedMirror::kNone, ComputeNestedMirror(true, false, false, false));
}
