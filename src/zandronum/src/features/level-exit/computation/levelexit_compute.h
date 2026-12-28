// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The rules of the level exit event: when a map's exit asks a mod first, what its answer does, and the held exit's savegame record.

#ifndef ZX_LEVELEXIT_COMPUTE_H
#define ZX_LEVELEXIT_COMPUTE_H

#include <cstdint>
#include <string>

namespace zx { namespace levelexit {

// [Doruk-Aksoy] The event's number, well past Zandronum's own, and the ACS functions'.
const int kEvent = 1000;
const int kResumeLevelExit = 24220, kLevelExitInfo = 24221, kLevelExitMap = 24222;

// [Doruk-Aksoy] The exit specials, as actionspecials.h numbers them (the glue static_asserts each).
const int kSpecialNewMap = 74, kSpecialEndGame = 75, kSpecialExitNormal = 243, kSpecialExitSecret = 244;

enum Kind { KIND_NORMAL, KIND_SECRET, KIND_MAP, KIND_ENDGAME, NUM_KINDS };
enum Source { BY_LINE, BY_SCRIPT, BY_BOSS, BY_SECTOR, BY_INVASION, NUM_SOURCES };
enum Prop { PROP_HELD, PROP_KIND, PROP_SOURCE, PROP_POSITION, PROP_FLAGS, PROP_SKILL, PROP_LINE, PROP_PLAYER };

// [Doruk-Aksoy] One exit the map asked for.
struct Exit
{
	Kind kind = KIND_NORMAL;
	Source source = BY_SCRIPT;
	int position = 0;
	int flags = 0;				// CHANGELEVEL_
	int skill = -1;				// -1 for no change
	int line = -1;				// a BY_LINE exit's line index
	int player = -1;			// who set it off
	bool announce = false;		// "player exited the level." is due when it happens
	bool killPlayers = false;	// MBF21's death exit
	std::string map;			// KIND_MAP's name
};

bool ComputeIsExitSpecial(int special);

// [Doruk-Aksoy] ChangeLevel's kind: the end of the game for an empty or missing name.
Kind ComputeChangeLevelKind(const char *map);

// [Doruk-Aksoy] What the game is doing when an exit is asked for or resumed.
struct Moment
{
	bool enabled = false;		// GAMEINFO's fua_levelexitevents
	bool client = false;		// client mode, where the server decides
	bool inLevel = true;		// a level is being played, not a title map
	bool ending = false;		// an exit is already under way
	bool unloading = false;		// an UNLOADING script is running
	bool deciding = false;		// an exit event is running
	bool committing = false;	// an exit is being carried out
	bool countdown = false;		// survival's countdown, which no normal or secret exit ends
};

enum Route
{
	ROUTE_COMMIT,	// end the level now, no event
	ROUTE_EVENT,	// ask the mod
	ROUTE_SERVER,	// a client's own copy of the exit: the server's answer comes
	ROUTE_NOTHING,	// an exit that does nothing
};

Route ComputeRoute(const Moment &now, Kind kind);
bool ComputeCanResume(const Moment &now, bool held, Kind kind);

enum Answer { ANSWER_ALLOW, ANSWER_HOLD, ANSWER_DENY };

// [Doruk-Aksoy] LEVELEXIT_HOLD is 0, LEVELEXIT_DENY -1, and any other result lets the exit go.
Answer ComputeAnswer(long result);

// [Doruk-Aksoy] Whether P_ActivateLine treats a line as repeatable this once: always when it is, else when its exit was held.
bool ComputeLineRepeats(bool repeats, Answer answer);

// [Doruk-Aksoy] The "exited the level." message: online, not twice for one exit, and only while the player is still in the game.
bool ComputeAnnounces(const Exit &exit, bool singlePlayer, bool ending, bool playerInGame);

// [Doruk-Aksoy] fua_LevelExitInfo: the exit being decided, else the held one; PROP_HELD is always about the held one.
int ComputeInfo(int prop, const Exit *deciding, const Exit *held);

// [Doruk-Aksoy] What a sector's floor does about ending the level, `plain` being sv_fua_nodeathexits.
struct FloorExit
{
	bool exits;			// it asks for an exit now
	Kind kind;
	bool killPlayers;	// MBF21: everyone dies as it happens
	bool hurts;			// it does its damage
};

FloorExit ComputeFloorExit(unsigned damageFlags, int amount, bool plain);

// [Doruk-Aksoy] The held exit as a savegame chunk, and back; false leaves `exit` alone, for a record cut short or naming what does not exist.
std::string ComputeSaveRecord(const Exit &exit);
bool ComputeReadRecord(const std::string &record, int maxPlayers, Exit &exit);

}} // namespace zx::levelexit

#endif // ZX_LEVELEXIT_COMPUTE_H
