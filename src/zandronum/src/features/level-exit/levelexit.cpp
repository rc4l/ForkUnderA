// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-exit/levelexit.h"

#include <cstdio>
#include <string>

#include "actor.h"
#include "c_cvars.h"
#include "cooperative.h"
#include "d_event.h"
#include "d_player.h"
#include "doomdef.h"
#include "doomstat.h"
#include "g_game.h"
#include "g_level.h"
#include "gamemode.h"
#include "gi.h"
#include "m_png.h"
#include "network.h"
#include "p_lnspec.h"
#include "p_local.h"
#include "p_spec.h"
#include "survival.h"
#include "features/net-session/netrole.h"

// [Doruk-Aksoy] Floors that end the level (MBF21's death exits, sector type 11) exit at a touch as a line does, hurting nobody; only the server reads it.
CVAR(Bool, sv_fua_nodeathexits, false, CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_GAMEPLAYSETTING)

namespace zx { namespace levelexit {

static_assert(GAMEEVENT_FUA_LEVELEXIT == kEvent, "the level exit event keeps its number");
static_assert(Exit_Normal == kSpecialExitNormal && Exit_Secret == kSpecialExitSecret && Teleport_NewMap == kSpecialNewMap && Teleport_EndGame == kSpecialEndGame,
	"the exit specials' numbers");

namespace {

const DWORD kChunkHeld = MAKE_ID('f', 'x', 'I', 't');
const unsigned int kMaxRecord = 4096;

Exit g_held;
bool g_hasHeld = false;
const Exit *g_deciding = nullptr;
bool g_committing = false;
OriginScope *g_origin = nullptr;

// [Doruk-Aksoy] Sets a variable for the scope's life and puts back what it held.
template <typename T> struct Hold
{
	T &variable;
	const T before;
	Hold(T &v, T value) : variable(v), before(v) { v = value; }
	~Hold() { variable = before; }
};

Moment Now()
{
	Moment now;
	now.enabled = gameinfo.bFuaLevelExitEvents;
	now.client = zx::net::InClientMode();
	now.inLevel = gamestate == GS_LEVEL;
	now.ending = gameaction == ga_completed;
	now.unloading = G_IsUnloading();
	now.deciding = g_deciding != nullptr;
	now.committing = g_committing;
	now.countdown = survival && SURVIVAL_GetState() == SURVS_COUNTDOWN;
	return now;
}

void KillEveryone()
{
	for (int i = 0; i < MAXPLAYERS; ++i)
	{
		if (playeringame[i] && players[i].mo != NULL && players[i].bSpectating == false)
			P_DamageMobj(players[i].mo, NULL, NULL, TELEFRAG_DAMAGE, NAME_InstantDeath);
	}
}

// [Doruk-Aksoy] Ends the level by the exit, a copy since G_ChangeLevel forgets the held one; the next map is worked out here, so a rotation changed while it was held counts.
void Commit(const Exit exit)
{
	const Hold<bool> committing(g_committing, true);
	const bool inGame = exit.player >= 0 && playeringame[exit.player];
	// [BC] Shown any time we're not in single player mode, since it's nice to know who exits the map in cooperative too.
	if (ComputeAnnounces(exit, NETWORK_GetState() == NETSTATE_SINGLE, gameaction == ga_completed, inGame))
		NETWORK_Printf("%s exited the level.\n", players[exit.player].userinfo.GetName());	// [K6/BB] The server lets the clients know.
	if (exit.killPlayers)
		KillEveryone();
	switch (exit.kind)
	{
	case KIND_SECRET:
		G_SecretExitLevel(exit.position);
		break;
	case KIND_MAP:
		G_ChangeLevel(exit.map.c_str(), exit.position, exit.flags, exit.skill);
		break;
	case KIND_ENDGAME:
		G_ChangeLevel(NULL, exit.position, exit.flags, exit.skill);
		break;
	default:
		G_ExitLevel(exit.position, false);
		break;
	}
}

// [Doruk-Aksoy] The exit rules passed for this activator, so its exit is announced; a monster's or a voodoo doll's is not.
bool Announces(const AActor *activator)
{
	return activator != NULL && activator->player != NULL && activator->player->mo == activator;
}

Answer Request(Exit exit, AActor *activator)
{
	exit.player = activator != NULL && activator->player != NULL ? int(activator->player - players) : -1;
	switch (ComputeRoute(Now(), exit.kind))
	{
	case ROUTE_SERVER:
		return ANSWER_HOLD;
	case ROUTE_NOTHING:
		return ANSWER_ALLOW;
	case ROUTE_COMMIT:
		Commit(exit);
		return ANSWER_ALLOW;
	default:
		break;
	}

	Answer answer;
	{
		const Hold<const Exit *> deciding(g_deciding, &exit);
		answer = ComputeAnswer(GAMEMODE_HandleEvent(GAMEEVENT_FUA_LEVELEXIT, activator, exit.kind, exit.source, true));
	}
	// [Doruk-Aksoy] The handler ended the level itself, which settles this exit.
	if (gameaction == ga_completed)
		return ANSWER_ALLOW;
	if (answer == ANSWER_HOLD)
	{
		g_held = exit;
		g_hasHeld = true;
	}
	else if (answer == ANSWER_ALLOW)
		Commit(exit);
	return answer;
}

} // namespace

OriginScope::OriginScope(Source from, int special, int lineIndex)
	: source(from), line(lineIndex), previous(g_origin)
{
	g_origin = ComputeIsExitSpecial(special) ? this : nullptr;
}

OriginScope::~OriginScope()
{
	g_origin = previous;
}

bool RunExitSpecial(Kind kind, AActor *activator, level_info_t *next, int position, int flags, const char *map)
{
	// [Doruk-Aksoy] Taken before the rules run: a script their damage starts is no line's exit.
	OriginScope *const origin = g_origin;
	const Hold<OriginScope *> taken(g_origin, nullptr);
	if (!CheckIfExitIsGood(activator, next))
		return false;
	Exit exit;
	exit.kind = kind;
	exit.source = origin != nullptr ? origin->source : BY_SCRIPT;
	exit.position = position;
	exit.flags = flags;
	exit.line = origin != nullptr ? origin->line : -1;
	exit.announce = Announces(activator);
	exit.map = map;
	const Answer answer = Request(exit, activator);
	if (origin != nullptr)
		origin->answer = answer;
	return answer != ANSWER_DENY;
}

void ChangeLevel(AActor *activator, const char *map, int position, int flags, int skill)
{
	Exit exit;
	exit.kind = ComputeChangeLevelKind(map);
	exit.position = position;
	exit.flags = flags;
	exit.skill = skill;
	if (exit.kind == KIND_MAP)
		exit.map = map;
	Request(exit, activator);
}

void RequestNormalExit(Source source, AActor *activator)
{
	Exit exit;
	exit.source = source;
	Request(exit, activator);
}

void RunFloorExit(AActor *activator, Kind kind, bool killPlayers)
{
	if (!CheckIfExitIsGood(activator, NULL))
	{
		if (killPlayers)
			KillEveryone();
		return;
	}
	Exit exit;
	exit.kind = kind;
	exit.source = BY_SECTOR;
	exit.announce = Announces(activator);
	exit.killPlayers = killPlayers;
	Request(exit, activator);
}

FloorExit FloorExitOf(unsigned damageFlags, int amount)
{
	return ComputeFloorExit(damageFlags, amount, sv_fua_nodeathexits);
}

bool Resume()
{
	if (!ComputeCanResume(Now(), g_hasHeld, g_held.kind))
		return false;
	Commit(g_held);
	return true;
}

int Info(int prop)
{
	return ComputeInfo(prop, g_deciding, g_hasHeld ? &g_held : nullptr);
}

FString NextMap()
{
	const Exit *const exit = g_deciding != nullptr ? g_deciding : g_hasHeld ? &g_held : nullptr;
	if (exit == nullptr || exit->kind == KIND_ENDGAME)
		return "";
	const char *const map = exit->kind == KIND_MAP ? exit->map.c_str() : exit->kind == KIND_SECRET ? G_GetSecretExitMap() : G_GetExitMap();
	level_info_t *info = NULL;
	return map == NULL || *map == 0 ? FString("") : G_ResolveExitMap(map, info);
}

void Clear()
{
	g_hasHeld = false;
}

void PlayerLeft(int player)
{
	if (g_held.player == player)
	{
		g_held.player = -1;
		g_held.announce = false;
	}
}

void WriteHeld(FILE *file)
{
	if (!g_hasHeld)
		return;
	const std::string record = ComputeSaveRecord(g_held);
	M_AppendPNGChunk(file, kChunkHeld, reinterpret_cast<const BYTE *>(record.data()), DWORD(record.size()));
}

void ReadHeld(PNGHandle *png)
{
	Clear();
	const unsigned int length = M_FindPNGChunk(png, kChunkHeld);
	if (length > 0 && length <= kMaxRecord)
	{
		std::string record(length, '\0');
		g_hasHeld = fread(&record[0], 1, length, png->File->GetFile()) == length && ComputeReadRecord(record, MAXPLAYERS, g_held);
	}
	png->File->ResetFilePtr();
}

}} // namespace zx::levelexit
