// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] fua_HoldActor: an actor's state clock stopped for a while, its physics and hits going on, with the picture of another state if asked.

#ifndef ZX_ACTORHOLD_H
#define ZX_ACTORHOLD_H

#include "actor.h"
#include "features/actor-hold/computation/hold_compute.h"

class FArchive;

namespace zx { namespace actorhold {

// [Doruk-Aksoy] Whether it is held, on a client too, whose mirrors take the flag from their records.
inline bool Held(const AActor *actor)
{
	return (actor->fua_flags & FUAF_HELD) != 0;
}

// [Doruk-Aksoy] fua_HoldActor: holds it for `tics`, until released at -1, or releases it at 0, showing the first real frame of the state `pose` names; false when refused.
bool Hold(AActor *actor, int tics, const char *pose);

// [Doruk-Aksoy] fua_GetActorHold.
int LeftOf(const AActor *actor);

// [Doruk-Aksoy] A held actor's state clock step: true to skip it, false once the hold has ended and the step runs.
bool SkipsClock(AActor *actor);

// [Doruk-Aksoy] Ends a hold without what it owes the actor's states, as it dies, morphs or is hidden.
void Forget(AActor *actor);

// [Doruk-Aksoy] A hit woke a sleeping actor: true when it is held, and goes to See once released instead.
bool WakesLater(AActor *actor);

// [Doruk-Aksoy] fua_GetStateSprite and fua_GetStateFrame: the picture a pose of that state shows, "####" and '#' for none.
FString SpriteOf(const AActor *actor, const char *state);
char FrameOf(const AActor *actor, const char *state);

// [MGOOOOOO] Puts the sprite on an actor that its class draws it in, as a scripted marine's, over the pose of a held one too, whose release still knows that and ends in the same sprite.
void WearSprite(AActor *actor, int sprite);

// [Doruk-Aksoy] Saves its rare fields, from kSaveVersion on.
void Serialize(FArchive &arc, AActor *actor);

}} // namespace zx::actorhold

#endif // ZX_ACTORHOLD_H
