// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-replication/heldstate.h"

#include "a_pickups.h"
#include "d_player.h"
#include "network.h"
#include "sv_commands.h"

#include "features/net-replication/computation/heldstate_compute.h"
#include "features/net-replication/mapstate.h"
#include "features/net-session/netrole.h"

namespace {

using zx::netreplication::HeldList;

bool g_tracking = false;
HeldList g_told[MAXPLAYERS];
HeldList g_before[MAXPLAYERS];

// [rc4l] Whether a server compares held amounts this tic.
bool Comparing()
{
	return g_tracking && zx::net::IsServer();
}

// [rc4l] A player's held amounts, leaving out what never reaches clients.
HeldList ReadHeld(int player)
{
	HeldList held;
	AActor *mo = players[player].mo;
	for (AInventory *item = mo != NULL ? mo->Inventory : NULL; item != NULL; item = item->Inventory)
		if (!(item->NetworkFlags & NETFL_SERVERSIDEONLY))
			held.push_back({ item->GetClass(), item->Amount });
	return held;
}

} // namespace

namespace zx { namespace netreplication {

void TrackHeldAmounts(bool on)
{
	g_tracking = on;
	for (HeldList &told : g_told) told.clear();
}

void NoteSentHeld(int player, const PClass *type, int amount, unsigned flags)
{
	if (Comparing() && player >= 0 && player < MAXPLAYERS && ToEveryClient(flags))
		ComputeNoteHeld(g_told[player], type, amount);
}

void SendHeldAmounts()
{
	if (!Comparing()) return;
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		if (!playeringame[i] || players[i].mo == NULL)
		{
			g_told[i].clear();
			continue;
		}
		const HeldList now = ReadHeld(i);
		for (const HeldAmount &send : ComputeHeldSends(g_told[i], now))
			SERVERCOMMANDS_TakeInventory(i, static_cast<const PClass *>(send.type), send.amount);
		g_told[i] = now;
	}
}

PredictedHeldScope::PredictedHeldScope(player_t *player)
	: Player(int(player - players)), Before(nullptr)
{
	if (!Comparing() || player->mo == NULL) return;
	Before = &g_before[Player];
	*Before = ReadHeld(Player);
}

PredictedHeldScope::~PredictedHeldScope()
{
	if (Before != nullptr && Comparing() && players[Player].mo != NULL)
		ComputeAbsorbRun(g_told[Player], *Before, ReadHeld(Player));
}

}} // namespace zx::netreplication
