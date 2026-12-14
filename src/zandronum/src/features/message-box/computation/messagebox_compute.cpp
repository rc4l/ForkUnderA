// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/message-box/computation/messagebox_compute.h"

namespace zx
{

int ComputeMessageBoxOption(int x, int y, int screenWidth, int screenHeight, int xfac, int yfac, int left, int right, int top, int rowHeight)
{
	const int vx = (x - screenWidth / 2) / xfac + 160;
	const int vy = (y - screenHeight / 2) / yfac + 100;
	if (vx < left || vx > right || vy < top || vy >= top + 2 * rowHeight) return -1;
	return vy >= top + rowHeight;
}

MessageBoxPointer ComputeMessageBoxPointer(int option, int selection, bool release)
{
	if (option < 0) return { selection, -1 };
	return { option, release ? option == 0 : -1 };
}

} // namespace zx
