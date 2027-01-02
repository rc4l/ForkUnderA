// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/computation/rowlist_compute.h"

#include <algorithm>

namespace zx
{

namespace
{

// [rc4l] The first row at or below `y`.
int RowFrom(const RowList &list, int y)
{
	return static_cast<int>(std::lower_bound(list.tops.begin(), list.tops.end(), y) - list.tops.begin());
}

int ClampFirst(const RowList &list, int first)
{
	return std::max(0, std::min(first, ComputeListMaxFirst(list)));
}

} // namespace

RowList ComputeRowList(const std::vector<int> &gaps, int rowHeight, int view)
{
	RowList out;
	out.rowHeight = std::max(1, rowHeight);
	out.view = std::max(0, view);
	out.tops.clear();

	int y = 0;
	for (std::size_t i = 0; i < gaps.size(); ++i)
	{
		if (i > 0)
			y += gaps[i];
		out.tops.push_back(y);
		y += out.rowHeight;
	}
	out.tops.push_back(y);
	return out;
}

int ComputeListMaxOffset(const RowList &list)
{
	return std::max(0, list.tops.back() - list.view);
}

int ComputeListMaxFirst(const RowList &list)
{
	return RowFrom(list, ComputeListMaxOffset(list));
}

int ComputeListOffset(const RowList &list, int first)
{
	return std::min(list.tops[ClampFirst(list, first)], ComputeListMaxOffset(list));
}

int ComputeListFirstAt(const RowList &list, int offset)
{
	const int after = ClampFirst(list, RowFrom(list, offset));
	if (after > 0 && offset - list.tops[after - 1] < list.tops[after] - offset)
		return after - 1;
	return after;
}

int ComputeListReveal(const RowList &list, int first, int from, int row)
{
	first = ClampFirst(list, first);
	if (row < 0 || row >= list.Rows())
		return first;

	const int bottom = list.tops[row] + list.rowHeight;
	if (bottom > ComputeListOffset(list, first) + list.view)
		first = RowFrom(list, bottom - list.view);

	// [rc4l] Last, so the row itself wins when the rows above it do not fit as well.
	from = std::max(0, std::min(from, row));
	while (from < row && bottom - list.tops[from] > list.view)
		++from;
	if (list.tops[from] < ComputeListOffset(list, first))
		first = from;
	return ClampFirst(list, first);
}

int ComputeListPage(const RowList &list, int first, int direction)
{
	const int page = std::max(list.rowHeight, list.view - list.rowHeight);
	first = ClampFirst(list, first);
	return ClampFirst(list, RowFrom(list, list.tops[first] + direction * page));
}

int ComputeListRowAt(const RowList &list, int offset, int y)
{
	if (y < 0 || y >= list.view)
		return -1;

	const int at = y + offset;
	const int row = static_cast<int>(std::upper_bound(list.tops.begin(), list.tops.end(), at) - list.tops.begin()) - 1;
	return (row >= 0 && row < list.Rows() && at < list.tops[row] + list.rowHeight) ? row : -1;
}

int ComputeMenuBoxHeight(const LetterHeights &letters)
{
	return std::max(9, std::max(letters.plain + 2, letters.tallest + 1));
}

int ComputeOptionRowHeight(int linespacing, const LetterHeights &letters)
{
	return std::max(linespacing, ComputeMenuBoxHeight(letters));
}

} // namespace zx
