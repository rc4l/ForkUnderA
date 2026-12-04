// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_PLAYERFIELDS_H
#define ZX_PLAYERFIELDS_H

#include <cstdint>

#include "features/acs-player-fields/computation/playerfields_compute.h"

class AActor;
class APlayerPawn;
class FArchive;

namespace zx { namespace playerfields {

// [Doruk-Aksoy] The savegame version whose pawns hold the fields this feature made writable.
constexpr int kSaveVersion = 4565;

// [Doruk-Aksoy] How a routed write reaches its ACS actor property, which only a running script can set.
struct PropertyWriter
{
	void *script;
	void (*set)(void *script, AActor *actor, int property, int value);
};

// [Doruk-Aksoy] Whether `actor` is a player pawn with a field named `name`, which acs-fields asks once DECORATE's symbols miss.
bool Has(AActor *actor, const char *name);

// [Doruk-Aksoy] fua_GetField of a pawn's field: a number, or an ACS string for a text field; 0 for a bad index.
int32_t Get(AActor *actor, const char *name, int index);

// [Doruk-Aksoy] fua_SetField of a pawn's field, a text field's `value` an ACS string; false when refused or not taken.
bool Set(AActor *actor, const char *name, int index, int32_t value, const PropertyWriter &writer);

// [Doruk-Aksoy] fua_HandlePlayer: the player number of the actor, or -1.
int HandlePlayer(AActor *actor, bool dolls);

// [Doruk-Aksoy] From APlayerPawn::Serialize: the fields the savegame version kSaveVersion began to hold.
void Serialize(FArchive &arc, APlayerPawn *pawn);

// [Doruk-Aksoy] From the server's update of an actor for a joining client: every sent field of a pawn that differs from its class's.
void SendChanged(AActor *actor, unsigned int client);

// [Doruk-Aksoy] A client's apply of the server's command; false for a field or element the command never sends, or no pawn.
bool Apply(AActor *actor, int field, int element, int32_t value, const char *text);

}} // namespace zx::playerfields

#endif
