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

// [MGOOOOOO] The surfaces its CANBURROW* flags let it pass.
int Surfaces(const AActor *mo);

// [MGOOOOOO] A missile stopped by geometry asks to burrow: true when it went in (or a client holds the server's missile at the face), false to explode or bounce as before.
bool TryBegin(AActor *mo);

// [MGOOOOOO] On a client, the server's run for its copy of a missile, which replaces whatever burrow the client foresaw for it.
void ApplyFromServer(AActor *mo, const WireRun &w);

// [MGOOOOOO] On a server, the run of a missile mid-burrow to a client joining now.
void SendToJoiner(AActor *mo, int client);

// [MGOOOOOO] A running burrow's tic, in place of the movers: false when the missile ended itself.
bool Tick(AActor *mo);

// [MGOOOOOO] Ends any burrow as the missile explodes, handing back its Burrow.DeadEnd state when it dies at its dead end, else NULL.
FState *EndForExplosion(AActor *mo);

// [MGOOOOOO] Saves and loads a running burrow, leaving an actor that has none reading its class's block.
void SerializeRun(FArchive &arc, AActor *mo);

}} // namespace zx::burrow

#endif // ZX_BURROW_H
