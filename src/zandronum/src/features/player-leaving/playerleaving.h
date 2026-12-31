// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] GAMEEVENT_FUA_PLAYERLEAVING, which runs while a leaving player still has their body and inventory (README.md).

#ifndef ZX_PLAYERLEAVING_H
#define ZX_PLAYERLEAVING_H

#include "features/player-leaving/computation/playerleaving_compute.h"

namespace zx { namespace playerleaving {

// [Doruk-Aksoy] Unmorphs a player about to go and, when leavesGame, runs the event; players[].mo can be another body or none afterwards.
void BeforeLeaving(int player, bool leavesGame, Why why);

// [Doruk-Aksoy] Whether the player's event is running, during which nothing else makes them leave, spectate or come back.
bool IsLeaving(int player);

}} // namespace zx::playerleaving

#endif // ZX_PLAYERLEAVING_H
