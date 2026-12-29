// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <vector>

#include "features/hwrender/computation/wallorder_compute.h"

using namespace zx::hwrender;

namespace {

struct Vert { float x, y, z; };

WallLine Line(float x1, float y1, float x2, float y2)
{
	WallLine w;
	w.x1 = x1; w.y1 = y1; w.x2 = x2; w.y2 = y2;
	w.upright = true;
	return w;
}

WallOrderItem Sprite(float x, float y, int run = 0, float reach = 0.f) { return { x, y, NULL, false, run, 0.f, reach, 0.f, 0.f }; }
// [Doruk-Aksoy] A sprite standing from one end of its line to the other.
WallOrderItem Standing(float x1, float y1, float x2, float y2, int run = 0)
{
	const float ex = (x2 - x1) / 2, ey = (y2 - y1) / 2;
	return { (x1 + x2) / 2, (y1 + y2) / 2, NULL, false, run, 0.f, std::hypot(ex, ey), ex, ey };
}
WallOrderItem Wall(const WallLine &w, int run = 0)
{
	return { (w.x1 + w.x2) / 2, (w.y1 + w.y2) / 2, &w, false, run, 0.f, 0.5f * std::hypot(w.x2 - w.x1, w.y2 - w.y1), 0.f, 0.f };
}

// [Doruk-Aksoy] The order of items as listed, each put just high enough over the eye that its distance keeps it there, and the pieces cut of them.
std::vector<unsigned> Order(std::vector<WallOrderItem> items, float eyeX, float eyeY, std::vector<WallPiece> &pieces, size_t limit = 100)
{
	for (size_t i = items.size(); i-- > 0; )
	{
		const float dx = items[i].x - eyeX, dy = items[i].y - eyeY, least = i + 1 < items.size() ? items[i + 1].dist : 0.f;
		items[i].dist = std::max(least, dx * dx + dy * dy);
	}
	std::vector<unsigned> order;
	WallOrderScratch scratch;
	ComputeWallOrder(items, eyeX, eyeY, limit, order, pieces, scratch);
	return order;
}

std::vector<unsigned> Order(const std::vector<WallOrderItem> &items, float eyeX, float eyeY)
{
	std::vector<WallPiece> pieces;
	const std::vector<unsigned> order = Order(items, eyeX, eyeY, pieces);
	EXPECT_TRUE(pieces.empty());
	return order;
}

void ExpectPiece(const WallPiece &p, unsigned item, float from, float to)
{
	EXPECT_EQ(item, p.item);
	EXPECT_NEAR(from, p.from, 1e-5f);
	EXPECT_NEAR(to, p.to, 1e-5f);
}

typedef std::vector<unsigned> Indices;

} // namespace

TEST(WallOrder, AnUprightQuadIsALine)
{
	const Vert quad[6] = { { 0, 0, 0 }, { 0, 599, 0 }, { 30, 599, 40 }, { 0, 0, 0 }, { 30, 599, 40 }, { 30, 0, 40 } };
	const WallLine w = ComputeWallLine(quad, 6);
	ASSERT_TRUE(w.upright);
	EXPECT_NEAR(0.0, ComputeWallSide(w, 0, 0), 1e-9);
	EXPECT_NEAR(0.0, ComputeWallSide(w, 30, 40), 1e-9);
	EXPECT_NEAR(5.0, std::max(ComputeWallSide(w, 4, -3), ComputeWallSide(w, -4, 3)), 1e-6);
}

TEST(WallOrder, FlatsPointsAndPairsAreNotLines)
{
	const Vert flat[4] = { { 0, 8, 0 }, { 64, 8, 0 }, { 64, 8, 64 }, { 0, 8, 64 } };
	const Vert pole[3] = { { 5, 0, 5 }, { 5, 9, 5 }, { 5, 4, 5 } };
	EXPECT_FALSE(ComputeWallLine(flat, 4).upright);
	EXPECT_FALSE(ComputeWallLine(pole, 3).upright);
	EXPECT_FALSE(ComputeWallLine(flat, 2).upright);
}

TEST(WallOrder, AWallOfNoLengthHasNoSides)
{
	EXPECT_EQ(0.0, ComputeWallSide(Line(3, 3, 3, 3), 10, 20));
}

