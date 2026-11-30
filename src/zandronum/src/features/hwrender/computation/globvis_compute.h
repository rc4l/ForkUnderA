// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The ZDoom software light mode's visibility constant, as UZDoom gives its shader (R_GetGlobVis / 32), from the view's window and r_visibility.
#ifndef ZX_GLOBVIS_COMPUTE_H
#define ZX_GLOBVIS_COMPUTE_H

namespace zx { namespace hwrender {

// [Doruk-Aksoy] The view as R_GetGlobVis reads it: the screen and view widths in pixels, the view's centre x, its focal tangent, and the aspect helpers' answers for its ratio.
struct GlobVisView
{
	double screenW, screenH, viewW, centerX, focalTangent;
	bool tallerThanWide;     // [Doruk-Aksoy] AspectTallerThanWide(WidescreenRatio)
	int aspectMultiplier;    // [Doruk-Aksoy] AspectMultiplier(WidescreenRatio)
	int aspectBaseHeight;    // [Doruk-Aksoy] AspectBaseHeight(WidescreenRatio)
};

// [Doruk-Aksoy] uGlobVis: R_GetGlobVis(view, visibility) / 32, visibility clamped to UZDoom's +-204.7, 0 for a view with no size.
double ComputeGlobVis(const GlobVisView &view, double visibility);

}} // namespace zx::hwrender

#endif // ZX_GLOBVIS_COMPUTE_H
