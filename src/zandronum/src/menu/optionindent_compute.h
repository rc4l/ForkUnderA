// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Where an option menu's label column ends and its values begin, as UZDoom's OptionMenu.GetIndent places it (UZDoom's optionmenu.zs).

#ifndef ZX_OPTIONINDENT_COMPUTE_H
#define ZX_OPTIONINDENT_COMPUTE_H

namespace zx {

// [rc4l] The screen x of the indent for a menu whose labels need menuIndent clean pixels: the screen's middle, moved right only by what the labels and a 40-pixel margin need beyond half the clean width, and never past 40 clean pixels from the right edge.
int ComputeOptionMenuIndent(int menuIndent, int screenWidth, int cleanWidth, int cleanScale);

} // namespace zx

#endif // ZX_OPTIONINDENT_COMPUTE_H
