// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/slope-walk/slopewalk.h"

#include "actor.h"
#include "r_defs.h"
#include "p_3dfloors.h"

#include "features/slope-walk/computation/slopewalk_compute.h"

namespace zx { namespace slopewalk {

static bool DriftedOff(const AActor *actor, const secplane_t &plane)
{
	return ComputeDriftedOff((actor->z - actor->floorz).Raw(), actor->velx.Raw(), actor->vely.Raw(), actor->velz.Raw(),
		plane.a.Raw(), plane.b.Raw(), plane.c.Raw());
}

bool OnSlope(const AActor *actor)
{
	const sector_t *const floor = actor->floorsector;
	if (floor == NULL)
		return false;
	if (DriftedOff(actor, floor->floorplane))
		return true;
	for (unsigned int i = 0; i < floor->e->XFloor.ffloors.Size(); i++)
	{
		const F3DFloor *const rover = floor->e->XFloor.ffloors[i];
		if ((rover->flags & FF_EXISTS) && (rover->flags & FF_SOLID) && DriftedOff(actor, *rover->top.plane))
			return true;
	}
	return false;
}

}} // namespace zx::slopewalk