// [Doruk-Aksoy] SSNX MAP01's waterfall from the south: the wall's centre is 300 up and so sorts beyond a corpse lying behind its foot, which was painted over the water.
TEST(WallOrder, WhatLiesBehindAWallGoesFirstHoweverNear)
{
	const WallLine water = Line(-128, -112, 128, -112);
	const std::vector<WallOrderItem> items = { Wall(water), Sprite(0, 16), Sprite(0, -224) };
	EXPECT_EQ((Indices{ 1, 0, 2 }), Order(items, 0, -330));
}

// [Doruk-Aksoy] And one before the wall's far end, farther than its centre, goes after it.
TEST(WallOrder, WhatStandsBeforeAWallGoesLastHoweverFar)
{
	const WallLine glass = Line(0, 0, 1000, 0);
	const std::vector<WallOrderItem> items = { Sprite(900, -2), Wall(glass), Sprite(20, 30) };
	EXPECT_EQ((Indices{ 2, 1, 0 }), Order(items, 0, -40));
	// [Doruk-Aksoy] Seen from the other side the two change places, whichever way the line runs.
	EXPECT_EQ((Indices{ 0, 1, 2 }), Order(items, 0, 40));
	const WallLine back = Line(1000, 0, 0, 0);
	EXPECT_EQ((Indices{ 2, 1, 0 }), Order({ Sprite(900, -2), Wall(back), Sprite(20, 30) }, 0, -40));
}

TEST(WallOrder, TheRestKeepsItsOrder)
{
	const WallLine glass = Line(0, 0, 100, 0);
	const std::vector<WallOrderItem> items = { Sprite(10, 50), Sprite(20, -5), Sprite(30, 40), Wall(glass), Sprite(40, -6), Sprite(50, 30) };
	EXPECT_EQ((Indices{ 0, 2, 5, 3, 1, 4 }), Order(items, 50, -90));
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Sprite(1, 1), Sprite(2, 2) }, 0, 0));
	EXPECT_TRUE(Order({}, 0, 0).empty());
	EXPECT_EQ((Indices{ 0 }), Order({ Wall(glass) }, 0, -9));
}

// [Doruk-Aksoy] Several sprites pulled ahead of a wall together stay farthest first among themselves, pieces of cut ones too.
TEST(WallOrder, WhatIsPulledAheadStaysBackToFront)
{
	const WallLine glass = Line(0, 0, 100, 0), front = Line(0, -20, 100, -20);
	EXPECT_EQ((Indices{ 1, 2, 3, 0 }), Order({ Wall(glass), Sprite(40, 60), Sprite(50, 40), Sprite(60, 20) }, 50, -90));
	// [Doruk-Aksoy] The front pane goes before the first draw and so brings all three with it.
	EXPECT_EQ((Indices{ 2, 3, 4, 1, 0 }), Order({ Sprite(50, -40), Wall(front), Sprite(40, 60), Sprite(50, 40), Sprite(60, 20) }, 50, -90));
	std::vector<WallPiece> pieces;
	EXPECT_EQ((Indices{ 1, 5, 3, 0, 4 }), Order({ Wall(glass), Sprite(40, 60), Standing(20, -10, 60, 30), Sprite(60, 20) }, 50, -90, pieces));
}

// [Doruk-Aksoy] A run is a layer of the translucent planes, which nothing leaves.
TEST(WallOrder, RunsAreNotCrossed)
{
	const WallLine glass = Line(0, 0, 100, 0);
	const std::vector<WallOrderItem> items = { Wall(glass, 2), Sprite(50, 40, 2), Sprite(50, 30, 0), Wall(glass, 0), Sprite(50, 20, 0) };
	EXPECT_EQ((Indices{ 1, 0, 2, 4, 3 }), Order(items, 50, -90));
}

TEST(WallOrder, AWeaponStaysOverEveryWall)
{
	const WallLine glass = Line(0, 0, 100, 0);
	WallOrderItem gun = Sprite(50, 40);
	gun.overlay = true;
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Wall(glass), gun }, 50, -90));
	// [Doruk-Aksoy] Once and last, even listed before a wall it stands beyond.
	EXPECT_EQ((Indices{ 1, 2, 0 }), Order({ gun, Wall(glass), Sprite(50, -20) }, 50, -90));
}

