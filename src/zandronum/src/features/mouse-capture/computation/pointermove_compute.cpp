// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mouse-capture/computation/pointermove_compute.h"

namespace zx {

bool ComputePointerMoved(PointerSeen &seen, int x, int y)
{
	const bool moved = !seen.any || seen.x != x || seen.y != y;
	seen.any = true;
	seen.x = x;
	seen.y = y;
	return moved;
}

} // namespace zx
