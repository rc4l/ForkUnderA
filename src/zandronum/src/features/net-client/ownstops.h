// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] net-client: who stops a player's sound channel on a client, its own copy of the player or the server's word, and which sounds the second may end.

#ifndef ZX_OWNSTOPS_H
#define ZX_OWNSTOPS_H

class AActor;

namespace zx { namespace netclient {

// [MGOOOOOO] This client stopped a player's channel (below 0 every one) without the server's word; nothing for another actor or on another role.
void NoteOwnStop(const AActor *actor, int channel);

// [MGOOOOOO] Whether the server's stop of a player's channel is the word of one noted here, whose note it uses up.
bool TakeOwnStop(const AActor *actor, int channel);

// [MGOOOOOO] Whether this client leaves an actor's A_StopSound to the server, which tells each in its place among the actor's sounds: every actor's but its own player's, whose shots sound here at once.
bool LeavesStopToServer(const AActor *actor);

}} // namespace zx::netclient

#endif // ZX_OWNSTOPS_H
