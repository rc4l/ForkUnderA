// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: viewpoints_compute_test.cpp
//
// Description: Tests for viewpoints_compute: what an eye is given to see from, in what order and
// how many, and which view point an actor or an event is judged from.
//
//-----------------------------------------------------------------------------

#include "viewpoints_compute.h"
#include <gtest/gtest.h>

#include <math.h>
#include <vector>

using namespace zx::netsnapshot;
using namespace zx::portaltable;

static const DWORD kEast = 0u, kNorth = 0x40000000u, kWest = 0x80000000u, kSouth = 0xC0000000u;

// [Kaori-Chani] A line facing `side` at (x, y), 128 wide about it, its front that way.
static PortalLineEnds vt_Facing(DWORD side, double x, double y)
{
	if (side == kSouth) { const PortalLineEnds e = { x - 64, y, x + 64, y }; return e; }
	if (side == kNorth) { const PortalLineEnds e = { x + 64, y, x - 64, y }; return e; }
	if (side == kEast) { const PortalLineEnds e = { x, y - 64, x, y + 64 }; return e; }
	const PortalLineEnds e = { x, y + 64, x, y - 64 };
	return e;
}

static SnapViewDoor vt_Portal(const PortalLineEnds& line, const PortalLineEnds& to)
{
	SnapViewDoor d;
	d.bMirror = false;
	d.line = line;
	d.to = to;
	d.move = ComputePortalMove(line, to, false, 0);
	return d;
}

static SnapViewDoor vt_Mirror(const PortalLineEnds& line)
{
	SnapViewDoor d = vt_Portal(line, line);
	d.bMirror = true;
	return d;
}

// [Kaori-Chani] A map under test and the views it gives an eye, by the server's limits unless set.
struct ViewTest
{
	std::vector<SnapViewDoor> doors;
	std::vector<SnapViewStack> stacks;
	std::vector<SnapViewSky> skies;
	std::vector<SnapViewCamera> cameras;
	SnapViewLimits limits = { 16, 4096, SNAP_VIEW_DEPTH, SNAP_VIEW_DEPTH, SNAP_VIEW_STACKS };
	SnapView views[SNAP_VIEWS_MAX];
	unsigned int count = 0;

	unsigned int Run(double x, double y, DWORD angle)
	{
		const SnapViewMap map = { doors.data(), (unsigned int)doors.size(), stacks.data(),
			(unsigned int)stacks.size(), skies.data(), (unsigned int)skies.size(),
			cameras.data(), (unsigned int)cameras.size() };
		count = ComputeViews(ComputeEyeView(x, y, 41, angle), map, limits, views);
		return count;
	}
};

// [Kaori-Chani] A place's square distance from the nearest of two views.
static long long vt_NearSq(const ViewTest& t, long long x, long long y)
{
	long long sq = 0;
	ComputeNearestView(t.views, 2, x, y, sq);
	return sq;
}

static void vt_At(const SnapView& v, double x, double y, DWORD angle)
{
	EXPECT_NEAR(v.x, x, 0.01);
	EXPECT_NEAR(v.y, y, 0.01);
	EXPECT_LT(abs((int)(v.angle - angle)), 1 << 20);
}

// [Kaori-Chani] A map with nothing to see through gives the eye alone, and so does a cap of 1.
TEST(ViewPointsCompute, TheEyeAlone)
{
	ViewTest t;
	EXPECT_EQ(t.Run(10.5, -3.25, kNorth), 1u);
	vt_At(t.views[0], 10.5, -3.25, kNorth);
	EXPECT_EQ(t.views[0].ux, 10);
	EXPECT_EQ(t.views[0].uy, -4);
	EXPECT_NEAR(t.views[0].sinA, 1.0, 1e-9);
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 0, 500), vt_Facing(kNorth, 9000, 0)));
	t.limits.cap = 1;
	EXPECT_EQ(t.Run(0, 0, kNorth), 1u);
}

