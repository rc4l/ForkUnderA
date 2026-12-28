// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/walklinks_compute.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace zx { namespace smartchase {

namespace {

// [Doruk-Aksoy] The least free part of an edge that counts, half a map unit.
const int64_t kLeastFree = kUnit / 2;
// [Doruk-Aksoy] Steps an edge's crossing point is stored in.
const int kCrossSteps = 253;

typedef std::pair<int64_t, int64_t> Span;

int64_t FloorDiv(int64_t a, int64_t b)
{
	return a >= 0 ? a / b : -((-a + b - 1) / b);
}

// [Doruk-Aksoy] One edge from a to b, given the touching spans in order and apart, none ending at or before a.
uint8_t EdgeState(const std::vector<Span> &spans, size_t first, int64_t a, int64_t b)
{
	if (first == spans.size() || spans[first].first >= b)
		return kEdgeWhole;
	int64_t at = a, best = 0, middle = 0;
	auto offer = [&](int64_t end) {
		if (end - at > best)
		{
			best = end - at;
			middle = (at + end) / 2 - a;
		}
	};
	for (size_t k = first; k < spans.size() && spans[k].first < b; k++)
	{
		offer(spans[k].first);
		at = spans[k].second;
	}
	offer(b);
	return best < kLeastFree ? kEdgeShut : (uint8_t)(middle * kCrossSteps / kCell);
}

void MergeSpans(std::vector<Span> &spans)
{
	std::sort(spans.begin(), spans.end());
	size_t kept = 0;
	for (size_t k = 0; k < spans.size(); k++)
	{
		if (kept > 0 && spans[k].first <= spans[kept - 1].second)
			spans[kept - 1].second = std::max(spans[kept - 1].second, spans[k].second);
		else
			spans[kept++] = spans[k];
	}
	spans.resize(kept);
}

// [Doruk-Aksoy] The edges after cells from..to of one axis, along rows lo..hi of the other.
void ReadEdges(const Grid &grid, const std::vector<Wall> &walls, const std::vector<StepPair> &pairs, int radius, bool swapped, int from, int to, int lo, int hi, int layer, std::vector<uint8_t> &out)
{
	const int64_t across = swapped ? grid.y0 : grid.x0, along = swapped ? grid.x0 : grid.y0;
	std::vector<std::vector<Span> > lines((size_t)(to - from + 1));
	// [Doruk-Aksoy] Every edge line a wall this far widened may touch.
	auto each = [&](const Wall &wall, int reach, auto span) {
		const int64_t least = (swapped ? std::min(wall.ay, wall.by) : std::min(wall.ax, wall.bx)) - reach - across;
		const int64_t most = (swapped ? std::max(wall.ay, wall.by) : std::max(wall.ax, wall.bx)) + reach - across;
		const int first = (int)std::max<int64_t>(from, FloorDiv(least, kCell) - 1), last = (int)std::min<int64_t>(to, FloorDiv(most, kCell));
		for (int i = first; i <= last; i++)
		{
			Span found;
			if (ComputeWallSpan(wall, across + (int64_t)(i + 1) * kCell, reach, swapped, found.first, found.second))
				span(i, found);
		}
	};
	for (const Wall &wall : walls)
		each(wall, radius, [&](int i, const Span &span) { lines[(size_t)(i - from)].push_back(span); });
	for (const StepPair &pair : pairs)
		each(pair.a, pair.radius, [&](int i, const Span &span) {
			Span other;
			if (!ComputeWallSpan(pair.b, across + (int64_t)(i + 1) * kCell, pair.radius, swapped, other.first, other.second))
				return;
			const Span both(std::max(span.first, other.first), std::min(span.second, other.second));
			if (both.first < both.second)
				lines[(size_t)(i - from)].push_back(both);
		});
	for (int i = from; i <= to; i++)
	{
		std::vector<Span> &spans = lines[(size_t)(i - from)];
		MergeSpans(spans);
		size_t k = 0;
		for (int j = lo; j <= hi; j++)
		{
			const int64_t a = along + (int64_t)j * kCell;
			while (k < spans.size() && spans[k].second <= a)
				k++;
			const int cell = layer * grid.PerLayer() + (swapped ? i * grid.w + j : j * grid.w + i);
			const bool read = layer == 0 || (grid.active[(size_t)cell] && grid.active[(size_t)(cell + (swapped ? grid.w : 1))]);
			out[(size_t)cell] = read ? EdgeState(spans, k, a, a + kCell) : kEdgeShut;
		}
	}
}

Rect Grow(const Rect &rect, int by, int w, int h)
{
	return Rect{ std::max(0, rect.i0 - by), std::max(0, rect.j0 - by), std::min(w - 1, rect.i1 + by), std::min(h - 1, rect.j1 + by) };
}

} // namespace

