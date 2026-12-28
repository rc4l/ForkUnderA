// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/server-browser/computation/listlayout_compute.h"

#include <algorithm>

namespace zx
{

namespace
{

const int kShippedRowHeight = 16;
const int kShippedCountGap = 68;  // from the player count's left edge to the ping's right one
const int kIconRoom = 12;
const int kColumnGap = 8;

const int kDetailRight = 596;
const int kDetailPad = 10;
const int kButtonHeight = 16;

const int kStripHeight = 90;
const int kStripInfoWidth = 184;
const int kStripPlayersWidth = 144;
const int kStripGap = 14;

int RowHeight(const ListLayoutIn &in)
{
	if (in.rowHeight > 0)
		return std::max(in.rowHeight, in.fontHeight + 2);
	return in.ownFont ? std::max(kShippedRowHeight, in.fontHeight + 4) : kShippedRowHeight;
}

int CountGap(const ListLayoutIn &in)
{
	return in.ownFont ? std::max(kShippedCountGap, in.countWidth + kIconRoom + in.pingWidth + kColumnGap) : kShippedCountGap;
}

// [Doruk-Aksoy] The details beside the list, as the menu shipped.
void PlaceBeside(const ListLayoutIn &in, ListLayout &out)
{
	out.columns = false;
	out.detail = { 418, in.detailTop, kDetailRight, in.detailBottom };
	out.info = { out.detail.left + kDetailPad, out.detail.right - kDetailPad };
	out.files = out.info;
	out.players = out.info;
	out.listRight = out.detail.left - 8;
	out.filesMaxHeight = 88;
	out.playersMaxHeight = 56;
}

// [Doruk-Aksoy] The details in a strip under a list as wide as the menu, in three columns.
void PlaceBelow(const ListLayoutIn &in, ListLayout &out)
{
	out.columns = true;
	out.detail = { 44, in.detailBottom - kStripHeight, kDetailRight, in.detailBottom };

	const int left = out.detail.left + kDetailPad;
	const int right = out.detail.right - kDetailPad;
	out.info = { left, left + kStripInfoWidth };
	out.players = { right - kStripPlayersWidth, right };
	out.files = { out.info.right + kStripGap, out.players.left - kStripGap };
	out.listRight = kDetailRight;
	out.filesMaxHeight = kStripHeight;
	out.playersMaxHeight = kStripHeight;
}

} // namespace

ListLayout ComputeListLayout(const ListLayoutIn &in)
{
	ListLayout out;
	if (in.layout == BrowserLayout::Split)
		PlaceBeside(in, out);
	else
		PlaceBelow(in, out);

	const int insideBottom = out.detail.bottom - kDetailPad;
	out.button = { out.info.left, insideBottom - kButtonHeight, out.info.right, insideBottom };
	out.infoBottom = out.button.top - 6;
	out.listsBottom = out.columns ? insideBottom : out.infoBottom;

	const int rowsBottom = out.columns ? out.detail.top - 6 : in.rowsBottom;
	out.rowHeight = RowHeight(in);
	out.visibleRows = std::max(1, (rowsBottom - in.rowsTop) / out.rowHeight);

	// [Doruk-Aksoy] The classic cursor is a picture as wide as a row is tall, so the columns start to the right of it.
	const int shift = (in.layout == BrowserLayout::Classic) ? 18 : 0;
	out.cursorX = 45 + shift / 2;
	out.flagX = 48 + shift;
	out.nameX = 84 + shift;
	out.pingRight = out.listRight - 12;
	out.playersX = out.pingRight - CountGap(in);
	return out;
}

} // namespace zx