// [Kaori-Chani] A portal gives the moved eye, 300 behind the far line as it is 300 before the near.
TEST(ViewPointsCompute, APortalMovesTheEye)
{
	ViewTest t;
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 0, 300), vt_Facing(kNorth, 9000, 0)));
	ASSERT_EQ(t.Run(0, 0, kNorth), 2u);
	vt_At(t.views[1], 9000, -300, kNorth);
	EXPECT_EQ(t.views[1].kind, SNAP_VIEW_PORTAL);
	EXPECT_EQ(t.views[1].level, 1);
	EXPECT_DOUBLE_EQ(t.views[1].key, 300);
	// [Kaori-Chani] Only what is in front of the far line counts, whatever stands behind it.
	EXPECT_TRUE(ComputeViewShows(t.views[1], 9000, 50));
	EXPECT_FALSE(ComputeViewShows(t.views[1], 9000, -50));
	EXPECT_TRUE(ComputeViewShows(t.views[0], 9000, -50));
	// [Kaori-Chani] 700 past the line is 1000 seen through it, and as far as it ever was behind it.
	EXPECT_EQ(vt_NearSq(t, 9000, 700), 1000LL * 1000);
	EXPECT_EQ(vt_NearSq(t, 9000, -100), 9000LL * 9000 + 100 * 100);
	EXPECT_NEAR(ComputeNearestViewDist(t.views, 2, 9000, 700, 41), 1000, 0.01);
	EXPECT_NEAR(ComputeNearestViewDist(t.views, 2, 9000, -100, 41), hypot(9000, 100), 0.01);
}

// [Kaori-Chani] From its back, or past the reach, one adds nothing.
TEST(ViewPointsCompute, FromBehindOrTooFarAddsNone)
{
	ViewTest t;
	t.doors.push_back(vt_Portal(vt_Facing(kNorth, 0, 300), vt_Facing(kNorth, 9000, 0)));
	EXPECT_EQ(t.Run(0, 0, kNorth), 1u);
	t.doors[0] = vt_Portal(vt_Facing(kSouth, 0, 5000), vt_Facing(kNorth, 9000, 0));
	EXPECT_EQ(t.Run(0, 0, kNorth), 1u);
	EXPECT_EQ(t.Run(0, 1000, kNorth), 2u);
}

// [Kaori-Chani] Five portals in a row, the second turning a quarter: four are followed, each moving
// on from the last, and none leads back.
TEST(ViewPointsCompute, AChainIsFollowedFourDeep)
{
	ViewTest t;
	for (int i = 0; i < 5; ++i)
	{
		const double x = i * 10000.0;
		const DWORD side = (i == 2) ? kEast : kNorth;
		if (i > 0)
			t.doors.push_back(vt_Portal(vt_Facing(kSouth, x - 10000, 400),
				vt_Facing(side, x, 0)));
	}
	// [Kaori-Chani] The third room is entered by its west side, so its way on is to the east.
	t.doors[2] = vt_Portal(vt_Facing(kWest, 20400, 0), vt_Facing(kNorth, 30000, 0));
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 40000, 400), vt_Facing(kNorth, 50000, 0)));
	ASSERT_EQ(t.Run(0, 100, kNorth), 5u);
	vt_At(t.views[1], 10000, -300, kNorth);
	vt_At(t.views[2], 20000 - 700, 0, kEast);
	vt_At(t.views[3], 30000, -1100, kNorth);
	vt_At(t.views[4], 40000, -1500, kNorth);
	EXPECT_EQ(t.views[4].level, 4);
	t.limits.portalDepth = 5;
	EXPECT_EQ(t.Run(0, 100, kNorth), 6u);
	t.limits.portalDepth = 2;
	EXPECT_EQ(t.Run(0, 100, kNorth), 3u);
}

// [Kaori-Chani] A mirror 200 ahead puts the eye 200 behind it facing back, and shows only what is
// before it; from its back it shows nothing.
TEST(ViewPointsCompute, AMirrorTurnsTheEyeBack)
{
	ViewTest t;
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 9000, 200)));
	ASSERT_EQ(t.Run(9000, 0, kNorth), 2u);
	vt_At(t.views[1], 9000, 400, kSouth);
	EXPECT_EQ(t.views[1].kind, SNAP_VIEW_MIRROR);
	EXPECT_TRUE(ComputeViewShows(t.views[1], 9000, -1500));
	EXPECT_FALSE(ComputeViewShows(t.views[1], 9000, 300));
	EXPECT_EQ(t.Run(9000, 300, kNorth), 1u);
	t.limits.mirrorDepth = 0;
	EXPECT_EQ(t.Run(9000, 0, kNorth), 1u);
}

