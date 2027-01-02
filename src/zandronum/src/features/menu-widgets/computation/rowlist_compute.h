// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] A list of rows scrolled by whole rows in a view of its own height, each row with room above it or none.
#ifndef ZX_ROWLIST_COMPUTE_H
#define ZX_ROWLIST_COMPUTE_H

#include <vector>

namespace zx
{

// [rc4l] In pixels; `tops` is where each row starts from the top of the list, the list's own end last.
struct RowList
{
	std::vector<int> tops;
	int rowHeight;
	int view;

	RowList() : tops(1, 0), rowHeight(1), view(0) {}

	int Rows() const { return static_cast<int>(tops.size()) - 1; }
};

// [rc4l] The list of rows with these gaps above them, the first one's left out since nothing is above it.
RowList ComputeRowList(const std::vector<int> &gaps, int rowHeight, int view);

// [rc4l] The furthest the list scrolls, in pixels and as the row then at the top, which leaves the last row at the bottom of the view.
int ComputeListMaxOffset(const RowList &list);
int ComputeListMaxFirst(const RowList &list);

// [rc4l] How far down the list is with this row at the top, and the row nearest the top when it is this far down.
int ComputeListOffset(const RowList &list, int first);
int ComputeListFirstAt(const RowList &list, int offset);

// [rc4l] The least scroll from `first` that shows `row` and, where they fit, the rows above it from `from`.
int ComputeListReveal(const RowList &list, int first, int from, int row);

// [rc4l] A page down (1) or up (-1), which keeps one row of the last page.
int ComputeListPage(const RowList &list, int first, int direction);

// [rc4l] The row at `y` from the top of the view with the list this far down, or -1 between rows and outside it.
int ComputeListRowAt(const RowList &list, int offset, int y);

// [rc4l] How far down a font's letters reach: its digits and capitals, and the tallest of any.
struct LetterHeights
{
	int plain, tallest;
};

// [rc4l] A menu box's height, one pixel clear above and below the plain letters with a taller one still inside the frame.
int ComputeMenuBoxHeight(const LetterHeights &letters);

// [rc4l] The room on each side of the text in a menu box, which the caret past its end also fits in.
const int kMenuBoxSide = 3;

// [rc4l] The least an option menu's rows stand apart, which leaves a box clear of the rows beside it.
int ComputeOptionRowHeight(int linespacing, const LetterHeights &letters);

} // namespace zx

#endif // ZX_ROWLIST_COMPUTE_H