// [Doruk-Aksoy] A sprite standing in a wall's line goes after the wall covering it, and the wall beside that one stays.
TEST(WallOrder, WhatIsOnTheLineFollowsItsWalls)
{
	const WallLine left = Line(0, 0, 100, 0), right = Line(100, 0, 200, 0);
	const std::vector<WallOrderItem> items = { Sprite(150, 0), Wall(left), Wall(right), Sprite(150, 60) };
	EXPECT_EQ((Indices{ 3, 2, 0, 1 }), Order(items, 50, -90));
	// [Doruk-Aksoy] Two walls overlapping along one line have no order of their own.
	const WallLine over = Line(50, 0, 150, 0);
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Wall(left), Wall(over) }, 50, -90));
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Wall(over), Wall(left) }, 50, -90));
}

// [Doruk-Aksoy] A wall seen edge on divides nothing and keeps its place.
TEST(WallOrder, AWallEdgeOnDividesNothing)
{
	const WallLine glass = Line(0, 0, 100, 0);
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Wall(glass), Sprite(50, 40) }, -50, 0));
}

// [Doruk-Aksoy] A pool inside a windowed room: the window's line leaves the pool whole while the pool's side would cut the window, so the window divides them.
TEST(WallOrder, TheWallCrossingTheFewestDivides)
{
	const WallLine window = Line(-600, 500, 600, 500), front = Line(-100, -100, 100, -100), side = Line(100, -100, 100, 100);
	const std::vector<WallOrderItem> items = { Wall(front), Wall(side), Wall(window), Sprite(0, 0), Sprite(0, 550) };
	const Indices order = Order(items, 300, -300);
	auto at = [&](unsigned i) { return std::find(order.begin(), order.end(), i) - order.begin(); };
	EXPECT_LT(at(4), at(2));
	EXPECT_LT(at(2), at(3));
	EXPECT_LT(at(3), at(0));
	EXPECT_LT(at(3), at(1));
}

// [Doruk-Aksoy] Two walls crossing like an X go by their centres, each side of the other.
TEST(WallOrder, CrossingWallsGoByTheirCentres)
{
	const WallLine a = Line(-100, 0, 100, 0), b = Line(0, -20, 0, 100), c = Line(0, -100, 0, 20);
	EXPECT_EQ((Indices{ 1, 0 }), Order({ Wall(a), Wall(b) }, 60, -90));
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Wall(a), Wall(c) }, 60, -90));
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Wall(c), Wall(a) }, 60, -90));
}

// [Doruk-Aksoy] Panes one behind another with a sprite between each two come out back to front, more of them than are tried as a root, from a list in any order.
TEST(WallOrder, ManyPanesComeOutBackToFront)
{
	const int n = 40;
	std::vector<WallLine> panes;
	for (int i = 0; i < n; i++) panes.push_back(Line(0, 10.f * i, 500, 10.f * i));
	std::vector<WallOrderItem> items;
	for (int k = 0; k < n; k++)
	{
		const int i = (k * 7) % n;
		items.push_back(Wall(panes[i]));
		items.push_back(Sprite(30.f + i, 10.f * i + 5.f));
	}
	const Indices order = Order(items, 250, -50);
	ASSERT_EQ(items.size(), order.size());
	for (size_t i = 1; i < order.size(); i++) EXPECT_GT(items[order[i - 1]].y, items[order[i]].y) << i;
}

// [Doruk-Aksoy] A corner off the line on either side makes no wall.
TEST(WallOrder, ABentPieceIsNotALine)
{
	const Vert left[3] = { { 0, 0, 0 }, { 100, 0, 0 }, { 50, 0, 2 } }, right[3] = { { 0, 0, 0 }, { 100, 0, 0 }, { 50, 0, -2 } };
	EXPECT_FALSE(ComputeWallLine(left, 3).upright);
	EXPECT_FALSE(ComputeWallLine(right, 3).upright);
}

// [Doruk-Aksoy] A draw a wall neither covers nor is covered by stays where distance has it, though it is on the far side of the wall's line.
TEST(WallOrder, WhatAWallDoesNotCoverStays)
{
	const WallLine glass = Line(0, 0, 100, 0);
	EXPECT_EQ((Indices{ 0, 1, 2 }), Order({ Wall(glass), Sprite(900, 40), Sprite(-900, 40) }, 50, -90));
}