// [Kaori-Chani] Two mirrors facing each other go four deep, and a portal seen in a mirror is the
// second level, each kind stopping at its own depth.
TEST(ViewPointsCompute, MirrorsAndPortalsCountTogether)
{
	ViewTest t;
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 0, 100)));
	t.doors.push_back(vt_Mirror(vt_Facing(kNorth, 0, -100)));
	EXPECT_EQ(t.Run(0, 0, kNorth), 9u);
	for (unsigned int i = 1; i < t.count; ++i)
		EXPECT_GE(t.views[i].key, t.views[i - 1].key);
	t.doors[1] = vt_Portal(vt_Facing(kNorth, 0, -100), vt_Facing(kNorth, 9000, 0));
	t.limits.mirrorDepth = 1;
	ASSERT_EQ(t.Run(0, 0, kNorth), 4u);
	EXPECT_EQ(t.views[3].kind, SNAP_VIEW_PORTAL);
	EXPECT_EQ(t.views[3].level, 2);
	t.limits.portalDepth = 1;
	EXPECT_EQ(t.Run(0, 0, kNorth), 3u);
}

// [Kaori-Chani] A door wholly behind the line a view looks through isn't seen by it.
TEST(ViewPointsCompute, WhatIsBehindTheFarLineIsNotFollowed)
{
	ViewTest t;
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 0, 300), vt_Facing(kNorth, 9000, 0)));
	// [Kaori-Chani] 100 south of the far line, facing the moved eye 300 south of it.
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 9000, -100), vt_Facing(kNorth, 20000, 0)));
	EXPECT_EQ(t.Run(0, 0, kNorth), 2u);
	t.doors[1] = vt_Portal(vt_Facing(kSouth, 9000, 100), vt_Facing(kNorth, 20000, 0));
	EXPECT_EQ(t.Run(0, 0, kNorth), 3u);
}

// [Kaori-Chani] A wide portal of many lines is one view point, but two leading apart are two.
TEST(ViewPointsCompute, OneWidePortalIsOneViewPoint)
{
	ViewTest t;
	for (int i = 0; i < 20; ++i)
		t.doors.push_back(vt_Portal(vt_Facing(kSouth, i * 128.0, 300),
			vt_Facing(kNorth, 9000 + i * 128.0, 0)));
	EXPECT_EQ(t.Run(0, 0, kNorth), 2u);
	t.doors.push_back(vt_Mirror(vt_Facing(kEast, -100, 0)));
	EXPECT_GT(t.Run(0, 0, kNorth), 2u);
}

// [Kaori-Chani] Past the cap the nearest stay, in order.
TEST(ViewPointsCompute, TheCapKeepsTheNearest)
{
	ViewTest t;
	for (int i = 0; i < 100; ++i)
		t.doors.push_back(vt_Portal(vt_Facing(kSouth, 0, 2000 - i * 10),
			vt_Facing(kNorth, 10000 + i * 1000.0, 0)));
	t.limits.cap = 5;
	ASSERT_EQ(t.Run(0, 0, kNorth), 5u);
	for (int i = 1; i < 5; ++i)
		EXPECT_DOUBLE_EQ(t.views[i].key, 1010 + (i - 1) * 10);
	t.limits.cap = 1000;
	EXPECT_EQ(t.Run(0, 0, kNorth), (unsigned int)SNAP_VIEWS_MAX);
}

