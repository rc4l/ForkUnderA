// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/wallpush_compute.h"

#include <cmath>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::leveledit;

namespace {

// [Doruk-Aksoy] A wall going north at x, its front to the east, that was at `from`.
MovedWall North(double from, double to)
{
	return MovedWall{ Segment{ { from, 0 }, { from, 100 } }, Segment{ { to, 0 }, { to, 100 } } };
}

// [Doruk-Aksoy] Bodies in a room whose far wall is at x = end.
class Room : public PushWorld
{
public:
	std::vector<Body> bodies;
	double end = 1000;

	Body At(int body) const override { return bodies[body]; }
	bool Fits(int body, const Point &at) const override { return at.x + bodies[body].radius <= end; }
	std::vector<int> InWay(int body, const Point &at) const override
	{
		std::vector<int> found;
		for (size_t i = 0; i < bodies.size(); i++)
		{
			const double reach = bodies[i].radius + bodies[body].radius;
			if (int(i) != body && std::fabs(bodies[i].at.x - at.x) < reach && std::fabs(bodies[i].at.y - at.y) < reach)
				found.push_back(int(i));
		}
		return found;
	}
	void Put(int body, const Point &at) override { bodies[body].at = at; }
};

TEST(WallPush, GoesJustClearOfTheWallOnTheSideItWas)
{
	const Point ahead = ComputeWayOut(Body{ { 30, 50 }, 16 }, North(10, 20));
	EXPECT_NEAR(ahead.x, 6 + kPushGap, 1e-9);
	EXPECT_NEAR(ahead.y, 0, 1e-9);
	EXPECT_NEAR(ComputeWayOut(Body{ { 30, 50 }, 16 }, North(10, 60)).x, 46 + kPushGap, 1e-9) << "passed right over it";
	EXPECT_NEAR(ComputeWayOut(Body{ { 30, 50 }, 16 }, North(50, 40)).x, -6 - kPushGap, 1e-9) << "from the other side";
	EXPECT_NEAR(ComputeWayOut(Body{ { 10, 50 }, 16 }, North(10, 5)).x, -21 - kPushGap, 1e-9) << "stood on it: on where it goes";
}

TEST(WallPush, LeavesAloneWhatTheWallDoesNotReach)
{
	for (const Body &b : { Body{ { 40, 50 }, 16 }, Body{ { 30, 130 }, 16 }, Body{ { 30, -30 }, 16 } })
	{
		const Point way = ComputeWayOut(b, North(10, 20));
		EXPECT_EQ(way.x, 0);
		EXPECT_EQ(way.y, 0);
	}
	const MovedWall none = { Segment{ { 0, 0 }, { 0, 0 } }, Segment{ { 0, 0 }, { 0, 0 } } };
	EXPECT_EQ(ComputeWayOut(Body{ { 0, 0 }, 16 }, none).x, 0);
	// [Doruk-Aksoy] Past the wall's end its box still meets it, on the side of where the wall is now.
	EXPECT_GT(ComputeWayOut(Body{ { 30, 108 }, 16 }, North(10, 20)).x, 0);
	EXPECT_LT(ComputeWayOut(Body{ { 15, 108 }, 16 }, North(10, 20)).x, 0);
}

TEST(WallPush, ASlantedWallPushesASquareByItsCorner)
{
	const double part = std::sqrt(0.5);
	const MovedWall slope = { Segment{ { 0, 0 }, { 100, 100 } }, Segment{ { 0, 10 }, { 100, 110 } } };
	const Point way = ComputeWayOut(Body{ { 50, 80 }, 16 }, slope);
	EXPECT_NEAR(std::hypot(way.x, way.y), 32 * part + kPushGap - 20 * part, 1e-9);
	EXPECT_NEAR(way.x, -way.y, 1e-9);
	EXPECT_GT(way.y, 0);
}

TEST(WallPush, ComesClearOfACornersBothWalls)
{
	const MovedWall below = { Segment{ { 200, 0 }, { 0, 0 } }, Segment{ { 200, 8 }, { 0, 8 } } };
	const Point at = ComputeClearOf(Body{ { 20, 20 }, 16 }, { North(0, 10), below });
	EXPECT_NEAR(at.x, 26 + kPushGap, 1e-9);
	EXPECT_NEAR(at.y, 24 + kPushGap, 1e-9);
	EXPECT_EQ(ComputeClearOf(Body{ { 90, 90 }, 16 }, { North(0, 10) }).x, 90);
	// [Doruk-Aksoy] Between two walls nearer each other than it is wide no place is clear, which ends all the same.
	ComputeClearOf(Body{ { 20, 50 }, 16 }, { North(0, 10), MovedWall{ North(40, 30).was, North(40, 30).now } });
}

TEST(WallPush, WhatIsAheadGoesOnAlongThePush)
{
	const Body mover = { { 0, 0 }, 16 };
	const Point on = ComputePushedOn(mover, Body{ { 24, 6 }, 16 }, Point{ 3, 0 });
	EXPECT_NEAR(on.x, 32 + kPushGap, 1e-9);
	EXPECT_NEAR(on.y, 6, 1e-9);
	const Point slant = ComputePushedOn(mover, Body{ { -24, -20 }, 16 }, Point{ -1, -1 });
	EXPECT_NEAR(slant.x, -32 - kPushGap, 1e-9);
	EXPECT_NEAR(slant.y, -28 - kPushGap, 1e-9);
	// [Doruk-Aksoy] Beside or behind it, out past the nearest edge.
	EXPECT_NEAR(ComputePushedOn(mover, Body{ { -24, 6 }, 16 }, Point{ 3, 0 }).x, -32 - kPushGap, 1e-9);
	EXPECT_NEAR(ComputePushedOn(mover, Body{ { 24, 6 }, 16 }, Point{ 0, 0 }).x, 32 + kPushGap, 1e-9);
	EXPECT_NEAR(ComputePushedOn(mover, Body{ { -4, 20 }, 16 }, Point{ 3, 0 }).y, 32 + kPushGap, 1e-9);
	EXPECT_NEAR(ComputePushedOn(mover, Body{ { -4, -20 }, 16 }, Point{ 3, 0 }).y, -32 - kPushGap, 1e-9);
	// [Doruk-Aksoy] One it was pushed past goes on ahead of it, not back behind.
	EXPECT_NEAR(ComputePushedOn(mover, Body{ { 6, 0 }, 16 }, Point{ -48, 0 }).x, -32 - kPushGap, 1e-9);
}

TEST(WallPush, ARowMovesUpTogetherUntilItMeetsTheWall)
{
	Room room;
	for (int i = 0; i < 4; i++)
		room.bodies.push_back(Body{ { 16.0 + 32 * i, 0 }, 16 });
	EXPECT_TRUE(ComputePush(room, 0, Point{ 26, 0 }));
	for (int i = 0; i < 4; i++)
		EXPECT_NEAR(room.bodies[i].at.x, 26 + (32 + kPushGap) * i, 1e-9);
	room.end = room.bodies[3].at.x + 16;
	EXPECT_FALSE(ComputePush(room, 0, Point{ 30, 0 }));
	EXPECT_EQ(room.bodies[0].at.x, 26) << "there is no room for the last";
}

TEST(WallPush, NeverRunsInACircle)
{
	// [Doruk-Aksoy] The second goes back into the first, which is already on its way.
	class Ring : public Room
	{
		std::vector<int> InWay(int body, const Point &) const override { return { 1 - body }; }
	} ring;
	ring.bodies = { Body{ { 0, 0 }, 16 }, Body{ { 20, 0 }, 16 } };
	EXPECT_FALSE(ComputePush(ring, 0, Point{ 4, 0 }));
	class Endless : public Room
	{
		Body At(int body) const override { return Body{ { body * 32.0, 0 }, 16 }; }
		bool Fits(int, const Point &) const override { return true; }
		std::vector<int> InWay(int body, const Point &) const override { return { body + 1 }; }
	} endless;
	EXPECT_FALSE(ComputePush(endless, 0, Point{ 4, 0 }));
}

} // namespace
