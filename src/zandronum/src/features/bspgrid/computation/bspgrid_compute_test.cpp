// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/bspgrid/computation/bspgrid_compute.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <climits>
#include <cstdint>
#include <vector>
#include <cstddef>

using namespace zx::bspgrid;

namespace {

const int64_t kUnit = 65536;   // [Doruk-Aksoy] one map unit in raw 48.16

// [Doruk-Aksoy] The subsector a walk from `from` ends in, as P_PointInSubsector walks.
int Walk(const std::vector<GridNode> &nodes, int from, int64_t x, int64_t y)
{
	return ComputeWalk(nodes, from, x, y);
}

// [rc4l] How many of each cell's corners and `interior` points from `seed` land elsewhere walking from the cell's start than from the root; points tested go to tested.
int GridMismatches(const std::vector<GridNode> &nodes, const StartGrid &grid, int interior, uint64_t seed, int &tested)
{
	int mismatches = 0;
	tested = 0;
	if (grid.start.empty()) return 0;
	const int64_t size = (int64_t)1 << grid.shift;
	auto check = [&](int64_t x, int64_t y) {
		tested++;
		if (Walk(nodes, ComputeGridStart(grid, x, y), x, y) != Walk(nodes, grid.root, x, y)) mismatches++;
	};
	for (int r = 0; r < grid.rows; r++)
		for (int c = 0; c < grid.cols; c++)
		{
			const int64_t x0 = grid.originX + ((int64_t)c << grid.shift), y0 = grid.originY + ((int64_t)r << grid.shift);
			check(x0, y0);
			check(x0 + size - 1, y0);
			check(x0, y0 + size - 1);
			check(x0 + size - 1, y0 + size - 1);
			for (int i = 0; i < interior; i++)
			{
				seed = seed * 6364136223846793005ull + 1442695040888963407ull;
				check(x0 + (int64_t)((seed >> 20) % (uint64_t)size), y0 + (int64_t)((seed >> 40) % (uint64_t)size));
			}
		}
	return mismatches;
}

struct Rng
{
	uint64_t s;
	uint64_t Next() { s = s * 6364136223846793005ull + 1442695040888963407ull; return s >> 17; }
	int64_t In(int64_t lo, int64_t hi) { return lo + (int64_t)(Next() % (uint64_t)(hi - lo + 1)); }
};

// [Doruk-Aksoy] A random tree over the box: partitions through a point of the box, diagonal, axis-aligned or steep, leaves numbered as they come.
int Build(std::vector<GridNode> &nodes, Rng &rng, int depth, int64_t x0, int64_t y0, int64_t x1, int64_t y1, int &leaves)
{
	if (depth == 0 || rng.Next() % 9 == 0) return -1 - leaves++;
	GridNode n;
	n.x = rng.In(x0, x1);
	n.y = rng.In(y0, y1);
	switch (rng.Next() % 4)
	{
	case 0: n.dx = rng.In(-64, 64) * kUnit; n.dy = 0; break;
	case 1: n.dx = 0; n.dy = rng.In(-64, 64) * kUnit; break;
	default: n.dx = rng.In(-4096, 4096) * kUnit + rng.In(-9, 9); n.dy = rng.In(-4096, 4096) * kUnit + rng.In(-9, 9); break;
	}
	if (n.dx == 0 && n.dy == 0) n.dx = kUnit;
	const int at = (int)nodes.size();
	nodes.push_back(n);
	const int front = Build(nodes, rng, depth - 1, x0, y0, x1, y1, leaves);
	const int back = Build(nodes, rng, depth - 1, x0, y0, x1, y1, leaves);
	nodes[at].child[0] = front;
	nodes[at].child[1] = back;
	return at;
}

// [Doruk-Aksoy] Every point given lands where the walk from the root does.
void ExpectSameLeaves(const std::vector<GridNode> &nodes, int root, const StartGrid &grid, const std::vector<int64_t> &points)
{
	for (size_t i = 0; i + 1 < points.size(); i += 2)
	{
		const int64_t x = points[i], y = points[i + 1];
		ASSERT_EQ(Walk(nodes, ComputeGridStart(grid, x, y), x, y), Walk(nodes, root, x, y)) << "at " << x << "," << y;
	}
}

} // namespace

