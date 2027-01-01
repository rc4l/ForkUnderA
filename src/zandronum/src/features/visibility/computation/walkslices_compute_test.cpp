// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/visibility/computation/walkslices_compute.h"

#include <cstddef>
#include <gtest/gtest.h>

#include <random>
#include <set>
#include <vector>

using namespace zx::visibility;

namespace {

// [rc4l] A wall as the clipper meets it: its span from start to end, rising and wrapping, and whether it hides what lies behind it.
struct Wall { unsigned start, end; bool solid; };

// [rc4l] Walk walls front to back through one clipper, as AddLine does: which were seen.
std::vector<bool> WalkWalls(ClipRanges &clip, const std::vector<Wall> &walls)
{
	std::vector<bool> seen(walls.size(), false);
	for (size_t i = 0; i < walls.size(); i++)
	{
		if (!clip.SafeCheckRange(walls[i].start, walls[i].end)) continue;
		seen[i] = true;
		if (walls[i].solid) clip.SafeAddClipRange(walls[i].start, walls[i].end);
	}
	return seen;
}

} // namespace

namespace {

// [rc4l] Edges splitting the view into `count` even slices.
std::vector<double> EvenEdges(int count)
{
	std::vector<double> e(count + 1);
	for (int k = 0; k <= count; k++) e[k] = double(k) / count;
	return e;
}

} // namespace

TEST(WalkSlices, AWholeTurnSplitsEvenlyFromZero)
{
	unsigned b[5];
	ComputeWalkSlices(0x12345678u, 0x80000000u, 4, &EvenEdges(4)[0], b);
	EXPECT_EQ(0u, b[0]);
	EXPECT_EQ(0x40000000u, b[1]);
	EXPECT_EQ(0x80000000u, b[2]);
	EXPECT_EQ(0xC0000000u, b[3]);
	EXPECT_EQ(0u, b[4]);
}

TEST(WalkSlices, AWalkIsSplitByLaneOnceItIsBigEnough)
{
	EXPECT_EQ(12, ComputeSliceCount(-1, 12, 64, 0, 0));
	EXPECT_EQ(64, ComputeSliceCount(-1, 96, 64, 0, 0));
	EXPECT_EQ(3, ComputeSliceCount(3, 12, 64, 0, 0));
	EXPECT_EQ(1, ComputeSliceCount(0, 12, 64, 0, 0));
	EXPECT_EQ(1, ComputeSliceCount(-1, 1, 64, 9000, 0));
	EXPECT_EQ(1, ComputeSliceCount(-1, 12, 64, 1499, 1500));
	EXPECT_EQ(12, ComputeSliceCount(-1, 12, 64, 1500, 1500));
}

TEST(WalkSlices, EveryViewHasItsOwnKey)
{
	std::set<unsigned long long> keys;
	for (ViewKind kind : { kViewCamera, kViewStack, kViewSkybox, kViewLine })
		for (int depth = 0; depth < 3; depth++)
			for (int id : { -1, 0, 1, 70000 }) keys.insert(ComputeViewKey(kind, id, depth));
	EXPECT_EQ(48u, keys.size());
}

TEST(WalkSlices, AFrustumSplitsWhatItLeavesOpen)
{
	const unsigned view = 0x10000000u, half = 0x20000000u;
	unsigned b[9];
	ComputeWalkSlices(view, half, 8, &EvenEdges(8)[0], b);
	EXPECT_EQ(ComputeAngleToPseudo(view - half), b[0]);
	EXPECT_EQ(ComputeAngleToPseudo(view + half), b[8]);
	// [rc4l] Each slice rises from the last, through the wrap at zero.
	for (int k = 0; k < 8; k++) EXPECT_LT(b[k + 1] - b[0], 0x80000000u) << k;
	for (int k = 1; k < 8; k++) EXPECT_GT(b[k + 1] - b[0], b[k] - b[0]) << k;
}

TEST(WalkSlices, ASeedLeavesOnlyItsSliceOpen)
{
	ClipRanges clip;
	ComputeSliceSeed(clip, 0x40000000u, 0x50000000u);
	EXPECT_TRUE(clip.SafeCheckRange(0x44000000u, 0x45000000u));
	EXPECT_FALSE(clip.SafeCheckRange(0x51000000u, 0x52000000u));
	EXPECT_FALSE(clip.SafeCheckRange(0x10000000u, 0x20000000u));

	ClipRanges wrap;
	ComputeSliceSeed(wrap, 0xF0000000u, 0x10000000u);
	EXPECT_TRUE(wrap.SafeCheckRange(0xF8000000u, 0x08000000u));
	EXPECT_FALSE(wrap.SafeCheckRange(0x20000000u, 0x30000000u));

	ClipRanges none;
	ComputeSliceSeed(none, 0x40000000u, 0x40000000u);
	EXPECT_FALSE(none.SafeCheckRange(0x40000000u, 0x40000001u));
	EXPECT_FALSE(none.SafeCheckRange(0x10000000u, 0x90000000u));
}

