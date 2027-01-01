// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/linegrid_compute.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace zx { namespace leveledit {

namespace {

// [Doruk-Aksoy] How far past a cell's edge a line still counts in it, over any rounding of either.
const double kGridMargin = 1.0 / 16;

int CellAt(double at, double from, double size, int count)
{
	return int(std::min(std::max(std::floor((at - from) / size), 0.0), double(count - 1)));
}

} // namespace

Box ComputeBoxOf(const Segment &s)
{
	return Box{ std::min(s.a.x, s.b.x), std::max(s.a.x, s.b.x), std::min(s.a.y, s.b.y), std::max(s.a.y, s.b.y) };
}

void ComputeWiden(Box &box, const Point &at)
{
	box.left = std::min(box.left, at.x);
	box.right = std::max(box.right, at.x);
	box.low = std::min(box.low, at.y);
	box.high = std::max(box.high, at.y);
}

bool ComputeBoxesMeet(const Box &a, const Box &b, double margin)
{
	return a.left <= b.right + margin && b.left <= a.right + margin && a.low <= b.high + margin && b.low <= a.high + margin;
}

std::vector<int> ComputeCellsOf(const Segment &s, const GridShape &grid, double margin)
{
	std::vector<int> cells;
	const Point &low = s.a.y <= s.b.y ? s.a : s.b, &high = s.a.y <= s.b.y ? s.b : s.a;
	const int first = CellAt(low.y - margin, grid.y, grid.size, grid.rows), last = CellAt(high.y + margin, grid.y, grid.size, grid.rows);
	// [Doruk-Aksoy] The line's x at a height, kept on the line.
	const auto across = [&low, &high](double y) {
		const double t = high.y > low.y ? std::min(std::max((y - low.y) / (high.y - low.y), 0.0), 1.0) : 0;
		return low.x + (high.x - low.x) * t;
	};
	for (int row = first; row <= last; row++)
	{
		double from = across(grid.y + row * grid.size - margin), to = across(grid.y + (row + 1) * grid.size + margin);
		if (row == first)
			from = low.x;
		if (row == last)
			to = high.x;
		const int left = CellAt(std::min(from, to) - margin, grid.x, grid.size, grid.cols), right = CellAt(std::max(from, to) + margin, grid.x, grid.size, grid.cols);
		for (int col = left; col <= right; col++)
			cells.push_back(row * grid.cols + col);
	}
	return cells;
}

GridShape ComputeGridOver(const Box &box, double size, int most)
{
	const double wide = std::max(box.right - box.left, box.high - box.low);
	const double cell = std::max(size, wide / most);
	return GridShape{ box.left, box.low, cell, std::max(int(std::ceil((box.right - box.left) / cell)), 1), std::max(int(std::ceil((box.high - box.low) / cell)), 1) };
}

void LineGrid::Start(const GridShape &shape)
{
	m_shape = shape;
	m_cells.assign(size_t(shape.cols) * shape.rows, std::vector<int>());
}

void LineGrid::Put(int line, const Segment &s)
{
	for (int cell : ComputeCellsOf(s, m_shape, kGridMargin))
		m_cells[cell].push_back(line);
}

void LineGrid::Take(int line, const Segment &s)
{
	for (int cell : ComputeCellsOf(s, m_shape, kGridMargin))
	{
		std::vector<int> &lines = m_cells[cell];
		lines.erase(std::remove(lines.begin(), lines.end(), line), lines.end());
	}
}

int LineGrid::Column(double x) const
{
	return CellAt(x, m_shape.x, m_shape.size, m_shape.cols);
}

int LineGrid::Row(double y) const
{
	return CellAt(y, m_shape.y, m_shape.size, m_shape.rows);
}

std::vector<int> LineGrid::Near(const Box &box) const
{
	std::vector<int> lines;
	const int right = Column(box.right + kGridMargin), high = Row(box.high + kGridMargin);
	for (int row = Row(box.low - kGridMargin); row <= high; row++)
	{
		for (int col = Column(box.left - kGridMargin); col <= right; col++)
		{
			const std::vector<int> &cell = Cell(col, row);
			lines.insert(lines.end(), cell.begin(), cell.end());
		}
	}
	std::sort(lines.begin(), lines.end());
	lines.erase(std::unique(lines.begin(), lines.end()), lines.end());
	return lines;
}

}} // namespace zx::leveledit
