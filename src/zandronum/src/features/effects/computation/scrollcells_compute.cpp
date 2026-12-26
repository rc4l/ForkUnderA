// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/effects/computation/scrollcells_compute.h"

#include <algorithm>

namespace zx { namespace effects {

namespace {

// [Doruk-Aksoy] A cell is 128 map units a side.
const int64_t kCell = int64_t(128) << 16;

size_t CellOf(int64_t at, int64_t origin, size_t count)
{
	return at <= origin ? 0 : size_t(std::min<int64_t>((at - origin) / kCell, int64_t(count) - 1));
}

} // namespace

void ScrollCells::Reset(const ScrollBox &bounds)
{
	x = bounds.left;
	y = bounds.bottom;
	columns = size_t(std::max<int64_t>(bounds.right - bounds.left, 0) / kCell) + 1;
	rows = size_t(std::max<int64_t>(bounds.top - bounds.bottom, 0) / kCell) + 1;
	cells.assign(columns * rows, 0);
}

ScrollCells::Span ScrollCells::ComputeSpan(const ScrollBox &box) const
{
	return Span{ CellOf(box.left, x, columns), CellOf(box.bottom, y, rows), CellOf(box.right, x, columns), CellOf(box.top, y, rows) };
}

void ScrollCells::Mark(const ScrollBox &box)
{
	const Span s = ComputeSpan(box);
	for (size_t row = s.bottom; row <= s.top; row++)
		std::fill(cells.begin() + row * columns + s.left, cells.begin() + row * columns + s.right + 1, (unsigned char)1);
}

bool ScrollCells::ComputeNear(const ScrollBox &box) const
{
	const Span s = ComputeSpan(box);
	for (size_t row = s.bottom; row <= s.top; row++)
		for (size_t column = s.left; column <= s.right; column++)
			if (cells[row * columns + column] != 0) return true;
	return false;
}

}} // namespace zx::effects
