// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Ported from UZDoom src/rendering/r_utility.cpp R_GetGlobVis and R_ClampVisibility, with hw_drawinfo.cpp's division by 32.
#include "features/hwrender/computation/globvis_compute.h"

namespace zx { namespace hwrender {

double ComputeGlobVis(const GlobVisView &view, double visibility)
{
	if (view.screenW <= 0 || view.screenH <= 0 || view.viewW <= 0 || view.focalTangent <= 0 || view.aspectMultiplier <= 0) return 0.0;
	const double kYaspect = 200.0;
	const double vis = visibility < -204.7 ? -204.7 : visibility > 204.7 ? 204.7 : visibility;
	double virtwidth = view.screenW, virtheight = view.screenH;
	if (view.tallerThanWide) virtheight = (virtheight * view.aspectMultiplier) / 48;
	else virtwidth = (virtwidth * view.aspectMultiplier) / 48;
	const double YaspectMul = 320.0 * virtheight / (200.0 * virtwidth);
	const double InvZtoScale = YaspectMul * view.centerX;
	double wallVisibility = vis;
	// [Doruk-Aksoy] R_GetGlobVis's guard against overflowing walls.
	double maxVisForWall = (InvZtoScale * (view.screenW * kYaspect) / (view.viewW * view.screenH * view.focalTangent));
	maxVisForWall = 32767.0 / maxVisForWall;
	if (vis < 0 && vis < -maxVisForWall) wallVisibility = -maxVisForWall;
	else if (vis > 0 && vis > maxVisForWall) wallVisibility = maxVisForWall;
	wallVisibility = InvZtoScale * view.screenW * view.aspectBaseHeight / (view.viewW * view.screenH * 3) * (wallVisibility * view.focalTangent);
	return wallVisibility / view.focalTangent / 32.0;
}

}} // namespace zx::hwrender
