// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] The engine side of reverse gravity (see reversegravity.h).
#include "features/reverse-gravity/reversegravity.h"

#include "features/reverse-gravity/computation/reversegravity_compute.h"
#include "features/quake-movement/quakemove.h"
#include "c_cvars.h"
#include "d_player.h"
#include "i_system.h"
#include "p_local.h"
#include "p_terrain.h"
#include "r_defs.h"

// [MGOOOOOO] The player's choice of an upside-down view, with turning, looking and strafing turned to match, while reversed.
CVAR(Bool, cl_fua_reversegravityview, true, CVAR_ARCHIVE)

namespace zx { namespace reversegravity {

bool ViewTurned(bool reversed)
{
	return ComputeViewTurned(reversed, cl_fua_reversegravityview);
}

angle_t FlipRoll(unsigned int cameraId, bool freshView, bool reversed)
{
	// [MGOOOOOO] Only the main thread's frame setup eases it, so plain statics hold it.
	static bool s_started = false;
	static unsigned int s_camera = 0;
	static unsigned int s_lastMs = 0;
	static double s_roll = 0.0;
	const bool turned = ViewTurned(reversed);
	const unsigned int now = I_MSTime();
	const bool snap = !s_started || freshView || cameraId != s_camera;
	s_roll = ComputeFlipRollStep(s_roll, turned, snap ? kFlipRollMs : (double)(now - s_lastMs));
	s_started = true;
	s_camera = cameraId;
	s_lastMs = now;
	return (angle_t)(int64_t)(s_roll / 360.0 * 4294967296.0);
}

bool FlaggedActs(const AActor *mo)
{
	const bool pawn = mo->IsKindOf(RUNTIME_CLASS(APlayerPawn));
	return ComputeReversed(true, pawn, zx::quakemove::UsesQuakeMovement(mo), mo->player != NULL && mo->player->bSpectating);
}

// [MGOOOOOO] The height an actor of this type spawns with, as Spawn replaces it.
static int64_t SpawnedHeight(const PClass *type)
{
	return GetDefaultByType(type->GetReplacement())->height.Raw();
}

fixed_t SpawnRise(const AActor *self, fixed_t fromFeet, const PClass *type)
{
	return fixed_t::FromRaw(ComputeSpawnRise(Reversed(self), self->height.Raw(), fromFeet.Raw(), SpawnedHeight(type)));
}

fixed_t SpawnZ(const AActor *self, fixed_t fromFeet, const PClass *type)
{
	return fixed_t::FromRaw(ComputeSpawnZ(Reversed(self), self->z.Raw(), self->height.Raw(), self->floorclip.Raw(), fromFeet.Raw(), SpawnedHeight(type)));
}

fixed_t SpawnClampZ(const AActor *self, fixed_t z, const PClass *type)
{
	return fixed_t::FromRaw(ComputeSpawnClampZ(Reversed(self), z.Raw(), SpawnedHeight(type), self->floorz.Raw(), self->ceilingz.Raw()));
}

void FuaFlagsChanged(AActor *mo, uint32_t oldFuaFlags)
{
	// [MGOOOOOO] What it stood on is behind its feet once its gravity turns, so it falls free until it lands again.
	if ((mo->fua_flags ^ oldFuaFlags) & FUAF_REVERSEGRAVITY)
		mo->flags2 &= ~MF2_ONMOBJ;
}

int GroundTerrain(AActor *mo)
{
	return P_GetThingPlaneType(mo, Reversed(mo));
}

const secplane_t &GroundPlaneOf(bool reversed, const sector_t *sec)
{
	return *ComputeGroundOf(reversed, &sec->floorplane, &sec->ceilingplane);
}

const secplane_t &HeadPlaneOf(bool reversed, const sector_t *sec)
{
	return *ComputeHeadOf(reversed, &sec->floorplane, &sec->ceilingplane);
}

bool OnSpringPad(bool reversed, const AActor *mo)
{
	return (GroundSector(reversed, mo)->GetFlags(ComputeGroundOf<int>(reversed, sector_t::floor, sector_t::ceiling)) & PLANEF_SPRINGPAD) != 0;
}

void TakeFrom(const AActor *pawn, AActor *shown)
{
	shown->fua_flags = ComputeTakenFlags(shown->fua_flags, pawn->fua_flags, Reversed(pawn), FUAF_REVERSEGRAVITY, FUAF_REVERSEGRAVITYKEEPSPRITE);
}

void CarryOver(const AActor *from, AActor *to)
{
	const uint32_t oldFuaFlags = to->fua_flags;
	to->fua_flags = (to->fua_flags & ~FUAF_REVERSEGRAVITY) | (from->fua_flags & FUAF_REVERSEGRAVITY);
	FuaFlagsChanged(to, oldFuaFlags);
	to->z = FeetKeptZ(to, from->z, from->height, to->height);
}

void KeepFeet(AActor *mo, fixed_t oldHeight)
{
	const fixed_t moved = FeetKeptZ(mo, mo->z, oldHeight, mo->height) - mo->z;
	mo->z += moved;
	mo->PrevZ += moved;
}

fixed_t ServerZ(const APlayerPawn *mo, fixed_t z, fixed_t crouchfactor)
{
	return FeetKeptZ(mo, z, mo->CrouchedHeight(crouchfactor), mo->height);
}

}} // namespace zx::reversegravity