// [Kaori-Chani] A stack moves the eye by its offset, shows all about it, and shows on through
// others on its own plane four deep, but no portal; one shown only past the reach adds none.
TEST(ViewPointsCompute, StacksFollowTheirOwnPlane)
{
	ViewTest t;
	const SnapViewBox here = { -100, -100, 100, 100 }, there = { 8900, -100, 9100, 100 };
	const SnapViewBox far = { 5000, 0, 5100, 100 };
	const SnapViewStack down = { 9000, 0, 0, &here, 1 }, on = { 9000, 0, 0, &there, 1 };
	t.stacks = { down, on };
	ASSERT_EQ(t.Run(0, 0, kNorth), 3u);
	vt_At(t.views[1], 9000, 0, kNorth);
	vt_At(t.views[2], 18000, 0, kNorth);
	EXPECT_EQ(t.views[2].kind, SNAP_VIEW_STACK);
	EXPECT_TRUE(ComputeViewShows(t.views[1], 9000, -5000));
	// [Kaori-Chani] Two slots for one stack are one view point.
	t.stacks.push_back(down);
	EXPECT_EQ(t.Run(0, 0, kNorth), 3u);
	t.stacks.pop_back();
	t.stacks[1].plane = 2;
	EXPECT_EQ(t.Run(0, 0, kNorth), 3u);
	t.stacks[1].plane = 1;
	EXPECT_EQ(t.Run(0, 0, kNorth), 2u);
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 9000, 100)));
	EXPECT_EQ(t.Run(0, 0, kNorth), 2u);
	t.stacks[0].boxes = &far;
	EXPECT_EQ(t.Run(0, 0, kNorth), 1u);
}

// [Kaori-Chani] A mirror or a portal shows the stacks before it, the line it is seen through moved
// with the eye, and none that is all behind that line.
TEST(ViewPointsCompute, AStackSeenThroughADoorIsFollowed)
{
	ViewTest t;
	const SnapViewBox before = { -100, -900, 100, -700 }, behind = { -100, 300, 100, 500 };
	t.stacks.push_back({ 9000, 50, 1, &before, 1 });
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 0, 200)));
	ASSERT_EQ(t.Run(0, 0, kNorth), 4u);
	EXPECT_EQ(t.views[1].kind, SNAP_VIEW_MIRROR);
	vt_At(t.views[2], 9000, 50, kNorth);
	vt_At(t.views[3], 9000, 450, kSouth);
	EXPECT_EQ(t.views[3].kind, SNAP_VIEW_STACK);
	EXPECT_EQ(t.views[3].level, 2);
	EXPECT_DOUBLE_EQ(t.views[3].key, 1100);
	EXPECT_TRUE(ComputeViewShows(t.views[3], 9000, 240));
	EXPECT_FALSE(ComputeViewShows(t.views[3], 9000, 260));
	t.stacks[0].boxes = &behind;
	EXPECT_EQ(t.Run(0, 0, kNorth), 3u);
	t.doors[0] = vt_Portal(vt_Facing(kSouth, 0, 300), vt_Facing(kNorth, 20000, 0));
	const SnapViewBox room = { 19900, 0, 20100, 500 };
	t.stacks[0].boxes = &room;
	ASSERT_EQ(t.Run(0, 0, kNorth), 3u);
	vt_At(t.views[2], 29000, -250, kNorth);
}

// [Kaori-Chani] A stack in a skybox's room shows from its viewpoint, near for nothing more than the
// skybox is, on either plane with no mirror or portal on the map, and in a mirror in that room.
TEST(ViewPointsCompute, AStackInASkyboxIsFollowed)
{
	ViewTest t;
	const SnapViewBox room = { 19900, -100, 20100, 100 };
	t.skies.push_back({ 20000, 0, 128, 0, NULL, 0 });
	t.stacks.push_back({ 7000, 0, 1, &room, 1 });
	t.stacks.push_back({ -7000, 0, 0, &room, 1 });
	ASSERT_EQ(t.Run(0, 0, kNorth), 4u);
	vt_At(t.views[2], 27000, 0, kNorth);
	vt_At(t.views[3], 13000, 0, kNorth);
	EXPECT_EQ(t.views[2].kind, SNAP_VIEW_STACK);
	EXPECT_EQ(t.views[2].level, 2);
	EXPECT_DOUBLE_EQ(t.views[2].nearest, SNAP_VIEW_SKYNEAR);
	t.limits.stackDepth = 1;
	EXPECT_EQ(t.Run(0, 0, kNorth), 2u);
	t.limits.stackDepth = SNAP_VIEW_STACKS;
	t.stacks.pop_back();
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 20000, 200)));
	ASSERT_EQ(t.Run(0, 0, kNorth), 5u);
	vt_At(t.views[4], 27000, 400, kSouth);
}

