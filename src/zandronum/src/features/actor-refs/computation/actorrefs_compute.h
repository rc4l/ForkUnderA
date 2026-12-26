// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTORREFS_COMPUTE_H
#define ZX_ACTORREFS_COMPUTE_H

#include <cstddef>
#include <cstdint>

#include "features/acs-handles/computation/handles_compute.h"

namespace zx { namespace actorrefs {

// [Doruk-Aksoy] A TID argument at or below kRefMax names one actor by reference (a negated handle); the negatives above it are TIDs.
inline bool ComputeIsRef(int tid)
{
	return tid <= acshandles::kRefMax;
}

// [Doruk-Aksoy] FUA_NEWREF: as a spawn's newtid, the call gives no TID and a counting call returns the spawned actor's reference.
constexpr int32_t kNewRef = INT32_MIN;

// [Doruk-Aksoy] FUA_TEMPREF: as FUA_NEWREF, but the reference ends at the actor's first tick; its slot bits are 0, so it is never an actor's reference.
constexpr int32_t kTempRef = kNewRef + (int32_t(1) << acshandles::kSlotBits);

// [Doruk-Aksoy] Whether a spawn's newtid asks for the actor's reference rather than giving a TID.
inline bool ComputeAsksForRef(int32_t newtid)
{
	return newtid == kNewRef || newtid == kTempRef;
}

// [Doruk-Aksoy] How many actors fua_LastSpawned keeps from one spawning call.
constexpr int kLastSpawnedCap = 64;

// [Doruk-Aksoy] The TID an argument that gives one actually gives: a value in the reference range gives none.
int ComputeGivenTid(int tid);

// [Doruk-Aksoy] Whether giving `tid` warns: a reference-range value is refused with a warning, but FUA_NEWREF and FUA_TEMPREF ask for no TID.
bool ComputeGivenTidWarns(int tid);

// [Doruk-Aksoy] Whether line special `special` spawns actors (Thing_Spawn*, Thing_Projectile*), so a script's call starts a new spawn list.
inline bool ComputeSpecialSpawns(int special)
{
	switch (special)
	{
	case 134: case 135: case 136: case 137: case 139: case 175: case 178:
		return true;
	default:
		return false;
	}
}

// [Doruk-Aksoy] The newtid argument of a special whose count FUA_NEWREF or FUA_TEMPREF turns into a reference (Thing_Spawn, Thing_SpawnNoFog, Thing_SpawnFacing), -1 for others.
int ComputeNewRefArg(int special);

// [Doruk-Aksoy] What a counting spawn call returns: with FUA_NEWREF or FUA_TEMPREF and something spawned, the last spawn's reference, else the count.
int32_t ComputeSpawnResult(int32_t count, int32_t newtid, int32_t lastRef);

// [Doruk-Aksoy] The slot fua_LastSpawned(i) reads in a list of `count`: below 0 the last, -1 past the list.
int ComputeLastSpawnedSlot(int count, int i);

// [Doruk-Aksoy] The pointers fua_SetPointer sets, AAPTR_TARGET, AAPTR_MASTER and AAPTR_TRACER by number.
constexpr int kPointerTarget = 0x2;
constexpr int kPointerMaster = 0x4;
constexpr int kPointerTracer = 0x8;

// [Doruk-Aksoy] What fua_SetPointer does: whether it runs, whether the pointer is cleared, and whether the actor first joins its new master's side.
struct PointerChange
{
	bool runs;
	bool clears;
	bool joins;
};

// [Doruk-Aksoy] No target or the actor itself clears the pointer, and a monster given a player as its master turns friendly to that player, as APROP_MasterTID does.
PointerChange ComputePointerChange(int pointer, bool hasActor, bool hasTarget, bool isSelf, bool isMonster, bool targetIsPlayer);

// [Doruk-Aksoy] Whether an actor answers a TID argument: a reference only its own actor, a TID every actor carrying it.
bool ComputeTidMatches(int tid, int actorTid, bool isNamedActor);

// [Doruk-Aksoy] Whether a refusal of `kind` still warns this map, given the kinds already warned; records it when it does.
bool ComputeWarnOnce(const char *kind, const char **warned, size_t &count, size_t capacity);

}} // namespace zx::actorrefs

#endif