Grid ComputeGrid(int64_t minX, int64_t minY, int64_t maxX, int64_t maxY, int64_t maxCells)
{
	Grid grid;
	if (minX > maxX || minY > maxY)
		return grid;
	const int64_t w = (maxX - minX) / kCell + 3, rows = (maxY - minY) / kCell + 3, h = rows + (rows & 1);
	if (w * h > maxCells)
		return grid;
	grid.x0 = (int32_t)(minX - kCell);
	grid.y0 = (int32_t)(minY - kCell);
	grid.w = (int)w;
	grid.h = (int)h;
	return grid;
}

int ComputeCellAt(const Grid &grid, int64_t x, int64_t y)
{
	const int64_t i = FloorDiv(x - grid.x0, kCell), j = FloorDiv(y - grid.y0, kCell);
	return i < 0 || j < 0 || i >= grid.w || j >= grid.h ? -1 : (int)(j * grid.w + i);
}

void Area::Grow(const Area &other)
{
	minX = std::min(minX, other.minX);
	minY = std::min(minY, other.minY);
	maxX = std::max(maxX, other.maxX);
	maxY = std::max(maxY, other.maxY);
}

void ComputeAreaAdded(std::vector<Area> &areas, Area area)
{
	for (size_t i = 0; i < areas.size();)
	{
		if (!areas[i].Meets(area))
		{
			i++;
			continue;
		}
		// [Doruk-Aksoy] It is larger now, so those passed before may meet it.
		area.Grow(areas[i]);
		areas.erase(areas.begin() + i);
		i = 0;
	}
	areas.push_back(area);
}

bool ComputeOnGrid(const Grid &grid, const Area &area)
{
	return area.minX >= grid.x0 && area.minY >= grid.y0 && area.maxX <= grid.x0 + (int64_t)grid.w * kCell && area.maxY <= grid.y0 + (int64_t)grid.h * kCell;
}

bool ComputeCellRect(const Grid &grid, int64_t minX, int64_t minY, int64_t maxX, int64_t maxY, Rect &out)
{
	out.i0 = (int)std::max<int64_t>(0, FloorDiv(minX - grid.x0, kCell));
	out.j0 = (int)std::max<int64_t>(0, FloorDiv(minY - grid.y0, kCell));
	out.i1 = (int)std::min<int64_t>(grid.w - 1, FloorDiv(maxX - grid.x0, kCell));
	out.j1 = (int)std::min<int64_t>(grid.h - 1, FloorDiv(maxY - grid.y0, kCell));
	return out.i0 <= out.i1 && out.j0 <= out.j1;
}

int ComputeSizeGroup(int64_t radius, int64_t height, bool flies)
{
	for (int g = 0; g < kGroups; g++)
		if (kSizeGroups[g].flies == flies && radius <= (int64_t)kSizeGroups[g].radius << 16 && height <= (int64_t)kSizeGroups[g].height << 16)
			return g;
	return -1;
}

bool ComputeMonsterUses(bool playerUse, bool monsterUse, bool flagged, bool oldRules)
{
	return playerUse ? flagged || oldRules : monsterUse;
}

bool ComputeRampStops(int64_t a, int64_t b, int64_t c, int radius, int64_t rise, int64_t step)
{
	return rise > step && (std::abs(a) + std::abs(b)) * radius * 65536 >= step * std::abs(c);
}

