// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The level's and each player's state clients hold only from a server's send: which families changed since clients were last sent them, and the row once some are sent.

#ifndef ZX_STATEROWS_COMPUTE_H
#define ZX_STATEROWS_COMPUTE_H

#include <cstdint>

namespace zx { namespace netreplication {

// [rc4l] The level's gravity, air control and counts.
struct LevelRow
{
	double gravity = 0;
	int64_t airControl = 0;
	int totalMonsters = 0, killedMonsters = 0;
	int totalItems = 0, foundItems = 0;
	int totalSecrets = 0, foundSecrets = 0;
};

// [rc4l] A level row's families, one bit each in the order of the commands that send them.
enum LevelFamily : unsigned
{
	LF_Limits = 1u << 0,          // gravity and air control, sent with the game mode's limits
	LF_TotalMonsters = 1u << 1,
	LF_KilledMonsters = 1u << 2,
	LF_TotalItems = 1u << 3,
	LF_FoundItems = 1u << 4,
	LF_TotalSecrets = 1u << 5,
	LF_FoundSecrets = 1u << 6,
	LF_Count = 7,
	LF_Counts = LF_TotalMonsters | LF_KilledMonsters | LF_TotalItems | LF_FoundItems | LF_TotalSecrets | LF_FoundSecrets,
};

// [rc4l] One player's presence, health, frags and kills.
struct PlayerRow
{
	bool inGame = false;
	int health = 0, bodyHealth = 0;
	int frags = 0, kills = 0;
};

// [rc4l] A player row's families, one bit each in the order of the commands that send them, then presence, which no command sends.
enum PlayerFamily : unsigned
{
	PF_Health = 1u << 0,          // the player's health or its pawn's
	PF_Frags = 1u << 1,
	PF_Kills = 1u << 2,
	PF_Presence = 1u << 3,        // whether the player is in the game
	PF_Count = 4,
	PF_Sent = PF_Health | PF_Frags | PF_Kills,
};

// [rc4l] The families that differ between the row clients were last sent and the level's row now.
unsigned ComputeLevelChanges(const LevelRow &sent, const LevelRow &now);

// [rc4l] The families that differ between a player's row as last sent and now: every one for a player who entered, as a script may change it in the tic it enters, and presence alone for one who left.
unsigned ComputePlayerChanges(const PlayerRow &sent, const PlayerRow &now);

// [rc4l] The row as sent once the given families of now went out, the rest as they were.
LevelRow ComputeTakeFamilies(const LevelRow &sent, const LevelRow &now, unsigned families);
PlayerRow ComputeTakeFamilies(const PlayerRow &sent, const PlayerRow &now, unsigned families);

}} // namespace zx::netreplication

#endif // ZX_STATEROWS_COMPUTE_H