// [Kaori-Chani] A skybox is its viewpoint's place turned with the eye, at any distance, and what it
// shows counts as no nearer than the second ring.
TEST(ViewPointsCompute, ASkyboxAtAnyDistance)
{
	ViewTest t;
	const SnapViewBox far = { 50000, 0, 50100, 100 };
	const SnapViewSky sky = { 9000, 500, 128, kNorth, &far, 1 };
	t.skies = { sky };
	ASSERT_EQ(t.Run(0, 0, kNorth), 2u);
	vt_At(t.views[1], 9000, 500, kWest);
	EXPECT_EQ(t.views[1].kind, SNAP_VIEW_SKY);
	EXPECT_EQ(vt_NearSq(t, 9010, 500), 512LL * 512);
	EXPECT_DOUBLE_EQ(ComputeNearestViewDist(t.views, 2, 9010, 500, 128), 512);
	EXPECT_EQ(vt_NearSq(t, 9000, 1500), 1000LL * 1000);
}

// [Kaori-Chani] Past the cap skyboxes go in by the nearest sector showing each, with the portals.
TEST(ViewPointsCompute, SkyboxesShareTheCap)
{
	ViewTest t;
	const SnapViewBox boxes[3] = { { -50, -50, 50, 50 }, { 2000, 0, 2100, 100 },
		{ 400, 0, 500, 100 } };
	for (int i = 0; i < 3; ++i)
	{
		const SnapViewSky sky = { 9000 + i * 1000.0, 0, 128, 0, &boxes[i], 1 };
		t.skies.push_back(sky);
	}
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 0, 300), vt_Facing(kNorth, 30000, 0)));
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 0, 900), vt_Facing(kNorth, 40000, 0)));
	EXPECT_EQ(t.Run(0, 0, kNorth), 6u);
	t.limits.cap = 4;
	ASSERT_EQ(t.Run(0, 0, kNorth), 4u);
	vt_At(t.views[1], 30000, -300, kNorth);
	vt_At(t.views[2], 9000, 0, kNorth);
	vt_At(t.views[3], 11000, 0, kNorth);
	// [Kaori-Chani] With only skyboxes the farthest are dropped, and with a near portal the skies.
	t.doors.clear();
	t.limits.cap = 2;
	ASSERT_EQ(t.Run(0, 0, kNorth), 2u);
	vt_At(t.views[1], 9000, 0, kNorth);
	t.skies.erase(t.skies.begin());
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 0, 100), vt_Facing(kNorth, 30000, 0)));
	ASSERT_EQ(t.Run(0, 0, kNorth), 2u);
	EXPECT_EQ(t.views[1].kind, SNAP_VIEW_PORTAL);
}

// [Kaori-Chani] A mirror shows a skybox turned as its reflection is, beside the eye's own view of
// it, and one a portal turns likewise; one turned as the eye already sees it adds none.
TEST(ViewPointsCompute, ASkyboxSeenThroughADoorTurnsWithIt)
{
	ViewTest t;
	t.skies.push_back({ 20000, 500, 128, kNorth, NULL, 0 });
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 0, 200)));
	ASSERT_EQ(t.Run(0, 0, kNorth), 4u);
	vt_At(t.views[2], 20000, 500, kWest);
	EXPECT_EQ(t.views[2].level, 1);
	vt_At(t.views[3], 20000, 500, kEast);
	EXPECT_EQ(t.views[3].kind, SNAP_VIEW_SKY);
	EXPECT_EQ(t.views[3].level, 2);
	EXPECT_EQ(t.views[3].sky, 0);
	EXPECT_DOUBLE_EQ(t.views[3].nearest, SNAP_VIEW_SKYNEAR);
	EXPECT_EQ(t.Run(0, 0, kEast), 3u);
	t.doors[0] = vt_Portal(vt_Facing(kSouth, 0, 300), vt_Facing(kEast, 9000, 0));
	ASSERT_EQ(t.Run(0, 0, kNorth), 4u);
	vt_At(t.views[3], 20000, 500, kNorth);
	t.doors[0] = vt_Portal(vt_Facing(kSouth, 0, 300), vt_Facing(kNorth, 9000, 0));
	EXPECT_EQ(t.Run(0, 0, kNorth), 3u);
}