// [Doruk-Aksoy] The side test is R_PointOnSide's: behind a partition is 1, in front or on it 0.
TEST(BspGridCompute, SideMatchesPointOnSide)
{
	const GridNode up = { 0, 0, 0, 64 * kUnit, { -1, -2 } };   // a partition along +y through the origin
	EXPECT_EQ(ComputeNodeSide(-kUnit, 5 * kUnit, up), 1);
	EXPECT_EQ(ComputeNodeSide(kUnit, 5 * kUnit, up), 0);
	EXPECT_EQ(ComputeNodeSide(0, 5 * kUnit, up), 0) << "on the line is the front";
}

// [Doruk-Aksoy] Thousands of points, at random, on the partitions, on cell edges and outside the map, land where a walk from the root does in random trees.
TEST(BspGridCompute, StartsLandWhereTheRootDoes)
{
	Rng rng = { 7 };
	for (int tree = 0; tree < 60; tree++)
	{
		std::vector<GridNode> nodes;
		int leaves = 0;
		const int64_t x0 = rng.In(-40000, 0) * kUnit, y0 = rng.In(-40000, 0) * kUnit;
		const int64_t x1 = x0 + rng.In(64, 40000) * kUnit, y1 = y0 + rng.In(64, 40000) * kUnit;
		const int root = Build(nodes, rng, 4 + tree % 10, x0, y0, x1, y1, leaves);
		if (root < 0) continue;
		StartGrid grid;
		ComputeStartGrid(nodes, root, x0, y0, x1, y1, 22, 1 << 14, grid);
		ASSERT_FALSE(grid.start.empty());
		std::vector<int64_t> points;
		for (int i = 0; i < 3000; i++) { points.push_back(rng.In(x0 - kUnit * 300, x1 + kUnit * 300)); points.push_back(rng.In(y0 - kUnit * 300, y1 + kUnit * 300)); }
		for (const GridNode &n : nodes)
			for (int k = -3; k <= 3; k++) { points.push_back(n.x + n.dx * k / 4); points.push_back(n.y + n.dy * k / 4); }
		for (int c = 0; c <= grid.cols; c += 1 + grid.cols / 40)
			for (int64_t d : { (int64_t)-1, (int64_t)0 })
			{
				points.push_back(grid.originX + ((int64_t)c << grid.shift) + d);
				points.push_back(rng.In(y0, y1));
			}
		ExpectSameLeaves(nodes, root, grid, points);
		int tested = 0;
		EXPECT_EQ(GridMismatches(nodes, grid, 3, 99, tested), 0);
		EXPECT_EQ(tested, grid.cols * grid.rows * 7);
	}
}

// [rc4l] The corner check counts a cell whose start is wrong, and an empty grid tests nothing.
TEST(BspGridCompute, TheCheckFindsAWrongStart)
{
	const std::vector<GridNode> nodes = { { 32 * kUnit, 0, 0, 64 * kUnit, { -1, -2 } } };
	StartGrid grid;
	ComputeStartGrid(nodes, 0, -1024 * kUnit, -1024 * kUnit, 1024 * kUnit, 1024 * kUnit, 22, 1 << 16, grid);
	int tested = 0;
	EXPECT_EQ(GridMismatches(nodes, grid, 2, 5, tested), 0);
	for (int &s : grid.start) if (s == -2) s = -1;   // [Doruk-Aksoy] every cell behind the partition now claims the front's subsector
	EXPECT_GT(GridMismatches(nodes, grid, 2, 5, tested), 0);
	StartGrid empty;
	EXPECT_EQ(GridMismatches(nodes, empty, 2, 5, tested), 0);
	EXPECT_EQ(tested, 0);
}

