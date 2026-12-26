// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/actorrefs.h"

#include <cstdint>

#include "c_console.h"
#include "dthinker.h"
#include "farchive.h"
#include "features/acs-handles/acshandles.h"
#include "features/actor-refs/computation/actorindex_compute.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/ghostactor.h"
#include "network.h"

extern int SaveVersion;

namespace zx { namespace actorrefs {

namespace {

// [Doruk-Aksoy] The SAVEVER from which actors save their index, the one Part 2's spawn lists came with.
const int kIndexSaveVersion = 4582;

// [Doruk-Aksoy] This machine's index holders, rebuilt from the actors' fields at each level's start.
IndexTable g_indices;

// [Doruk-Aksoy] Whether this map already warned of an index out of range, and of a client indexing what the server sends.
bool g_warnedRange = false;
bool g_warnedClient = false;

// [Doruk-Aksoy] Gives `actor` index `n`, taking it from whichever actor held it.
void Give(AActor *actor, int n)
{
	if (AActor *displaced = static_cast<AActor *>(const_cast<void *>(g_indices.Set(actor, actor->fua_index, n))))
		displaced->fua_index = 0;
	actor->fua_index = n;
}

} // namespace

bool SetActorIndex(AActor *actor, int n)
{
	const bool serverActor = actor != NULL && (actor->NetID != 0 || (actor->NetworkFlags & NETFL_MIRROR));
	switch (ComputeIndexSet(actor != NULL, n, zx::net::InClientMode(), serverActor))
	{
	case kIndexSet:
		Give(actor, n);
		// [Doruk-Aksoy] An indexed actor is one a script means to find again, so its temporary reference lasts.
		if (n != 0)
			zx::acshandles::KeepRef(actor);
		return true;
	case kIndexOutOfRange:
		if (!g_warnedRange)
			Printf("fua_SetActorIndex: an index runs from 1 to %d, so %d was not given.\n", kIndexLimit - 1, n);
		g_warnedRange = true;
		return false;
	case kIndexClientRefused:
		if (!g_warnedClient)
			Printf("fua_SetActorIndex: a client indexes only its own client-side actors; the server's come with the server's index.\n");
		g_warnedClient = true;
		return false;
	default:
		return false;
	}
}

int ActorIndexOfTidSearch(int tid, AActor *activator)
{
	const AActor *actor = ActorOfTidArg(tid, activator);
	return actor != NULL ? actor->fua_index : 0;
}

int32_t ActorByIndex(int n)
{
	return zx::acshandles::RefFor(static_cast<AActor *>(const_cast<void *>(g_indices.Holder(n))));
}

// [Doruk-Aksoy] A client takes the index the server's snapshot gives `actor`, which wins over any local holder of it.
static void TakeServerIndex(AActor *actor, int n)
{
	if (actor != NULL && actor->fua_index != n)
		Give(actor, ComputeIndexValid(n) ? n : 0);
}

// [Doruk-Aksoy] net-snapshot hands each id's carried index here, so the snapshot never reaches into actor-refs.
static const bool s_mirrorIndex = (netsnapshot::SetMirrorIndex(&TakeServerIndex), true);

void ReleaseIndex(AActor *actor)
{
	if (actor->fua_index == 0)
		return;
	g_indices.Release(actor, actor->fua_index);
	actor->fua_index = 0;
}

void SerializeIndex(FArchive &arc, AActor *actor)
{
	if (SaveVersion < kIndexSaveVersion)
	{
		if (arc.IsLoading())
			actor->fua_index = 0;
		return;
	}
	SDWORD n = actor->fua_index;
	arc << n;
	if (arc.IsLoading())
		actor->fua_index = ComputeIndexValid(n) ? n : 0;
}

void RebuildIndex()
{
	g_indices.Reset();
	g_warnedRange = false;
	g_warnedClient = false;
	TThinkerIterator<AActor> it;
	for (AActor *actor = it.Next(); actor != NULL; actor = it.Next())
		if (actor->fua_index != 0)
			Give(actor, actor->fua_index);
}

}} // namespace zx::actorrefs
