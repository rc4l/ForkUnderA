// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] uzdoom@9082ef7d: MBF's bouncing and jumping read from an actor's current flags, and Boom's two colour bits, for DeHackEd and MBF21's flag pointers.

#ifndef ZX_DEHFLAGS_COMPUTE_H
#define ZX_DEHFLAGS_COMPUTE_H

#include <cstdint>

namespace zx { namespace mbf21 {

const int64_t kFracUnit = 65536;

// [Doruk-Aksoy] MBF's bounce factors, from the flags an actor has when it bounces.
const int64_t kMbfBounceNoGravity = kFracUnit;					// full momentum
const int64_t kMbfBounceFloatDropoff = (kFracUnit * 85) / 100;	// FLOAT and DROPOFF
const int64_t kMbfBounceFloat = (kFracUnit * 70) / 100;			// FLOAT alone
const int64_t kMbfBounceDefault = (kFracUnit * 45) / 100;		// none of those
const int64_t kMbfBounceWall = (kFracUnit * 50) / 100;			// off walls
// [Doruk-Aksoy] The class's own factors a DeHackEd BOUNCES leaves, unused while the bounce is DeHackEd's.
const int64_t kDehBounceFactor = (kFracUnit * 45) / 100;
const int64_t kDehWallBounceFactor = (kFracUnit * 85) / 100;

// [Doruk-Aksoy] A floor or ceiling bounce's factor: MBF's from the current flags for a DeHackEd bounce, else the actor's own.
int64_t ComputeMbfBounceFactor(bool dehBounce, bool noGravity, bool floats, bool dropOff, int64_t own);

// [Doruk-Aksoy] A wall or actor bounce's factor: MBF's from the current flags for a DeHackEd bounce, else the actor's own.
int64_t ComputeWallBounceFactor(bool dehBounce, bool noGravity, int64_t own);

// [Doruk-Aksoy] Whether MBF counts an actor as sentient: alive, with a state to chase in.
bool ComputeSentient(int health, bool hasSeeState);

// [Doruk-Aksoy] Whether a walker may rise to a ledge: CANJUMP, or an MBF bouncer that thinks and floats.
bool ComputeCanJump(bool canJump, bool mbfBounce, bool sentient, bool floats);

// [Doruk-Aksoy] The bounce flags BOUNCES gives: a missile bounces as Doom's classic, anything else as a grenade, both marked DeHackEd's.
unsigned ComputeDehBounceFlags(bool missile, unsigned classic, unsigned grenade, unsigned dehBit);

// [Doruk-Aksoy] The bounce flags after MISSILE changes: a DeHackEd bounce follows the new MISSILE, any other stays.
unsigned ComputeDehMissileBounce(unsigned bounceFlags, bool missile, unsigned classic, unsigned grenade, unsigned dehBit);

// [Doruk-Aksoy] Boom's colour bits as a level: 1 and 2 for each bit alone, 3 for both, 0 for none or another translation.
int ComputeDehTranslationLevel(int level, int bit, bool set);

}} // namespace zx::mbf21

#endif
