// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/teleport-dests/teleportdests.h"

#include "actor.h"
#include "dthinker.h"
#include "info.h"
#include "features/teleport-dests/computation/ordercache_compute.h"

#include <vector>

namespace zx { namespace teleportdests {

static ZxOrderCache<AActor *> g_dests;

AActor *FirstIn(const sector_t *sector)
{
	return g_dests.ComputeFirst([](std::vector<AActor *> &out) {
		TThinkerIterator<AActor> it(NAME_TeleportDest);
		while (AActor *dest = it.Next())
			out.push_back(dest);
	}, [sector](AActor *dest) { return dest->Sector == sector; }, (AActor *)NULL);
}

void NoteChanged(const AActor *actor)
{
	const PClass *dest = PClass::FindClass(NAME_TeleportDest);
	if (dest != NULL && actor->IsKindOf(dest))
		Forget();
}

void Forget()
{
	g_dests.Forget();
}

}} // namespace zx::teleportdests