bool ComputeLineIsWall(const LineFacts &line, int64_t height, int64_t step)
{
	if (!line.twoSided || line.blocks || line.teleports || line.steep)
		return true;
	const int64_t low = std::min(line.floorFront, line.floorBack), bottom = std::max(line.floorFront, line.floorBack), top = std::min(line.ceilingFront, line.ceilingBack);
	auto shuts = [&](int64_t from, int64_t to) { return from - low > step || to - from < height; };
	if (line.bar)
		return shuts(bottom, std::min(top, line.barLow)) && shuts(std::max(bottom, line.barHigh), top);
	return shuts(bottom, top);
}

bool ComputeWallSpan(const Wall &wall, int64_t at, int64_t radius, bool swapped, int64_t &lo, int64_t &hi)
{
	int64_t ax = wall.ax, ay = wall.ay, bx = wall.bx, by = wall.by;
	if (swapped)
	{
		std::swap(ax, ay);
		std::swap(bx, by);
	}
	if (ax > bx)
	{
		std::swap(ax, bx);
		std::swap(ay, by);
	}
	const int64_t left = at - radius, right = at + radius;
	// [Doruk-Aksoy] Doom's boxes touch nothing they only share an edge with.
	if (bx <= left || ax >= right)
		return false;
	const int64_t dx = bx - ax, dy = by - ay;
	const int64_t y0 = ax < left ? ay + dy * (left - ax) / dx : ay;
	const int64_t y1 = bx > right ? ay + dy * (right - ax) / dx : by;
	lo = std::min(y0, y1) - radius;
	hi = std::max(y0, y1) + radius;
	return true;
}

int64_t ComputeBoxDistance(const Wall &a, const Wall &b)
{
	// [Doruk-Aksoy] Lines that cross are not apart, and otherwise an end of one is where they come closest.
	auto side = [](const Wall &w, int64_t x, int64_t y) {
		const int64_t s = ((int64_t)w.bx - w.ax) * (y - w.ay) - ((int64_t)w.by - w.ay) * (x - w.ax);
		return s > 0 ? 1 : s < 0 ? -1 : 0;
	};
	if (side(a, b.ax, b.ay) * side(a, b.bx, b.by) < 0 && side(b, a.ax, a.ay) * side(b, a.bx, a.by) < 0)
		return 0;
	int64_t best = INT64_MAX;
	auto end = [&best](const Wall &w, int64_t x, int64_t y) {
		const int64_t dx = (int64_t)w.bx - w.ax, dy = (int64_t)w.by - w.ay, ox = x - w.ax, oy = y - w.ay;
		// [Doruk-Aksoy] The farther axis is least at an end, where one axis meets, or where both are equal.
		const int64_t over[] = { 0, 1, ox, oy, ox - oy, ox + oy }, under[] = { 1, 1, dx, dy, dx - dy, dx + dy };
		for (int k = 0; k < 6; k++)
		{
			int64_t n = over[k], d = under[k];
			if (d < 0)
			{
				n = -n;
				d = -d;
			}
			if (d == 0 || n < 0 || n > d)
				continue;
			best = std::min(best, std::max(std::abs(ox - dx * n / d), std::abs(oy - dy * n / d)));
		}
	};
	end(a, b.ax, b.ay);
	end(a, b.bx, b.by);
	end(b, a.ax, a.ay);
	end(b, a.bx, a.by);
	return best;
}

bool ComputeStep(const LineFacts &line, bool flies, int32_t &low, int32_t &high)
{
	low = (int32_t)(std::min(flies ? line.ceilingFront : line.floorFront, flies ? line.ceilingBack : line.floorBack) / (65536 / kUnit));
	high = (int32_t)(std::max(line.floorFront, line.floorBack) / (65536 / kUnit));
	return line.floorFront != line.floorBack || (flies && line.ceilingFront != line.ceilingBack);
}

int32_t ComputeStepSpan(const SizeGroup &size)
{
	return (size.flies ? -size.height : 24) * kUnit;
}

