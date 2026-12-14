// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Where the pointer is on a Yes/No prompt and what it does there, so a pointer leaving the options keeps the highlight Enter answers with.
#ifndef ZX_MESSAGEBOX_COMPUTE_H
#define ZX_MESSAGEBOX_COMPUTE_H

namespace zx
{

// [Doruk-Aksoy] The option under a screen point: 0 Yes, 1 No, -1 neither; the options sit at virtual x left..right, Yes from top and No a row below, the virtual screen 320x200 scaled by xfac and yfac about the screen's centre.
int ComputeMessageBoxOption(int x, int y, int screenWidth, int screenHeight, int xfac, int yfac, int left, int right, int top, int rowHeight);

// [Doruk-Aksoy] The prompt after a pointer event: the highlighted option and the answer, 1 Yes, 0 No, -1 none.
struct MessageBoxPointer
{
	int selection;
	int answer;
};

// [Doruk-Aksoy] A pointer over an option highlights it and a release there answers with it; off the options the highlight stays and a release answers nothing.
MessageBoxPointer ComputeMessageBoxPointer(int option, int selection, bool release);

} // namespace zx

#endif
