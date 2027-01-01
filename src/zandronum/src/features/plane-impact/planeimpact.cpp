// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/plane-impact/planeimpact.h"
#include "features/portals/linkedgroups.h"   // [Doruk-Aksoy] P_SeenFrom
#include "features/plane-impact/computation/planeimpact_compute.h"
#include "features/burrow/burrow.h"
#include "p_local.h"
#include "r_defs.h"

namespace zx { namespace planeimpact {

namespace
{
// [MGOOOOOO] The strike being handled, none outside a StrikeScope.
Strike g_strike = { NULL, false, false, 0, 0, 0, 0 };

// [MGOOOOOO] Where the movers left a missile and the floor and ceiling they found around it there.
struct Spot
{
	fixed_t x, y, z, floorz, ceilingz, dropoffz;
	FTextureID floorpic, ceilingpic;
	sector_t *floorsector, *ceilingsector;
};

Spot SpotOf(const AActor *mo)
{
	const Spot s = { mo->x, mo->y, mo->z, mo->floorz, mo->ceilingz, mo->dropoffz, mo->floorpic, mo->ceilingpic, mo->floorsector, mo->ceilingsector };
	return s;
}

// [MGOOOOOO] Puts back what SpotOf read, without relinking the actor.
void Restore(AActor *mo, const Spot &s)
{
	mo->x = s.x;
	mo->y = s.y;
	mo->z = s.z;
	mo->floorz = s.floorz;
	mo->ceilingz = s.ceilingz;
	mo->dropoffz = s.dropoffz;
	mo->floorpic = s.floorpic;
	mo->ceilingpic = s.ceilingpic;
	mo->floorsector = s.floorsector;
	mo->ceilingsector = s.ceilingsector;
}

// [MGOOOOOO] The plane whose height under (or over) the box's centre is the one it struck, so a slope is read along the step, else NULL for a level height.
const secplane_t *StruckPlane(const AActor *mo, bool ceiling)
{
	// [Doruk-Aksoy] features/portals: read where the plane's own group sees it.
	const sector_t *const sec = ceiling ? mo->ceilingsector : mo->floorsector;
	if (sec == NULL) return NULL;
	const fixedvec2 at = P_SeenFrom(mo->Sector, sec, mo->x, mo->y);
	const secplane_t &plane = ceiling ? sec->ceilingplane : sec->floorplane;
	return plane.ZatPoint(at.x, at.y) == (ceiling ? mo->ceilingz : mo->floorz) ? &plane : NULL;
}

// [MGOOOOOO] Whether the box at (x, y, z) rests on the struck plane there, read as the movers read a box's floor and ceiling and then put back.
bool RestsAt(AActor *mo, bool ceiling, fixed_t x, fixed_t y, fixed_t z)
{
	const Spot left = SpotOf(mo);
	mo->x = x;
	mo->y = y;
	mo->z = z;
	P_FindFloorCeiling(mo);
	const bool rests = ComputeRestsOnStruckPlane(ceiling, mo->floorz.Raw(), mo->ceilingz.Raw(), z.Raw(), mo->height.Raw());
	Restore(mo, left);
	return rests;
}
} // namespace

StrikeScope::StrikeScope(AActor *mo, bool ceiling, fixed_t fromZ, fixed_t toZ, fixed_t stepX, fixed_t stepY) : outer(g_strike)
{
	const Strike s = { mo, ceiling, false, fromZ, toZ, stepX, stepY };
	g_strike = s;
}

StrikeScope::~StrikeScope()
{
	g_strike = outer;
}

bool Place(AActor *mo)
{
	Strike &s = g_strike;
	if (mo == NULL || s.mo != mo || s.placed)
		return false;
	s.placed = true;
	const fixed_t struck = s.ceiling ? mo->ceilingz : mo->floorz;
	const secplane_t *plane = StruckPlane(mo, s.ceiling);
	const fixed_t atStart = plane != NULL ? plane->ZatPoint(mo->x - s.stepX, mo->y - s.stepY) : struck;
	const ContactBack back = ComputeContactBack(s.stepX.Raw(), s.stepY.Raw(), ComputePlaneGap(s.ceiling, s.fromZ.Raw(), mo->height.Raw(), atStart.Raw()),
		ComputePlaneGap(s.ceiling, s.toZ.Raw(), mo->height.Raw(), struck.Raw()));
	if (!back.crossed || (back.x == 0 && back.y == 0))
		return false;
	const fixed_t x = mo->x - fixed_t::FromRaw(back.x), y = mo->y - fixed_t::FromRaw(back.y);
	const fixed_t onPlane = plane != NULL ? plane->ZatPoint(x, y) : struck;
	const fixed_t z = s.ceiling ? onPlane - mo->height : onPlane;
	if (!RestsAt(mo, s.ceiling, x, y, z))
		return false;
	mo->SetOrigin(x, y, z);
	P_FindFloorCeiling(mo);
	return true;
}

bool TryBurrow(AActor *mo, bool endsHere)
{
	if (zx::burrow::Surfaces(mo) == zx::burrow::SURF_None)
		return false;
	const Spot left = SpotOf(mo);
	const bool placed = Place(mo);
	if (zx::burrow::TryBegin(mo))
		return true;
	// [MGOOOOOO] One that bounces, hugs or slides on instead goes on from where its step left it, and a bounce that ends it may place it again.
	if (placed && !endsHere)
	{
		mo->SetOrigin(left.x, left.y, left.z);
		Restore(mo, left);
		g_strike.placed = false;
	}
	return false;
}

}} // namespace zx::planeimpact
