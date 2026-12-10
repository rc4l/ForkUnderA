// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Actor's fields and natives as FUA's AActor answers them: fixed_t fields convert on each access, and each C++ virtual's native is the Super call of a script override.

#include "actor.h"
#include "d_player.h"
#include "dthinker.h"
#include "info.h"
#include "p_enemy.h"
#include "p_local.h"
#include "p_lnspec.h"

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/net-replication/actorstate.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/computation/fixedfield_compute.h"
#include "features/zscript/core/types.h"
#include "features/zscript/interface/overrides.h"
#include "features/zscript/backend/codegen_doom.h"
#include "features/zscript/engine/actors.h"

namespace zs {

// [rc4l] The fields whose engine type has the library's size; each fixed_t field converts, and each angle_t reads in degrees.
DEFINE_FIELD_NAMED(AActor, snext, snext)
DEFINE_FIELD_FIXED_VECTOR(AActor, x, z, pos)
DEFINE_FIELD_FIXED_VECTOR(AActor, PrevX, PrevZ, prev)
DEFINE_FIELD_NAMED(AActor, ThruBits, thrubits)
DEFINE_FIELD_BAM(AActor, angle, angle)
DEFINE_FIELD_BAM(AActor, roll, roll)
DEFINE_FIELD_FIXED_VECTOR(AActor, velx, velz, vel)
DEFINE_FIELD_FIXED(AActor, Speed, speed)
DEFINE_FIELD_FIXED(AActor, FloatSpeed, floatspeed)
DEFINE_FIELD_NAMED(AActor, frame, frame)
DEFINE_FIELD_FIXED_VECTOR(AActor, scaleX, scaleY, scale)
DEFINE_FIELD_NAMED(AActor, picnum, picnum)
DEFINE_FIELD_FIXED(AActor, alpha, alpha)
DEFINE_FIELD_NAMED(AActor, Sector, cursector)
DEFINE_FIELD_FIXED(AActor, ceilingz, ceilingz)
DEFINE_FIELD_FIXED(AActor, floorz, floorz)
DEFINE_FIELD_FIXED(AActor, dropoffz, dropoffz)
DEFINE_FIELD_NAMED(AActor, floorsector, floorsector)
DEFINE_FIELD_NAMED(AActor, floorpic, floorpic)
DEFINE_FIELD_NAMED(AActor, ceilingsector, ceilingsector)
DEFINE_FIELD_NAMED(AActor, ceilingpic, ceilingpic)
DEFINE_FIELD_FIXED(AActor, height, height)
DEFINE_FIELD_FIXED(AActor, radius, radius)
DEFINE_FIELD_FIXED(AActor, projectilepassheight, projectilepassheight)
DEFINE_FIELD_NAMED(AActor, tics, tics)
DEFINE_FIELD_NAMED(AActor, state, curstate)
DEFINE_FIELD_NAMED(AActor, Damage, damage)
DEFINE_FIELD_NAMED(AActor, special1, special1)
DEFINE_FIELD_NAMED(AActor, special2, special2)
DEFINE_FIELD_NAMED(AActor, health, health)
DEFINE_FIELD_NAMED(AActor, movedir, movedir)
DEFINE_FIELD_NAMED(AActor, visdir, visdir)
DEFINE_FIELD_NAMED(AActor, movecount, movecount)
DEFINE_FIELD_NAMED(AActor, strafecount, strafecount)
DEFINE_FIELD_NAMED(AActor, target, target)
DEFINE_FIELD_NAMED(AActor, master, master)
DEFINE_FIELD_NAMED(AActor, tracer, tracer)
DEFINE_FIELD_NAMED(AActor, Inventory, Inv)
DEFINE_FIELD_NAMED(AActor, InventoryID, InventoryID)
DEFINE_FIELD_NAMED(AActor, LastHeard, lastheard)
DEFINE_FIELD_NAMED(AActor, lastenemy, lastenemy)
DEFINE_FIELD_NAMED(AActor, reactiontime, reactiontime)
DEFINE_FIELD_NAMED(AActor, threshold, threshold)
DEFINE_FIELD_NAMED(AActor, DefThreshold, defthreshold)
DEFINE_FIELD_FIXED(AActor, SpawnPoint, spawnpoint)
DEFINE_FIELD_NAMED(AActor, SpawnAngle, spawnangle)
DEFINE_FIELD_NAMED(AActor, WeaveIndexXY, weaveindexxy)
DEFINE_FIELD_NAMED(AActor, WeaveIndexZ, weaveindexz)
DEFINE_FIELD_NAMED(AActor, args, args)
DEFINE_FIELD_NAMED(AActor, Mass, mass)
DEFINE_FIELD_NAMED(AActor, special, special)
DEFINE_FIELD_NAMED(AActor, tid, tid)
DEFINE_FIELD_NAMED(AActor, TIDtoHate, tidtohate)
DEFINE_FIELD_NAMED(AActor, waterlevel, waterlevel)
DEFINE_FIELD_FIXED(AActor, meleerange, meleerange)
DEFINE_FIELD_NAMED(AActor, PainThreshold, painthreshold)
DEFINE_FIELD_FIXED(AActor, gravity, gravity)
DEFINE_FIELD_FIXED(AActor, floorclip, floorclip)
DEFINE_FIELD_NAMED(AActor, DamageType, damagetype)
DEFINE_FIELD_NAMED(AActor, DamageTypeReceived, damagetypereceived)
DEFINE_FIELD_NAMED(AActor, FloatBobPhase, floatbobphase)
DEFINE_FIELD_NAMED(AActor, Species, species)
DEFINE_FIELD_NAMED(AActor, goal, goal)
DEFINE_FIELD_NAMED(AActor, MinMissileChance, minmissilechance)
DEFINE_FIELD_NAMED(AActor, LastLookPlayerNumber, lastlookplayernumber)
DEFINE_FIELD_NAMED(AActor, SpawnFlags, spawnflags)
DEFINE_FIELD_FIXED(AActor, meleethreshold, meleethreshold)
DEFINE_FIELD_NAMED(AActor, player, player)

// [rc4l] The PlayerPawn fields FUA's engine keeps, its fixed_t ones declared double; UZDoom's others are declared and not exported.
DEFINE_FIELD(APlayerPawn, crouchsprite)
DEFINE_FIELD(APlayerPawn, MaxHealth)
DEFINE_FIELD(APlayerPawn, MugShotMaxHealth)
DEFINE_FIELD(APlayerPawn, RunHealth)
DEFINE_FIELD(APlayerPawn, InvFirst)
DEFINE_FIELD(APlayerPawn, InvSel)
DEFINE_FIELD_FIXED(APlayerPawn, JumpZ, JumpZ)
DEFINE_FIELD_FIXED(APlayerPawn, GruntSpeed, GruntSpeed)
DEFINE_FIELD_FIXED(APlayerPawn, FallingScreamMinSpeed, FallingScreamMinSpeed)
DEFINE_FIELD_FIXED(APlayerPawn, FallingScreamMaxSpeed, FallingScreamMaxSpeed)
DEFINE_FIELD_FIXED(APlayerPawn, ViewHeight, ViewHeight)
DEFINE_FIELD_FIXED(APlayerPawn, ForwardMove1, ForwardMove1)
DEFINE_FIELD_FIXED(APlayerPawn, ForwardMove2, ForwardMove2)
DEFINE_FIELD_FIXED(APlayerPawn, SideMove1, SideMove1)
DEFINE_FIELD_FIXED(APlayerPawn, SideMove2, SideMove2)
DEFINE_FIELD(APlayerPawn, ScoreIcon)
DEFINE_FIELD(APlayerPawn, SpawnMask)
DEFINE_FIELD(APlayerPawn, MorphWeapon)
DEFINE_FIELD_FIXED(APlayerPawn, AttackZOffset, AttackZOffset)
DEFINE_FIELD_FIXED(APlayerPawn, UseRange, UseRange)
DEFINE_FIELD_FIXED(APlayerPawn, AirCapacity, AirCapacity)
DEFINE_FIELD(APlayerPawn, FlechetteType)
DEFINE_FIELD_FIXED(APlayerPawn, FlyBob, FlyBob)
DEFINE_FIELD_FIXED(APlayerPawn, ViewBob, ViewBob)
DEFINE_FIELD_FIXED(APlayerPawn, ViewBobSpeed, ViewBobSpeed)
DEFINE_FIELD_FIXED(APlayerPawn, WaterClimbSpeed, WaterClimbSpeed)
DEFINE_FIELD_FIXED(APlayerPawn, FullHeight, FullHeight)

// [rc4l] A double of map units as the engine's fixed_t, rounded as a fixed field's store rounds it.
static fixed_t FixedOf(double value)
{
	return fixed_t::FromRaw(ComputeFixedFromDouble(value));
}

DEFINE_ACTION_FUNCTION(DThinker, Tick)
{
	PARAM_SELF_PROLOGUE(DThinker);
	self->Tick();
	return 0;
}

DEFINE_ACTION_FUNCTION(DThinker, PostBeginPlay)
{
	PARAM_SELF_PROLOGUE(DThinker);
	self->PostBeginPlay();
	return 0;
}

DEFINE_ACTION_FUNCTION(AActor, BeginPlay)
{
	PARAM_SELF_PROLOGUE(AActor);
	self->BeginPlay();
	return 0;
}

// [rc4l] FUA's damage takes no angle, so the last parameter is read and left out.
DEFINE_ACTION_FUNCTION(AActor, DamageMobj)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_OBJECT(inflictor, AActor);
	PARAM_OBJECT(source, AActor);
	PARAM_INT(damage);
	PARAM_NAME(mod);
	PARAM_INT(flags);
	PARAM_FLOAT(angle);
	ACTION_RETURN_INT(P_DamageMobjNative(self, inflictor, source, damage, mod, flags));
}

