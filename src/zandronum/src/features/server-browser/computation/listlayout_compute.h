// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Where the server list and the details of the selected server sit in each layout a FUABROWS lump can pick, in the menu's 640x400 units.

#ifndef ZX_LISTLAYOUT_COMPUTE_H
#define ZX_LISTLAYOUT_COMPUTE_H

#include "features/menu-style/computation/browserstyle_compute.h"

namespace zx
{

struct LayoutSpan
{
	int left;
	int right;
};

struct LayoutBox
{
	int left;
	int top;
	int right;
	int bottom;
};

// [Doruk-Aksoy] What a layout is fitted to: the room under the header and the size of the rows' font.
struct ListLayoutIn
{
	BrowserLayout layout;
	int rowsTop;
	int rowsBottom;
	int detailTop;
	int detailBottom;

	int rowHeight;   // the style's own, 0 to follow the font
	int fontHeight;
	bool ownFont;    // the rows have a font of their own, so its widths move the columns
	int countWidth;  // the widest player count
	int pingWidth;   // the widest ping, or its title when that is wider
};

struct ListLayout
{
	int listRight;
	int rowHeight;
	int visibleRows;

	int cursorX;
	int flagX;
	int nameX;
	int playersX;
	int pingRight;

	bool columns;  // the details stand side by side, not one under the other
	LayoutBox detail;
	LayoutBox button;
	LayoutSpan info;
	LayoutSpan files;
	LayoutSpan players;
	int infoBottom;
	int listsBottom;
	int filesMaxHeight;
	int playersMaxHeight;
};

ListLayout ComputeListLayout(const ListLayoutIn &in);

} // namespace zx

#endif // ZX_LISTLAYOUT_COMPUTE_H
