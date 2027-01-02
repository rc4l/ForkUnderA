// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] uzdoom@5abadd3aab, 98e6330eaa, 69ee1eb0a2, b55ffdbfd3: A_ChangeModel and the model flag actions, an actor's models, skins and MODELDEF flags changed at run time, set by the server and sent to its clients.
#ifndef ZX_CHANGEMODEL_H
#define ZX_CHANGEMODEL_H

#include "features/change-model/computation/changemodel_compute.h"

class AActor;
class FArchive;
struct PClass;
struct FSpriteModelFrame;

namespace zx { namespace changemodel {

// [Doruk-Aksoy] An actor's overrides with its frame class's MODELDEF frames rebuilt under them, interned and never freed, so a frame's copy may point at one.
struct ModelOverride;

// [Doruk-Aksoy] A_ChangeModel on mobj, which the action picks as UZDoom does; an unknown modeldef class prints and changes nothing.
void Change(AActor *mobj, const ChangeArgs &args);

// [Doruk-Aksoy] A_SetModelFlag, A_ClearModelFlag and A_ResetModelFlags on mobj, with UZDoom's MDL_ bits.
void SetFlag(AActor *mobj, unsigned flag);
void ClearFlag(AActor *mobj, unsigned flag);
void ResetFlags(AActor *mobj);

// [Doruk-Aksoy] gl_FindModelFrame for an actor drawn under ov: its frame class's frame with the overrides applied, the plain lookup for none.
const FSpriteModelFrame *FindFrame(const ModelOverride *ov, const PClass *ti, int sprite, int frame, bool dropped);

// [Doruk-Aksoy] The class whose MODELDEF frames an actor of class ti is drawn by under ov: the override's, or its own for none.
const PClass *FrameClassOf(const ModelOverride *ov, const PClass *ti);

// [Doruk-Aksoy] The actor's overrides as ComputeSpecText writes them, empty for none, for world.actors and the wire.
const char *SpecText(const AActor *actor);

// [Doruk-Aksoy] A client's take of the server's overrides for an actor, empty text for none.
void TakeFromServer(AActor *actor, const char *text);

// [Doruk-Aksoy] The actor's overrides to a joining client, when it has any.
void SendTo(AActor *actor, unsigned client);

// [Doruk-Aksoy] An actor's overrides in a save, from 4577 on, as their text.
void Serialize(FArchive &arc, AActor *actor);

} }

#endif
