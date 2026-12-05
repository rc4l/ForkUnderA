// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] GAMEINFO's normforwardmove and normsidemove: the move a tier gives at a turbo, and the fastest move a server lets a player send.

#ifndef ZX_MOVESPEED_COMPUTE_H
#define ZX_MOVESPEED_COMPUTE_H

namespace zx { namespace movespeed {

// [Doruk-Aksoy] Zandronum's TURBOTHRESHOLD: Doom's running forward move, 0x32, in a ticcmd's units.
constexpr int kTurboThreshold = 0x32 * 256;

// [Doruk-Aksoy] Doom's walk and run moves, which GAMEINFO's normforwardmove and normsidemove replace.
constexpr float kNormForwardMove[2] = { 0x19, 0x32 };
constexpr float kNormSideMove[2] = { 0x18, 0x28 };

// [Doruk-Aksoy] A tier's move at a turbo percentage, as the turbo cvar's callback scales it.
int ComputeTierMove(float normMove, float turboPercent);

// [Doruk-Aksoy] The fastest move a server takes before its anti-turbo kick, raised to the game's running moves so a mod's faster GAMEINFO speeds are not a cheat.
int ComputeTurboThreshold(float normForwardRun, float normSideRun);

}} // namespace zx::movespeed

#endif // ZX_MOVESPEED_COMPUTE_H
