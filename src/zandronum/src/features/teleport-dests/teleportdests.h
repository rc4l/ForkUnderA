// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The level's teleport exits, so a teleport by sector tag need not search every thinker (see README.md).
#ifndef ZX_TELEPORTDESTS_H
#define ZX_TELEPORTDESTS_H

class AActor;
struct sector_t;

namespace zx { namespace teleportdests {

// [Doruk-Aksoy] The first TeleportDest in sector, in the order a TThinkerIterator meets them, or NULL.
AActor *FirstIn(const sector_t *sector);

// [Doruk-Aksoy] An actor spawned, destroyed or moved to another thinker list, which changes the exits when it is one.
void NoteChanged(const AActor *actor);

// [Doruk-Aksoy] Every thinker destroyed or loaded.
void Forget();

}} // namespace zx::teleportdests

#endif
