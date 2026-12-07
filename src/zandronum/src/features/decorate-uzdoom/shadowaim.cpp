// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <cmath>
#include <cstdint>

#include "features/decorate-uzdoom/shadowaim.h"
#include "features/decorate-uzdoom/classprops.h"
#include "features/decorate-uzdoom/computation/shadowaim_compute.h"
#include "p_trace.h"
#include "doomdata.h"

namespace zx { namespace decorateuzdoom {

namespace {

// [Doruk-Aksoy] uzdoom CheckForShadowBlockers: stop at the first SHADOWBLOCK actor, pass other actors, end at anything else.
ETraceStatus CheckForShadowBlockers(FTraceResults &res, void *userdata)
{
	AActor **hit = static_cast<AActor **>(userdata);
	if (res.HitType == TRACE_HitActor && res.Actor != NULL && (res.Actor->flags9 & MF9_SHADOWBLOCK))
	{
		*hit = res.Actor;
		return TRACE_Stop;
	}
	return res.HitType != TRACE_HitActor ? TRACE_Stop : TRACE_Continue;
}

// [Doruk-Aksoy] uzdoom P_CheckForShadowBlock: the line of fire to other, or along self's facing and pitch without one.
AActor *CheckForShadowBlock(AActor *self, AActor *other, fixed_t x, fixed_t y, fixed_t z)
{
	fixed_t vx, vy, vz, dist;
	if (other != NULL)
	{
		const double dx = FIXED2DBL(other->x - self->x), dy = FIXED2DBL(other->y - self->y), dz = FIXED2DBL(other->z - self->z);
		const double len = sqrt(dx * dx + dy * dy + dz * dz);
		if (len <= 0)
			return NULL;
		// [Doruk-Aksoy] Through the double constructor, since FLOAT2FIXED's 32 bits overflow past 32768 units.
		vx = fixed_t(dx / len * 65536.0);
		vy = fixed_t(dy / len * 65536.0);
		vz = fixed_t(dz / len * 65536.0);
		dist = fixed_t(len * 65536.0);
	}
	else
	{
		const angle_t pitch = angle_t(uint32_t(self->pitch.Raw())) >> ANGLETOFINESHIFT;
		const angle_t angle = self->angle >> ANGLETOFINESHIFT;
		vx = FixedMul(finecosine[pitch], finecosine[angle]);
		vy = FixedMul(finecosine[pitch], finesine[angle]);
		vz = -finesine[pitch];
		dist = 65536 * FRACUNIT;
	}
	AActor *hit = NULL;
	FTraceResults res;
	Trace(x, y, z, self->Sector, vx, vy, vz, dist, 0xFFFFFFFF, ML_BLOCKEVERYTHING, self, res, 0, CheckForShadowBlockers, &hit);
	return hit;
}

} // namespace

AActor *PerformShadowChecks(AActor *self, AActor *other, fixed_t x, fixed_t y, fixed_t z, fixed_t &penaltyFactor)
{
	penaltyFactor = other != NULL ? ShadowPenaltyFactor(other) : fixed_t(FRACUNIT);
	const bool targetShadowed = other != NULL && (other->flags & MF_SHADOW);
	const bool traced = ComputeShadowTraces(ComputeAffectedByShadows(!!(self->flags6 & MF6_SEEINVISIBLE), !!(self->flags9 & MF9_SHADOWAIM)),
		targetShadowed, !!(self->flags9 & MF9_DOSHADOWBLOCK));
	AActor *blocker = traced ? CheckForShadowBlock(self, other, x, y, z) : NULL;
	switch (ComputeShadowSeen(traced, targetShadowed, blocker != NULL))
	{
	case ShadowSeen::Blocker:
		penaltyFactor = ShadowPenaltyFactor(blocker);
		return blocker;
	case ShadowSeen::Target:
		return other;
	default:
		return NULL;
	}
}

angle_t ShadowSpread(const AActor *self, int random2, int64_t step, fixed_t penaltyFactor)
{
	const int64_t spread = int64_t(random2) * step;
	return angle_t(uint32_t(ComputeShadowSpread(spread, ShadowAimFactor(self).Raw(), penaltyFactor.Raw())));
}

}} // namespace zx::decorateuzdoom
