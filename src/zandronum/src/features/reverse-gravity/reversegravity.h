// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] The engine side of reverse gravity: which actors are reversed, and what a change of the flag does (see README.md).
#ifndef ZX_REVERSEGRAVITY_H
#define ZX_REVERSEGRAVITY_H

#include "actor.h"
#include "features/reverse-gravity/computation/reversegravity_compute.h"

class APlayerPawn;

namespace zx { namespace reversegravity {

// [MGOOOOOO] Whether a flagged actor is one the flag acts on, the part of Reversed past the flag's bit.
bool FlaggedActs(const AActor *mo);

// [MGOOOOOO] Whether an actor's gravity is reversed, the one gate every hook asks.
inline bool Reversed(const AActor *mo)
{
	return (mo->fua_flags & FUAF_REVERSEGRAVITY) && FlaggedActs(mo);
}

// [MGOOOOOO] Whether an actor is drawn turned over, hanging from its top (ComputeHalfTurned).
inline bool HalfTurned(const AActor *mo)
{
	return ComputeHalfTurned(Reversed(mo), (mo->fua_flags & FUAF_REVERSEGRAVITYKEEPSPRITE) != 0);
}

// [MGOOOOOO] The sector an actor stands on (ComputeGroundOf): its ceiling's when reversed.
inline sector_t *GroundSector(bool reversed, const AActor *mo)
{
	return ComputeGroundOf(reversed, mo->floorsector, mo->ceilingsector);
}

// [MGOOOOOO] The plane of a sector an actor stands on (ComputeGroundOf): its ceiling when reversed.
const secplane_t &GroundPlaneOf(bool reversed, const sector_t *sec);

// [MGOOOOOO] The plane of a sector over an actor's head (ComputeHeadOf): its floor when reversed.
const secplane_t &HeadPlaneOf(bool reversed, const sector_t *sec);

// [MGOOOOOO] ComputeGroundGap for an actor where it is now.
inline fixed_t GroundGap(bool reversed, const AActor *mo)
{
	return fixed_t::FromRaw(ComputeGroundGap(reversed, mo->z.Raw(), mo->height.Raw(), mo->floorz.Raw(), mo->ceilingz.Raw()));
}

// [MGOOOOOO] ComputeGroundVelZ on a fixed_t: a vertical speed or nudge as the actor's ground sees it, and back.
inline fixed_t GroundVelZ(bool reversed, fixed_t v)
{
	return fixed_t::FromRaw(ComputeGroundVelZ(reversed, v.Raw()));
}

// [MGOOOOOO] ComputeHeightFromFeet for an actor at z: a height from its feet, from its top when reversed.
inline fixed_t HeightFromFeet(bool reversed, const AActor *mo, fixed_t z, fixed_t offset)
{
	return fixed_t::FromRaw(ComputeHeightFromFeet(reversed, z.Raw(), mo->height.Raw(), offset.Raw()));
}

// [MGOOOOOO] ComputeCappedLift for an actor's own vertical speed.
inline fixed_t CappedLift(const AActor *mo, fixed_t add, fixed_t most)
{
	return fixed_t::FromRaw(ComputeCappedLift(Reversed(mo), mo->velz.Raw(), add.Raw(), most.Raw()));
}

// [MGOOOOOO] ComputeFeetOver for an actor and another.
inline fixed_t FeetOver(const AActor *mo, const AActor *other)
{
	return fixed_t::FromRaw(ComputeFeetOver(Reversed(mo), mo->z.Raw(), mo->height.Raw(), other->z.Raw(), other->height.Raw()));
}

// [MGOOOOOO] The height a blast reaches an actor from: the bomb's bottom, or its top for a reversed actor, whose ground is over it.
inline fixed_t BlastZ(const AActor *mo, const AActor *bomb)
{
	return HeightFromFeet(Reversed(mo), bomb, bomb->z, 0);
}

// [MGOOOOOO] ComputeSlabSides for an actor's box at z, a solid 3D floor and the planes found so far.
inline SlabSides SlabSidesOf(const AActor *mo, fixed_t z, bool steps, fixed_t bottom, fixed_t top, fixed_t floorz, fixed_t ceilingz)
{
	return ComputeSlabSides(Reversed(mo), z.Raw(), mo->height.Raw(), mo->MaxStepHeight.Raw(), steps, Planes{ bottom.Raw(), top.Raw() }, Planes{ floorz.Raw(), ceilingz.Raw() });
}

// [MGOOOOOO] ComputeFeetKeptZ for an actor: the z of a box toHeight tall sharing the feet of one fromHeight tall at z.
inline fixed_t FeetKeptZ(const AActor *mo, fixed_t z, fixed_t fromHeight, fixed_t toHeight)
{
	return fixed_t::FromRaw(ComputeFeetKeptZ(Reversed(mo), z.Raw(), fromHeight.Raw(), toHeight.Raw()));
}

// [MGOOOOOO] The bottom of what a hit height covers of an actor, counted from its feet: its own z, or hung from its top when reversed.
inline fixed_t HitZ(const AActor *mo, fixed_t hitHeight)
{
	return FeetKeptZ(mo, mo->z, mo->height, hitHeight);
}

// [MGOOOOOO] Called once an actor's height changed from oldHeight: its feet stay where they were, and where this tic began for the renderer moves with it.
void KeepFeet(AActor *mo, fixed_t oldHeight);

// [MGOOOOOO] A server's z for a player it holds at a crouch factor, as this machine's body takes it while still at its own height, which its next tic crouches with its feet kept.
fixed_t ServerZ(const APlayerPawn *mo, fixed_t z, fixed_t crouchfactor);

// [MGOOOOOO] ComputeRestZ for an actor between a floor and a ceiling at these heights.
inline fixed_t RestZ(bool reversed, const AActor *mo, fixed_t floorz, fixed_t ceilingz)
{
	return fixed_t::FromRaw(ComputeRestZ(reversed, mo->height.Raw(), floorz.Raw(), ceilingz.Raw()));
}

// [MGOOOOOO] ComputeStepRise for an actor at z onto a ground between a floor and a ceiling at these heights.
inline fixed_t StepRise(bool reversed, const AActor *mo, fixed_t z, fixed_t floorz, fixed_t ceilingz)
{
	return fixed_t::FromRaw(ComputeStepRise(reversed, z.Raw(), mo->height.Raw(), floorz.Raw(), ceilingz.Raw()));
}

// [MGOOOOOO] ComputeHeadRoom for an actor at z under a head plane between a floor and a ceiling at these heights.
inline fixed_t HeadRoom(bool reversed, const AActor *mo, fixed_t z, fixed_t floorz, fixed_t ceilingz)
{
	return fixed_t::FromRaw(ComputeHeadRoom(reversed, z.Raw(), mo->height.Raw(), floorz.Raw(), ceilingz.Raw()));
}

// [MGOOOOOO] ComputeBodyAxis for an actor: a side or vertical offset, speed or pitch it gives in its own frame, as the world reads it.
inline fixed_t BodyAxis(const AActor *mo, fixed_t offset)
{
	return fixed_t::FromRaw(ComputeBodyAxis(Reversed(mo), offset.Raw()));
}

// [MGOOOOOO] BodyAxis on a whole-unit side offset, as codepointers take Spawnofs_XY.
inline int BodySide(const AActor *mo, int offset)
{
	return (int)ComputeBodyAxis(Reversed(mo), (int64_t)offset);
}

// [MGOOOOOO] BodyAxis on an angle's bits: a turn or pitch off an actor's own aim, or a pitch DECORATE gives it.
inline angle_t BodyTurn(const AActor *mo, angle_t turn)
{
	return (angle_t)ComputeBodyAxis(Reversed(mo), (int64_t)turn);
}

// [MGOOOOOO] BodyAxis on a pitch in degrees, as DECORATE reads an actor's own: turned over for a half-turned body.
inline double BodyPitch(const AActor *mo, double degrees)
{
	return ComputeBodyAxis(Reversed(mo), degrees);
}

// [MGOOOOOO] ComputeSpawnZ for a point this high over an actor's feet, its attacks' origin: from its top when reversed.
inline fixed_t AttackZ(const AActor *mo, fixed_t fromFeet)
{
	return fixed_t::FromRaw(ComputeSpawnZ(Reversed(mo), mo->z.Raw(), mo->height.Raw(), mo->floorclip.Raw(), fromFeet.Raw(), 0));
}

// [MGOOOOOO] The eye P_CheckSight looks from, a quarter of an actor's height under its top, or over its bottom when reversed.
inline fixed_t SightZ(const AActor *mo)
{
	return HeightFromFeet(Reversed(mo), mo, mo->z, mo->height - (mo->height >> 2));
}

// [MGOOOOOO] ComputeSpawnRise for an actor of this type (as it is replaced) spawned this high over a caller's feet.
fixed_t SpawnRise(const AActor *self, fixed_t fromFeet, const PClass *type);

// [MGOOOOOO] ComputeSpawnZ for an actor of this type (as it is replaced) spawned this high over a caller's feet.
fixed_t SpawnZ(const AActor *self, fixed_t fromFeet, const PClass *type);

// [MGOOOOOO] ComputeSpawnClampZ for a player's missile of this type at z.
fixed_t SpawnClampZ(const AActor *self, fixed_t z, const PClass *type);

// [MGOOOOOO] Called once an actor's fua_flags were written: a turn of its gravity drops what it stood on.
void FuaFlagsChanged(AActor *mo, uint32_t oldFuaFlags);

// [MGOOOOOO] The terrain of what an actor stands on: its ceiling's flat when reversed, else its floor's.
int GroundTerrain(AActor *mo);

// [MGOOOOOO] Whether what an actor stands on is a spring pad: its ceiling's plane when reversed, else its floor's.
bool OnSpringPad(bool reversed, const AActor *mo);

// [MGOOOOOO] The actor shown for a pawn elsewhere, a snapshot client's mirror of a player, takes whether that pawn's gravity is reversed and whether it keeps its sprite.
void TakeFrom(const AActor *pawn, AActor *shown);

// [MGOOOOOO] A morph's new body takes the old one's gravity, placed with its top where the old top was when reversed.
void CarryOver(const AActor *from, AActor *to);

// [MGOOOOOO] ComputeViewTurned with the player's cl_fua_reversegravityview.
bool ViewTurned(bool reversed);

// [MGOOOOOO] The roll a camera's view takes this frame, eased while ViewTurned changes and snapped for a new camera or a fresh view.
angle_t FlipRoll(unsigned int cameraId, bool freshView, bool reversed);

}} // namespace zx::reversegravity

#endif // ZX_REVERSEGRAVITY_H
