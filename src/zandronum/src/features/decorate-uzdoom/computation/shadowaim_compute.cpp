// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "shadowaim_compute.h"

namespace zx { namespace decorateuzdoom {

bool ComputeAffectedByShadows(bool seeInvisible, bool shadowAim)
{
	return !seeInvisible || shadowAim;
}

bool ComputeShadowTraces(bool affected, bool targetShadowed, bool doShadowBlock)
{
	return affected && (targetShadowed || doShadowBlock);
}

ShadowSeen ComputeShadowSeen(bool traced, bool targetShadowed, bool blockerHit)
{
	if (!traced)
		return ShadowSeen::None;
	if (blockerHit)
		return ShadowSeen::Blocker;
	return targetShadowed ? ShadowSeen::Target : ShadowSeen::None;
}

int64_t ComputeShadowSpread(int64_t spread, int64_t aimFactor, int64_t penaltyFactor)
{
	// [Doruk-Aksoy] Divisions, not shifts, so a negative spread scales the same way a positive one does.
	return spread * aimFactor / 65536 * penaltyFactor / 65536;
}

}} // namespace zx::decorateuzdoom
