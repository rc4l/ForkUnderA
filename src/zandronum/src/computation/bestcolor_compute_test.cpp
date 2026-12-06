// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/bestcolor_compute.h"

#include <cstdint>
#include <memory>
#include <random>

#include <gtest/gtest.h>

using zx::palette::BestColorCache;
using zx::palette::BestColorTable;
using zx::palette::ComputeBestColor;
using zx::palette::ComputeBestColorCached;
using zx::palette::ComputeBestColorFromTable;
using zx::palette::ComputeBestColorTable;

namespace {

uint32_t Rgb(int r, int g, int b) { return 0xff000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b); }

// [Doruk-Aksoy] A palette of random colours, some repeated, so ties between lanes and between the scalar ends and the blocks occur.
void RandomPalette(std::mt19937 &rng, uint32_t *pal)
{
	std::uniform_int_distribution<int> c(0, 255), pick(0, 255), coin(0, 3);
	for (int i = 0; i < 256; i++) pal[i] = Rgb(c(rng), c(rng), c(rng));
	for (int i = 0; i < 256; i++) if (coin(rng) == 0) pal[i] = pal[pick(rng)];
}

} // namespace

TEST(BestColor, AnExactColourIsItsFirstIndex)
{
	uint32_t pal[256];
	for (int i = 0; i < 256; i++) pal[i] = Rgb(i, 255 - i, i / 2);
	pal[200] = pal[100];
	EXPECT_EQ(100, ComputeBestColor(pal, 100, 155, 50, 0, 256));
	EXPECT_EQ(200, ComputeBestColor(pal, 100, 155, 50, 101, 256));
}

TEST(BestColor, TheNearestWinsAndTheEarlierOnATie)
{
	uint32_t pal[256] = {};
	for (int i = 0; i < 256; i++) pal[i] = Rgb(255, 255, 255);
	pal[3] = Rgb(10, 0, 0);
	pal[7] = Rgb(0, 10, 0);
	EXPECT_EQ(3, ComputeBestColor(pal, 0, 0, 0, 1, 255));
	pal[2] = Rgb(0, 0, 9);
	EXPECT_EQ(2, ComputeBestColor(pal, 0, 0, 0, 1, 255));
}

TEST(BestColor, AnEmptyRangeIsItsFirst)
{
	uint32_t pal[256] = {};
	EXPECT_EQ(5, ComputeBestColor(pal, 1, 2, 3, 5, 5));
	BestColorTable table;
	ComputeBestColorTable(pal, table);
	EXPECT_EQ(5, ComputeBestColorFromTable(table, 1, 2, 3, 5, 5));
	EXPECT_EQ(9, ComputeBestColorFromTable(table, 1, 2, 3, 9, 4));
}

TEST(BestColor, TheTableHoldsEachColoursComponents)
{
	uint32_t pal[256] = {};
	pal[1] = Rgb(1, 2, 3);
	BestColorTable table;
	ComputeBestColorTable(pal, table);
	EXPECT_EQ(1, table.rg[2]);
	EXPECT_EQ(2, table.rg[3]);
	EXPECT_EQ(3, table.b0[2]);
	EXPECT_EQ(0, table.b0[3]);
}

// [Doruk-Aksoy] The table's answer is the one-at-a-time answer for every range shape: blocks only, ends only, both, and none.
TEST(BestColor, TheTableAgreesWithTheSearchEverywhere)
{
	std::mt19937 rng(1234);
	std::uniform_int_distribution<int> c(0, 255);
	const int ranges[][2] = { { 1, 255 }, { 0, 256 }, { 0, 3 }, { 2, 3 }, { 4, 8 }, { 3, 9 }, { 5, 252 }, { 0, 4 }, { 250, 256 } };
	uint32_t pal[256];
	BestColorTable table;
	for (int p = 0; p < 40; p++)
	{
		RandomPalette(rng, pal);
		ComputeBestColorTable(pal, table);
		for (int q = 0; q < 300; q++)
		{
			const int r = c(rng), g = c(rng), b = c(rng);
			for (const auto &range : ranges)
			{
				ASSERT_EQ(ComputeBestColor(pal, r, g, b, range[0], range[1]), ComputeBestColorFromTable(table, r, g, b, range[0], range[1]))
					<< r << "," << g << "," << b << " in [" << range[0] << "," << range[1] << ")";
			}
		}
		// [Doruk-Aksoy] Each palette colour asked for itself, the exact matches every lane can hold.
		for (int i = 0; i < 256; i++)
		{
			const int r = (pal[i] >> 16) & 0xff, g = (pal[i] >> 8) & 0xff, b = pal[i] & 0xff;
			ASSERT_EQ(ComputeBestColor(pal, r, g, b, 1, 255), ComputeBestColorFromTable(table, r, g, b, 1, 255)) << i;
		}
	}
}

