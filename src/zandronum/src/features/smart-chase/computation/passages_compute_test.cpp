// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/passages_compute.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

using namespace zx::smartchase;

namespace {

Passage Pair(int id, double x0, double y0, double x1, double y1, double radius = 56) { return Passage{ id, { x0, x1 }, { y0, y1 }, { 58, 58 }, radius }; }

double Off(const WayPoint &a, const WayPoint &b) { return std::hypot((double)(a.x - b.x), (double)(a.y - b.y)) / kUnit; }

Way Into(int id, int mouth, int side, int from, int to)
{
	return Way{ from, to, -1, { { 100, 200, 300 }, { 110, 210, 310 } }, { 400, 500, 600 }, 31, 64, 0, Hold(), Through{ id, mouth, side } };
}
Way Learnt() { return Way{ 1, 2, -1, { { 1, 2, 3 } }, { 4, 5, 6 }, 31, 64, 0, Hold(), Through() }; }

} // namespace

TEST(SmartChasePassages, PairsAreTakenInSixteenthsWhileThereIsRoom)
{
	std::vector<Passage> all = { Pair(0, 1, 2, 3, 4), Pair(7, 1.5, -2, 3, 4, 40) };
	const std::vector<Mouths> two = ComputeMouths(all);
	ASSERT_EQ(two.size(), 1u) << "no id is no pair";
	EXPECT_EQ(two[0].id, 7);
	EXPECT_EQ(two[0].at[0].x, 24);
	EXPECT_EQ(two[0].at[0].y, -32);
	EXPECT_EQ(two[0].at[1].z, 58 * kUnit);
	EXPECT_EQ(two[0].radius, 40 * kUnit);
	EXPECT_EQ(ComputeMouthsOf(two, 7), &two[0]);
	EXPECT_EQ(ComputeMouthsOf(two, 8), nullptr);
	for (int k = 0; k < 2 * kMostPassages; k++)
		all.push_back(Pair(100 + k, 0, 0, 0, 0));
	EXPECT_EQ(ComputeMouths(all).size(), (size_t)kMostPassages);
}

TEST(SmartChasePassages, EverySideIsAsFarFromTheMiddle)
{
	const Mouths pair = ComputeMouths({ Pair(1, 0, 0, 1000, 500) })[0];
	for (int side = 0; side < kSides; side++)
	{
		const WayPoint at = ComputeMouthSide(pair, 1, side, 80 * kUnit);
		EXPECT_NEAR(Off(at, pair.at[1]), 80, 0.1) << side;
		EXPECT_GT((at.x - pair.at[1].x) * kDirX[side] + (at.y - pair.at[1].y) * kDirY[side], 0) << side;
		EXPECT_EQ(at.z, 2 * kUnit);
	}
}

TEST(SmartChasePassages, TheStepsToAMouthEndInIt)
{
	for (double radius : { 24.0, 56.0, 57.3, 200.0 })
	{
		const Mouths pair = ComputeMouths({ Pair(1, 0, 0, 1000, 500, radius) })[0];
		for (int side = 0; side < kSides; side++)
		{
			const std::vector<WayPoint> path = ComputeMouthApproach(pair, 1, side, 24 * kUnit, 8 * kUnit);
			ASSERT_EQ(path.size(), 5u);
			EXPECT_NEAR(Off(path[0], pair.at[1]), radius + 24, 0.2);
			for (size_t k = 1; k < path.size(); k++)
				EXPECT_NEAR(Off(path[k - 1], path[k]), 8, 0.2);
			EXPECT_FALSE(ComputeInMouth(pair, 1, path[2], (int64_t)(2 * radius) * kUnit)) << side;
			EXPECT_TRUE(ComputeInMouth(pair, 1, path.back(), (int64_t)(2 * radius) * kUnit)) << side << " of " << radius;
		}
	}
	EXPECT_EQ(ComputeMouthApproach(ComputeMouths({ Pair(1, 0, 0, 1000, 500) })[0], 0, 0, -40 * kUnit, 8 * kUnit).size(), 1u) << "never none";
}

TEST(SmartChasePassages, AWalkerIsInAMouthByItsMiddle)
{
	const Mouths pair = ComputeMouths({ Pair(1, 0, 0, 1000, 500) })[0];
	EXPECT_TRUE(ComputeInMouth(pair, 0, WayPoint{ 55 * kUnit, 0, 0 }, 56 * kUnit));
	EXPECT_FALSE(ComputeInMouth(pair, 0, WayPoint{ 56 * kUnit, 0, 0 }, 56 * kUnit));
	EXPECT_FALSE(ComputeInMouth(pair, 0, WayPoint{ 40 * kUnit, 40 * kUnit, 0 }, 56 * kUnit)) << "past its round edge";
	EXPECT_FALSE(ComputeInMouth(pair, 1, WayPoint{ 0, 0, 0 }, 56 * kUnit));
	EXPECT_FALSE(ComputeInMouth(pair, 0, WayPoint{ 0, 0, 90 * kUnit }, 56 * kUnit)) << "over it";
	EXPECT_FALSE(ComputeInMouth(pair, 0, WayPoint{ 0, 0, -90 * kUnit }, 56 * kUnit)) << "under it";
}

