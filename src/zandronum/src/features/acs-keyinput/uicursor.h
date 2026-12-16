// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A script UI mode's own animated pointer, shown only over its mode, see README.md.

#ifndef ZX_KEYINPUT_UICURSOR_H
#define ZX_KEYINPUT_UICURSOR_H

#include <cstdint>

namespace zx { namespace keyinput {

// [Doruk-Aksoy] Main thread, each tic: builds the OS cursors a script applied, picks the frame showing, and hands the pointer back when its mode is not frontmost.
void UpdateUiCursor();

}} // namespace zx::keyinput

// [Doruk-Aksoy] Each platform's cursor from width by height BGRA pixels with its hot spot, or null where it has none.
void *I_CreateUiCursor(const uint8_t *bgra, int width, int height, int hotX, int hotY);
// [Doruk-Aksoy] Frees a cursor I_CreateUiCursor made, never the one showing.
void I_DestroyUiCursor(void *cursor);
// [Doruk-Aksoy] Shows a cursor I_CreateUiCursor made over the window, or with null the engine's pointer (vid_cursor's or the OS arrow) again.
void I_ShowUiCursor(void *cursor);

#endif
