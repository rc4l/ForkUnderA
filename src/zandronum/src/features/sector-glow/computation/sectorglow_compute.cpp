// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sector-glow/computation/sectorglow_compute.h"

namespace zx { namespace sectorglow {

Glow ComputePlaneGlow(unsigned color, float height, bool flatGlows, const float flatColor[3], float flatHeight)
{
	Glow g = { 0.f, 0.f, 0.f, 0.f, false };
	if (color == kGlowFromFlat)
	{
		if (flatGlows)
		{
			g.r = flatColor[0];
			g.g = flatColor[1];
			g.b = flatColor[2];
			g.height = flatHeight;
			g.on = true;
		}
	}
	else if (color != kGlowOff)
	{
		g.r = ((color >> 16) & 0xff) / 255.f;
		g.g = ((color >> 8) & 0xff) / 255.f;
		g.b = (color & 0xff) / 255.f;
		g.height = height;
		g.on = height > 0;
	}
	return g;
}

bool ComputeSameFlatGlow(const FlatGlow &a, const FlatGlow &b)
{
	return a.glows == b.glows && a.color[0] == b.color[0] && a.color[1] == b.color[1] && a.color[2] == b.color[2] && a.height == b.height;
}

unsigned ComputeAcsGlowColor(int r, int g, int b)
{
	if (r == -1)
		return kGlowOff;
	return (unsigned(r & 0xff) << 16) | (unsigned(g & 0xff) << 8) | unsigned(b & 0xff);
}

unsigned ComputeSpecialGlowColor(int height, int r, int g, int b)
{
	if (height < 0)
		return kGlowOff;
	return (unsigned(r & 0xff) << 16) | (unsigned(g & 0xff) << 8) | unsigned(b & 0xff);
}

}} // namespace zx::sectorglow
