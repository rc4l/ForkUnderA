// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/corpse-slide/corpseslide.h"

#include "actor.h"
#include "c_cvars.h"
#include "m_bbox.h"
#include "m_fixed.h"
#include "p_local.h"
#include "r_defs.h"
#include "features/corpse-slide/computation/corpseslide_compute.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"

// [Doruk-Aksoy] Off by default, as UZDoom and Doom leave a corpse resting across steps; only the server reads it, its clients following the pushes it sends.
CVAR(Bool, sv_fua_corpseslide, false, CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_GAMEPLAYSETTING)

namespace zx { namespace corpseslide {

// [Doruk-Aksoy] MBF's PIT_ApplyTorque over every two-sided line the corpse's box straddles, its pushes added to the velocity and its gear stepped as P_ApplyTorque does.
static void ApplyTorque(AActor *mo)
{
	const bool wasFalling = (mo->flags6 & MF6_FALLING) != 0;
	int gear = mo->Ext().TorqueGear;
	const FBoundingBox box(mo->x, mo->y, mo->radius);
	FBlockLinesIterator it(box);
	const double z = FIXED2DBL(mo->z);
	while (line_t *ld = it.Next())
	{
		if (ld->backsector == NULL || box.Right() <= ld->bbox[BOXLEFT] || box.Left() >= ld->bbox[BOXRIGHT]
			|| box.Top() <= ld->bbox[BOXBOTTOM] || box.Bottom() >= ld->bbox[BOXTOP] || box.BoxOnLineSide(ld) != -1)
			continue;
		const double dx = FIXED2DBL(ld->dx), dy = FIXED2DBL(ld->dy);
		const double lever = ComputeTorqueLever(FIXED2DBL(ld->v1->x), FIXED2DBL(ld->v1->y), dx, dy, FIXED2DBL(mo->x), FIXED2DBL(mo->y));
		const double front = FIXED2DBL(ld->frontsector->floorplane.ZatPoint(mo->x, mo->y));
		const double back = FIXED2DBL(ld->backsector->floorplane.ZatPoint(mo->x, mo->y));
		if (!ComputeTorqueFalls(lever, front, back, z))
			continue;
		const Push p = ComputeTorquePush(lever, dx, dy, gear);
		gear = p.gear;
		mo->velx += FLOAT2FIXED(p.vx);
		mo->vely += FLOAT2FIXED(p.vy);
	}
	const bool falling = (mo->velx | mo->vely) != 0;
	if (falling) mo->flags6 |= MF6_FALLING;
	else mo->flags6 &= ~MF6_FALLING;
	const int next = ComputeTorqueGear(wasFalling, falling, gear);
	if (next != mo->Ext().TorqueGear) mo->SetExt(&ZxActorExt::TorqueGear, next);
	// [Doruk-Aksoy] Clients never push a corpse themselves, so each push goes to them with its place, whole.
	if (falling) zx::netreplication::SendCorpseSlide(mo);
}

void Tick(AActor *mo)
{
	// [Doruk-Aksoy] MBF's P_MobjThinker tips only a thing at rest on its floor, leaving one still moving to slide on its last push.
	const bool atRest = mo->z == mo->floorz && mo->velz == 0 && (mo->velx | mo->vely) == 0;
	const bool applies = ComputeTorqueApplies(sv_fua_corpseslide, zx::net::InClientMode(), (mo->flags & MF_CORPSE) != 0,
		(mo->flags & MF_NOGRAVITY) != 0, atRest, FIXED2DBL(mo->z), FIXED2DBL(mo->dropoffz));
	if (applies)
	{
		ApplyTorque(mo);
		return;
	}
	// [Doruk-Aksoy] A corpse come to rest past the ledge lets its torque go, its resting place sent whole; nothing else is touched, as only corpses are ever pushed.
	if (!atRest || !(mo->flags & MF_CORPSE) || !(mo->flags6 & MF6_FALLING) || zx::net::InClientMode())
		return;
	mo->flags6 &= ~MF6_FALLING;
	if (mo->Ext().TorqueGear != 0) mo->SetExt(&ZxActorExt::TorqueGear, 0);
	zx::netreplication::SendCorpseSlide(mo);
}

}} // namespace zx::corpseslide