// [Doruk-Aksoy] A sprite reaching in past a wall's end goes by whether it is nearer than that end, not by the wall's line.
TEST(WallOrder, ASpriteReachingPastAnEndGoesByTheEnd)
{
	const WallLine glass = Line(0, 0, 100, 0);
	for (const float x : { -10.f, 110.f })
	{
		EXPECT_EQ((Indices{ 1, 0 }), Order({ Wall(glass), Sprite(x, 40, 0, 40) }, 50, -90)) << x;
		EXPECT_EQ((Indices{ 1, 0 }), Order({ Sprite(x, -20, 0, 40), Wall(glass) }, 50, -90)) << x;
	}
}

// [Doruk-Aksoy] A draw pulled ahead brings what must stay before it: the near sprite needs the front pane, which needs the sprite listed between them and the back pane's far side.
TEST(WallOrder, APulledDrawBringsWhatGoesBeforeIt)
{
	const WallLine front = Line(0, 0, 400, 0), back = Line(0, 100, 400, 100);
	const std::vector<WallOrderItem> items = { Sprite(370, -10), Sprite(200, 50), Wall(back), Wall(front), Sprite(210, 150) };
	EXPECT_EQ((Indices{ 4, 2, 1, 3, 0 }), Order(items, 200, -90));
}

// [Doruk-Aksoy] Four walls round the eye, each past the next one's end, go before one another in a ring, which is broken rather than followed for ever.
TEST(WallOrder, ARingOfWallsIsBroken)
{
	const WallLine a = Line(-100, 50, 60, 50), b = Line(50, 100, 50, -60), c = Line(100, -50, -60, -50), d = Line(-50, -100, -50, 60);
	Indices order = Order({ Wall(a), Wall(b), Wall(c), Wall(d) }, 0, 0);
	std::sort(order.begin(), order.end());
	EXPECT_EQ((Indices{ 0, 1, 2, 3 }), order);
}

// [Doruk-Aksoy] Pools of four walls with sprites thrown among them, seen from many places: every sprite a wall covers comes before it and every one covering it after, the rest of the list barely stirred.
TEST(WallOrder, EveryCoveredPairOfAHallOfPoolsIsRight)
{
	std::mt19937 random(7);
	const auto within = [&](float lo, float hi) { return lo + (hi - lo) * (float)(random() % 10000) / 10000.f; };
	int ringed = 0;
	for (int round = 0; round < 100; round++)
	{
		std::vector<WallLine> lines;
		for (int i = 0; i < 6; i++)
			for (int j = 0; j < 6; j++)
			{
				const float x = 400.f * i, y = 400.f * j, w = within(40, 300), h = within(40, 300);
				lines.push_back(Line(x, y, x + w, y)); lines.push_back(Line(x + w, y, x + w, y + h));
				lines.push_back(Line(x + w, y + h, x, y + h)); lines.push_back(Line(x, y + h, x, y));
			}
		const float eyeX = within(-200, 2400), eyeY = within(-200, 2400);
		std::vector<WallOrderItem> items;
		for (const WallLine &w : lines) items.push_back(Wall(w));
		for (int k = 0; k < 300; k++) items.push_back(Sprite(within(-200, 2400), within(-200, 2400), 0, round % 2 ? 20.f : 0.f));
		for (WallOrderItem &it : items) it.dist = (it.x - eyeX) * (it.x - eyeX) + (it.y - eyeY) * (it.y - eyeY) + within(0, 10000);
		std::sort(items.begin(), items.end(), [](const WallOrderItem &a, const WallOrderItem &b) { return a.dist > b.dist; });
		std::vector<unsigned> order;
		std::vector<WallPiece> pieces;
		WallOrderScratch scratch;
		ComputeWallOrder(items, eyeX, eyeY, 0, order, pieces, scratch);
		ASSERT_EQ(items.size(), order.size());
		std::vector<size_t> at(items.size(), items.size());
		for (size_t i = 0; i < order.size(); i++) at[order[i]] = i;
		int wrong = 0;
		for (size_t w = 0; w < items.size(); w++)
		{
			if (items[w].wall == NULL) continue;
			const WallLine &line = *items[w].wall;
			const double eye = ComputeWallSide(line, eyeX, eyeY);
			for (size_t s = 0; s < items.size(); s++)
			{
				if (items[s].wall != NULL) continue;
				// [Doruk-Aksoy] Covered when the sight line to the sprite, drawn out, meets the wall.
				const WallLine sight = Line(eyeX, eyeY, items[s].x, items[s].y);
				const double a = ComputeWallSide(sight, line.x1, line.y1), b = ComputeWallSide(sight, line.x2, line.y2);
				if ((a > 0) == (b > 0) || std::fabs(eye) < 1.0) continue;
				const double mx = line.x1 + (line.x2 - line.x1) * a / (a - b) - eyeX, my = line.y1 + (line.y2 - line.y1) * a / (a - b) - eyeY;
				if (mx * (items[s].x - eyeX) + my * (items[s].y - eyeY) <= 0.0) continue;
				const double side = ComputeWallSide(line, items[s].x, items[s].y);
				if (std::fabs(side) < 1.0) continue;
				if (((side > 0) == (eye > 0)) != (at[s] > at[w])) wrong++;
			}
		}
		// [Doruk-Aksoy] Wide sprites reaching past the ends of two walls can close a ring, where one pair has to give.
		if (round % 2) ringed += wrong; else EXPECT_EQ(0, wrong) << "round " << round;
	}
	EXPECT_LE(ringed, 2);
}