TEST(WalkSlices, SlicesSeeExactlyWhatOneWalkSees)
{
	std::mt19937 rng(1234);
	for (int trial = 0; trial < 300; trial++)
	{
		const unsigned view = rng(), half = 0x18000000u + (rng() % 0x10000000u);
		std::vector<Wall> walls;
		for (int i = 0; i < 400; i++)
		{
			const unsigned start = ComputeAngleToPseudo(view - half - 0x04000000u + rng() % (2 * half + 0x08000000u));
			const unsigned span = 1 + rng() % (1u << (12 + rng() % 16));
			walls.push_back({ start, start + span, rng() % 10 < 7 });
		}
		ClipRanges whole;
		ComputeSeedFrustum(whole, view, half);
		const std::vector<bool> one = WalkWalls(whole, walls);

		const int count = 2 + trial % 15;
		std::vector<unsigned> b(count + 1);
		ComputeWalkSlices(view, half, count, &EvenEdges(count)[0], &b[0]);
		std::vector<bool> any(walls.size(), false);
		for (int k = 0; k < count; k++)
		{
			ClipRanges slice;
			ComputeSeedFrustum(slice, view, half);
			ComputeSliceSeed(slice, b[k], b[k + 1]);
			const std::vector<bool> seen = WalkWalls(slice, walls);
			for (size_t i = 0; i < walls.size(); i++) if (seen[i]) any[i] = true;
		}
		ASSERT_EQ(one, any) << "trial " << trial;
	}
}

// [Doruk-Aksoy] A stacked view's covered subsectors open the view again as they are reached, which must not let one slice see into another's share.
TEST(WalkSlices, SlicesThatOpenAgainSeeExactlyWhatOneWalkSees)
{
	int skipped = 0;
	std::mt19937 rng(77);
	for (int trial = 0; trial < 300; trial++)
	{
		const unsigned view = rng(), half = 0x18000000u + (rng() % 0x10000000u);
		// [Doruk-Aksoy] Every tenth wall is an opening: what it spans is seen from the other side, so it is taken out of the clipper.
		std::vector<Wall> walls;
		std::vector<bool> opens;
		for (int i = 0; i < 400; i++)
		{
			const unsigned start = ComputeAngleToPseudo(view - half - 0x04000000u + rng() % (2 * half + 0x08000000u));
			const unsigned span = 1 + rng() % (1u << (12 + rng() % 16));
			walls.push_back({ start, start + span, rng() % 10 < 7 });
			opens.push_back(rng() % 10 == 0);
		}
		// [Doruk-Aksoy] Seeded as ComputeSeedPortal does, all shut but one span; every third seen from outside, shut until an opening.
		ClipRanges seed;
		seed.SafeAddClipRange(0, 0xffffffffu);
		seed.SafeRemoveClipRange(ComputeAngleToPseudo(view - half / 2), ComputeAngleToPseudo(view + half / 3));
		ComputeSeedFrustum(seed, view, half);
		seed.SetSilhouette();
		if (trial % 3 == 0) seed.Block();

		const int count = 2 + trial % 15;
		std::vector<unsigned> b(count + 1);
		ComputeWalkSlices(view, half, count, &EvenEdges(count)[0], &b[0]);
		std::vector<int> entered(walls.size(), 0);
		const auto walk = [&](ClipRanges clip, int &past, int k)
		{
			std::vector<bool> seen(walls.size(), false);
			for (size_t i = 0; i < walls.size(); i++)
			{
				// [Doruk-Aksoy] An opening in another slice's share is passed over, but for its having opened the walk.
				if (opens[i] && !ComputeCoveredEntered(clip, seed, walls[i].start, walls[i].end, (int)i, k < 0 ? 0 : k, k < 0 ? 1 : count))
				{
					clip.Opened();
					skipped++;
					continue;
				}
				if (opens[i] && k >= 0) entered[i]++;
				if (opens[i]) clip.SafeRemoveClipRange(walls[i].start, walls[i].end);
				if (clip.Blocked() || !clip.SafeCheckRange(walls[i].start, walls[i].end)) continue;
				seen[i] = true;
				// [Doruk-Aksoy] Seen, yet wholly outside the slice's share.
				if (k >= 0 && walls[i].start - b[k] >= b[k + 1] - b[k] && walls[i].end - b[k] > b[k + 1] - b[k] && walls[i].start - b[k] <= walls[i].end - b[k]) past++;
				if (walls[i].solid) clip.SafeAddClipRange(walls[i].start, walls[i].end);
			}
			return seen;
		};
		int past = 0;
		const std::vector<bool> one = walk(seed, past, -1);
		std::vector<bool> any(walls.size(), false);
		for (int k = 0; k < count; k++)
		{
			ClipRanges slice = seed;
			ComputeSliceSeed(slice, b[k], b[k + 1]);
			const std::vector<bool> seen = walk(slice, past, k);
			for (size_t i = 0; i < walls.size(); i++) if (seen[i]) any[i] = true;
		}
		ASSERT_EQ(one, any) << "trial " << trial;
		ASSERT_EQ(0, past) << "trial " << trial;
		for (size_t i = 0; i < walls.size(); i++)
			if (opens[i]) ASSERT_TRUE(seed.KeptOut(walls[i].start, walls[i].end) ? entered[i] == 1 : entered[i] >= 1) << "trial " << trial;
	}
	EXPECT_GT(skipped, 1000);
}

