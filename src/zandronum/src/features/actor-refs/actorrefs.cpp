// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/actorrefs.h"

#include <cstddef>
#include <cstdint>

#include "actorptrselect.h"
#include "c_console.h"
#include "farchive.h"
#include "features/acs-handles/acshandles.h"
#include "features/net-replication/statechange.h"
#include "features/net-snapshot/capture.h"
#include "p_lnspec.h"
#include "version.h"

// [Doruk-Aksoy] APROP_MasterTID's setter (p_acs.cpp), which also changes the monster's side.
int DoSetMaster(AActor *self, AActor *master);

namespace zx { namespace actorrefs {

namespace {

static_assert(kPointerTarget == AAPTR_TARGET && kPointerMaster == AAPTR_MASTER && kPointerTracer == AAPTR_TRACER,
	"ComputePointerChange names the pointers by number");

// [Doruk-Aksoy] The refusal kinds warned this map; past the capacity each refusal warns.
constexpr size_t kWarnKinds = 16;
const char *g_warned[kWarnKinds];
size_t g_warnedCount = 0;

// [Doruk-Aksoy] The spawning call running now, its list and the script owning it, or null.
SpawnList *g_spawnList = nullptr;
DObject *g_spawnOwner = nullptr;

// [Doruk-Aksoy] The save version a script's spawn list is saved from.
constexpr int kSpawnListSaveVersion = 4582;

static_assert(Thing_Projectile == 134 && Thing_Spawn == 135 && Thing_ProjectileGravity == 136 && Thing_SpawnNoFog == 137
	&& Thing_SpawnFacing == 139 && Thing_ProjectileIntercept == 175 && Thing_ProjectileAimed == 178,
	"ComputeSpecialSpawns names the spawning specials by number");

// [Doruk-Aksoy] The reference a script is given for a spawn, which a routed copy's flush then keeps reachable.
int32_t RefOfSpawn(AActor *actor)
{
	if (actor == nullptr)
		return 0;
	zx::netsnapshot::NoteSpawnRef(actor);
	return zx::acshandles::RefFor(actor);
}

} // namespace

AActor *SpawnList::At(int slot) const
{
	if (slot < 0 || slot >= Count())
		return nullptr;
	AActor *actor = actors_[slot];
	return (actor != nullptr && !(actor->ObjectFlags & OF_EuthanizeMe)) ? actor : nullptr;
}

void SpawnList::Mark()
{
	for (AActor *&actor : actors_)
		GC::Mark(actor);
}

void SpawnList::Serialize(FArchive &arc)
{
	if (SaveVersion < kSpawnListSaveVersion)
	{
		if (arc.IsLoading())
			actors_.clear();
		return;
	}
	DWORD count = static_cast<DWORD>(actors_.size());
	arc << count;
	if (arc.IsLoading())
		actors_.assign(count < static_cast<DWORD>(kLastSpawnedCap) ? count : kLastSpawnedCap, nullptr);
	for (DWORD i = 0; i < count; ++i)
	{
		AActor *actor = arc.IsStoring() ? At(static_cast<int>(i)) : nullptr;
		arc << actor;
		if (i < actors_.size())
			actors_[i] = actor;
	}
}

SpawnScope::SpawnScope(SpawnList &list, DObject *owner)
	: prevList_(g_spawnList), prevOwner_(g_spawnOwner)
{
	list.Clear();
	g_spawnList = &list;
	g_spawnOwner = owner;
}

SpawnScope::~SpawnScope()
{
	g_spawnList = prevList_;
	g_spawnOwner = prevOwner_;
}

void NoteSpawned(AActor *actor)
{
	if (g_spawnList == nullptr || actor == nullptr)
		return;
	g_spawnList->Note(actor);
	GC::WriteBarrier(g_spawnOwner, actor);
}

int32_t SpawnResult(const SpawnList &list, int32_t count, int32_t newtid)
{
	if (!ComputeAsksForRef(newtid) || count == 0)
		return count;
	AActor *last = list.At(list.Count() - 1);
	return ComputeSpawnResult(count, newtid, newtid == kTempRef ? zx::acshandles::TempRefFor(last) : RefOfSpawn(last));
}

int32_t LastSpawnedRef(const SpawnList &list, int i)
{
	return RefOfSpawn(list.At(ComputeLastSpawnedSlot(list.Count(), i)));
}

bool SetPointer(AActor *actor, int pointer, AActor *target, int flags)
{
	const PointerChange change = ComputePointerChange(pointer, actor != nullptr, target != nullptr, actor == target,
		actor != nullptr && (actor->flags3 & MF3_ISMONSTER) != 0, target != nullptr && target->player != nullptr);
	if (!change.runs)
		return false;
	if (change.joins)
	{
		// [MGOOOOOO] Its new side reaches the copies clients collide with, as a script's property does.
		const zx::netreplication::StateChangeScope toldScope(actor, g_bSnapDetourWatch);
		DoSetMaster(actor, target);
	}
	ASSIGN_AAPTR(actor, pointer, change.clears ? nullptr : target, flags);
	// [Doruk-Aksoy] ASSIGN_AAPTR drops a pointer that would close a loop.
	return !change.clears && COPY_AAPTR(actor, pointer) == target;
}

int32_t ActivatorRefOf(AActor *activator)
{
	return zx::acshandles::RefFor(activator);
}

int GivenTid(int tid, const char *kind)
{
	const int given = ComputeGivenTid(tid);
	if (ComputeGivenTidWarns(tid) && ComputeWarnOnce(kind, g_warned, g_warnedCount, kWarnKinds))
		Printf("%s: a TID at or below %d is an actor reference in FUA, so it was not given.\n", kind, zx::acshandles::kRefMax);
	return given;
}

void NewLevel()
{
	g_warnedCount = 0;
}

}} // namespace zx::actorrefs
