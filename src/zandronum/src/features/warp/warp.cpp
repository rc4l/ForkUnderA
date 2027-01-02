// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] UZDoom's P_Thing_Warp (playsim/p_things.cpp) on 48.16 positions, its maths in computation/warp_compute.

#include "features/warp/warp.h"

#include "actor.h"
#include "p_local.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_level.h"
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] things made and put beside an actor through an interactive portal
#include "sv_commands.h"
#include "features/net-replication/actorstate.h"
#include "features/own-eye/computation/owneye_compute.h"
#include "features/smooth-steps/smoothsteps.h"
#include "features/warp/computation/warp_compute.h"

namespace zx { namespace warp {

namespace {

fixed_t Units(double units)
{
	return fixed_t::FromRaw(ComputeWarpRaw(units));
}

double Radians(angle_t angle)
{
	return angle * (6.283185307179586476925286766559 / 4294967296.0);
}

} // namespace

bool ThingWarp(AActor *caller, AActor *reference, fixed_t xofs, fixed_t yofs, fixed_t zofs, angle_t angle, int flags,
	double heightOffset, double radiusOffset, angle_t pitch)
{
	if (flags & kMovePtr)
	{
		AActor *temp = reference;
		reference = caller;
		caller = temp;
	}

	const fixed_t oldx = caller->x, oldy = caller->y, oldz = caller->z;
	const MoveThingData before(caller);

	angle = ComputeWarpAngle(angle, caller->angle, reference->angle, flags);
	const WarpPlan plan = ComputeWarpPlan(FIXED2DBL(xofs), FIXED2DBL(yofs), FIXED2DBL(zofs), Radians(angle), flags,
		FIXED2DBL(reference->height), FIXED2DBL(reference->radius), heightOffset, radiusOffset);

	if (!plan.absolute)
	{
		fixed_t x = reference->x + Units(plan.dx), y = reference->y + Units(plan.dy);
		P_PortalOffset(reference->x, reference->y, x, y);
		caller->SetOrigin(x, y, plan.toFloor ? reference->z : reference->z + Units(plan.dz));
	}
	else
		caller->SetOrigin(Units(plan.dx), Units(plan.dy), Units(plan.dz));
	// [Doruk-Aksoy] The floor is the one under the new spot, so it is read after the move links the caller there.
	if (plan.toFloor)
		caller->z = caller->floorz + Units(plan.dz);

	if (!(flags & kNoCheckPosition) && !P_TestMobjLocation(caller))
	{
		caller->SetOrigin(oldx, oldy, oldz);
		return false;
	}
	if (flags & kTestOnly)
	{
		caller->SetOrigin(oldx, oldy, oldz);
		return true;
	}

	caller->angle = angle;
	if (flags & kCopyPitch)
		caller->SetPitch((int)reference->pitch, false);
	if (pitch != 0)
		caller->SetPitch((int)caller->pitch + (int)pitch, false);
	if (flags & kCopyVelocity)
	{
		caller->velx = reference->velx;
		caller->vely = reference->vely;
		caller->velz = reference->velz;
	}
	if (flags & kStop)
		caller->velx = caller->vely = caller->velz = 0;

	switch (ComputeWarpInterpolation(flags))
	{
	case kMoveWithWarp:
		caller->PrevX += caller->x - oldx;
		caller->PrevY += caller->y - oldy;
		caller->PrevZ += caller->z - oldz;
		break;
	case kCopyReference:
		caller->PrevX = caller->x + reference->PrevX - reference->x;
		caller->PrevY = caller->y + reference->PrevY - reference->y;
		caller->PrevZ = caller->z + reference->PrevZ - reference->z;
		break;
	case kClearPrevious:
		caller->PrevX = caller->x;
		caller->PrevY = caller->y;
		caller->PrevZ = caller->z;
		caller->PrevAngle = caller->angle;
		caller->PrevRoll = caller->roll;
		break;
	case kKeepPrevious:
		break;
	}

	if ((flags & kBob) && (reference->flags2 & MF2_FLOATBOB))
		caller->z += reference->GetBobOffset();
	P_TryMove(caller, caller->x, caller->y, false);

	smoothsteps::Follow(caller, reference);
	// [Doruk-Aksoy] features/own-eye: what is warped onto the local player, or onto something that goes with them, is drawn with their view.
	caller->FuaCarried = owneye::ComputeCarriedNote(level.maptime, owneye::ComputeWarpCarried(flags, reference == players[consoleplayer].mo,
		owneye::ComputeCarriedAt(reference->FuaCarried, level.maptime, owneye::kCarriedTics)));
	netreplication::SendMovedThing(caller, before);
	return true;
}

}} // namespace zx::warp
