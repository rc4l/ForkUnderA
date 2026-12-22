// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] uzdoom@878c5f0857: what a missile rising or falling through P_TestMobjZ passes, by the rules PIT_CheckThing uses when it moves sideways.

#ifndef ZX_TESTMOBJZ_COMPUTE_H
#define ZX_TESTMOBJZ_COMPUTE_H

#include <cstdint>

namespace zx { namespace testmobjz {

// [rc4l] How high a thing stands to a missile: its attack height under a positive ProjectilePassHeight, the pass height's size under missile clipping when negative, else its height.
int64_t ComputeProjectileClipHeight(int64_t passHeight, int64_t attackHeight, int64_t height, bool missileClip);

// [rc4l] What P_TestMobjZ knows of a missile (or a non-solid MBF bouncer) and one thing it overlaps.
struct FMissileThing
{
	bool nonShootable = false;		// [rc4l] The thing is +NONSHOOTABLE.
	bool ghostPassed = false;		// [rc4l] The thing is a ghost and the missile +THRUGHOST.
	bool shooterSpecies = false;	// [rc4l] The missile is +MTHRUSPECIES and the thing is its shooter's species.
	bool isShooter = false;			// [rc4l] The thing fired the missile.
	bool hitOwner = false;			// [rc4l] The missile is +HITOWNER.
	bool allyPassed = false;		// [rc4l] The shooter's teammate, under ZADF_SHOOT_THROUGH_ALLIES.
	bool thruReflect = false;		// [rc4l] The thing reflects with +THRUREFLECT and the actor is a missile.
	bool ripsThrough = false;		// [rc4l] The missile rips this thing (P_RipsThrough).
	int64_t missileZ = 0, missileTop = 0;
	int64_t thingZ = 0, clipHeight = 0;	// [MGOOOOOO] The bottom of what its clip height covers of the thing, counted from its feet, and that height.
};

// [rc4l] Whether the missile passes the thing rather than standing on it.
bool ComputeMissilePassesThing(const FMissileThing &m);

}} // namespace zx::testmobjz

#endif // ZX_TESTMOBJZ_COMPUTE_H