// [Doruk-Aksoy] uzdoom@a8e7a7c9 SortSpriteIntoWall: a sprite standing across a wall is cut where they meet, the part beyond drawn before the wall and the near one after it.
TEST(WallOrder, ASpriteAcrossAWallIsCutWhereTheyMeet)
{
	const WallLine glass = Line(0, 0, 100, 0);
	std::vector<WallPiece> pieces;
	// [Doruk-Aksoy] Its left end 10 before the glass and its right 30 beyond it, so a quarter is near.
	EXPECT_EQ((Indices{ 3, 0, 2 }), Order({ Wall(glass), Standing(20, -10, 60, 30) }, 50, -90, pieces));
	ASSERT_EQ(2u, pieces.size());
	ExpectPiece(pieces[0], 1, 0.f, 0.25f);
	ExpectPiece(pieces[1], 1, 0.25f, 1.f);
	EXPECT_EQ(pieces[0].to, pieces[1].from);
	// [Doruk-Aksoy] Listed before the glass, and seen from its other side, where the near and far parts change places.
	EXPECT_EQ((Indices{ 3, 1, 2 }), Order({ Standing(20, -10, 60, 30), Wall(glass) }, 50, -90, pieces));
	EXPECT_EQ((Indices{ 2, 1, 3 }), Order({ Standing(20, -10, 60, 30), Wall(glass) }, 50, 90, pieces));
	// [Doruk-Aksoy] One standing square to the glass, its line along an axis.
	EXPECT_EQ((Indices{ 3, 1, 2 }), Order({ Standing(40, -10, 40, 30), Wall(glass) }, 90, -90, pieces));
	ExpectPiece(pieces[0], 0, 0.f, 0.25f);
}

TEST(WallOrder, ASpriteBesideOrAlongAWallStaysWhole)
{
	const WallLine glass = Line(0, 0, 100, 0);
	// [Doruk-Aksoy] Wholly before it, wholly beyond it, and flat against it.
	EXPECT_EQ((Indices{ 1, 0 }), Order({ Wall(glass), Standing(20, 5, 60, 30) }, 50, -90));
	EXPECT_EQ((Indices{ 1, 0 }), Order({ Standing(20, -5, 60, -30), Wall(glass) }, 50, -90));
	EXPECT_EQ((Indices{ 1, 0 }), Order({ Standing(20, 0, 60, 0), Wall(glass) }, 50, -90));
	// [Doruk-Aksoy] Nothing cuts a weapon, a sprite of another run or one on no wall's side of the hall.
	WallOrderItem gun = Standing(20, -10, 60, 30);
	gun.overlay = true;
	EXPECT_EQ((Indices{ 1, 0 }), Order({ gun, Wall(glass) }, 50, -90));
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Standing(20, -10, 60, 30, 1), Wall(glass) }, 50, -90));
	EXPECT_EQ((Indices{ 0, 1, 2 }), Order({ Standing(20, 890, 60, 930), Wall(glass), Standing(40, -80, 60, -75) }, 50, -90));
}

