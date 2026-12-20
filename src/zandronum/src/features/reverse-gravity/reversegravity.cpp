// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] The engine side of reverse gravity (see reversegravity.h).
#include "features/reverse-gravity/reversegravity.h"

#include "features/reverse-gravity/computation/reversegravity_compute.h"
#include "features/quake-movement/quakemove.h"
#include "d_player.h"
#include "p_local.h"
#include "p_terrain.h"
#include "r_defs.h"

namespace zx { namespace reversegravity {

bool FlaggedActs(const AActor *mo)
{
	const bool pawn = mo->IsKindOf(RUNTIME_CLASS(APlayerPawn));
	return ComputeReversed(true, pawn, zx::quakemove::UsesQuakeMovement(mo), mo->player != NULL && mo->player->bSpectating);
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

bool OnSpringPad(bool reversed, const AActor *mo)
{
	const sector_t *sec = reversed ? mo->ceilingsector : mo->floorsector;
	return (sec->GetFlags(reversed ? sector_t::ceiling : sector_t::floor) & PLANEF_SPRINGPAD) != 0;
}

void CarryOver(const AActor *from, AActor *to)
{
	const uint32_t oldFuaFlags = to->fua_flags;
	to->fua_flags = (to->fua_flags & ~FUAF_REVERSEGRAVITY) | (from->fua_flags & FUAF_REVERSEGRAVITY);
	FuaFlagsChanged(to, oldFuaFlags);
	to->z = fixed_t::FromRaw(ComputeCrouchAnchorZ(Reversed(to), from->z.Raw(), from->height.Raw(), to->height.Raw()));
}

}} // namespace zx::reversegravity