void ComputeStepPairs(const std::vector<StepLine> &lines, int radius, int32_t span, std::vector<StepPair> &out)
{
	std::vector<std::pair<int32_t, int>> order;
	for (size_t k = 0; k < lines.size(); k++)
		order.push_back({ std::min(lines[k].line.ax, lines[k].line.bx), (int)k });
	std::sort(order.begin(), order.end());
	for (size_t m = 0; m < order.size(); m++)
	{
		const StepLine &a = lines[(size_t)order[m].second];
		const int32_t right = std::max(a.line.ax, a.line.bx) + 2 * radius;
		for (size_t n = m + 1; n < order.size() && order[n].first < right; n++)
		{
			const StepLine &b = lines[(size_t)order[n].second];
			if (std::max(a.high, b.high) - std::min(a.low, b.low) <= span)
				continue;
			const int64_t shared = 2 * radius - ComputeBoxDistance(a.line, b.line);
			if (shared > 0)
				out.push_back(StepPair{ a.line, b.line, radius + (int)std::max<int64_t>(0, (kCell + 3 - shared) / 2) });
		}
	}
}

void ComputeLinks(const Grid &grid, const std::vector<Wall> &walls, const std::vector<StepPair> &pairs, int radius, const Rect &rect, Links &links, int layer)
{
	const size_t cells = (size_t)grid.Cells();
	if (links.dirs.size() != cells)
	{
		links.dirs.assign(cells, 0);
		links.east.assign(cells, kEdgeShut);
		links.north.assign(cells, kEdgeShut);
	}
	// [Doruk-Aksoy] The rect's own edges and those its west and south neighbours keep; the grid's outer edges stay shut.
	ReadEdges(grid, walls, pairs, radius, false, std::max(0, rect.i0 - 1), std::min(grid.w - 2, rect.i1), rect.j0, rect.j1, layer, links.east);
	ReadEdges(grid, walls, pairs, radius, true, std::max(0, rect.j0 - 1), std::min(grid.h - 2, rect.j1), rect.i0, rect.i1, layer, links.north);

	const Rect grown = Grow(rect, 1, grid.w, grid.h);
	const int w = grid.w;
	auto east = [&](int c) { return links.east[(size_t)c]; };
	auto north = [&](int c) { return links.north[(size_t)c]; };
	// [Doruk-Aksoy] A corner is crossed only where all four edges meeting there are whole, since a walker is wider than a cell and nothing can then stand inside.
	auto corner = [&](int c) { return (east(c) & north(c) & north(c + 1) & east(c + w)) == kEdgeWhole; };
	for (int j = grown.j0; j <= grown.j1; j++)
	{
		for (int i = grown.i0; i <= grown.i1; i++)
		{
			const int c = layer * grid.PerLayer() + j * w + i;
			const bool right = i + 1 < w, up = j + 1 < grid.h, left = i > 0, down = j > 0;
			unsigned dirs = 0;
			if (right && east(c) != kEdgeShut) dirs |= 1u << 0;
			if (up && north(c) != kEdgeShut) dirs |= 1u << 2;
			if (left && east(c - 1) != kEdgeShut) dirs |= 1u << 4;
			if (down && north(c - w) != kEdgeShut) dirs |= 1u << 6;
			if (right && up && corner(c)) dirs |= 1u << 1;
			if (left && up && corner(c - 1)) dirs |= 1u << 3;
			if (left && down && corner(c - w - 1)) dirs |= 1u << 5;
			if (right && down && corner(c - w)) dirs |= 1u << 7;
			links.dirs[(size_t)c] = (uint8_t)dirs;
		}
	}
}

int ComputeEdgeCrossing(uint8_t edge)
{
	return edge >= kEdgeShut ? kCell / 2 : (edge * kCell + kCrossSteps / 2) / kCrossSteps;
}

uint8_t ComputeEdgeOf(const Grid &grid, const Links &links, int cell, int dir)
{
	switch (dir)
	{
	case 0: return links.east[(size_t)cell];
	case 2: return links.north[(size_t)cell];
	case 4: return links.east[(size_t)(cell - 1)];
	case 6: return links.north[(size_t)(cell - grid.w)];
	default: return kEdgeWhole;
	}
}

