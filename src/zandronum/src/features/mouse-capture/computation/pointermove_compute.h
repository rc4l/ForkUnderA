// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which of Windows' mouse-move messages are the pointer moving, for the Win32 input backend.
#ifndef ZX_POINTERMOVE_COMPUTE_H
#define ZX_POINTERMOVE_COMPUTE_H

namespace zx {

// [Doruk-Aksoy] Where the last mouse-move message put the pointer, in window pixels.
struct PointerSeen
{
	bool any = false;
	int x = 0, y = 0;
};

// [Doruk-Aksoy] True when (x, y) differs from the last move seen, which it then becomes; Windows repeats a move in place whenever a window under or over the pointer changes.
bool ComputePointerMoved(PointerSeen &seen, int x, int y);

} // namespace zx

#endif // ZX_POINTERMOVE_COMPUTE_H
