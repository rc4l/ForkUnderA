// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/net-replication/statechange.h"

#include "d_player.h"
#include "network.h"
#include "sv_commands.h"
#include "features/move-record/computation/moverecord_compute.h"	// ComputeFlagWordSet
#include "features/net-replication/computation/statechange_compute.h"
#include "features/net-snapshot/capture.h"	// ReadFlagWords, SuppressesLegacy

namespace zx { namespace netreplication {

static_assert(kToldMF_SOLID == MF_SOLID && kToldMF_SHOOTABLE == MF_SHOOTABLE && kToldMF_AMBUSH == MF_AMBUSH && kToldMF_FLOAT == MF_FLOAT
	&& kToldMF_SKULLFLY == MF_SKULLFLY && kToldMF3_NOSIGHTCHECK == MF3_NOSIGHTCHECK && kToldMF5_CHASEGOAL == MF5_CHASEGOAL, "the bits a state change leaves out are actor.h's");

namespace {
// [MGOOOOOO] The innermost action being compared, and what this tic's have changed.
StateChangeScope *g_inner = NULL;
std::vector<StateChange> g_changes;
}

void StateChangeScope::Begin(AActor *actor)
{
	// [MGOOOOOO] Only where a client's copy waits for the server's word: a player's own body on everyone else's client, and any other actor below level 3, where there is no copy.
	if (actor->player != NULL ? (actor->player->mo != actor || actor->NetID == 0)
		: (!netsnapshot::SuppressesLegacy(actor, SNAPLEGACY_ANIM) || netsnapshot::SuppressesLegacy(actor, SNAPLEGACY_EXISTENCE) || NETWORK_IsActorClientHandled(actor)))
		return;
	m_actor = actor;
	m_outer = g_inner;
	g_inner = this;
	netsnapshot::ReadFlagWords(actor, m_words);
	m_radius = actor->radius;
	m_height = actor->height;
}

void StateChangeScope::End()
{
	g_inner = m_outer;
	if (m_actor->ObjectFlags & OF_EuthanizeMe)
		return;
	DWORD now[SNAP_FLAGWORDS];
	netsnapshot::ReadFlagWords(m_actor, now);
	const bool corpse = (m_actor->flags & MF_CORPSE) != 0;
	uint32_t changed = (m_actor->radius != m_radius ? uint32_t(kChangedRadius) : 0) | (m_actor->height != m_height ? uint32_t(kChangedHeight) : 0);
	for (int word = 0; word < SNAP_FLAGWORDS; ++word)
	{
		if (ComputeStateChangeTold(word, m_words[word], now[word], corpse) != 0)
			changed |= 1u << word;
	}
	ComputeAddStateChange(g_changes, m_actor->NetID, changed);
}

void StateChangeScope::Told(unsigned changed)
{
	DWORD now[SNAP_FLAGWORDS];
	netsnapshot::ReadFlagWords(m_actor, now);
	for (int word = 0; word < SNAP_FLAGWORDS; ++word)
	{
		if (changed & (1u << word))
			m_words[word] = now[word];
	}
	if (changed & kChangedRadius)
		m_radius = m_actor->radius;
	if (changed & kChangedHeight)
		m_height = m_actor->height;
}

void StateChangeScope::FlagsTold(const AActor *actor, int flagset)
{
	for (StateChangeScope *scope = g_inner; scope != NULL; scope = scope->m_outer)
	{
		for (int word = 0; scope->m_actor == actor && word < SNAP_FLAGWORDS; ++word)
		{
			if (moverecord::ComputeFlagWordSet(word) == flagset)
				scope->Told(1u << word);
		}
	}
}

void StateChangeScope::SizeTold(const AActor *actor, unsigned sizeFlags)
{
	const unsigned changed = ((sizeFlags & ACTORSIZE_RADIUS) ? unsigned(kChangedRadius) : 0) | ((sizeFlags & ACTORSIZE_HEIGHT) ? unsigned(kChangedHeight) : 0);
	for (StateChangeScope *scope = g_inner; scope != NULL; scope = scope->m_outer)
	{
		if (scope->m_actor == actor)
			scope->Told(changed);
	}
}

void SendStateChanges()
{
	for (const StateChange &row : g_changes)
	{
		AActor *actor = g_ActorNetIDList.findPointerByID(row.netId);
		if (actor == NULL)
			continue;
		// [MGOOOOOO] A player's own client runs their states itself, a round trip ahead of this.
		const bool body = actor->player != NULL && actor->player->mo == actor;
		const ULONG owner = body ? ULONG(actor->player - players) : MAXPLAYERS;
		const ServerCommandFlags who = body ? ServerCommandFlags(SVCF_SKIPTHISCLIENT) : ServerCommandFlags(0);
		for (int word = 0; word < SNAP_FLAGWORDS; ++word)
		{
			if (row.changed & (1u << word))
				SERVERCOMMANDS_SetThingFlags(actor, static_cast<FlagSet>(moverecord::ComputeFlagWordSet(word)), owner, who);
		}
		const unsigned sizes = ((row.changed & kChangedRadius) ? unsigned(ACTORSIZE_RADIUS) : 0) | ((row.changed & kChangedHeight) ? unsigned(ACTORSIZE_HEIGHT) : 0);
		SERVERCOMMANDS_SetThingSize(actor, sizes, owner, who);
	}
	g_changes.clear();
}

}} // namespace zx::netreplication
