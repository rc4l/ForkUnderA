// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A map's exits ask the mod first (GAMEEVENT_FUA_LEVELEXIT), which lets one go, holds it to resume later, or refuses it.

#ifndef ZX_LEVELEXIT_H
#define ZX_LEVELEXIT_H

#include <cstdio>

#include "features/level-exit/computation/levelexit_compute.h"
#include "zstring.h"

class AActor;
struct level_info_t;
struct PNGHandle;

namespace zx { namespace levelexit {

// [Doruk-Aksoy] Held around running one special, it tells an exit special what ran it and hears what became of the exit; any other special leaves its scripts' exits BY_SCRIPT.
class OriginScope
{
public:
	OriginScope(Source from, int special, int lineIndex = -1);
	~OriginScope();
	OriginScope(const OriginScope &) = delete;
	OriginScope &operator=(const OriginScope &) = delete;

	const Source source;
	const int line;
	Answer answer = ANSWER_ALLOW;

private:
	OriginScope *const previous;
};

// [Doruk-Aksoy] An exit special: the exit rules, then the request; what the special returns.
bool RunExitSpecial(Kind kind, AActor *activator, level_info_t *next, int position, int flags = 0, const char *map = "");
// [Doruk-Aksoy] ACS ChangeLevel, which no exit rule stops.
void ChangeLevel(AActor *activator, const char *map, int position, int flags, int skill);
// [Doruk-Aksoy] An exit from code, which no exit rule stops either: a boss death or a finished invasion.
void RequestNormalExit(Source source, AActor *activator);
// [Doruk-Aksoy] A floor that ends the level, killing everyone with it when `killPlayers`.
void RunFloorExit(AActor *activator, Kind kind, bool killPlayers);
// [Doruk-Aksoy] What a damaging floor does, by sv_fua_nodeathexits.
FloorExit FloorExitOf(unsigned damageFlags, int amount);

// [Doruk-Aksoy] The ACS functions.
bool Resume();
int Info(int prop);
FString NextMap();

// [Doruk-Aksoy] Forgets the held exit: the level ends, one loads, or the map is reset.
void Clear();
// [Doruk-Aksoy] The player who set the held exit off left, and another may take the number.
void PlayerLeft(int player);
void WriteHeld(FILE *file);
void ReadHeld(PNGHandle *png);

}} // namespace zx::levelexit

#endif // ZX_LEVELEXIT_H