TEST(WalkSlices, LeafCountsSumEachSubtreeFromTheRoot)
{
	std::vector<int> leaves;
	ComputeLeafCounts(NULL, 0, leaves);
	EXPECT_TRUE(leaves.empty());

	// [rc4l] Root 3; node 1 holds node 2, whose index is higher than its parent's.
	const CoverageNode nodes[4] = { { { ~3, ~4 } }, { { 2, ~1 } }, { { 0, ~2 } }, { { 1, ~0 } } };
	ComputeLeafCounts(nodes, 4, leaves);
	ASSERT_EQ(4u, leaves.size());
	EXPECT_EQ(2, leaves[0]);
	EXPECT_EQ(4, leaves[1]);
	EXPECT_EQ(3, leaves[2]);
	EXPECT_EQ(5, leaves[3]);
}

// [Doruk-Aksoy] Root node 1: child 0 is node 0, child 1 subsector 2; node 0 holds subsectors 0 and 1, subsector 3 stands alone and empty.
TEST(WalkSlices, AWalkBoxHoldsEveryVertexUnderIt)
{
	const int nodeUp[2] = { 2, -1 }, subUp[4] = { 0, 1, 3, -1 };
	const int subFirst[4] = { 0, 1, 3, 3 }, subCount[4] = { 1, 2, 0, 0 };
	const long long u = 65536;
	const long long points[12] = {
		-u / 2, 0, 4 * u, 4 * u,                  // [Doruk-Aksoy] half a unit left of its box
		8 * u, 0, 12 * u, 4 * u + 1,              // [Doruk-Aksoy] and the smallest step above its
		9 * u, 1 * u, 10 * u, 2 * u,
	};
	// [Doruk-Aksoy] Top, bottom, left, right of node 0's children, then node 1's.
	const long long given[16] = { 4 * u, 0, 0, 4 * u,   4 * u, 0, 8 * u, 12 * u,   4 * u, 0, 0, 12 * u,   -4 * u, -9 * u - 1, -3 * u, -2 * u };
	std::vector<int> boxes;
	ComputeWalkBoxes(nodeUp, subUp, 4, subFirst, subCount, points, given, 4, boxes);
	const std::vector<int> want = { 4, 0, -1, 4,   5, 0, 8, 12,   5, 0, -1, 12,   -4, -10, -3, -2 };
	EXPECT_EQ(want, boxes);
}

TEST(WalkSlices, UnevenEdgesSplitTheViewWhereTheySay)
{
	const double edges[3] = { 0, 0.25, 1 };
	unsigned b[3];
	ComputeWalkSlices(0, 0x80000000u, 2, edges, b);
	EXPECT_EQ(0u, b[0]);
	EXPECT_EQ(0x40000000u, b[1]);
	EXPECT_EQ(0u, b[2]);
}

TEST(WalkSlices, BalancingMovesEdgesHalfwayToEqualWork)
{
	const double even[5] = { 0, 0.25, 0.5, 0.75, 1 };
	double out[5];
	// [rc4l] Equal work leaves them where they are.
	const long long same[4] = { 10, 10, 10, 10 };
	ComputeBalancedSlices(even, same, 4, 0.01, out);
	for (int k = 0; k <= 4; k++) EXPECT_DOUBLE_EQ(even[k], out[k]) << k;

	// [rc4l] All the work in the first quarter: equal shares would cut it at 1/16, 2/16 and 3/16, and the edges go halfway there.
	const long long first[4] = { 40, 0, 0, 0 };
	ComputeBalancedSlices(even, first, 4, 0.01, out);
	EXPECT_DOUBLE_EQ(0.5 * (0.25 + 0.0625), out[1]);
	EXPECT_DOUBLE_EQ(0.5 * (0.5 + 0.125), out[2]);
	EXPECT_DOUBLE_EQ(0.5 * (0.75 + 0.1875), out[3]);

	// [rc4l] No work measured leaves them too.
	const long long none[4] = { 0, 0, 0, 0 };
	ComputeBalancedSlices(even, none, 4, 0.01, out);
	EXPECT_DOUBLE_EQ(0.5, out[2]);
}

TEST(WalkSlices, BalancingKeepsEverySliceSomeWidth)
{
	const long long none[3] = { 0, 0, 0 };
	double out[4];
	const double crowded[4] = { 0, 0.001, 0.002, 1 };
	ComputeBalancedSlices(crowded, none, 3, 0.05, out);
	EXPECT_DOUBLE_EQ(0.05, out[1]);
	EXPECT_DOUBLE_EQ(0.1, out[2]);

	const double late[4] = { 0, 0.998, 0.999, 1 };
	ComputeBalancedSlices(late, none, 3, 0.05, out);
	EXPECT_DOUBLE_EQ(0.95, out[2]);
	EXPECT_DOUBLE_EQ(0.9, out[1]);
}
