// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/bspgrid/computation/bspgrid_compute.h"
#include "features/fixed64/computation/fixed64_scale_compute.h"

#include <climits>
#include <cstddef>

namespace zx { namespace bspgrid {

int ComputeNodeSide(int64_t x, int64_t y, const GridNode &node)
{
	return zx::DMulScale64(y - node.y, node.dx, node.x - x, node.dy, 32) > 0;
}

namespace {

// [Doruk-Aksoy] Whether v is small enough that a product of two such and their sum shifted down stay exact in 64 bits.
bool Small(int64_t v)
{
	const int64_t limit = (int64_t)1 << 46;
	return v > -limit && v < limit;
}

// [Doruk-Aksoy] The side test is a threshold on a function linear in x and y, so when a box's four corners agree every point in it does, while the arithmetic stays exact: never at a node whose int32 product sum can overflow (dx and dy both INT32_MIN), nor past 2^46.
bool CornersAgree(const GridNode &node, int64_t x0, int64_t y0, int64_t x1, int64_t y1, int &side)
{
	if (node.dx == INT32_MIN && node.dy == INT32_MIN) return false;
	if (!Small(node.dx) || !Small(node.dy) || !Small(x0 - node.x) || !Small(x1 - node.x) || !Small(y0 - node.y) || !Small(y1 - node.y)) return false;
	side = ComputeNodeSide(x0, y0, node);
	return ComputeNodeSide(x1, y0, node) == side && ComputeNodeSide(x0, y1, node) == side && ComputeNodeSide(x1, y1, node) == side;
}

// [Doruk-Aksoy] Cells c0..c1 by r0..r1 (exclusive) walked down together from node `from` while their corners agree, then each quarter on its own.
void Fill(const std::vector<GridNode> &nodes, StartGrid &grid, int c0, int r0, int c1, int r1, int from)
{
	const int64_t x0 = grid.originX + ((int64_t)c0 << grid.shift), x1 = grid.originX + ((int64_t)c1 << grid.shift) - 1;
	const int64_t y0 = grid.originY + ((int64_t)r0 << grid.shift), y1 = grid.originY + ((int64_t)r1 << grid.shift) - 1;
	int at = from, side;
	while (at >= 0 && CornersAgree(nodes[at], x0, y0, x1, y1, side)) at = nodes[at].child[side];
	if (at < 0 || (c1 - c0 == 1 && r1 - r0 == 1))
	{
		for (int r = r0; r < r1; r++)
			for (int c = c0; c < c1; c++) grid.start[(size_t)r * grid.cols + c] = at;
		return;
	}
	const int cm = c1 - c0 > 1 ? (c0 + c1) / 2 : c1, rm = r1 - r0 > 1 ? (r0 + r1) / 2 : r1;
	Fill(nodes, grid, c0, r0, cm, rm, at);
	if (cm < c1) Fill(nodes, grid, cm, r0, c1, rm, at);
	if (rm < r1) Fill(nodes, grid, c0, rm, cm, r1, at);
	if (cm < c1 && rm < r1) Fill(nodes, grid, cm, rm, c1, r1, at);
}

} // namespace

void ComputeStartGrid(const std::vector<GridNode> &nodes, int root, int64_t minX, int64_t minY, int64_t maxX, int64_t maxY, int minShift,
	int maxCells, StartGrid &out)
{
	out = StartGrid();
	out.root = root;
	// [Doruk-Aksoy] A box past 2^55 raw (half a billion map units) gets no grid, so no cell's corners can overflow.
	const int64_t far = (int64_t)1 << 55;
	if (root < 0 || root >= (int)nodes.size() || maxX < minX || maxY < minY || maxCells <= 0 || minShift < 0 || minShift > 56) return;
	if (minX <= -far || minY <= -far || maxX >= far || maxY >= far) return;
	int shift = minShift;
	for (;; shift++)
	{
		const int64_t cols = ((maxX - minX) >> shift) + 1, rows = ((maxY - minY) >> shift) + 1;
		if (cols * rows <= maxCells)
		{
			out.cols = (int)cols;
			out.rows = (int)rows;
			break;
		}
	}
	out.shift = shift;
	out.originX = minX;
	out.originY = minY;
	out.start.assign((size_t)out.cols * out.rows, root);
	Fill(nodes, out, 0, 0, out.cols, out.rows, root);
}

int ComputeGridStart(const StartGrid &grid, int64_t x, int64_t y)
{
	if (grid.start.empty() || x < grid.originX || y < grid.originY) return grid.root;
	const int64_t c = (x - grid.originX) >> grid.shift, r = (y - grid.originY) >> grid.shift;
	if (c >= grid.cols || r >= grid.rows) return grid.root;
	return grid.start[(size_t)r * grid.cols + c];
}

int ComputeWalk(const std::vector<GridNode> &nodes, int from, int64_t x, int64_t y)
{
	int at = from;
	while (at >= 0) at = nodes[at].child[ComputeNodeSide(x, y, nodes[at])];
	return at;
}

void ComputePreorder(const std::vector<GridNode> &nodes, int root, std::vector<GridNode> &out, std::vector<int> &newIndex)
{
	const int count = (int)nodes.size();
	newIndex.assign((size_t)count, -1);
	std::vector<int> order, stack;
	order.reserve((size_t)count);
	if (root >= 0 && root < count) stack.push_back(root);
	while (!stack.empty())
	{
		const int at = stack.back();
		stack.pop_back();
		if (newIndex[(size_t)at] >= 0) continue;
		newIndex[(size_t)at] = (int)order.size();
		order.push_back(at);
		// [Doruk-Aksoy] The back child goes on first, so the front one comes right after its parent.
		for (int k = 1; k >= 0; k--)
		{
			const int child = nodes[(size_t)at].child[k];
			if (child >= 0) stack.push_back(child);
		}
	}
	for (int i = 0; i < count; i++)
	{
		if (newIndex[(size_t)i] >= 0) continue;
		newIndex[(size_t)i] = (int)order.size();
		order.push_back(i);
	}
	out.resize((size_t)count);
	for (int i = 0; i < count; i++)
	{
		GridNode n = nodes[(size_t)order[(size_t)i]];
		for (int k = 0; k < 2; k++)
			if (n.child[k] >= 0) n.child[k] = newIndex[(size_t)n.child[k]];
		out[(size_t)i] = n;
	}
}

void ComputeRenumberGrid(StartGrid &grid, const std::vector<int> &newIndex)
{
	if (grid.root >= 0) grid.root = newIndex[(size_t)grid.root];
	for (int &s : grid.start)
		if (s >= 0) s = newIndex[(size_t)s];
}

void ComputeStartLists(const StartGrid &grid, int nodes, int subs, StartLists &out)
{
	out.atNode.assign((size_t)nodes, -1);
	out.atSub.assign((size_t)subs, -1);
	out.next.resize(grid.start.size());
	for (size_t cell = grid.start.size(); cell-- > 0;)
	{
		const int at = grid.start[cell];
		int &head = at >= 0 ? out.atNode[(size_t)at] : out.atSub[(size_t)(-1 - at)];
		out.next[cell] = head;
		head = (int)cell;
	}
}

void ComputeRestart(StartGrid &grid, StartLists &lists, const std::vector<ReplacedPart> &parts)
{
	std::vector<int> kept(parts.size(), -1);
	for (size_t p = 0; p < parts.size(); p++)
	{
		const auto take = [&](int &head)
		{
			for (int cell = head; cell >= 0;)
			{
				const int next = lists.next[(size_t)cell];
				grid.start[(size_t)cell] = parts[p].to;
				lists.next[(size_t)cell] = kept[p];
				kept[p] = cell;
				cell = next;
			}
			head = -1;
		};
		for (int n : parts[p].nodes) take(lists.atNode[(size_t)n]);
		for (int s : parts[p].subs) take(lists.atSub[(size_t)s]);
	}
	// [Doruk-Aksoy] Only once every part gave up its lists, as a start may stand where one of them was.
	for (size_t p = 0; p < parts.size(); p++)
	{
		const int to = parts[p].to;
		(to >= 0 ? lists.atNode[(size_t)to] : lists.atSub[(size_t)(-1 - to)]) = kept[p];
	}
}

}} // namespace zx::bspgrid
