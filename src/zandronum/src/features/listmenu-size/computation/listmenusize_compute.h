// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] MENUDEF ListMenu `Size`: the canvas a list menu's items draw on and the pointer mapped onto it (uzdoom@acd71f7019, f1b0f32786, 497c474fee).

#ifndef ZX_LISTMENUSIZE_COMPUTE_H
#define ZX_LISTMENUSIZE_COMPUTE_H

namespace zx { namespace listmenusize {

// [Doruk-Aksoy] A descriptor's width: unset, `Size clean`, `Size optclean`, or else a virtual width.
enum { kListMenuUnset = 0, kListMenuClean = -1, kListMenuOptClean = -2 };

// [Doruk-Aksoy] The clean-scaled 320x200 page, or a virtual width by height fitted to the screen as a 4:3 page.
struct Canvas { bool clean; int width, height; };

// [Doruk-Aksoy] UZDoom's DisplayWidth/DisplayHeight with m_cleanscale off: optclean is 320 by 200, unset or clean the clean page.
Canvas ComputeListMenuCanvas(int virtWidth, int virtHeight);

// [Doruk-Aksoy] A `Size` word's value, kListMenuUnset for a word that is neither clean nor optclean.
int ComputeListMenuSizeWord(const char *word);

// [Doruk-Aksoy] A screen pixel on the canvas: about the screen's middle by the clean scale, or across (fx, fy, fw, fh), the rect a virtual canvas fills.
void ComputeListMenuPointer(const Canvas &c, int x, int y, int screenW, int screenH, int cleanX, int cleanY,
	double fx, double fy, double fw, double fh, int &outX, int &outY);

}} // namespace zx::listmenusize

#endif // ZX_LISTMENUSIZE_COMPUTE_H
