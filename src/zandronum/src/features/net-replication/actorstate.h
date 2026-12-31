// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] net-replication's public header for actors: what a server sends of one that changed.

#ifndef ZX_ACTORSTATE_H
#define ZX_ACTORSTATE_H

#include "features/decorate-blocks/computation/blocks_compute.h"   // [Doruk-Aksoy] FieldSend

class AActor;
struct FState;
struct MoveThingData;
namespace zx { namespace sticky { struct WireStick; } }
namespace zx { namespace attachlight { struct UserLight; } }

namespace zx { namespace netreplication {

// [Doruk-Aksoy] A non-player that died, on a server: its health, and the map's kills where it counted, to every client when the snapshot suppresses the KillThing that carried them.
void SendDeathHealth(AActor *actor);

// [rc4l] An actor took damage and lived, on a server: its health goes to every client at the tic's end (ComputeSendsWoundedHealth).
void NoteDamaged(AActor *target);

// [rc4l] Each actor wounded this tic and still alive sends its health once, from SendChanges.
void SendWoundedHealth();

// [Doruk-Aksoy] The map's monster and item totals, each one that moved this tic, from SendChanges (ComputeTotalsSend).
void SendChangedTotals();

// [rc4l] An actor whose floorclip changed after its spawn went out, on a server: the clip to every client (SVC2_SETTHINGFLOORCLIP).
void SendFloorClip(AActor *actor);

// [Doruk-Aksoy] An actor's angle a script set, on a server: to every client, exactly when the approximate command would round it, and a 0 only with `evenZero` (a spawn starts at 0).
void SendThingAngle(AActor *actor, bool evenZero = false);

// [rc4l] An actor property a script changed, on a server: the new value to every client (SVC_SETTHINGPROPERTY).
void SendThingProperty(AActor *actor, int property);

// [Doruk-Aksoy] An actor's gravity a state change put back (features/move-record), on a server: the new value to every client (SVC_SETTHINGGRAVITY).
void SendThingGravity(AActor *actor);

// [Kaori-Chani] A fade's alpha, sent every tic: the snapshot's props leave it to the render word.
void SendFadedAlpha(AActor *actor);

// [Doruk-Aksoy] A player pawn's field a script wrote (features/acs-player-fields), on a server: to every client, or to `client` alone when it is not negative.
void SendPlayerField(AActor *actor, int field, int element, int value, const char *text, int client);

// [MGOOOOOO] The master a MASTERNOSEE actor's view is hidden from, on a server: to every client, or to `client` alone when it is not negative, where no snapshot's set names it.
void SendHiddenFrom(AActor *actor, int client = -1);

// [Doruk-Aksoy] An actor whose translation a state changed (A_SetTranslation), on a server: the new one to every client (SVC_SETTHINGTRANSLATION).
void SendThingTranslation(AActor *actor);

// [Doruk-Aksoy] One of an actor's flag words a script or A_ChangeFlag changed (a FlagSet), on a server: the word to every client (SVC_SETTHINGFLAGS).
void SendThingFlags(AActor *actor, int flagset);

// [Doruk-Aksoy] The map's kill, item and secret totals a flag change moved, on a server: each one that moved to every client.
void SendMapTotals(bool monsters, bool items, bool secrets);

// [Doruk-Aksoy] An actor a server put in a state of its class's own (a Slam state), on a server: the state to every client (SVC_SETTHINGFRAME).
void SendThingFrame(AActor *actor, FState *state, bool callFunction = true);

// [Doruk-Aksoy] An actor a server removed (a DECORATE Destroy), on a server: the removal to every client.
void SendDestroyedThing(AActor *actor);

// [Doruk-Aksoy] An actor's TID a server changed, on a server: the new TID to every client.
void SendThingTid(AActor *actor);

// [Doruk-Aksoy] One of an actor's string properties (APROP_NameTag) a server changed, on a server: the new text to every client.
void SendThingStringProperty(AActor *actor, int property);

// [Doruk-Aksoy] An actor a codepointer spawned on a server, such as a flash: sent to every client.
void SendSpawnedThing(AActor *actor);

// [Doruk-Aksoy] An actor a DECORATE method spawned on a server, sent with its angle and velocity as A_SpawnItemEx sends them.
void SendSpawnedMovingThing(AActor *actor);

// [Doruk-Aksoy] A missile a codepointer spawned unsent and then aimed, on a server: sent to every client where it is and as it moves.
void SendSpawnedMissile(AActor *missile);

// [Doruk-Aksoy] features/fine-chase: a flyer rose or sank this tic, on a server.
void SendSoared(AActor *actor);

// [Doruk-Aksoy] A mover P_XYMovement stopped dead against a block, on a server: its place and velocity exactly to every client when it was moving (ComputeSendsBlockedStop).
void SendBlockedStop(AActor *actor, bool wasMoving);

// [MGOOOOOO] features/burrow: a missile's burrow, on a server: the run to every client, or to `client` alone when it is not negative, so their copies follow the same tunnel.
// [Kaori-Chani] Neither burrow send goes out at snapshot level 3, where a client holds no copy.
void SendThingBurrow(AActor *actor, int client);

// [MGOOOOOO] features/burrow: a missile out of its tunnel, on a server: its place and velocity exactly to every client.
void SendBurrowedOut(AActor *actor);

// [MGOOOOOO] features/sticky: an actor's stick or release, on a server: to every client, or to `client` alone with the frame it is in when it is not negative.
void SendThingStick(AActor *actor, const zx::sticky::WireStick &stick, int client);

// [MGOOOOOO] features/sticky: an actor let go, on a server: its place and velocity exactly to every client.
void SendUnstuck(AActor *actor);

// [Doruk-Aksoy] features/attach-light: a light attached by id, on a server: to every client, or to `client` alone when it is not negative; never for a client-side actor.
void SendUserLight(AActor *actor, const zx::attachlight::UserLight &light, int client);

// [Doruk-Aksoy] features/attach-light: the light attached by `id` taken off, on a server: to every client.
void SendUserLightRemoved(AActor *actor, const char *id);

// [Doruk-Aksoy] features/change-model: an actor's changed models as text, on a server: to every client, or to `client` alone when it is not negative; an item a player carries by its player and class.
void SendModelData(AActor *actor, const char *text, int client);

// [Doruk-Aksoy] A walker whose direction a server's AI dropped (MBF's smart move) or a map chose (features/smart-chase), on a server: its place and direction to every client.
void SendWalkerTurned(AActor *actor);

// [Doruk-Aksoy] features/corpse-slide: a corpse the server pushed off a ledge or let come to rest, on a server: its place and velocity exactly to every client, which never push one themselves.
void SendCorpseSlide(AActor *actor);

// [Doruk-Aksoy] An actor a script put somewhere (fua_SetActorOrigin), on a server: its exact place to every client.
void SendThingOrigin(AActor *actor);

// [Doruk-Aksoy] features/warp: an actor a warp moved, on a server: whatever of its place, angle, pitch and velocity changed, to every client.
void SendMovedThing(AActor *actor, const MoveThingData &before);

// [Doruk-Aksoy] An actor a script or a state resized, on a server: the dimensions that changed to every client (SVC2_SETTHINGSIZE), unless only its own client handles it.
void SendThingSize(AActor *actor, bool radius, bool height);

// [MGOOOOOO] An actor's attack box changed on a server: the ACTORSIZE_HIT* parts in sizeflags to every client, only while the hitbox overlay's debug feed is on.
void SendAttackBox(AActor *actor, int sizeflags);

// [rc4l] A puff a server spawned, to its clients in state (STATE_SPAWN or the one it jumped to) as ComputePuffSend says, flags its P_SpawnPuff flags.
void SendPuff(AActor *puff, AActor *source, unsigned state, int flags);

// [Doruk-Aksoy] features/decorate-blocks: a native field a { } block changed, to every client with the command FieldSend names.
void SendActorField(AActor *actor, zx::decorateblocks::FieldSend send);

}} // namespace zx::netreplication

#endif // ZX_ACTORSTATE_H
