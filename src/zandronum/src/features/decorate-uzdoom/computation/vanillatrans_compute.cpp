// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/vanillatrans_compute.h"

#include <algorithm>
#include <cfloat>

namespace zx { namespace decorateuzdoom {

int ComputeVanillaTransparency(int mode, bool dehackedTrans, bool moddedTrans)
{
	switch (mode)
	{
	case kVanillaTransAutoZDoom:
		return dehackedTrans ? 1 : 0;
	case kVanillaTransAutoVanilla:
		return moddedTrans ? 0 : 1;
	default:
		return std::max(-1, std::min(mode, 1));
	}
}

bool ComputeVanillaSolid(int useVanilla, bool zdoomTrans, bool coreClass)
{
	return useVanilla != 0 && zdoomTrans && (useVanilla == 1 || coreClass);
}

int ComputeTransClaim(int claim, bool zdoomTrans, bool engineLump)
{
	if (claim != kTransClaimNone || !zdoomTrans)
		return claim;
	return engineLump ? kTransClaimCore : kTransClaimMod;
}

bool ComputeModdedTrans(bool zdoomTrans, int claim, bool replaced)
{
	return zdoomTrans && claim != kTransClaimCore && !replaced;
}

bool ComputeDehackedTrans(bool zdoomTrans, bool replaced)
{
	return zdoomTrans && !replaced;
}

bool ComputeDehTranslucentSet(bool zdoomTrans, double alpha)
{
	return !zdoomTrans && alpha < 1 - FLT_EPSILON;
}

int ComputeDehShadowStyle(bool set, double alpha)
{
	if (set)
		return kDehStyleOptFuzzy;
	return alpha >= 1 - FLT_EPSILON ? kDehStyleNormal : kDehStyleTranslucent;
}

}} // namespace zx::decorateuzdoom
