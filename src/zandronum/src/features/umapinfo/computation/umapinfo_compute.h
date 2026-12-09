// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
// [rc4l] A UMAPINFO lump read without the engine, as UZDoom's gamedata/umapinfo.cpp reads it.
#ifndef ZX_UMAPINFO_COMPUTE_H
#define ZX_UMAPINFO_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zx { namespace umapinfo {

// [rc4l] A 'jumping', 'crouching' or 'freeaim' value; Unset leaves the map's flags alone.
enum class PlayerAction { Unset, Disallow, Allow, Require };

// [rc4l] One kept 'bossaction': the class whose last death runs a Doom-format line special on a tag.
struct BossAction
{
	std::string type;
	int special = 0;
	int tag = 0;
};

// [rc4l] One 'episode' line: clear the list, or add (or replace) the episode this map starts.
struct EpisodeLine
{
	bool clear = false;
	std::string pic;
	std::string name;
	char key = 0;
};

// [rc4l] One 'map' block; empty strings and zero numbers mean the key was not given.
struct MapEntry
{
	std::string mapName;
	std::string levelName;
	std::string author;
	std::string label;			// [rc4l] "*" for 'label = clear'.
	std::string interText;		// [rc4l] "-" for 'intertext = clear'.
	std::string interTextSecret;
	std::string levelPic;
	std::string nextMap;
	std::string nextSecret;
	std::string music;
	std::string skyTexture;
	std::string endPic;			// [rc4l] "$CAST" or "$BUNNY" for those endings, "-" for a false end flag.
	std::string endFinale;		// [Doruk-Aksoy] ID24's finale lump, played in place of the end picture.
	std::string finaleNextMap;	// [Doruk-Aksoy] The next map as given, for a finale that goes on to it.
	std::string exitPic;
	std::string enterPic;
	std::string exitAnim;
	std::string enterAnim;
	std::string interBackdrop = "FLOOR4_8";
	std::string interMusic;
	int parTime = 0;
	bool noIntermission = false;
	std::vector<BossAction> bossActions;
	bool bossCleared = false;
	std::vector<EpisodeLine> episodes;
	PlayerAction jumping = PlayerAction::Unset;
	PlayerAction crouching = PlayerAction::Unset;
	PlayerAction freeAim = PlayerAction::Unset;
};

// [rc4l] Where a lump stopped being UMAPINFO, numbered from line 1.
struct ParseError
{
	int line = 0;
	std::string message;
};

// [rc4l] Reads a whole lump into its map blocks in order, or returns false with the first error.
bool ComputeParseUMapInfo(const char *text, size_t size, std::vector<MapEntry> &entries, ParseError &error);

// [rc4l] Replaces escape sequences as the engine's strbin does, ending the string at a produced NUL.
std::string ComputeUMapUnescape(const std::string &text);

// [rc4l] Adds parsed blocks to the pending ones, a block for a map already pending (same case) replacing it whole.
void ComputeMergeUMapEntries(std::vector<MapEntry> &pending, const std::vector<MapEntry> &parsed);

// [rc4l] Whether a wad's UMAPINFO is read: a MAPINFO or ZMAPINFO in the same wad overrides it.
bool ComputeUMapLumpUsed(bool wadHasMapinfo, bool wadHasZMapinfo);

// [rc4l] Whether a boss action is kept: one with a tag, or an untagged level exit (11, 51, 52, 124).
bool ComputeUMapBossActionKept(int special, int tag);

// [rc4l] What an 'intertext' value asks for.
enum class InterText { Unset, Clear, Text };
InterText ComputeUMapInterText(const std::string &text);

// [rc4l] What an end picture asks for: the cast call, the bunny scroller or a still picture.
enum class EndKind { Cast, Bunny, Pic };
EndKind ComputeUMapEndKind(const std::string &endPic);

// [Doruk-Aksoy] What reading a map's finale lump came to: none named, unreadable, ending the game, or played before the next map.
enum class FinaleLoad { None, Failed, Ending, NextMap };

// [Doruk-Aksoy] Where a map's normal exit goes: as MAPINFO has it, its next map, its end picture, or its finale.
enum class UMapExit { Default, NextMap, EndPic, FinaleEnding, FinaleThenNextMap };
UMapExit ComputeUMapExit(bool hasNextMap, bool hasEndPic, FinaleLoad finale);

// [rc4l] The level-flag bits the three player actions set or clear.
struct PlayerActionBits
{
	uint32_t jumpNo;
	uint32_t crouchNo;
	uint32_t freelookNo;
	uint32_t freelookYes;
};

// [rc4l] A map's level flags after its 'jumping', 'crouching' and 'freeaim' values.
uint32_t ComputeUMapPlayerActionFlags(uint32_t flags, PlayerAction jumping, PlayerAction crouching, PlayerAction freeAim, const PlayerActionBits &bits);

}} // namespace zx::umapinfo

#endif // ZX_UMAPINFO_COMPUTE_H
