// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <cstddef>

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

// [Doruk-Aksoy] Each kind stops at its own limit, whatever the other's is.
TEST(LineMirror, APortalAndAMirrorEachStopAtTheirOwnLimit)
{
	EXPECT_TRUE(ComputeLineViewDrawn(true, 2, 0, 2));
	EXPECT_FALSE(ComputeLineViewDrawn(true, 3, 10, 2));
	EXPECT_TRUE(ComputeLineViewDrawn(false, 3, 3, 0));
	EXPECT_FALSE(ComputeLineViewDrawn(false, 4, 3, 16));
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

// [Doruk-Aksoy] A camera at the origin looking down +z, a map unit at depth 1 half the screen: clip x and y are the mesh's, w its depth.
static const float kLookDownZ[16] = { 1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 1,  0, 0, 0, 0 };
static const MirrorPictureRect kWholePass = { 0, 0, 1000, 800 };
static void Face(float (&c)[4][3], float x0, float x1, float y0, float y1, float z)
{
	const float at[4][3] = { { x0, y0, z }, { x0, y1, z }, { x1, y1, z }, { x1, y0, z } };
	for (int k = 0; k < 4; k++) for (int i = 0; i < 3; i++) c[k][i] = at[k][i];
}

// [Doruk-Aksoy] The face reads its picture flipped, so a mirror on the screen's right keeps the picture's left, or it would show texels never copied.
TEST(LineMirror, AMirrorKeepsTheFlippedTexelsItsFaceReads)
{
	float face[4][3];
	Face(face, 1.f, 1.5f, 0.f, 1.f, 2.f);
	const MirrorPictureRect r = ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, kWholePass, true);
	EXPECT_EQ(123, r.x0);
	EXPECT_EQ(252, r.x1);
	EXPECT_EQ(198, r.y0);
	EXPECT_EQ(402, r.y1);
	EXPECT_FALSE(r.Empty());
}

TEST(LineMirror, AMirrorPastTheScreensEdgeKeepsOnlyWhatIsOnIt)
{
	float face[4][3];
	Face(face, -9.f, 9.f, -9.f, 9.f, 2.f);
	const MirrorPictureRect all = ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, kWholePass, true);
	EXPECT_EQ(0, all.x0); EXPECT_EQ(1000, all.x1); EXPECT_EQ(0, all.y0); EXPECT_EQ(800, all.y1);
	Face(face, 5.f, 6.f, 0.f, 1.f, 2.f);
	EXPECT_TRUE(ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, kWholePass, true).Empty());
	Face(face, 0.f, 1.f, 5.f, 6.f, 2.f);
	EXPECT_TRUE(ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, kWholePass, true).Empty());
}

// [Doruk-Aksoy] Standing against a mirror puts one end behind the eye, where dividing by depth would fold it to the wrong side.
TEST(LineMirror, AMirrorReachingBehindTheEyeKeepsWhatIsInFrontOfIt)
{
	float face[4][3];
	Face(face, 0.5f, 0.5f, -1.f, 1.f, 1.f);
	face[2][2] = face[3][2] = -1.f;
	const MirrorPictureRect r = ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, kWholePass, true);
	EXPECT_EQ(0, r.x0); EXPECT_EQ(252, r.x1); EXPECT_EQ(0, r.y0); EXPECT_EQ(800, r.y1);
	for (int k = 0; k < 4; k++) face[k][2] = -1.f;
	EXPECT_TRUE(ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, kWholePass, true).Empty());
}

// [Doruk-Aksoy] A mirror in a reflection shows only where the reflecting mirror does, and one wholly outside it needs no picture.
TEST(LineMirror, AMirrorInAReflectionKeepsOnlyWhatThatReflectionShows)
{
	float face[4][3];
	Face(face, -9.f, 9.f, -9.f, 9.f, 2.f);
	const MirrorPictureRect r = ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, { 100, 50, 300, 200 }, true);
	EXPECT_EQ(700, r.x0); EXPECT_EQ(900, r.x1); EXPECT_EQ(50, r.y0); EXPECT_EQ(200, r.y1);
	Face(face, 1.f, 1.5f, 0.f, 1.f, 2.f);
	EXPECT_TRUE(ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, { 0, 0, 500, 800 }, true).Empty());
}

