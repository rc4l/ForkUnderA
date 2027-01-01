// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTORREFS_H
#define ZX_ACTORREFS_H

#include <cstdint>

#include "actor.h"
#include "features/acs-handles/acshandles.h"
#include "features/actor-refs/computation/actorrefs_compute.h"
#include "features/actor-refs/spawnlist.h"

namespace zx { namespace actorrefs {

// [Doruk-Aksoy] The actor a TID argument in the reference range names, or null once it is gone.
// [Kaori-Chani] To compare or read alone: call-free for the interpreter, so it wakes no mirror.
inline AActor *ActorOfRef(int tid)
{
	return const_cast<AActor *>(
		static_cast<const AActor *>(zx::acshandles::detail::g_table.Resolve(tid)));
}

// [Doruk-Aksoy] The one actor a TID argument names: `defactor` for 0, a reference's actor, else the TID's first.
inline AActor *ActorOfTidArg(int tid, AActor *defactor)
{
	if (tid == 0)
		return defactor;
	if (ComputeIsRef(tid))
		return zx::acshandles::ActorOf(tid);
	FActorIterator iterator(tid);
	return iterator.Next();
}

// [Doruk-Aksoy] The index a TID argument that is no reference names, out of line so the interpreter loop holds no TID search.
int ActorIndexOfTidSearch(int tid, AActor *activator);

// [Doruk-Aksoy] The index PCD_FUA_ACTORINDEX and fua_ActorIndex give, 0 for none; MSVC keeps it one call-free function for a reference, as the interpreter takes no more inlining.
inline int ActorIndexOfTid(int tid, AActor *activator)
{
	if (ComputeIsRef(tid))
	{
		const AActor *actor = ActorOfRef(tid);
		return actor != NULL ? actor->fua_index : 0;
	}
	return ActorIndexOfTidSearch(tid, activator);
}

// [Doruk-Aksoy] The reference PCD_FUA_ACTIVATORREF pushes, out of line so the interpreter loop holds no inline lookup.
int32_t ActivatorRefOf(AActor *activator);

// [Doruk-Aksoy] The TID `kind` gives; one in the reference range is refused, with one console warning a map for that kind.
int GivenTid(int tid, const char *kind);

// [Doruk-Aksoy] Before a level's things spawn, so each kind may warn again.
void NewLevel();

// [Doruk-Aksoy] A TID argument resolved once, for the loops that test many actors against it.
class TidMatch
{
public:
	explicit TidMatch(int tid) : tid_(tid), named_(ComputeIsRef(tid) ? ActorOfRef(tid) : nullptr) {}
	bool Matches(const AActor *actor) const { return actor != nullptr && ComputeTidMatches(tid_, actor->tid, actor == named_); }

private:
	int tid_;
	const AActor *named_;
};

// [Doruk-Aksoy] Whether `hater` hates `other` by its TIDtoHate, which may be a reference.
inline bool Hates(const AActor *hater, const AActor *other)
{
	return hater->TIDtoHate != 0 && TidMatch(hater->TIDtoHate).Matches(other);
}

// [Doruk-Aksoy] From each spawn site a script reaches: notes the actor in the running spawning call's list, if a script is spawning.
void NoteSpawned(AActor *actor);

// [Doruk-Aksoy] A counting spawn call's result: FUA_NEWREF turns a count into the last spawn's reference, FUA_TEMPREF into a temporary one.
int32_t SpawnResult(const SpawnList &list, int32_t count, int32_t newtid);

// [Doruk-Aksoy] fua_LastSpawned: the reference of the list's `i`-th spawn (below 0 the last), 0 past it or once gone.
int32_t LastSpawnedRef(const SpawnList &list, int i);

// [Doruk-Aksoy] fua_SetPointer: `actor`'s target, master or tracer set to `target`, null clearing it; true when the pointer now names `target`.
bool SetPointer(AActor *actor, int pointer, AActor *target, int flags);

// [Doruk-Aksoy] fua_SetActorIndex: gives `actor` index `n` (0 clears), taken from its holder; false, with one warning a map, when refused.
bool SetActorIndex(AActor *actor, int n);

// [Doruk-Aksoy] fua_ActorByIndex: the reference of the actor holding `n` on this machine, 0 for none.
int32_t ActorByIndex(int n);

// [Doruk-Aksoy] As an actor is destroyed: its index goes free.
void ReleaseIndex(AActor *actor);

// [Doruk-Aksoy] An actor's index in savegames and hub maps, from SAVEVER 4582.
void SerializeIndex(FArchive &arc, AActor *actor);

// [Doruk-Aksoy] Once a level's actors are in, loaded, unsnapshotted or travelled: the holders taken again from their fields.
void RebuildIndex();

}} // namespace zx::actorrefs

#endif