void ComputeExitPoint(const Grid &grid, const Links &links, int cell, int dir, int64_t x, int64_t y, int64_t &outx, int64_t &outy)
{
	const int64_t x0 = grid.x0 + (int64_t)(cell % grid.w) * kCell, y0 = grid.y0 + (int64_t)grid.RowOf(cell) * kCell;
	outx = kDirX[dir] > 0 ? x0 + kCell : x0;
	outy = kDirY[dir] > 0 ? y0 + kCell : y0;
	if (dir & 1)
		return;
	const bool sideways = kDirX[dir] != 0;
	const uint8_t edge = ComputeEdgeOf(grid, links, cell, dir);
	int64_t &along = sideways ? outy : outx;
	const int64_t from = sideways ? y0 : x0, at = sideways ? y : x;
	along = edge == kEdgeWhole ? std::max(from, std::min(from + kCell, at)) : from + ComputeEdgeCrossing(edge);
}

int ComputeStandingCell(const Grid &grid, const Links &links, int64_t x, int64_t y, int64_t reach, int layer)
{
	const int first = layer * grid.PerLayer(), inLayer = ComputeCellAt(grid, x, y), own = first + inLayer;
	if (inLayer < 0)
		return -1;
	if (links.dirs[(size_t)own] != 0)
		return own;
	int best = -1;
	int64_t least = reach;
	auto offer = [&](int i, int j) {
		const int beside = ComputeCellAt(grid, x + (int64_t)i * kCell, y + (int64_t)j * kCell), cell = first + beside;
		if (beside < 0)
			return;
		for (int e = 0; e < 8; e += 2)
		{
			if (!(links.dirs[(size_t)cell] >> e & 1))
				continue;
			int64_t ex, ey;
			ComputeExitPoint(grid, links, cell, e, x, y, ex, ey);
			const int64_t away = std::max(std::abs(ex - x), std::abs(ey - y));
			if (away < least)
			{
				best = cell;
				least = away;
			}
		}
	};
	// [Doruk-Aksoy] Nothing in a ring is nearer than all the rings inside it are wide; the cells straight across come first, so they win a tie.
	for (int ring = 1; best < 0 && (int64_t)(ring - 1) * kCell < reach; ring++)
	{
		for (int off = 0; off <= ring; off++)
			for (int d = 0; d < 8; d += 2)
			{
				const int i = kDirX[d] * ring, j = kDirY[d] * ring;
				offer(i + kDirY[d] * off, j + kDirX[d] * off);
				if (off > 0 && off < ring)
					offer(i - kDirY[d] * off, j - kDirX[d] * off);
			}
	}
	return best;
}

bool ComputePenned(const Grid &grid, const Links &links, int cell, int most, Rect &out)
{
	std::vector<uint8_t> seen((size_t)grid.PerLayer(), 0);
	std::vector<int> cells(1, cell);
	seen[(size_t)cell] = 1;
	out = Rect{ grid.w, grid.h, -1, -1 };
	for (size_t at = 0; at < cells.size(); at++)
	{
		const int c = cells[at], i = c % grid.w, j = c / grid.w;
		if ((int)cells.size() >= most || i <= 1 || j <= 1 || i >= grid.w - 2 || j >= grid.h - 2)
			return false;
		out = Rect{ std::min(out.i0, i), std::min(out.j0, j), std::max(out.i1, i), std::max(out.j1, j) };
		for (int d = 0; d < 8; d++)
		{
			const int next = c + kDirY[d] * grid.w + kDirX[d];
			if (!(links.dirs[(size_t)c] >> d & 1) || seen[(size_t)next])
				continue;
			seen[(size_t)next] = 1;
			cells.push_back(next);
		}
	}
	return true;
}