// [Doruk-Aksoy] Cells that lie wholly in one subsector start at it, so most lookups walk nothing.
TEST(BspGridCompute, ACellInsideOneSubsectorStartsThere)
{
	const std::vector<GridNode> nodes = { { 32 * kUnit, 0, 0, 64 * kUnit, { -1, -2 } } };   // [Doruk-Aksoy] along +y at x 32, inside a 64-unit cell
	StartGrid grid;
	ComputeStartGrid(nodes, 0, -1024 * kUnit, -1024 * kUnit, 1024 * kUnit, 1024 * kUnit, 22, 1 << 16, grid);
	EXPECT_EQ(ComputeGridStart(grid, -500 * kUnit, 3 * kUnit), -2) << "behind the partition";
	EXPECT_EQ(ComputeGridStart(grid, 500 * kUnit, 3 * kUnit), -1) << "in front of it";
	EXPECT_EQ(ComputeGridStart(grid, 40 * kUnit, 3 * kUnit), 0) << "a cell the partition crosses starts at the node";
	EXPECT_EQ(ComputeGridStart(grid, -5000 * kUnit, 0), 0) << "outside the map, the root";
	EXPECT_EQ(ComputeGridStart(grid, 5000 * kUnit, 0), 0);
	EXPECT_EQ(ComputeGridStart(grid, 0, 5000 * kUnit), 0);
	EXPECT_EQ(ComputeGridStart(grid, 0, -5000 * kUnit), 0);
}

// [Doruk-Aksoy] Where the arithmetic could leave exact integers, the corners are not trusted and the walk starts above.
TEST(BspGridCompute, InexactNodesAreNeverSkipped)
{
	std::vector<GridNode> nodes = {
		{ 0, 0, INT32_MIN, INT32_MIN, { 1, -1 } },
		{ 0, 0, (int64_t)1 << 50, 0, { -2, -3 } },
	};
	StartGrid grid;
	ComputeStartGrid(nodes, 0, -1024 * kUnit, -1024 * kUnit, 1024 * kUnit, 1024 * kUnit, 22, 1 << 12, grid);
	for (int r = 0; r < grid.rows; r++)
		for (int c = 0; c < grid.cols; c++) EXPECT_EQ(grid.start[(size_t)r * grid.cols + c], 0);
	nodes[0].dx = 64 * kUnit;
	nodes[0].dy = 0;
	ComputeStartGrid(nodes, 0, kUnit, -1024 * kUnit, 1024 * kUnit, -kUnit, 22, 1 << 12, grid);
	EXPECT_EQ(ComputeGridStart(grid, 500 * kUnit, -500 * kUnit), 1) << "past the first node, the huge partition is not trusted";
}

// [Doruk-Aksoy] A grid too fine for its cell budget coarsens, and nothing to build makes an empty grid that starts every walk at the root.
TEST(BspGridCompute, CellsAndInputsAreBounded)
{
	const std::vector<GridNode> nodes = { { 0, 0, 0, 64 * kUnit, { -1, -2 } } };
	StartGrid grid;
	ComputeStartGrid(nodes, 0, 0, 0, 40000 * kUnit, 40000 * kUnit, 22, 100, grid);
	EXPECT_LE(grid.cols * grid.rows, 100);
	EXPECT_GT(grid.shift, 22);
	ComputeStartGrid(nodes, 0, 0, 0, 40000 * kUnit, 40000 * kUnit, 22, 1, grid);
	EXPECT_EQ(grid.cols * grid.rows, 1) << "one cell is as coarse as it goes";
	for (int64_t big : { INT64_MAX / 2, INT64_MIN / 2 })
	{
		ComputeStartGrid(nodes, 0, big < 0 ? big : 0, 0, big < 0 ? 0 : big, kUnit, 22, 100, grid);
		EXPECT_TRUE(grid.start.empty()) << "a box past half a billion map units gets no grid";
		ComputeStartGrid(nodes, 0, 0, big < 0 ? big : 0, kUnit, big < 0 ? 0 : big, 22, 100, grid);
		EXPECT_TRUE(grid.start.empty());
	}
	ComputeStartGrid(nodes, 1, 0, 0, kUnit, kUnit, 22, 100, grid);
	EXPECT_TRUE(grid.start.empty());
	EXPECT_EQ(ComputeGridStart(grid, 0, 0), 1) << "no grid starts at the root";
	ComputeStartGrid(nodes, 0, kUnit, 0, 0, kUnit, 22, 100, grid);
	EXPECT_TRUE(grid.start.empty());
	ComputeStartGrid(nodes, 0, 0, kUnit, kUnit, 0, 22, 100, grid);
	EXPECT_TRUE(grid.start.empty());
	ComputeStartGrid(nodes, 0, 0, 0, kUnit, kUnit, 22, 0, grid);
	EXPECT_TRUE(grid.start.empty());
	ComputeStartGrid(nodes, 0, 0, 0, kUnit, kUnit, -1, 100, grid);
	EXPECT_TRUE(grid.start.empty());
	ComputeStartGrid(nodes, 0, 0, 0, kUnit, kUnit, 57, 100, grid);
	EXPECT_TRUE(grid.start.empty());
	ComputeStartGrid(nodes, -1, 0, 0, kUnit, kUnit, 22, 100, grid);
	EXPECT_TRUE(grid.start.empty());
}