DEFINE_ACTION_FUNCTION(AActor, Spawn)
{
	PARAM_PROLOGUE;
	PARAM_CLASS_NOT_NULL(type, AActor);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(z);
	PARAM_INT(replace);
	AActor *spawned = AActor::StaticSpawn(type, FixedOf(x), FixedOf(y), FixedOf(z), replace_t(replace));
	// [rc4l] A server announces the actor at once, as DECORATE's spawns do, so what play code sends about it in the same tic finds it.
	zx::netreplication::SendSpawnedThing(spawned);
	ACTION_RETURN_OBJECT(spawned);
}

// [rc4l] An origin set without moving leaves nothing to interpolate, as UZDoom's ClearInterpolation does.
DEFINE_ACTION_FUNCTION(AActor, SetOrigin)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_FLOAT(x);
	PARAM_FLOAT(y);
	PARAM_FLOAT(z);
	PARAM_BOOL(moving);
	self->SetOrigin(FixedOf(x), FixedOf(y), FixedOf(z));
	if (!moving)
	{
		self->PrevX = self->x;
		self->PrevY = self->y;
		self->PrevZ = self->z;
	}
	return 0;
}

// [rc4l] PlayerPawn's movement virtuals, which a script override's Super reaches, as the engine's C++ bodies.
DEFINE_ACTION_FUNCTION(APlayerPawn, PlayerThink)
{
	PARAM_SELF_PROLOGUE(APlayerPawn);
	if (self->player != nullptr) P_PlayerThinkNative(self->player);
	return 0;
}