TEST(SmartChasePassages, ItComesOutOnTheOppositeSideAsFarAlong)
{
	const Mouths pair = ComputeMouths({ Pair(1, 0, 0, 1000, 500) })[0];
	// [Doruk-Aksoy] Four units in from the west, so four units out to the east.
	const WayPoint east = ComputeMouthExit(pair, 0, 4, -52 * kUnit, 0);
	EXPECT_EQ(east.x, 1060 * kUnit);
	EXPECT_EQ(east.y, 500 * kUnit);
	EXPECT_EQ(east.z, 2 * kUnit);
	for (int k = 0; k < 40; k++)
	{
		const double turn = k * 0.157, deep = 20 + k % 30;
		const WayPoint in = { std::llround(1000 * kUnit + std::cos(turn) * deep * kUnit), std::llround(500 * kUnit + std::sin(turn) * deep * kUnit), 0 };
		const WayPoint out = ComputeMouthExit(pair, 1, 0, in.x, in.y);
		EXPECT_NEAR(Off(out, pair.at[0]), 2 * 56 - deep, 0.1);
		EXPECT_LT((double)out.x * (in.x - pair.at[1].x) + (double)out.y * (in.y - pair.at[1].y), 0);
	}
	const WayPoint middle = ComputeMouthExit(pair, 0, 4, 0, 0);
	EXPECT_EQ(middle.x, (1000 + 112) * kUnit) << "from its very middle by the side it came from";
	EXPECT_EQ(middle.y, 500 * kUnit);
}

TEST(SmartChasePassages, NewsIsACellOrAnotherPair)
{
	const std::vector<Mouths> was = ComputeMouths({ Pair(1, 0, 0, 1000, 0), Pair(2, 0, 500, 1000, 500) });
	auto news = [&was](const std::vector<Passage> &now) { return ComputeMouthNews(was, ComputeMouths(now)); };
	EXPECT_EQ(news({ Pair(2, 0, 500, 1000, 500), Pair(1, 0, 0, 1000, 0) }), kSameMouths);
	EXPECT_EQ(news({ Pair(1, 20, 20, 1000, 0), Pair(2, 0, 500, 1000, 500) }), kSameMouths);
	EXPECT_EQ(news({ Pair(1, 0, 0, 1000, 32), Pair(2, 0, 500, 1000, 500) }), kMovedMouths);
	EXPECT_EQ(news({ Pair(1, 0, 0, 1000, 300), Pair(2, 0, 500, 1000, 500) }), kOtherMouths) << "put elsewhere";
	EXPECT_EQ(news({ Pair(1, 0, 0, 1000, 0) }), kOtherMouths);
	EXPECT_EQ(news({ Pair(1, 0, 0, 1000, 0), Pair(3, 0, 500, 1000, 500) }), kOtherMouths);
	EXPECT_EQ(news({ Pair(1, 0, 0, 1000, 0, 60), Pair(2, 0, 500, 1000, 500) }), kOtherMouths);
	Passage lifted = Pair(1, 0, 0, 1000, 0);
	lifted.z[1] += 40;
	EXPECT_EQ(news({ lifted, Pair(2, 0, 500, 1000, 500) }), kMovedMouths);
}

TEST(SmartChasePassages, WaysGoAlongWithTheirMouths)
{
	const std::vector<Mouths> was = ComputeMouths({ Pair(1, 0, 0, 1000, 0), Pair(2, 0, 500, 1000, 500) }), now = ComputeMouths({ Pair(1, 1, 0, 1000, 2) });
	std::vector<Way> ways = { Learnt(), Into(1, 0, 3, 5, 6), Into(2, 0, 3, 7, 8), Into(1, 1, 3, 9, 10) };
	EXPECT_TRUE(ComputeWaysMoved(was, now, ways)) << "the second pair is gone";
	ASSERT_EQ(ways.size(), 3u);
	EXPECT_EQ(ways[0].path[0].x, 1) << "a learnt way stays";
	EXPECT_EQ(ways[1].path[0].x, 116);
	EXPECT_EQ(ways[1].path[1].y, 210);
	EXPECT_EQ(ways[1].land.y, 532);
	EXPECT_EQ(ways[2].path[1].y, 242);
	EXPECT_EQ(ways[2].land.x, 416);
	EXPECT_FALSE(ComputeWaysMoved(now, now, ways));
	EXPECT_TRUE(ComputeWaysMoved({}, now, ways)) << "a pair that was not there before";
	EXPECT_EQ(ways.size(), 1u);
}

TEST(SmartChasePassages, OnlyOtherWaysAreNewsToTheMaps)
{
	std::vector<Way> ways = { Learnt() };
	EXPECT_FALSE(ComputeWaysTaken(ways, {}));
	EXPECT_TRUE(ComputeWaysTaken(ways, { Into(1, 0, 3, 5, 6), Into(1, 1, 3, 9, 10) }));
	ASSERT_EQ(ways.size(), 3u);
	ways[1].hold.until = 77;
	Way again = Into(1, 0, 3, 5, 6);
	again.land.x = 999;
	EXPECT_FALSE(ComputeWaysTaken(ways, { Into(1, 1, 3, 9, 10), again })) << "the same cells";
	ASSERT_EQ(ways.size(), 3u);
	EXPECT_EQ(ways[2].hold.until, 77) << "its rest goes on";
	EXPECT_EQ(ways[2].land.x, 999);
	EXPECT_TRUE(ComputeWaysTaken(ways, { Into(1, 1, 3, 9, 10), Into(1, 0, 3, 5, 11) })) << "it ends in another cell";
	EXPECT_TRUE(ComputeWaysTaken(ways, { Into(1, 1, 3, 9, 10) })) << "a side was lost";
	EXPECT_TRUE(ComputeWaysTaken(ways, { Into(1, 1, 4, 9, 10) })) << "another side";
	EXPECT_EQ(ways.size(), 2u);
	EXPECT_EQ(ways[0].through.id, 0);
}
