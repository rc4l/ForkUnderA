// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/listmenu-size/computation/listmenusize_compute.h"

#include <cctype>

namespace zx { namespace listmenusize {

Canvas ComputeListMenuCanvas(int virtWidth, int virtHeight)
{
	if (virtWidth == kListMenuOptClean) return { false, 320, 200 };
	if (virtWidth <= 0 || virtHeight <= 0) return { true, 320, 200 };
	return { false, virtWidth, virtHeight };
}

int ComputeListMenuSizeWord(const char *word)
{
	const auto is = [word](const char *name) {
		int i = 0;
		for (; word[i] != 0 && name[i] != 0; ++i)
			if (std::tolower(static_cast<unsigned char>(word[i])) != name[i]) return false;
		return word[i] == name[i];
	};
	if (is("clean")) return kListMenuClean;
	if (is("optclean")) return kListMenuOptClean;
	return kListMenuUnset;
}

void ComputeListMenuPointer(const Canvas &c, int x, int y, int screenW, int screenH, int cleanX, int cleanY,
	double fx, double fy, double fw, double fh, int &outX, int &outY)
{
	if (c.clean || fw <= 0 || fh <= 0)
	{
		outX = ((x - (screenW / 2)) / cleanX) + 160;
		outY = ((y - (screenH / 2)) / cleanY) + 100;
		return;
	}
	outX = int((x - fx) * c.width / fw);
	outY = int((y - fy) * c.height / fh);
}

}} // namespace zx::listmenusize