// [Doruk-Aksoy] Equal colours in every lane and in both ends: the earliest index still wins.
TEST(BestColor, ACopyInEveryLaneGivesTheEarliest)
{
	uint32_t pal[256];
	for (int i = 0; i < 256; i++) pal[i] = Rgb(200, 200, 200);
	BestColorTable table;
	ComputeBestColorTable(pal, table);
	EXPECT_EQ(1, ComputeBestColorFromTable(table, 0, 0, 0, 1, 255));
	EXPECT_EQ(4, ComputeBestColorFromTable(table, 0, 0, 0, 4, 255));
	pal[11] = pal[6] = Rgb(0, 0, 1);
	ComputeBestColorTable(pal, table);
	EXPECT_EQ(6, ComputeBestColorFromTable(table, 0, 0, 0, 1, 255));
	// [Doruk-Aksoy] The first lane's copy is the later one here, so a later lane's earlier index must win.
	for (int i = 0; i < 256; i++) pal[i] = Rgb(200, 200, 200);
	pal[8] = pal[5] = Rgb(0, 0, 1);
	ComputeBestColorTable(pal, table);
	EXPECT_EQ(5, ComputeBestColorFromTable(table, 0, 0, 0, 4, 255));
}

// [Doruk-Aksoy] A component outside 0-255 is still answered as the one-at-a-time search answers it.
TEST(BestColor, AComponentOutOfRangeIsSearchedOneByOne)
{
	std::mt19937 rng(99);
	uint32_t pal[256];
	RandomPalette(rng, pal);
	BestColorTable table;
	ComputeBestColorTable(pal, table);
	const int asks[][3] = { { -1, 10, 10 }, { 10, 256, 10 }, { 10, 10, 300 }, { 400, -40, 1000 } };
	for (const auto &a : asks)
		EXPECT_EQ(ComputeBestColor(pal, a[0], a[1], a[2], 1, 255), ComputeBestColorFromTable(table, a[0], a[1], a[2], 1, 255));
}

// [Doruk-Aksoy] The cache answers as the search does, asked once or many times, through every slot collision.
TEST(BestColor, TheCacheAnswersAsTheSearchDoes)
{
	std::mt19937 rng(7);
	std::uniform_int_distribution<int> c(0, 255);
	uint32_t pal[256];
	RandomPalette(rng, pal);
	BestColorTable table;
	ComputeBestColorTable(pal, table);
	std::unique_ptr<BestColorCache> cache(new BestColorCache);
	for (int round = 0; round < 3; round++)
	{
		std::mt19937 asks(42);
		for (int q = 0; q < 200000; q++)
		{
			const int r = c(asks), g = c(asks), b = c(asks);
			ASSERT_EQ(ComputeBestColor(pal, r, g, b, 1, 255), ComputeBestColorCached(*cache, table, r, g, b, 1, 255)) << r << "," << g << "," << b;
		}
	}
}

// [Doruk-Aksoy] A cleared cache forgets the last palette's answers.
TEST(BestColor, AClearedCacheForgetsTheOldPalette)
{
	uint32_t pal[256];
	for (int i = 0; i < 256; i++) pal[i] = Rgb(255, 255, 255);
	pal[10] = Rgb(0, 0, 0);
	BestColorTable table;
	ComputeBestColorTable(pal, table);
	std::unique_ptr<BestColorCache> cache(new BestColorCache);
	EXPECT_EQ(10, ComputeBestColorCached(*cache, table, 0, 0, 0, 1, 255));
	EXPECT_EQ(10, ComputeBestColorCached(*cache, table, 0, 0, 0, 1, 255));
	pal[20] = pal[10];
	pal[10] = Rgb(255, 255, 255);
	ComputeBestColorTable(pal, table);
	cache->Clear();
	EXPECT_EQ(20, ComputeBestColorCached(*cache, table, 0, 0, 0, 1, 255));
}

// [Doruk-Aksoy] Answers the cache cannot hold, a component out of range or an index past 255, are searched each time.
TEST(BestColor, TheCacheKeepsOnlyWhatItCanHold)
{
	std::mt19937 rng(5);
	uint32_t pal[256];
	RandomPalette(rng, pal);
	BestColorTable table;
	ComputeBestColorTable(pal, table);
	std::unique_ptr<BestColorCache> cache(new BestColorCache);
	EXPECT_EQ(ComputeBestColor(pal, -5, 10, 10, 1, 255), ComputeBestColorCached(*cache, table, -5, 10, 10, 1, 255));
	EXPECT_EQ(ComputeBestColor(pal, 10, 999, 10, 1, 255), ComputeBestColorCached(*cache, table, 10, 999, 10, 1, 255));
	EXPECT_EQ(ComputeBestColor(pal, 10, 10, 256, 1, 255), ComputeBestColorCached(*cache, table, 10, 10, 256, 1, 255));
	EXPECT_EQ(300, ComputeBestColorCached(*cache, table, 1, 2, 3, 300, 300));
	EXPECT_EQ(300, ComputeBestColorCached(*cache, table, 1, 2, 3, 300, 300));
	EXPECT_EQ(-1, ComputeBestColorCached(*cache, table, 1, 2, 3, -1, -1));
}
