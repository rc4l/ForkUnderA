// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/udmf-keys/computation/udmfkeys_compute.h"

namespace zx { namespace udmfkeys {

MapThingHealth ComputeMapThingHealth(int classHealth, double factor)
{
	MapThingHealth result;
	result.health = factor > 0 ? int(classHealth * factor) : -int(factor);
	result.dies = factor == 0;
	result.ownStart = !result.dies && factor != 1;
	return result;
}

GravityMode ComputeMapThingGravityMode(double gravity)
{
	if (gravity < 0) return GravityMode::Absolute;
	if (gravity > 0) return GravityMode::Scale;
	return GravityMode::Float;
}

double ComputeUdmfFriction(double factor)
{
	if (factor < 0) return 0;
	if (factor > 1) return 1;
	return factor;
}

double ComputeUdmfMoveFactor(double factor)
{
	const double least = 1 / 2048.;
	return factor < least ? least : factor;
}

bool ComputeWalkingCrossRefused(bool crossActivation, bool walkingLine, bool aboveFloor, bool onThing)
{
	return crossActivation && walkingLine && aboveFloor && !onThing;
}

unsigned ComputeUdmfColorKey(int value)
{
	return ((unsigned)value & 0xffffffu) | 0xff000000u;
}

unsigned ComputeSpecialColor(unsigned held)
{
	return (held & 0xff000000u) != 0 ? (held & 0xffffffu) : 0xffffffu;
}

unsigned ComputeAdditiveColor(unsigned held)
{
	return (held & 0xff000000u) != 0 ? (held & 0xffffffu) : 0u;
}

unsigned ComputeModulateColor(unsigned color, unsigned by)
{
	unsigned out = color & 0xff000000u;
	for (int shift = 0; shift < 24; shift += 8)
		out |= ((((color >> shift) & 255u) * ((by >> shift) & 255u)) / 255u) << shift;
	return out;
}

bool ComputeSurfaceColored(const SurfaceColors &c)
{
	return c.top != 0xffffffu || c.bottom != 0xffffffu || c.add != 0u;
}

void ComputeSurfaceColorTint(const SurfaceColors &c, float tint[4])
{
	tint[0] = (float)c.top;
	tint[1] = (float)c.bottom;
	tint[2] = (float)c.add;
	tint[3] = c.top == c.bottom ? -1.f : -2.f;
}

float ComputeGradientFraction(float belowTop, float aboveBottom)
{
	const float span = belowTop + aboveBottom;
	const float f = span > 0.f ? belowTop / span : 0.f;
	return f < 0.f ? 0.f : f > 1.f ? 1.f : f;
}

// [Doruk-Aksoy] One channel of a colour packed as tint[] holds it, 0..1, read as the exact integer it is, since adding a half rounds white past 2^24.
static float ChannelOf(float packed, int shift)
{
	return (float)(((unsigned)packed >> shift) & 255u) / 255.f;
}

void ComputeSurfaceColorTexel(const float tint[4], float fraction, float rgba[4])
{
	const float f = tint[3] < -1.5f ? fraction : 0.f;
	for (int i = 0; i < 3; i++)
	{
		const int shift = 16 - 8 * i;
		const float top = ChannelOf(tint[0], shift), bottom = ChannelOf(tint[1], shift);
		rgba[i] = (rgba[i] + ChannelOf(tint[2], shift)) * (top + (bottom - top) * f);
	}
}

SidePartLight ComputeSidePartLight(int sideLight, bool sideAbsolute, int partLight, bool partAbsolute)
{
	SidePartLight result;
	result.light = partAbsolute ? partLight : sideLight + partLight;
	result.absolute = sideAbsolute || partAbsolute;
	return result;
}

}} // namespace zx::udmfkeys
