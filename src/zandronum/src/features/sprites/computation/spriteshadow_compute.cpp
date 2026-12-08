// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sprites/computation/spriteshadow_compute.h"
#include "features/sprites/computation/spritestyle_compute.h"

#include <algorithm>
#include <cmath>

namespace zx { namespace sprites {

bool ComputeSpriteShadowCast(const SpriteShadowIn &in)
{
	if (in.flatOrWall) return false;
	bool doit = false;
	if (in.mode == kShadowsFlagged) doit = in.cast;
	else if (in.mode == kShadowsAlways) doit = in.cast || (!in.noShadow && (in.monster || in.player));
	// [Doruk-Aksoy] Any other style would look wrong, so only a flagged actor casts in one.
	if (doit && !in.cast)
	{
		if (in.blendOp != kOpAdd && in.blendOp != kOpShadow) return false;
		if (in.destAlpha != kAlphaZero && in.destAlpha != kAlphaInvSrc) return false;
	}
	return doit;
}

bool ComputeSpriteShadowInRange(double dx, double dy, double dz, double maxDist)
{
	return dx * dx + dy * dy + dz * dz <= maxDist * maxDist;
}

float ComputeSpriteShadowAlpha(float trans, float shadowAlpha, float fadeHeight, double heightAboveFloor)
{
	if (fadeHeight <= 0.f) return trans * shadowAlpha;
	const float faded = float(shadowAlpha - heightAboveFloor * (1.0 / fadeHeight));
	// [Doruk-Aksoy] UZDoom's clamp(0, faded, shadowAlpha) as its clamp computes it, max(min(0, shadowAlpha), faded), so faded is never capped above.
	return trans * std::max(std::min(0.f, shadowAlpha), faded);
}

void ComputeSpriteShadowSortPoint(float viewX, float viewY, float viewZ, float &x, float &y, float &z)
{
	const float dx = x - viewX, dy = y - viewY, dz = z - viewZ;
	const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
	if (len <= 0.f) return;
	const float k = kSpriteShadowSortPush / len;
	x += dx * k; y += dy * k; z += dz * k;
}

}} // namespace zx::sprites
