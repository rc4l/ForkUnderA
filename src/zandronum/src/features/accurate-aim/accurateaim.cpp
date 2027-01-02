// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

// [Doruk-Aksoy] See accurateaim.h; the arithmetic lives in computation/ so this file is only engine glue.
#include "features/accurate-aim/accurateaim.h"
#include "features/accurate-aim/computation/accurateaim_compute.h"

#include "actor.h"
#include "d_player.h"
#include "doomdata.h"
#include "doomstat.h"
#include "features/reverse-gravity/reversegravity.h"
#include "features/thru-bits/thrubits.h"
#include "p_local.h"
#include "p_trace.h"
#include "unlagged.h"

#include <cstddef>
#include <cstdint>

namespace zx { namespace accurateaim {

namespace
{
	struct Passing
	{
		PassFn passes;
		const void *data;
	};

	ETraceStatus LookPast(FTraceResults &res, void *userdata)
	{
		const Passing *passing = static_cast<const Passing *>(userdata);
		return res.HitType == TRACE_HitActor && passing->passes(res.Actor, passing->data) ? TRACE_Skip : TRACE_Stop;
	}

	AimVec Point(fixed_t x, fixed_t y, fixed_t z)
	{
		return AimVec{ FIXED2DBL(x), FIXED2DBL(y), FIXED2DBL(z) };
	}

	struct MissileShot
	{
		AActor *source;
		AActor *missile;
	};

	// [Doruk-Aksoy] PIT_CheckThing's rules for a missile, asked before it is spawned.
	bool MissilePasses(AActor *met, const void *data)
	{
		const MissileShot *shot = static_cast<const MissileShot *>(data);
		AActor *missile = shot->missile;
		AimPassFacts facts{};
		facts.shotPassesActors = (missile->flags2 & MF2_THRUACTORS) != 0;
		facts.actorIsGhost = (met->flags3 & MF3_GHOST) != 0;
		facts.shotPassesGhosts = (missile->flags2 & MF2_THRUGHOST) != 0;
		facts.actorIsSpectral = (met->flags4 & MF4_SPECTRAL) != 0;
		facts.shotIsSpectral = (missile->flags4 & MF4_SPECTRAL) != 0;
		facts.sharedThruBits = zx::thrubits::ActorsPass(missile, met);
		facts.shooterSpecies = (missile->flags6 & MF6_MTHRUSPECIES) != 0 && met->GetSpecies() == shot->source->GetSpecies();
		facts.untouchableAlly = PLAYER_CannotAffectAllyWith(shot->source, met, missile, ZADF_SHOOT_THROUGH_ALLIES);
		return ComputeAimPasses(facts);
	}
}

bool Active(const AActor *source)
{
	return (zadmflags & ZADF_ACCURATE_CROSSHAIR) && source->player != NULL && source->player->mo != NULL;
}

fixed_t HitscanZ(const AActor *source, fixed_t offset)
{
	return Active(source) ? zx::reversegravity::AttackZ(source, source->player->viewheight + offset) : P_RailShootZ(source, offset, 0);
}

Aim FromMuzzle(AActor *source, const Aim &aim, fixed_t x, fixed_t y, fixed_t z, fixed_t range, uint32_t wallMask, PassFn passes, const void *data)
{
	const unsigned int fineangle = aim.angle >> ANGLETOFINESHIFT, finepitch = aim.pitch >> ANGLETOFINESHIFT;
	const fixed_t vx = FixedMul(finecosine[finepitch], finecosine[fineangle]);
	const fixed_t vy = FixedMul(finecosine[finepitch], finesine[fineangle]);
	const fixed_t vz = -finesine[finepitch];
	const fixed_t eyez = HitscanZ(source);

	Passing passing = { passes, data };
	FTraceResults trace;
	const bool hit = Trace(source->x, source->y, eyez, source->Sector, vx, vy, vz, range, MF_SHOOTABLE, wallMask, source, trace, 0, LookPast, &passing);

	// [Doruk-Aksoy] The point is laid out along the eye's own line, so one seen through a portal is aimed at as it is seen.
	const AimTurn turn = ComputeMuzzleAim(Point(source->x, source->y, eyez), Point(vx, vy, vz),
		FIXED2DBL(hit ? trace.Distance : range), Point(x, y, z), aim.angle);
	return Aim{ ComputeNearestFineTurn(turn.angle), ComputeNearestFineTurn(static_cast<uint32_t>(turn.pitch)) };
}

Aim MissileFromMuzzle(AActor *source, const Aim &aim, fixed_t x, fixed_t y, fixed_t z, AActor *missile)
{
	// [Doruk-Aksoy] A floor or ceiling hugger has no height to turn from, only a side.
	const fixed_t muzzleZ = (z == ONFLOORZ || z == ONCEILINGZ) ? HitscanZ(source) : z + missile->height / 2;
	const MissileShot shot = { source, missile };

	UNLAGGED_Reconcile(source, false);
	const Aim turned = FromMuzzle(source, aim, x, y, muzzleZ, PLAYERMISSILERANGE, ML_BLOCKEVERYTHING | ML_BLOCKPROJECTILE, MissilePasses, &shot);
	UNLAGGED_Restore(source);
	return turned;
}

}} // namespace zx::accurateaim
