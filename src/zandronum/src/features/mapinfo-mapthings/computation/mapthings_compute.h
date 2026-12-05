// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which map things MAPINFO lets spawn: a DoomEdNums entry's tail as UZDoom's ParseDoomEdNums reads it (uzdoom@3300817d65, @bd95c5eadf, @050acc9271), and the skill's game-type filter.

#ifndef ZX_MAPTHINGS_COMPUTE_H
#define ZX_MAPTHINGS_COMPUTE_H

#include <string>
#include <vector>

namespace zx { namespace mapthings {

// [Doruk-Aksoy] One comma-separated item after the class: a number, or a word (`noskillflags`, a special's name, `+`).
struct Token
{
	bool number;
	int value;
	std::string text;
};

// [Doruk-Aksoy] The entry's tail as read; `special` is the glue's to resolve when `specialName` is set, else it is 0 once args are defined.
struct Tail
{
	bool noSkillFlags = false;
	std::string specialName;
	int args[5] = { 0, 0, 0, 0, 0 };
	int argCount = 0;
	int argsDefined = 0;  // [Doruk-Aksoy] how many args replace the map thing's: 0 none, 5 all, fewer for an ambient sound's `+`
	std::string error;
};

Tail ComputeDoomEdTail(const std::vector<Token> &tokens);

// [Doruk-Aksoy] Whether a thing whose skill bits miss the skill's spawn filter still spawns: only for an entry marked noskillflags.
bool ComputeSpawnsOnSkill(int thingSkillBits, int skillFilter, bool noSkillFlags);

// [Doruk-Aksoy] doomdata.h's MTF_ game-type bits, which the glue asserts.
constexpr int kMtfSingle = 0x0100;
constexpr int kMtfCooperative = 0x0200;
constexpr int kMtfDeathmatch = 0x0400;

// [Doruk-Aksoy] How the game is played, for the game-type filter.
struct GameType
{
	bool deathmatch;
	bool netgame;
	bool coopSpActorSpawn;    // [Doruk-Aksoy] ZADF_COOP_SP_ACTOR_SPAWN: cooperative spawns the singleplayer things
	bool spawnMulti;          // [Doruk-Aksoy] the skill's SpawnMulti
	bool spawnMultiCoopOnly;  // [Doruk-Aksoy] the skill's SpawnMultiCoopOnly
};

// [Doruk-Aksoy] The MTF_ bits a map thing needs one of to spawn, as UZDoom's P_SpawnMapThing picks them, with Zandronum's cooperative singleplayer things.
int ComputeGameTypeMask(const GameType &game);

}} // namespace zx::mapthings

#endif // ZX_MAPTHINGS_COMPUTE_H
