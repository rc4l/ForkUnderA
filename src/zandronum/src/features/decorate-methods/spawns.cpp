// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9 actor.zs, attacks.zs and the natives behind them: the methods that spawn, splash, bleed and find secrets.

#include "actor.h"
#include "a_sharedglobal.h"
#include "c_console.h"
#include "info.h"
#include "m_fixed.h"
#include "network.h"
#include "p_effect.h"
#include "p_lnspec.h"
#include "p_local.h"
#include "p_spec.h"
#include "v_text.h"
#include "features/decorate-methods/methodtable.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"
#include "features/reverse-gravity/reversegravity.h"

namespace zx { namespace decoratemethods {

namespace {

// [Doruk-Aksoy] What a method spawned: a client's marked its own, as A_SpawnItemEx marks it, and a server's sent with its angle and velocity.
AActor *Spawned(AActor *mo, bool sends)
{
	if (mo == NULL)
		return NULL;
	if (zx::net::InClientMode())
		mo->NetworkFlags |= NETFL_CLIENTSIDEONLY;
	else if (sends)
		zx::netreplication::SendSpawnedMovingThing(mo);
	return mo;
}

// [Doruk-Aksoy] UZDoom's Spawn and SpawnClientSide, at the map origin DECORATE leaves them, each side spawning what A_SpawnItemEx would.
ExpVal SpawnAtOrigin(AActor *self, const MethodArgs &a, bool clientSide)
{
	const PClass *type = a.Class(0);
	if (type == NULL)
		return ObjectResult(NULL);
	if (clientSide && (GetDefaultByType(type)->ObjectFlags & OF_ClientSide) == 0)
	{
		// [Doruk-Aksoy] UZDoom aborts here; ours refuses, saying so once per class in a row.
		static const PClass *warned = NULL;
		if (warned != type)
			Printf(TEXTCOLOR_RED "SpawnClientSide: %s is not a client-side class\n", type->TypeName.GetChars());
		warned = type;
		return ObjectResult(NULL);
	}
	if (NETWORK_ShouldActorNotBeSpawned(self, type, clientSide))
		return ObjectResult(NULL);
	return ObjectResult(Spawned(Spawn(type, 0, 0, 0, replace_t(a.Int(2))), true));
}

ExpVal SpawnMethod(AActor *self, const MethodArgs &a)
{
	return SpawnAtOrigin(self, a, false);
}

ExpVal SpawnClientSideMethod(AActor *self, const MethodArgs &a)
{
	return SpawnAtOrigin(self, a, true);
}

// [Doruk-Aksoy] UZDoom's SpawnMissileAngleZSpeed, which the server's missile spawn sends as A_SpawnProjectile's does.
ExpVal MissileFrom(AActor *self, fixed_t z, const PClass *type, double angle, double vz, fixed_t speed, AActor *owner, bool checkspawn)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (type == NULL || !side.runs || NETWORK_ShouldActorNotBeSpawned(self, type))
		return ObjectResult(NULL);
	AActor *mo = P_SpawnMissileAngleZSpeed(self, z, type, FLOAT2ANGLE(angle), ToFixed(vz), speed, owner, checkspawn, side.sends);
	if (mo != NULL && zx::net::InClientMode())
		mo->NetworkFlags |= NETFL_CLIENTSIDEONLY;
	return ObjectResult(mo);
}

ExpVal SpawnMissileAngle(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(0);
	if (type == NULL)
		return ObjectResult(NULL);
	// [MGOOOOOO] features/reverse-gravity: a reversed caller's height hangs from its top and its vertical speed turns over, as A_SpawnProjectile's do.
	const fixed_t z = self->z + zx::reversegravity::SpawnRise(self, 32 * FRACUNIT + self->GetBobOffset(), type);
	return MissileFrom(self, z, type, a.Float(1), zx::reversegravity::ComputeBodyAxis(zx::reversegravity::Reversed(self), a.Float(2)), GetDefaultSpeed(type), NULL, true);
}

ExpVal SpawnMissileAngleZ(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(1);
	return MissileFrom(self, ToFixed(a.Float(0)), type, a.Float(2), a.Float(3), type != NULL ? GetDefaultSpeed(type) : fixed_t(0), a.Actor(4), true);
}

ExpVal SpawnMissileAngleZSpeed(AActor *self, const MethodArgs &a)
{
	return MissileFrom(self, ToFixed(a.Float(0)), a.Class(1), a.Float(2), a.Float(3), ToFixed(a.Float(4)), a.Actor(5), a.Bool(6));
}

// [Doruk-Aksoy] A missile's own spawn check, which explodes it where it does not fit and sends that as a spawned missile's would.
ExpVal CheckMissileSpawn(AActor *self, const MethodArgs &a)
{
	return BoolResult(ACTION_ChangeSide(self).runs && P_CheckMissileSpawn(self, ToFixed(a.Float(0))));
}

// [Doruk-Aksoy] Dirt a server sends, since a client makes its own only for the actions that spawn it.
ExpVal SpawnDirt(AActor *self, const MethodArgs &a)
{
	const ChangeSide side = ACTION_ChangeSide(self);
	if (side.runs)
		Spawned(P_SpawnDirt(self, ToFixed(a.Float(0)), side.sends), false);
	return IntResult(0);
}

// [Doruk-Aksoy] Sparks, which a server never draws, so each client draws its own as A_SpawnParticle's.
ExpVal DrawSplash(AActor *self, const MethodArgs &a)
{
	if (!zx::net::IsServer())
		P_DrawSplash(a.Int(0), self->x, self->y, self->z, FLOAT2ANGLE(a.Float(1)), a.Int(2));
	return IntResult(0);
}

// [Doruk-Aksoy] P_HitFloor sends the splash it makes.
ExpVal HitFloor(AActor *self, const MethodArgs &)
{
	return BoolResult(ACTION_ChangeSide(self).runs && P_HitFloor(self));
}

// [Doruk-Aksoy] A_Explode's splash check at a distance in map units, P_HitWater sending the splash.
ExpVal CheckSplash(AActor *self, const MethodArgs &a)
{
	if (ACTION_ChangeSide(self).runs && self->z <= self->floorz + ToFixed(a.Float(0)) && self->floorsector == self->Sector && self->Sector->GetHeightSec() == NULL)
		P_HitWater(self, self->Sector, self->x, self->y, self->floorz, false, false);
	return IntResult(0);
}

// [Doruk-Aksoy] Blood decals, which a server refuses, so each client sprays its own.
ExpVal TraceBleedAngle(AActor *self, const MethodArgs &a)
{
	if (!zx::net::IsServer())
		P_TraceBleed(a.Int(0), self, FLOAT2ANGLE(a.Float(1)), int(FLOAT2ANGLE(a.Float(2))));
	return IntResult(0);
}

// [Doruk-Aksoy] P_GiveSecret sends the secret and the map's count.
ExpVal GiveSecret(AActor *self, const MethodArgs &a)
{
	if (ACTION_ChangeSide(self).runs)
		P_GiveSecret(self, a.Bool(0), a.Bool(1));
	return IntResult(0);
}

// [Doruk-Aksoy] UZDoom's ACS_ExecuteWithResult of a named script, as ACS_NamedExecuteWithResult runs it.
ExpVal ACS_ScriptCall(AActor *self, const MethodArgs &a)
{
	return IntResult(P_ExecuteSpecial(ACS_ExecuteWithResult, NULL, self, false, -int(a.Name(0)), a.Int(1), a.Int(2), a.Int(3), a.Int(4)));
}

const MethodEntry kEntries[] = {
	{ "Actor Spawn(class<Actor> type, vector3 pos = (0,0,0), int replace = NO_REPLACE)", SpawnMethod },
	{ "Actor SpawnClientSide(class<Actor> type, vector3 pos = (0,0,0), int replace = NO_REPLACE)", SpawnClientSideMethod },
	{ "Actor SpawnMissileAngle(class<Actor> type, double angle, double vz)", SpawnMissileAngle },
	{ "Actor SpawnMissileAngleZ(double z, class<Actor> type, double angle, double vz, Actor owner = null)", SpawnMissileAngleZ },
	{ "Actor SpawnMissileAngleZSpeed(double z, class<Actor> type, double angle, double vz, double speed, Actor owner = null, bool checkspawn = true)", SpawnMissileAngleZSpeed },
	{ "bool CheckMissileSpawn(double maxdist)", CheckMissileSpawn },
	{ "void SpawnDirt(double radius)", SpawnDirt },
	{ "void DrawSplash(int count, double angle, int kind)", DrawSplash },
	{ "bool HitFloor()", HitFloor },
	{ "void CheckSplash(double distance)", CheckSplash },
	{ "void TraceBleedAngle(int damage, double angle, double pitch)", TraceBleedAngle },
	{ "void GiveSecret(bool printmsg = true, bool playsound = true)", GiveSecret },
	{ "int ACS_ScriptCall(name script, int arg1=0, int arg2=0, int arg3=0, int arg4=0)", ACS_ScriptCall },
};

} // namespace

const MethodTable kSpawnMethods = { kEntries, sizeof(kEntries) / sizeof(kEntries[0]) };

}} // namespace zx::decoratemethods