// [Doruk-Aksoy] One across the wall's line but past its end is left whole and goes by the side of its own line the wall is on.
TEST(WallOrder, ASpriteAcrossTheLinePastTheEndIsNotCut)
{
	const WallLine glass = Line(0, 0, 100, 0);
	for (const bool turned : { false, true })
	{
		const WallLine w = turned ? Line(100, 0, 0, 0) : glass;
		// [Doruk-Aksoy] Beyond the right end, its near half reaching over the wall's line.
		EXPECT_EQ((Indices{ 1, 0 }), Order({ Wall(w), Standing(90, 60, 130, -20) }, 50, -90));
		// [Doruk-Aksoy] Before each end, its far half reaching over the line, whichever way it runs.
		EXPECT_EQ((Indices{ 1, 0 }), Order({ Standing(110, -40, 130, 20), Wall(w) }, 200, -90));
		EXPECT_EQ((Indices{ 1, 0 }), Order({ Standing(-30, 20, -10, -40), Wall(w) }, -100, -90));
	}
}

// [Doruk-Aksoy] Three panes make four pieces of a sprite across them all, and one meeting two walls where they join is cut there once.
TEST(WallOrder, EveryWallASpriteStandsAcrossCutsIt)
{
	const WallLine a = Line(0, 0, 100, 0), b = Line(0, 10, 100, 10), c = Line(0, 20, 100, 20);
	std::vector<WallPiece> pieces;
	EXPECT_EQ((Indices{ 7, 0, 6, 1, 5, 2, 4 }), Order({ Wall(c), Wall(b), Wall(a), Standing(30, -10, 70, 30) }, 50, -90, pieces));
	ASSERT_EQ(4u, pieces.size());
	for (int k = 0; k < 4; k++) ExpectPiece(pieces[k], 3, 0.25f * k, 0.25f * (k + 1));
	const WallLine left = Line(0, 0, 50, 0), right = Line(50, 0, 100, 0);
	EXPECT_EQ((Indices{ 0, 4, 1, 3 }), Order({ Wall(left), Wall(right), Standing(40, -10, 60, 10) }, 50, -90, pieces));
	ASSERT_EQ(2u, pieces.size());
	ExpectPiece(pieces[0], 2, 0.f, 0.5f);
}

// [Doruk-Aksoy] Past the limit a sprite goes whole by its centre, and a later one with fewer pieces may still fit.
TEST(WallOrder, PastTheLimitASpriteGoesByItsCentre)
{
	const WallLine glass = Line(0, 0, 100, 0);
	std::vector<WallPiece> pieces;
	EXPECT_EQ((Indices{ 1, 0 }), Order({ Wall(glass), Standing(20, -10, 60, 30) }, 50, -90, pieces, 1));
	EXPECT_TRUE(pieces.empty());
	EXPECT_EQ((Indices{ 1, 0 }), Order({ Standing(20, -30, 60, 10), Wall(glass) }, 50, -90, pieces, 0));
	const WallLine back = Line(0, 20, 45, 20);
	EXPECT_EQ((Indices{ 0, 1, 5, 2, 4 }), Order({ Wall(back), Standing(30, -10, 50, 30), Wall(glass), Standing(55, -10, 75, 10) }, 50, -90, pieces, 2));
	ASSERT_EQ(2u, pieces.size());
	EXPECT_EQ(3u, pieces[0].item);
}

// [Doruk-Aksoy] With the eye nearly in line with a wall ahead, what stands behind the eye reaches over both edges of the little it covers, and is still left where distance has it.
TEST(WallOrder, WhatIsBehindTheEyeIsNotCovered)
{
	const WallLine ahead = Line(0, 100, 0, 300), behind = Line(-40, -60, 40, -50);
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Wall(ahead), Standing(-40, -60, 40, -50) }, 2, 0));
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Standing(-40, -60, 40, -50), Wall(ahead) }, 2, 0));
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Wall(ahead), Wall(behind) }, 2, 0));
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Wall(behind), Wall(ahead) }, 2, 0));
}

// [Doruk-Aksoy] One end of the sprite is before the eye and yet its line passes behind it, over both edges of the wall.
TEST(WallOrder, WhatPassesBehindTheEyeAtASlantIsNotCovered)
{
	const WallLine w = Line(100, -100, 100, 100);
	EXPECT_EQ((Indices{ 0, 1 }), Order({ Standing(-10, -30, 5, 30), Wall(w) }, 0, 0));
	EXPECT_EQ((Indices{ 1, 0 }), Order({ Standing(-5, -30, 10, 30), Wall(w) }, 0, 0));
}

