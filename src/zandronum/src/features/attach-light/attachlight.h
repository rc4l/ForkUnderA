// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] uzdoom@1dcbe43d95, uzdoom@8b4d85f0d7, uzdoom@e24c9c28ea: A_AttachLightDef, A_AttachLight and A_RemoveLight, lights an actor's DECORATE attaches by id, set by the server and sent to its clients.
#ifndef ZX_ATTACHLIGHT_H
#define ZX_ATTACHLIGHT_H

#include "name.h"

class AActor;
class FArchive;

namespace zx { namespace attachlight {

struct UserLight;

// [Doruk-Aksoy] DECORATE's three functions, each giving UZDoom's result; a client leaves an actor the server owns to the server's command.
bool AttachDef(AActor *self, FName id, FName def);
bool AttachDirect(AActor *self, FName id, int type, int color, int radius1, int radius2, int flags);
bool Remove(AActor *self, FName id);

// [Doruk-Aksoy] A client's take of the server's light, or of its removal, on the actor its command names.
void TakeFromServer(AActor *actor, const UserLight &light);
void RemoveFromServer(AActor *actor, FName id);

// [Doruk-Aksoy] Every light the actor holds, to a joining client.
void SendTo(AActor *actor, unsigned client);

// [Doruk-Aksoy] An actor's lights in a save, from 4574 on, names kept as text.
void Serialize(FArchive &arc, AActor *actor);

// [Doruk-Aksoy] A dedicated server's GLDEFS light names, which it has no renderer to read, so A_AttachLightDef answers there as on a client.
void ReadLightNames(const char *gameDefsLump);

} }

#endif
