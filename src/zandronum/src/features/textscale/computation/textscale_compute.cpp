// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] See textscale_compute.h.

#include "features/textscale/computation/textscale_compute.h"

#include <algorithm>

namespace zx { namespace textscale {

int ComputeAutoTextScale(int screenWidth, int screenHeight)
{
	// [Doruk-Aksoy] uzdoom@src/common/2d/v_draw.cpp GetUIScale, uiscale 0.
	const int fit = std::max(1, std::min(screenHeight / 400, screenWidth / 640));
	const int most = std::max(screenHeight / 200, screenWidth / 320);
	return std::max(1, std::min(fit, most));
}

VirtualScreen ComputeTextScaleScreen(bool scaleText, int virtualWidth, int virtualHeight, int screenWidth, int screenHeight)
{
	VirtualScreen v = { screenWidth, screenHeight, false };
	if (!scaleText) return v;
	if (virtualWidth <= 0 || virtualHeight <= 0)
	{
		const int scale = ComputeAutoTextScale(screenWidth, screenHeight);
		v.width = screenWidth / scale;
		v.height = screenHeight / scale;
	}
	else
	{
		v.width = virtualWidth;
		v.height = virtualHeight;
	}
	v.scaled = v.width != screenWidth || v.height != screenHeight;
	return v;
}

int ComputeVirtualSizeSetting(int value)
{
	if (value <= 0) return 0;
	return value < 32 ? 32 : value;
}

}} // namespace zx::textscale
