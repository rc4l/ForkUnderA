// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The rules of the event before a leaving player loses their body: its numbers, and who gets it.

#ifndef ZX_PLAYERLEAVING_COMPUTE_H
#define ZX_PLAYERLEAVING_COMPUTE_H

namespace zx { namespace playerleaving {

// [Doruk-Aksoy] The event's number, after the level exit's.
const int kEvent = 1001;

// [Doruk-Aksoy] The event's second argument.
enum Why
{
	WHY_DISCONNECT = 0,
	WHY_SPECTATE = 1,
};

// [Doruk-Aksoy] Whether a player who goes leaves the game, which starts the DISCONNECT scripts: one who plays or waits as a dead spectator, not a true spectator.
bool ComputeLeavesGame(bool spectating, bool deadSpectator);

// [Doruk-Aksoy] Whether the event runs: for a player who leaves the game with a body, on the machine that decides.
bool ComputeRunsEvent(bool client, bool leavesGame, bool hasBody);

}} // namespace zx::playerleaving

#endif // ZX_PLAYERLEAVING_COMPUTE_H
