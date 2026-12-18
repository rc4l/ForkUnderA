// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The fua_SetViewFog family: a script's call, a client receiving what a server's script did, what a joining player is sent, the level's fog in a savegame, and the actor an actor-centred fog is measured from.

#ifndef ZX_VIEWFOG_H
#define ZX_VIEWFOG_H

#include "features/view-fog/computation/viewfog_compute.h"

class AActor;
class FArchive;

namespace zx { namespace viewfog {

// [Doruk-Aksoy] Runs fua_SetViewFog, fua_SetViewFogChurn, fua_SetViewFogMode or fua_ClearViewFog for an ACS script whose activator is `activator`, returning 1 when the fog stands as asked and 0 when refused.
int CallViewFogFunction(AActor *activator, int function, const int *args, int argCount);

// [Doruk-Aksoy] A server's fog arriving on a client: everyone's, or (own) only this client's.
void ApplyViewFogWire(bool own, const FogWire &wire);

// [Doruk-Aksoy] Sends a joining player everyone's fog and their own.
void SendViewFogTo(int player);

// [Doruk-Aksoy] Forgets a leaving player's own fog.
void DropPlayerViewFog(int player);

// [Doruk-Aksoy] Clears every fog, as a round reset starts the level afresh on the server and each client.
void ResetLevelViewFog();

// [Doruk-Aksoy] The level's fog in a savegame, from SAVEVER 4580 on.
void SerializeLevelViewFog(FArchive &arc);

// [Doruk-Aksoy] The actor the fog `player` draws now is centred on, NULL when it is not actor-centred or the actor is gone (noted once on the console); for the render copy's fill.
AActor *ViewFogCentreActor(int player);

}} // namespace zx::viewfog

#endif // ZX_VIEWFOG_H
