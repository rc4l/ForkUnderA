// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "menu/optionindent_compute.h"

namespace zx {

int ComputeOptionMenuIndent(int menuIndent, int screenWidth, int cleanWidth, int cleanScale)
{
	const int beyond = menuIndent + 40 - cleanWidth / 2;
	const int indent = screenWidth / 2 + (beyond > 0 ? beyond : 0) * cleanScale;
	// [rc4l] Labels wider than the screen still leave the old kludge's 40 clean pixels for their values.
	const int last = screenWidth - 40 * cleanScale;
	return indent < last ? indent : last;
}

} // namespace zx
