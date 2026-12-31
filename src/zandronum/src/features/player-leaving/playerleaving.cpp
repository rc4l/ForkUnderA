// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/player-leaving/playerleaving.h"

#include <cstddef>

#include "d_player.h"
#include "doomdef.h"
#include "gamemode.h"
#include "g_shared/a_morph.h"
#include "features/net-session/netrole.h"

namespace zx { namespace playerleaving {

static_assert(GAMEEVENT_FUA_PLAYERLEAVING == kEvent, "the leaving player's event keeps its number");

namespace {

bool g_leaving[MAXPLAYERS];

struct LeavingScope
{
	const int player;
	explicit LeavingScope(int p) : player(p) { g_leaving[player] = true; }
	~LeavingScope() { g_leaving[player] = false; }
};

// [AK] Using MORPH_UNDOBYTIMEOUT ensures this succeeds when they're invulnerable.
void Unmorph(player_t &player)
{
	if (player.morphTics)
		P_UndoPlayerMorphWithoutFlash(&player, &player, MORPH_UNDOBYTIMEOUT, true);
}

} // namespace

void BeforeLeaving(int player, bool leavesGame, Why why)
{
	if (zx::net::InClientMode())
		return;

	player_t &leaver = players[player];
	Unmorph(leaver);
	if (!ComputeRunsEvent(false, leavesGame, leaver.mo != NULL))
		return;
	{
		const LeavingScope leaving(player);
		GAMEMODE_HandleEvent(GAMEEVENT_FUA_PLAYERLEAVING, leaver.mo, player, why, true);
	}
	// [Doruk-Aksoy] A handler may have removed the body, which the plain pointer does not tell, or morphed the player again.
	if (leaver.mo != NULL && (leaver.mo->ObjectFlags & OF_EuthanizeMe))
		leaver.mo = NULL;
	Unmorph(leaver);
}

bool IsLeaving(int player)
{
	return g_leaving[player];
}

}} // namespace zx::playerleaving
