// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] The engine side of burrowing missiles: the trace at the impact, the run on each tic and its end (see README.md).
#ifndef ZX_BURROW_H
#define ZX_BURROW_H

#include "actor.h"

class FArchive;

namespace zx { namespace burrow {

// [MGOOOOOO] Whether a burrow runs on this missile, a client's hold at the face (a refused run) included.
inline bool Running(const AActor *mo)
{
	return (mo->flags & MF_MISSILE) && mo->Ext().BurrowRun.plan.outcome != OUT_NothingSolid;
}

// [MGOOOOOO] Whether it died inside the solid, where the movers leave it for the rest of its life.
inline bool Buried(const AActor *mo)
{
	return (mo->fua_flags & FUAF_CANBURROW) && (mo->Ext().BurrowRun.flags & RUN_DiesInside);
}

// [MGOOOOOO] The surfaces its CANBURROW* flags let it pass.
int Surfaces(const AActor *mo);

// [MGOOOOOO] A missile stopped by geometry asks to burrow: true when it went in (or a client holds the server's missile at the face), false to explode or bounce as before.
bool TryBegin(AActor *mo);

// [MGOOOOOO] Whether TryBegin would take a missile stopped where it spawned, which then lives on to its first tic's mover, once its spawner has turned it and sent it.
bool WouldBegin(AActor *mo);

// [MGOOOOOO] Whether a bounce off any of these BOUNCE_ surfaces goes before the burrow at this impact (+BOUNCEBEFOREBURROW, ComputeBounceGoesFirst).
bool BounceFirst(const AActor *mo, int bounceSurfaces);

// [MGOOOOOO] On a client, the server's run for its copy of a missile, which replaces whatever burrow the client foresaw for it.
void ApplyFromServer(AActor *mo, const WireRun &w);

// [MGOOOOOO] On a server, the run of a missile mid-burrow to a client joining now.
void SendToJoiner(AActor *mo, int client);

// [MGOOOOOO] A running burrow's tic, in place of the movers: false when the missile ended itself.
bool Tick(AActor *mo);

// [MGOOOOOO] Ends any burrow as the missile explodes, handing back its Burrow.DeadEnd state when it dies at its dead end, else NULL.
FState *EndForExplosion(AActor *mo);

// [MGOOOOOO] Ends any burrow as the missile sticks, back in its Spawn state as when it comes out (ComputeBackToSpawn): false when that state ended it.
bool EndForStick(AActor *mo);

// [MGOOOOOO] Saves and loads a running burrow, leaving an actor that has none reading its class's block.
void SerializeRun(FArchive &arc, AActor *mo);

// [MGOOOOOO] fua_BurrowProbe: the solid the actor's box would tunnel through along an angle and pitch in turns, as a thickness or a PROBE_ code.
double Probe(AActor *mo, double distance, double angle, double pitch, int surfaces);

// [MGOOOOOO] fua_BurrowTexture: the face its last burrow went in by (FACE_Entry) or comes out by (FACE_Exit), a null texture for none.
FTextureID TextureOf(const AActor *mo, int face);

// [MGOOOOOO] fua_BurrowAbort: ends a running burrow where this machine decides it, dying inside or coming out at once; false when it ended none.
bool Abort(AActor *mo, int how);

// [MGOOOOOO] One of the four properties by its APROP number (kAPropBurrow*), 0 for any other.
int GetProperty(const AActor *mo, int property);

// [MGOOOOOO] Sets one of the four, at 0 or more, and a server tells its clients of a change, so a client's copy of a bouncer burrows as the server's does.
void SetProperty(AActor *mo, int property, int value);

}} // namespace zx::burrow

#endif // ZX_BURROW_H
