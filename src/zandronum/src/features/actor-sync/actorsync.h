// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Synced actor data: the actor-data keys a mod's FUASYNC lump declares per class, which the server owns and every client's copy of the actor carries.

#ifndef ZX_ACTORSYNC_H
#define ZX_ACTORSYNC_H

#include <cstdint>

#include "features/actor-sync/computation/actorsync_compute.h"

class AActor;

namespace zx { namespace actorsync {

// [Doruk-Aksoy] Reads every FUASYNC lump once the actor classes are loaded, giving each class its synced keys, and warns of what it cannot use.
void LoadDeclarations();

// [Doruk-Aksoy] The actor's class's synced keys, null for none.
const SyncKeys *KeysOf(const AActor *actor);

// [Doruk-Aksoy] Where the values are kept, which features/acs-handles installs, as the snapshot sits below it.
struct Store
{
	// [Doruk-Aksoy] The actor's synced keys as they stand, whose change is then no longer news.
	SyncMarks (*takeMarks)(AActor *actor);
	// [Doruk-Aksoy] The values under the actor's synced keys by their places, 0 for one unset.
	void (*read)(AActor *actor, int32_t values[kMaxSyncKeys]);
	// [Doruk-Aksoy] A client's copy's synced keys made what the server's are.
	void (*give)(AActor *copy, uint8_t set, const int32_t values[kMaxSyncKeys]);
};
void SetStore(const Store *store);
const Store *GetStore();

}} // namespace zx::actorsync

#endif
