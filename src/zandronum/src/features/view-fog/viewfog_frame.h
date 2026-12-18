// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The view fog a frame draws, found from the render copy before the frame's passes.

#ifndef ZX_VIEWFOG_FRAME_H
#define ZX_VIEWFOG_FRAME_H

#include "features/view-fog/computation/viewfog_compute.h"

namespace zx { namespace viewfog {

// [Doruk-Aksoy] The console player's fog this frame: whether one is drawn, its slot and look now, where it is measured from, and the game clock its churn moves by.
struct FrameFog
{
	bool on = false;
	FogSlot slot;
	FogLook look;
	bool fromEye = true;               // [Doruk-Aksoy] each pass measures from its own eye
	double centre[3] = { 0, 0, 0 };    // [Doruk-Aksoy] else from here, in map units, moved as each pass moves its eye
	double seconds = 0;
};

// [Doruk-Aksoy] This frame's fog, after R_SetupFrame has chosen the view.
FrameFog DrawnFrameFog();

}} // namespace zx::viewfog

#endif // ZX_VIEWFOG_FRAME_H