// [Doruk-Aksoy] Pools of four walls with billboards standing among them and across them: every piece lies on one side of each wall it could be over or under, and is drawn on that side of it.
TEST(WallOrder, EveryPieceOfAHallOfPoolsIsOnOneSide)
{
	std::mt19937 random(11);
	const auto within = [&](float lo, float hi) { return lo + (hi - lo) * (float)(random() % 10000) / 10000.f; };
	int wrong = 0;
	size_t cut = 0;
	for (int round = 0; round < 60; round++)
	{
		std::vector<WallLine> lines;
		for (int i = 0; i < 5; i++)
			for (int j = 0; j < 5; j++)
			{
				const float x = 400.f * i, y = 400.f * j, w = within(40, 300), h = within(40, 300);
				lines.push_back(Line(x, y, x + w, y)); lines.push_back(Line(x + w, y, x + w, y + h));
				lines.push_back(Line(x + w, y + h, x, y + h)); lines.push_back(Line(x, y + h, x, y));
			}
		const float eyeX = within(-200, 2000), eyeY = within(-200, 2000), turn = within(0, 6.28f), ex = 30.f * std::cos(turn), ey = 30.f * std::sin(turn);
		std::vector<WallOrderItem> items;
		for (const WallLine &w : lines) items.push_back(Wall(w));
		for (int k = 0; k < 300; k++) { const float x = within(-200, 2000), y = within(-200, 2000); items.push_back(Standing(x - ex, y - ey, x + ex, y + ey)); }
		for (WallOrderItem &it : items) it.dist = (it.x - eyeX) * (it.x - eyeX) + (it.y - eyeY) * (it.y - eyeY) + within(0, 10000);
		std::sort(items.begin(), items.end(), [](const WallOrderItem &a, const WallOrderItem &b) { return a.dist > b.dist; });
		std::vector<unsigned> order;
		std::vector<WallPiece> pieces;
		WallOrderScratch scratch;
		ComputeWallOrder(items, eyeX, eyeY, 5000, order, pieces, scratch);
		cut += pieces.size();
		std::vector<float> covered(items.size(), 0.f);
		std::vector<size_t> at(items.size(), order.size());
		for (size_t i = 0; i < order.size(); i++) if (order[i] < items.size()) { at[order[i]] = i; covered[order[i]] += 1.f; }
		for (const WallPiece &p : pieces) covered[p.item] += p.to - p.from;
		for (size_t i = 0; i < items.size(); i++) EXPECT_NEAR(1.f, covered[i], 1e-4f);
		for (size_t i = 0; i < order.size(); i++)
		{
			const bool piece = order[i] >= items.size();
			const WallPiece p = piece ? pieces[order[i] - items.size()] : WallPiece{ order[i], 0.f, 1.f };
			const WallOrderItem &it = items[p.item];
			if (it.wall != NULL) continue;
			for (size_t w = 0; w < items.size(); w++)
			{
				if (items[w].wall == NULL) continue;
				const WallLine &line = *items[w].wall;
				const double eye = ComputeWallSide(line, eyeX, eyeY);
				if (std::fabs(eye) < 1.0) continue;
				// [Doruk-Aksoy] Sight lines to points along the piece, each that meets the wall saying which of the two is nearer there.
				for (int k = 1; k < 8; k++)
				{
					const float t = 2.f * (p.from + (p.to - p.from) * k / 8.f) - 1.f, x = it.x + t * it.ex, y = it.y + t * it.ey;
					const WallLine sight = Line(eyeX, eyeY, x, y);
					const double a = ComputeWallSide(sight, line.x1, line.y1), b = ComputeWallSide(sight, line.x2, line.y2), side = ComputeWallSide(line, x, y);
					if ((a > 0) == (b > 0) || std::fabs(side) < 0.2) continue;
					const double mx = line.x1 + (line.x2 - line.x1) * a / (a - b) - eyeX, my = line.y1 + (line.y2 - line.y1) * a / (a - b) - eyeY;
					if (mx * (x - eyeX) + my * (y - eyeY) <= 0.0) continue;
					if (((side > 0) == (eye > 0)) != (i > at[w])) { wrong++; break; }
				}
			}
		}
	}
	EXPECT_GT(cut, 2000u);
	EXPECT_EQ(0, wrong);
}
