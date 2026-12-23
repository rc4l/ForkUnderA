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

SidePartLight ComputeSidePartLight(int sideLight, bool sideAbsolute, int partLight, bool partAbsolute)
{
	SidePartLight result;
	result.light = partAbsolute ? partLight : sideLight + partLight;
	result.absolute = sideAbsolute || partAbsolute;
	return result;
}

}} // namespace zx::udmfkeys
