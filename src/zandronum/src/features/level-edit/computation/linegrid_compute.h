// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Lines filed by the square cells they pass through, so a change to a map looks only at what is near it.

#ifndef ZX_LINEGRID_COMPUTE_H
#define ZX_LINEGRID_COMPUTE_H

#include <cstddef>
#include <vector>

#include "features/level-geometry/computation/geometry_compute.h"

namespace zx { namespace leveledit {

using levelgeometry::Point;
using levelgeometry::Segment;

// [Doruk-Aksoy] A grid's corner, its cells' size in map units and how many it has each way; what lies past its edge counts in the cells along it.
struct GridShape
{
	double x, y, size;
	int cols, rows;
};

struct Box
{
	double left, right, low, high;
};
const Box kNoBox = { 1, -1, 1, -1 };
Box ComputeBoxOf(const Segment &s);
void ComputeWiden(Box &box, const Point &at);
bool ComputeBoxesMeet(const Box &a, const Box &b, double margin);

// [Doruk-Aksoy] Every cell within `margin` of a line, each once, row by row.
std::vector<int> ComputeCellsOf(const Segment &s, const GridShape &grid, double margin);

// [Doruk-Aksoy] A grid over a box, its cells no smaller than `size` and no more than `most` each way.
GridShape ComputeGridOver(const Box &box, double size, int most);

class LineGrid
{
public:
	void Start(const GridShape &shape);
	void Put(int line, const Segment &s);
	void Take(int line, const Segment &s);

	// [Doruk-Aksoy] Every line filed in a cell the box meets, each once and in order.
	std::vector<int> Near(const Box &box) const;

	const GridShape &Shape() const { return m_shape; }
	const std::vector<int> &Cell(int col, int row) const { return m_cells[size_t(row) * m_shape.cols + col]; }
	int Column(double x) const;
	int Row(double y) const;

private:
	GridShape m_shape = { 0, 0, 1, 0, 0 };
	std::vector<std::vector<int>> m_cells;
};

}} // namespace zx::leveledit

#endif
