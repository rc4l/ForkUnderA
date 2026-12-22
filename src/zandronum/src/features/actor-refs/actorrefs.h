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
inline AActor *ActorOfRef(int tid)
{
	return zx::acshandles::ActorOf(tid);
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

// [Doruk-Aksoy] A counting spawn call's result: FUA_NEWREF turns a count into the last spawn's reference.
int32_t SpawnResult(const SpawnList &list, int32_t count, int32_t newtid);

// [Doruk-Aksoy] fua_LastSpawned: the reference of the list's `i`-th spawn (below 0 the last), 0 past it or once gone.
int32_t LastSpawnedRef(const SpawnList &list, int i);

}} // namespace zx::actorrefs

#endif