// [Doruk-Aksoy] The preorder copy, walked from its renumbered grid, lands on the subsector the original does from its root, and a front child sits right after its parent.
TEST(BspGridCompute, PreorderCopyLandsWhereTheOriginalDoes)
{
	Rng rng = { 11 };
	for (int tree = 0; tree < 40; tree++)
	{
		std::vector<GridNode> nodes;
		int leaves = 0;
		const int64_t x0 = rng.In(-30000, 0) * kUnit, y0 = rng.In(-30000, 0) * kUnit;
		const int64_t x1 = x0 + rng.In(64, 30000) * kUnit, y1 = y0 + rng.In(64, 30000) * kUnit;
		const int root = Build(nodes, rng, 4 + tree % 10, x0, y0, x1, y1, leaves);
		if (root < 0) continue;
		StartGrid grid;
		ComputeStartGrid(nodes, root, x0, y0, x1, y1, 22, 1 << 14, grid);
		std::vector<GridNode> pre;
		std::vector<int> newIndex;
		ComputePreorder(nodes, root, pre, newIndex);
		ASSERT_EQ(pre.size(), nodes.size());
		EXPECT_EQ(newIndex[(size_t)root], 0);
		for (size_t i = 0; i < pre.size(); i++)
			if (pre[i].child[0] >= 0) EXPECT_EQ(pre[i].child[0], (int)i + 1);
		StartGrid renumbered = grid;
		ComputeRenumberGrid(renumbered, newIndex);
		EXPECT_EQ(renumbered.root, 0);
		for (int i = 0; i < 4000; i++)
		{
			const int64_t x = rng.In(x0 - kUnit * 300, x1 + kUnit * 300), y = rng.In(y0 - kUnit * 300, y1 + kUnit * 300);
			ASSERT_EQ(ComputeWalk(pre, ComputeGridStart(renumbered, x, y), x, y), ComputeWalk(nodes, root, x, y)) << "at " << x << "," << y;
		}
	}
}

// [Doruk-Aksoy] Nodes the root never reaches follow in their old order, a child two parents share is placed once, and with no root every node keeps its place.
TEST(BspGridCompute, PreorderKeepsEveryNodeOnce)
{
	const std::vector<GridNode> nodes = {
		{ 0, 0, kUnit, 0, { -1, -2 } },   // [Doruk-Aksoy] 0: shared by 2 and 3
		{ 0, 0, kUnit, 0, { -3, -4 } },   // [Doruk-Aksoy] 1: unreached
		{ 0, 0, kUnit, 0, { 0, -5 } },
		{ 0, 0, 0, kUnit, { 2, 0 } },     // [Doruk-Aksoy] 3: root
	};
	std::vector<GridNode> pre;
	std::vector<int> newIndex;
	ComputePreorder(nodes, 3, pre, newIndex);
	EXPECT_EQ(newIndex, (std::vector<int>{ 2, 3, 1, 0 }));
	EXPECT_EQ(pre[0].child[0], 1);
	EXPECT_EQ(pre[0].child[1], 2);
	EXPECT_EQ(pre[1].child[0], 2);
	EXPECT_EQ(pre[1].child[1], -5);
	EXPECT_EQ(pre[3].child[0], -3) << "the unreached node keeps its subsector children";
	ComputePreorder(nodes, -1, pre, newIndex);
	EXPECT_EQ(newIndex, (std::vector<int>{ 0, 1, 2, 3 }));
	StartGrid grid;
	grid.root = -1;
	grid.start = { 3, -2, 1 };
	ComputeRenumberGrid(grid, std::vector<int>{ 2, 3, 1, 0 });
	EXPECT_EQ(grid.root, -1) << "no root stays none";
	EXPECT_EQ(grid.start, (std::vector<int>{ 0, -2, 3 }));
}

