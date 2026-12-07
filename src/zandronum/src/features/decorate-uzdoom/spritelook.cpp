// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <cstdint>

#include "features/decorate-uzdoom/spritelook.h"
#include "features/decorate-uzdoom/computation/spritelook_compute.h"
#include "actor.h"
#include "g_level.h"

namespace zx { namespace decorateuzdoom {

#define ZX_SAME_BIT(a, b) (uint32_t(a) == uint32_t(b))
static_assert(ZX_SAME_BIT(kRfMaskRotation, RF_MASKROTATION) && ZX_SAME_BIT(kRfAbsMaskAngle, RF_ABSMASKANGLE) && ZX_SAME_BIT(kRfAbsMaskPitch, RF_ABSMASKPITCH) &&
	ZX_SAME_BIT(kRfInterpolateAngles, RF_INTERPOLATEANGLES) && ZX_SAME_BIT(kRfDontInterpolate, RF_DONTINTERPOLATE), "renderflags must match");
static_assert(ZX_SAME_BIT(kRf2AngledRoll, RF2_ANGLEDROLL) && ZX_SAME_BIT(kRf2InterpolateScale, RF2_INTERPOLATESCALE) &&
	ZX_SAME_BIT(kRf2InterpolateAlpha, RF2_INTERPOLATEALPHA), "renderflags2 must match");
#undef ZX_SAME_BIT

void SaveShownStart(AActor &actor)
{
	if (!ComputeKeepsShownStart(actor.renderflags, actor.renderflags2)) return;
	ZxActorExt &ext = actor.ExtW();
	ext.PrevPitch = actor.pitch;
	ext.PrevScaleX = actor.scaleX;
	ext.PrevScaleY = actor.scaleY;
	ext.PrevAlpha = actor.alpha;
	ext.ShownStartTic = level.maptime;
}

bool ShownStartFresh(const AActor &actor)
{
	return actor.Ext().ShownStartTic + 1 == level.maptime;
}

}} // namespace zx::decorateuzdoom