// [Kaori-Chani] A mirror standing in a skybox reflects its view, near for nothing more than the
// skybox is, and shows neither that skybox again nor a portal, as the renderer draws none there.
TEST(ViewPointsCompute, AMirrorInASkyboxIsFollowed)
{
	ViewTest t;
	t.skies.push_back({ 20000, 0, 128, 0, NULL, 0 });
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 20000, 200)));
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 20000, 100), vt_Facing(kNorth, 40000, 0)));
	ASSERT_EQ(t.Run(0, 0, kNorth), 3u);
	vt_At(t.views[2], 20000, 400, kSouth);
	EXPECT_EQ(t.views[2].kind, SNAP_VIEW_MIRROR);
	EXPECT_EQ(t.views[2].level, 2);
	EXPECT_DOUBLE_EQ(t.views[2].nearest, SNAP_VIEW_SKYNEAR);
	EXPECT_DOUBLE_EQ(t.views[2].key, 200);
	EXPECT_TRUE(ComputeViewShows(t.views[2], 20000, -1500));
	EXPECT_FALSE(ComputeViewShows(t.views[2], 20000, 300));
	// [Kaori-Chani] The skybox is a step of the depth, so one mirror deep reaches none in it.
	t.limits.mirrorDepth = 1;
	EXPECT_EQ(t.Run(0, 0, kNorth), 2u);
	// [Kaori-Chani] A second skybox shows in the first's mirror, as that isn't the one it is in.
	t.limits.mirrorDepth = 2;
	t.skies.push_back({ 60000, 0, 128, 0, NULL, 0 });
	ASSERT_EQ(t.Run(0, 0, kNorth), 5u);
	vt_At(t.views[4], 60000, 0, kSouth);
	EXPECT_EQ(t.views[4].level, 3);
}

// [Kaori-Chani] Two mirrors facing each other in a skybox stop at the depth, the skybox one step.
TEST(ViewPointsCompute, MirrorsInASkyboxStopAtTheDepth)
{
	ViewTest t;
	t.skies.push_back({ 20000, 0, 128, 0, NULL, 0 });
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 20000, 100)));
	t.doors.push_back(vt_Mirror(vt_Facing(kNorth, 20000, -100)));
	EXPECT_EQ(t.Run(0, 0, kNorth), 2u + 2 * (SNAP_VIEW_DEPTH - 1));
	for (unsigned int i = 2; i < t.count; ++i)
		EXPECT_LE(t.views[i].level, SNAP_VIEW_DEPTH);
}

// [Kaori-Chani] They take only what all else leaves, so none that was in the list is pushed out.
TEST(ViewPointsCompute, WhatSkyboxesLeadToTakesTheRoomLeft)
{
	ViewTest t;
	t.skies.push_back({ 20000, 0, 128, 0, NULL, 0 });
	t.cameras.push_back({ 50000, 0, 64, kEast, 90 });
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 0, 200)));
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 20000, 200)));
	const BYTE kinds[4] = { SNAP_VIEW_EYE, SNAP_VIEW_MIRROR, SNAP_VIEW_SKY, SNAP_VIEW_CAMERA };
	for (unsigned int cap = 2; cap <= 6; ++cap)
	{
		t.limits.cap = cap;
		ASSERT_EQ(t.Run(0, 0, kNorth), cap);
		for (unsigned int i = 0; (i < cap) && (i < 4); ++i)
			EXPECT_EQ(t.views[i].kind, kinds[i]) << "of " << cap << " at " << i;
	}
	// [Kaori-Chani] The mirror in the skybox stands before both views of it.
	t.limits.cap = 16;
	EXPECT_EQ(t.Run(0, 0, kNorth), 7u);
}