DEFINE_ACTION_FUNCTION(APlayerPawn, MovePlayer)
{
	PARAM_SELF_PROLOGUE(APlayerPawn);
	if (self->player != nullptr) P_MovePlayerNative(self->player);
	return 0;
}

DEFINE_ACTION_FUNCTION(APlayerPawn, CheckJump)
{
	PARAM_SELF_PROLOGUE(APlayerPawn);
	if (self->player != nullptr) P_CheckJumpNative(self->player);
	return 0;
}

DEFINE_ACTION_FUNCTION(AActor, AngleToVector)
{
	PARAM_PROLOGUE;
	PARAM_FLOAT(angle);
	PARAM_FLOAT(length);
	ACTION_RETURN_VEC2(DAngle::fromDeg(angle).ToVector(length));
}

// [rc4l] UZDoom's A_Wander through the engine's own, which DECORATE's calls with the same CHF_ flags.
DEFINE_ACTION_FUNCTION(AActor, A_Wander)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_INT(flags);
	DoWander(self, flags);
	return 0;
}

// [rc4l] A state label found in this actor's class, as UZDoom's p_states.cpp finds it.
DEFINE_ACTION_FUNCTION(AActor, FindState)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_INT(label);
	PARAM_BOOL(exact);
	ACTION_RETURN_STATE(StateLabels.GetState(label, self->GetClass(), exact));
}

DEFINE_ACTION_FUNCTION(AActor, FindStateByString)
{
	PARAM_SELF_PROLOGUE(AActor);
	PARAM_STRING(label);
	PARAM_BOOL(exact);
	ACTION_RETURN_STATE(self->GetClass()->ActorInfo->FindStateByString(label.GetChars(), exact));
}

// [rc4l] A state label found in the class of the state's owner, such as a weapon's for a player.
DEFINE_ACTION_FUNCTION(AActor, ResolveState)
{
	PARAM_ACTION_PROLOGUE(AActor);
	PARAM_STATE_ACTION(newstate);
	ACTION_RETURN_STATE(newstate);
}

// [rc4l] A state some states on from this one, which must be the same class's.
DEFINE_ACTION_FUNCTION(DObject, BuiltinStateOffset)
{
	PARAM_PROLOGUE;
	PARAM_POINTER(state, FState);
	PARAM_INT(offset);
	const PClass *cls = FState::StaticFindStateOwner(state);
	const ptrdiff_t index = state - cls->ActorInfo->OwnedStates;
	if (index + offset < 0 || index + offset >= cls->ActorInfo->NumOwnedStates)
	{
		I_Error("Tried to fetch out-of-bounds state from Actor %s", cls->TypeName.GetChars());
	}
	ACTION_RETURN_STATE(&cls->ActorInfo->OwnedStates[index + offset]);
}

DEFINE_ACTION_FUNCTION(DObject, BuiltinCallLineSpecial)
{
	PARAM_PROLOGUE;
	PARAM_INT(special);
	PARAM_OBJECT(activator, AActor);
	PARAM_INT(arg1);
	PARAM_INT(arg2);
	PARAM_INT(arg3);
	PARAM_INT(arg4);
	PARAM_INT(arg5);
	ACTION_RETURN_INT(P_ExecuteSpecial(special, nullptr, activator, false, arg1, arg2, arg3, arg4, arg5));
}

int CallDamageMobj(AActor *target, AActor *inflictor, AActor *source, int damage, FName mod, int flags)
{
	VMValue params[7] = { VMValue(static_cast<DObject *>(target)), VMValue(static_cast<DObject *>(inflictor)), VMValue(static_cast<DObject *>(source)),
		VMValue(damage), VMValue(int(mod.GetIndex())), VMValue(flags), VMValue(0.0) };
	int dealt = 0;
	VMReturn ret(&dealt);
	CallOverride(target, SO_DamageMobj, params, 7, &ret, 1);
	return dealt;
}

} // namespace zs