bool ComputeStepLinked(const Grid &grid, const Links &links, int from, int to)
{
	const int dx = to % grid.w - from % grid.w, dy = to / grid.w - from / grid.w;
	if (dx == 0 && dy == 0)
		return true;
	if (dx < -1 || dx > 1 || dy < -1 || dy > 1)
		return false;
	auto leads = [&](int cell, int x, int y) {
		int d = 0;
		while (kDirX[d] != x || kDirY[d] != y)
			d++;
		return (links.dirs[(size_t)cell] >> d & 1) != 0;
	};
	if (leads(from, dx, dy))
		return true;
	return dx != 0 && dy != 0 &&
		((leads(from, dx, 0) && leads(from + dx, 0, dy)) || (leads(from, 0, dy) && leads(from + dy * grid.w, dx, 0)));
}

bool ComputePockets(const Grid &grid, const Links &links, const Rect &inLayer, Pockets &pockets, int layer)
{
	const int w = (grid.w + 1) / 2, h = (grid.Rows() + 1) / 2;
	const Rect rect = { inLayer.i0, inLayer.j0 + layer * grid.h, inLayer.i1, inLayer.j1 + layer * grid.h };
	if (pockets.of.size() != (size_t)grid.Cells() || pockets.w != w)
	{
		pockets.w = w;
		pockets.h = h;
		pockets.of.assign((size_t)grid.Cells(), 0);
		pockets.links.assign((size_t)w * h * 4, 0);
	}
	const Rect cells = Grow(rect, 1, grid.w, grid.Rows());
	const Rect blocks = { cells.i0 / 2, cells.j0 / 2, cells.i1 / 2, cells.j1 / 2 };
	auto inside = [&](int i, int j) { return i < grid.w && j < grid.Rows(); };
	for (int bj = blocks.j0; bj <= blocks.j1; bj++)
	{
		for (int bi = blocks.i0; bi <= blocks.i1; bi++)
		{
			// [Doruk-Aksoy] Four cells need at most three passes for the lowest number of a pocket to reach all of it.
			int id[4] = { 0, 1, 2, 3 };
			for (int pass = 0; pass < 3; pass++)
			{
				for (int k = 0; k < 4; k++)
				{
					const int i = bi * 2 + (k & 1), j = bj * 2 + (k >> 1);
					if (!inside(i, j))
						continue;
					const unsigned dirs = links.dirs[(size_t)(j * grid.w + i)];
					for (int d = 0; d < 8; d++)
					{
						const int x = (k & 1) + kDirX[d], y = (k >> 1) + kDirY[d];
						if ((dirs >> d & 1) && x >= 0 && x < 2 && y >= 0 && y < 2)
							id[k] = std::min(id[k], id[y * 2 + x]);
					}
				}
			}
			for (int k = 0; k < 4; k++)
			{
				const int i = bi * 2 + (k & 1), j = bj * 2 + (k >> 1);
				if (inside(i, j))
					pockets.of[(size_t)(j * grid.w + i)] = (uint8_t)id[k];
			}
		}
	}
	bool changed = false;
	const Rect around = Grow(blocks, 1, w, h);
	for (int bj = around.j0; bj <= around.j1; bj++)
	{
		for (int bi = around.i0; bi <= around.i1; bi++)
		{
			uint32_t *out = &pockets.links[(size_t)(bj * w + bi) * 4];
			const uint32_t before[4] = { out[0], out[1], out[2], out[3] };
			std::fill(out, out + 4, 0u);
			for (int k = 0; k < 4; k++)
			{
				const int i = bi * 2 + (k & 1), j = bj * 2 + (k >> 1);
				if (!inside(i, j))
					continue;
				const int c = j * grid.w + i;
				for (int d = 0; d < 8; d++)
				{
					if (!(links.dirs[(size_t)c] >> d & 1))
						continue;
					const int ni = i + kDirX[d], nj = j + kDirY[d], dx = ni / 2 - bi, dy = nj / 2 - bj;
					if (dx == 0 && dy == 0)
						continue;
					int blockDir = 0;
					while (kDirX[blockDir] != dx || kDirY[blockDir] != dy)
						blockDir++;
					out[pockets.of[(size_t)c]] |= 1u << (blockDir * 4 + pockets.of[(size_t)(nj * grid.w + ni)]);
				}
			}
			changed |= !std::equal(out, out + 4, before);
		}
	}
	return changed;
}

}} // namespace zx::smartchase
