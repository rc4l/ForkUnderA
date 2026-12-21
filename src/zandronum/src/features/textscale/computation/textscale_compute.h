// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The virtual screen scaled text is drawn on: a size the player picked, or UZDoom's automatic scale.

#ifndef ZX_TEXTSCALE_COMPUTE_H
#define ZX_TEXTSCALE_COMPUTE_H

namespace zx { namespace textscale {

// [Doruk-Aksoy] uzdoom GetUIScale with uiscale 0: the whole multiple that fits the screen to 640x400, kept within what a 320x200 screen fills.
int ComputeAutoTextScale(int screenWidth, int screenHeight);

struct VirtualScreen
{
	int width;     // [Doruk-Aksoy] the size text is laid out on
	int height;
	bool scaled;   // [Doruk-Aksoy] whether that differs from the real screen, so drawing goes through it
};

// [Doruk-Aksoy] The virtual screen for con_scaletext and con_virtualwidth/height: off is the real screen, a size of 0 is the automatic scale, else the size given.
VirtualScreen ComputeTextScaleScreen(bool scaleText, int virtualWidth, int virtualHeight, int screenWidth, int screenHeight);

// [Doruk-Aksoy] A con_virtualwidth or con_virtualheight as stored: 0 or below is automatic (0), and a size under 32 is 32, below which the menu crashed.
int ComputeVirtualSizeSetting(int value);

}} // namespace zx::textscale

#endif // ZX_TEXTSCALE_COMPUTE_H