// [Kaori-Chani] A camera comes after all else, shows only what is in its own view and a margin past
// it, follows no portal, and is dropped first at the cap.
TEST(ViewPointsCompute, ACameraComesLast)
{
	ViewTest t;
	t.cameras.push_back({ 9000, 0, 64, kEast, 90 });
	t.cameras.push_back({ 20000, 0, 64, kWest, 360 });
	t.doors.push_back(vt_Portal(vt_Facing(kSouth, 0, 300), vt_Facing(kNorth, 30000, 0)));
	t.doors.push_back(vt_Mirror(vt_Facing(kWest, 9500, 0)));
	ASSERT_EQ(t.Run(0, 0, kNorth), 4u);
	EXPECT_EQ(t.views[1].kind, SNAP_VIEW_PORTAL);
	EXPECT_EQ(t.views[2].kind, SNAP_VIEW_CAMERA);
	vt_At(t.views[2], 9000, 0, kEast);
	EXPECT_TRUE(ComputeViewShows(t.views[2], 9500, 0));
	EXPECT_TRUE(ComputeViewShows(t.views[2], 9100, 200));
	EXPECT_FALSE(ComputeViewShows(t.views[2], 9000, 200));
	EXPECT_FALSE(ComputeViewShows(t.views[2], 8900, 0));
	EXPECT_TRUE(ComputeViewShows(t.views[3], 20500, 0));
	t.limits.cap = 3;
	ASSERT_EQ(t.Run(0, 0, kNorth), 3u);
	EXPECT_EQ(t.views[2].kind, SNAP_VIEW_CAMERA);
	t.limits.cap = 2;
	ASSERT_EQ(t.Run(0, 0, kNorth), 2u);
	EXPECT_EQ(t.views[1].kind, SNAP_VIEW_PORTAL);
}

// [Kaori-Chani] The best view is one that has the place in its cone and the cull, however near a
// view that has it at its back, and the eye keeps a tie.
TEST(ViewPointsCompute, TheViewThatSuitsBest)
{
	const double cone = cos(100.0 * 3.14159265358979 / 180.0);
	ViewTest t;
	t.doors.push_back(vt_Mirror(vt_Facing(kSouth, 0, 300)));
	ASSERT_EQ(t.Run(0, 0, kNorth), 2u);
	// [Kaori-Chani] 1,500 behind the eye: out of its cone, 2,100 from the reflected one and in it.
	EXPECT_EQ(ComputeBestView(t.views, 2, 0, -1500, 4096, cone), 1u);
	// [Kaori-Chani] Ahead of the eye before the mirror, both see it and the eye is nearer.
	EXPECT_EQ(ComputeBestView(t.views, 2, 0, 200, 4096, cone), 0u);
	// [Kaori-Chani] Behind the mirror only the eye can.
	EXPECT_EQ(ComputeBestView(t.views, 2, 0, 500, 4096, cone), 0u);
	// [Kaori-Chani] Behind the eye and past the cull from the mirror, the cull is the better.
	EXPECT_EQ(ComputeBestView(t.views, 2, 0, -4000, 4096, cone), 1u);
	EXPECT_EQ(ComputeBestView(t.views, 1, 0, -4000, 4096, cone), 0u);
	// [Kaori-Chani] One ring: the nearer; two alike: the eye.
	SnapView two[2] = { ComputeEyeView(0, 0, 0, kEast), ComputeEyeView(100, 0, 0, kEast) };
	EXPECT_EQ(ComputeBestView(two, 2, 300, 0, 4096, cone), 1u);
	two[1] = two[0];
	EXPECT_EQ(ComputeBestView(two, 2, 300, 0, 4096, cone), 0u);
}

TEST(ViewPointsCompute, Distances)
{
	const PortalLineEnds line = { 0, 0, 100, 0 }, point = { 5, 5, 5, 5 };
	EXPECT_DOUBLE_EQ(ComputeSegmentDist(line, 50, 30), 30);
	EXPECT_DOUBLE_EQ(ComputeSegmentDist(line, -30, 40), 50);
	EXPECT_DOUBLE_EQ(ComputeSegmentDist(line, 130, -40), 50);
	EXPECT_DOUBLE_EQ(ComputeSegmentDist(point, 8, 9), 5);
	const SnapViewBox box = { 0, 0, 100, 100 };
	EXPECT_DOUBLE_EQ(ComputeBoxDist(box, 50, 50), 0);
	EXPECT_DOUBLE_EQ(ComputeBoxDist(box, -30, -40), 50);
	EXPECT_DOUBLE_EQ(ComputeBoxDist(box, 130, 140), 50);
}