// [Doruk-Aksoy] A line portal's face reads its picture where it stands on screen, a mirror's across it.
TEST(LineMirror, APortalsPictureLiesWhereItsFaceDoes)
{
	float face[4][3];
	Face(face, 1.f, 1.5f, 0.f, 1.f, 2.f);
	const MirrorPictureRect mirror = ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, kWholePass, true);
	const MirrorPictureRect portal = ComputeMirrorPictureRect(kLookDownZ, face, 1000, 800, kWholePass, false);
	EXPECT_EQ(1000 - mirror.x1, portal.x0); EXPECT_EQ(1000 - mirror.x0, portal.x1);
	EXPECT_EQ(mirror.y0, portal.y0); EXPECT_EQ(mirror.y1, portal.y1);
}

// [Doruk-Aksoy] An edge counts both its ends whichever way it runs, or a shape whose edges are no loop would lose the corner none starts at.
TEST(LineMirror, AnEdgeReachesBothItsEndsWhicheverWayItRuns)
{
	const float ends[2][3] = { { 0.f, 0.f, 4.f }, { 1.f, 1.f, 2.f } };
	const int ways[2][1][2] = { { { 0, 1 } }, { { 1, 0 } } };
	for (int k = 0; k < 2; k++)
	{
		const MirrorPictureRect r = ComputeEdgesOnScreen(kLookDownZ, ends, ways[k], 1, 1000, 800);
		EXPECT_EQ(498, r.x0); EXPECT_EQ(752, r.x1); EXPECT_EQ(198, r.y0); EXPECT_EQ(402, r.y1);
	}
}

// [Doruk-Aksoy] SSNX MAP16 held 37 full-screen pictures, 591 MB at 1920x1080, for mirrors a few texels wide standing side by side.
TEST(LineMirror, SmallMirrorsShareAPictureThoughTheyMeetOnScreen)
{
	std::vector<std::vector<MirrorPictureRect> > taken;
	for (int i = 0; i < 37; i++) EXPECT_EQ(0, ComputeMirrorPicturePlace(taken, { 300 + i, 100, 400 + i, 200 }, 1000, 800).picture);
	ASSERT_EQ(1u, taken.size());
	ASSERT_EQ(37u, taken[0].size());
	// [Doruk-Aksoy] One over another would show in its neighbour's glass, and one past the edge could not be copied.
	for (size_t i = 0; i < taken[0].size(); i++)
	{
		const MirrorPictureRect a = taken[0][i];
		EXPECT_EQ(100, a.x1 - a.x0); EXPECT_EQ(100, a.y1 - a.y0);
		EXPECT_TRUE(a.x0 >= 0 && a.y0 >= 0 && a.x1 <= 1000 && a.y1 <= 800);
		for (size_t k = 0; k < i; k++)
		{
			const MirrorPictureRect b = taken[0][k];
			EXPECT_FALSE(a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1);
		}
	}
}

TEST(LineMirror, AMirrorWithNoRoomLeftTakesANewPicture)
{
	std::vector<std::vector<MirrorPictureRect> > taken;
	const MirrorPicturePlace first = ComputeMirrorPicturePlace(taken, { 200, 100, 800, 800 }, 1000, 800);
	EXPECT_EQ(0, first.picture); EXPECT_EQ(0, first.x); EXPECT_EQ(0, first.y);
	const MirrorPicturePlace second = ComputeMirrorPicturePlace(taken, { 200, 100, 800, 800 }, 1000, 800);
	EXPECT_EQ(1, second.picture); EXPECT_EQ(0, second.x); EXPECT_EQ(0, second.y);
	const MirrorPicturePlace beside = ComputeMirrorPicturePlace(taken, { 0, 0, 400, 100 }, 1000, 800);
	EXPECT_EQ(0, beside.picture); EXPECT_EQ(600, beside.x); EXPECT_EQ(0, beside.y);
	const MirrorPicturePlace under = ComputeMirrorPicturePlace(taken, { 0, 0, 1000, 100 }, 1000, 800);
	EXPECT_EQ(0, under.picture); EXPECT_EQ(0, under.x); EXPECT_EQ(700, under.y);
}

// [Doruk-Aksoy] fua_dg_dynstats adds these up, so a reflection drawn whole for a sliver of glass shows as a screen of its own.
TEST(LineMirror, APassCountsForTheShareOfItThatIsDrawn)
{
	EXPECT_FLOAT_EQ(0.25f, ComputePassShare({ 500, 400, 1000, 800 }, 1000, 800));
	EXPECT_FLOAT_EQ(1.f, ComputePassShare({ 0, 0, 0, 0 }, 1000, 800));
	EXPECT_FLOAT_EQ(1.f, ComputePassShare({ 0, 0, 10, 10 }, 0, 800));
	EXPECT_FLOAT_EQ(1.f, ComputePassShare({ 0, 0, 10, 10 }, 1000, 0));
}
