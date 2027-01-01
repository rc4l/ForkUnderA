// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/net-replication/stateprints.h"

#include "actor.h"
#include "c_cvars.h"
#include "d_player.h"
#include "network.h"
#include "sv_commands.h"
#include "v_font.h"
#include "features/net-replication/statesounds.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/capture.h"	// SuppressesLegacyAnim

EXTERN_CVAR(Float, con_midtime)

namespace zx { namespace netreplication {

namespace {

// [MGOOOOOO] Who is told what an actor's own state prints: a player's own body's all but their own client, which runs its states itself, and anything else's all, where it is no copy each client runs.
struct Told
{
	explicit Told(const AActor *actor)
	{
		const bool body = StateSoundScope::Runs(actor);
		anyone = net::IsServer() && (body || (actor->NetID != 0 && netsnapshot::SuppressesLegacyAnim(actor)));
		but = body ? ULONG(actor->player - players) : ULONG(MAXPLAYERS);
		flags = body ? SVCF_SKIPTHISCLIENT : ServerCommandFlags(0);
	}
	bool anyone;
	ULONG but;
	ServerCommandFlags flags;
};

} // namespace

void TellStatePrint(const AActor *actor, const char *text)
{
	const Told told(actor);
	if (told.anyone)
		SERVERCOMMANDS_PrintMid(text, false, told.but, told.flags);
}

void TellStateBold(const AActor *actor, const char *text, float seconds, FName font)
{
	const Told told(actor);
	if (!told.anyone)
		return;
	// [MGOOOOOO] As A_Print sends one with a time or font of its own, in msgmidcolor2's default colour.
	if (seconds > 0 || font != NAME_None)
		SERVERCOMMANDS_PrintHUDMessage(text, 1.5f, 0.375f, 0, 0, HUDMESSAGETYPE_NORMAL | HUDMESSAGE_NET_LOG, CR_BROWN, seconds > 0 ? seconds : float(con_midtime), 0.0f, 0.0f,
			font != NAME_None ? font.GetChars() : "SmallFont", MAKE_ID('C', 'N', 'T', 'R'), told.but, told.flags);
	else
		SERVERCOMMANDS_PrintMid(text, true, told.but, told.flags);
}

}} // namespace zx::netreplication
