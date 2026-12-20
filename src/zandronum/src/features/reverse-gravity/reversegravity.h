// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] The engine side of reverse gravity: which actors are reversed, and what a change of the flag does (see README.md).
#ifndef ZX_REVERSEGRAVITY_H
#define ZX_REVERSEGRAVITY_H

#include "actor.h"
#include "features/reverse-gravity/computation/reversegravity_compute.h"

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

// [MGOOOOOO] Called once an actor's fua_flags were written: a turn of its gravity drops what it stood on.
void FuaFlagsChanged(AActor *mo, uint32_t oldFuaFlags);

// [MGOOOOOO] The terrain of what an actor stands on: its ceiling's flat when reversed, else its floor's.
int GroundTerrain(AActor *mo);

// [MGOOOOOO] Whether what an actor stands on is a spring pad: its ceiling's plane when reversed, else its floor's.
bool OnSpringPad(bool reversed, const AActor *mo);

// [MGOOOOOO] A morph's new body takes the old one's gravity, placed with its top where the old top was when reversed.
void CarryOver(const AActor *from, AActor *to);

}} // namespace zx::reversegravity

#endif // ZX_REVERSEGRAVITY_H
