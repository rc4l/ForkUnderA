// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACSHANDLES_H
#define ZX_ACSHANDLES_H

#include <cstdint>
#include <cstdio>

#include "actor.h"
#include "features/acs-handles/computation/handles_compute.h"

class DThinker;
class FArchive;
struct PNGHandle;

namespace zx { namespace acshandles {

// [Doruk-Aksoy] The ACS function numbers, fua_ block 24020-24023.
enum Function
{
	kGetActorHandle = 24020,
	kHandleValid = 24021,
	kHandlePointer = 24022,
	kSetActivatorHandle = 24023,
	// [Doruk-Aksoy] The per-actor key/value store, 24032-24035.
	kSetActorData = 24032,
	kGetActorData = 24033,
	kHasActorData = 24034,
	kClearActorData = 24035,
};

// [Doruk-Aksoy] The actor's handle, given out the first time a script asks, or 0 for no actor or a full table; a temporary one lasts from then on.
int32_t HandleFor(AActor *actor);

// [Doruk-Aksoy] What a script is given for an actor: its handle negated (an actor reference), or 0.
inline int32_t RefFor(AActor *actor)
{
	// [Doruk-Aksoy] An actor already holding a slot and no mirror skips HandleFor inline, as ActivatorRef runs on every script entry.
	if (actor != NULL && actor->fua_handleSlot != 0 && (actor->NetworkFlags & NETFL_MIRROR) == 0)
		if (const int32_t handle = detail::g_table.LastingHandleOf(actor->fua_handleSlot))
			return ComputeRefOf(handle);
	return ComputeRefOf(HandleFor(actor));
}

// [Doruk-Aksoy] FUA_TEMPREF's reference: one that ends at the actor's first tick, or the lasting one it already has.
int32_t TempRefFor(AActor *actor);

// [Doruk-Aksoy] The actor's temporary reference, if it has one, lasts from now on.
void KeepRef(AActor *actor);

// [Doruk-Aksoy] Whether a script may still hold the actor's reference past its first tick.
inline bool HoldsLastingRef(const AActor *actor)
{
	return actor->fua_handleSlot != 0 && !detail::g_table.IsTemporary(actor->fua_handleSlot);
}

// [Doruk-Aksoy] The actor a handle or reference names, or null once it is gone; inline, as every reference argument resolves through it.
// [Kaori-Chani] A mirror at rest wakes, as the caller may change it.
inline AActor *ActorOf(int32_t handle)
{
	AActor *const actor = const_cast<AActor *>(
		static_cast<const AActor *>(detail::g_table.Resolve(handle)));
	if (actor != NULL)
		actor->WakeResting();
	return actor;
}

// [Doruk-Aksoy] From AActor::Destroy: the actor's handles go stale, unless its hub map just parked it.
void ReleaseActor(AActor *actor);

// [Doruk-Aksoy] From TickThinkers at a thinker's first tick: an actor's temporary reference goes stale, one test on a tic with none.
void EndTempRef(DThinker *thinker);
inline void AtFirstTick(DThinker *thinker)
{
	if (detail::g_table.Temporaries() != 0)
		EndTempRef(thinker);
}

// [Doruk-Aksoy] From AActor::Serialize: the actor's slot, and on loading its claim on that slot.
void SerializeActor(FArchive &arc, AActor *actor);

// [Doruk-Aksoy] Leaving a hub map for another of its hub: every actor of the level but the travelling players parks its slot.
void ParkLevel();

// [Doruk-Aksoy] A level was entered, which counts as a visit to its map for the release-oldest valve.
void EnterLevel();

// [Doruk-Aksoy] The hub's snapshots are gone, so its parked slots are released.
void ReleaseParked();

// [Doruk-Aksoy] World and global variables were cleared, so no variable holds a handle: the table starts over.
void ResetTable();

// [Doruk-Aksoy] The table's savegame chunk, read before the level is rebuilt so its actors can claim their slots.
void WriteTable(FILE *file);
void ReadTable(PNGHandle *png);

// [Doruk-Aksoy] After a savegame's level is rebuilt, the live slots no actor claimed are released.
void FinishLoad();

// [Doruk-Aksoy] fua_SetActorData: the actor's value under `key`, false past its 64 keys (warned once a map) or for no actor.
bool SetActorData(AActor *actor, const char *key, int32_t value);

// [Doruk-Aksoy] fua_GetActorData and fua_HasActorData: the value under `key`, `fallback` when unset.
int32_t GetActorData(AActor *actor, const char *key, int32_t fallback);
bool HasActorData(AActor *actor, const char *key);

// [Doruk-Aksoy] fua_ClearActorData: one key removed, or every key when `key` is null.
void ClearActorData(AActor *actor, const char *key);

// [Doruk-Aksoy] The same store by a key's name number, as DECORATE resolves it at load, 0 naming no key and clearing every key.
bool SetActorDataByName(AActor *actor, int key, int32_t value);
int32_t GetActorDataByName(AActor *actor, int key, int32_t fallback);
bool HasActorDataByName(AActor *actor, int key);
void ClearActorDataByName(AActor *actor, int key);

}} // namespace zx::acshandles

#endif