// [Doruk-Aksoy] A part of a random tree cut out for what stands in its place: just the cells that started in it start there, and may again be found there.
TEST(BspGridCompute, CellsOfAPartStartAtWhatTookItsPlace)
{
	Rng rng = { 5 };
	std::vector<GridNode> nodes;
	int leaves = 0;
	const int64_t far = 20000 * kUnit;
	int root = -1;
	while (root < 0 || nodes[(size_t)root].child[0] < 0)
	{
		nodes.clear();
		leaves = 0;
		root = Build(nodes, rng, 9, -far, -far, far, far, leaves);
	}
	StartGrid grid;
	ComputeStartGrid(nodes, root, -far, -far, far, far, 22, 1 << 14, grid);
	StartLists lists;
	ComputeStartLists(grid, (int)nodes.size(), leaves + 1, lists);
	std::vector<int> partNodes, partSubs, stack(1, nodes[(size_t)root].child[0]);
	while (!stack.empty())
	{
		const int at = stack.back();
		stack.pop_back();
		if (at < 0) { partSubs.push_back(-1 - at); continue; }
		partNodes.push_back(at);
		stack.push_back(nodes[(size_t)at].child[0]);
		stack.push_back(nodes[(size_t)at].child[1]);
	}
	const StartGrid before = grid;
	const auto inPart = [&](int start) {
		const std::vector<int> &part = start >= 0 ? partNodes : partSubs;
		return std::find(part.begin(), part.end(), start >= 0 ? start : -1 - start) != part.end();
	};
	// [Doruk-Aksoy] First a subsector of its own, then a node, which was the part's and is its new root.
	int moved = 0;
	for (const int to : { -1 - leaves, partNodes[0] })
	{
		ComputeRestart(grid, lists, { ReplacedPart{ to < 0 ? partNodes : std::vector<int>(), to < 0 ? partSubs : std::vector<int>{ leaves }, to } });
		for (size_t cell = 0; cell < grid.start.size(); cell++)
		{
			EXPECT_EQ(grid.start[cell], inPart(before.start[cell]) ? to : before.start[cell]);
			moved += inPart(before.start[cell]);
		}
		int listed = 0;
		for (int cell = to >= 0 ? lists.atNode[(size_t)to] : lists.atSub[(size_t)leaves]; cell >= 0; cell = lists.next[(size_t)cell], listed++)
			EXPECT_EQ(grid.start[(size_t)cell], to);
		EXPECT_EQ(listed * (to < 0 ? 1 : 2), moved);
	}
	EXPECT_GT(moved, 0);
}

// [Doruk-Aksoy] A wall pushed into a room put every point of the next sector moved in the room round it, as the second part's old node was the first one's new root.
TEST(BspGridCompute, APartMayTakeTheNumbersAnotherGaveUp)
{
	StartGrid grid;
	grid.root = 0;
	grid.start = { 1, 2, 1, 2, -1, -2, 0 };
	StartLists lists;
	ComputeStartLists(grid, 4, 3, lists);
	ComputeRestart(grid, lists, { ReplacedPart{ { 1 }, { 0 }, 2 }, ReplacedPart{ { 2 }, { 1 }, -1 } });
	EXPECT_EQ(grid.start, (std::vector<int>{ 2, -1, 2, -1, 2, -1, 0 }));
	// [Doruk-Aksoy] Each is found again under its own.
	ComputeRestart(grid, lists, { ReplacedPart{ {}, { 0 }, 3 } });
	EXPECT_EQ(grid.start, (std::vector<int>{ 2, 3, 2, 3, 2, 3, 0 }));
}
