// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "actor.h"
#include "d_player.h"
#include "doomstat.h"
#include "features/net-client/ownstops.h"
#include "features/net-client/computation/ownstop_compute.h"
#include "features/net-session/netrole.h"

namespace zx { namespace netclient {

// [MGOOOOOO] What this client stopped itself, by player and channel.
static OwnStops g_ownStops[MAXPLAYERS][8];

void NoteOwnStop(const AActor *actor, int channel)
{
	if (!zx::net::InClientMode() || actor == NULL || actor->player == NULL)
		return;
	for (int slot = 0; slot < 8; ++slot)
	{
		if (channel < 0 || channel == slot)
			ComputeNoteOwnStop(g_ownStops[actor->player - players][slot], gametic);
	}
}

bool TakeOwnStop(const AActor *actor, int channel)
{
	return actor != NULL && actor->player != NULL
		&& ComputeTakeOwnStop(g_ownStops[actor->player - players][channel & 7], gametic);
}

bool LeavesStopToServer(const AActor *actor)
{
	return zx::net::InClientMode() && actor->NetID != 0
		&& (actor->NetworkFlags & NETFL_CLIENTSIDEONLY) == 0
		&& actor->player != &players[consoleplayer];
}

}} // namespace zx::netclient
