// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Refs across machines (Part 4): net refs, fua_NamedExecuteRefs and the player body count their generation is for player ids.

#include "features/actor-refs/netrefs.h"

#include <cstdint>

#include "features/actor-refs/actorrefs.h"

#include "features/acs-handles/acshandles.h"
#include "features/actor-refs/computation/netrefs_compute.h"
#include "features/net-snapshot/capture.h"
#include "features/net-snapshot/clienttrack.h"
#include "features/net-snapshot/entities.h"
#include "features/net-snapshot/ghostactor.h"
#include "g_level.h"
#include "network.h"
#include "network/servercommands.h"
#include "p_acs.h"
#include "p_spec.h"
#include "r_state.h"
#include "sv_main.h"

namespace zx { namespace actorrefs {

namespace {

// [Doruk-Aksoy] The bodies each player's reserved net id has named, counted by the server and told to clients by FuaPlayerBody.
BYTE g_bodyGen[MAXPLAYERS];

// [Doruk-Aksoy] Player ids are 1 to MAXPLAYERS, whose list generation never moves, so their body count stands for it.
bool IsPlayerID(unsigned int id)
{
	return id >= 1 && id < IDList<AActor>::firstDynamicID();
}

// [Doruk-Aksoy] The generation this machine holds for `id`, false where a client has no stamp for it.
bool GenerationOfID(unsigned int id, unsigned int &gen)
{
	if (IsPlayerID(id))
	{
		gen = g_bodyGen[id - 1];
		return true;
	}
	if (NETWORK_InClientMode())
		return netsnapshot::GhostGeneration(id, gen);
	gen = g_ActorNetIDList.generation(static_cast<unsigned short>(id));
	return true;
}

// [Doruk-Aksoy] The actor a value names here, by the stand-in rule a script's activator follows, and its fate.
NetRefFate FateOf(int32_t value, AActor *&actor)
{
	actor = nullptr;
	const unsigned int id = ComputeNetRefID(value);
	if (id == 0)
		return kNetRefNone;
	const bool client = NETWORK_InClientMode();
	actor = g_ActorNetIDList.findPointerByID(static_cast<unsigned short>(id));
	if (actor == nullptr && client)
	{
		AActor *mirror = netsnapshot::MirrorForNetID(id, false);
		actor = netsnapshot::MirrorStandsIn(mirror) ? mirror : nullptr;
	}
	netsnapshot::ESnapGeneration standing = netsnapshot::SNAPGEN_SAME;
	if (ComputeNetRefMarked(value))
	{
		const unsigned int refGen = ComputeNetRefGen(value);
		unsigned int held = 0;
		if (client && !IsPlayerID(id))
			standing = netsnapshot::GhostGenerationOf(id, refGen);
		else if (GenerationOfID(id, held))
			standing = netsnapshot::ComputeGenerationOf(refGen, held, true);
	}
	return ComputeNetRefFate(actor != nullptr, standing, client && netsnapshot::MirrorMayEnter(id));
}

// [Doruk-Aksoy] This machine's ref for a value, 0 for an actor it does not hold.
int32_t RefOfValue(int32_t value)
{
	AActor *actor = nullptr;
	return FateOf(value, actor) == kNetRefActor ? acshandles::RefFor(actor) : 0;
}

// [Doruk-Aksoy] One ref argument as the server sends it, and what decides each client's copy.
struct SentRef
{
	int32_t value = 0;
	unsigned int id = 0;
	bool perClient = false;
	bool fresh = false;
};

void SetSentArg(ServerCommands::FuaACSScriptExecuteRefs &command, int i, int32_t value)
{
	switch (i)
	{
	case 0: command.SetArg0(value); break;
	case 1: command.SetArg1(value); break;
	case 2: command.SetArg2(value); break;
	default: command.SetArg3(value); break;
	}
}

void SendExecuteRefs(AActor *activator, int lineid, bool backSide, int scriptnum, int mask, const int *args)
{
	const int netid = NETWORK_ACSScriptToNetID(scriptnum);
	if (netid == NO_SCRIPT_NETID)
		return;

	SentRef refs[4];
	int wireMask = 0;
	bool anyPerClient = false;
	for (int i = 0; i < 4; ++i)
	{
		if (!ComputeRefArgBit(mask, i) || !ComputeIsRef(args[i]))
			continue;
		wireMask |= 1 << i;
		AActor *actor = ActorOfRef(args[i]);
		unsigned int gen = 0;
		if (actor == nullptr || actor->NetID == 0 || !GenerationOfID(actor->NetID, gen))
			continue;
		refs[i].id = actor->NetID;
		refs[i].value = ComputeNetRefValue(actor->NetID, gen);
		refs[i].perClient = netsnapshot::SuppressesLegacy(actor, SNAPLEGACY_EXISTENCE);
		refs[i].fresh = level.totaltime - actor->SpawnTime < kNetRefFreshTics;
		anyPerClient = anyPerClient || refs[i].perClient;
	}

	ServerCommands::FuaACSScriptExecuteRefs command;
	command.SetNetid(netid);
	command.SetActivator(activator);
	command.SetLineid(lineid);
	command.SetLevelnum(0);
	command.SetRefmask(wireMask);
	command.SetBackSide(backSide);
	command.SetAlways(true);
	// [Doruk-Aksoy] Below level 3 every client holds every actor, so one command goes to all; at it each client gets the refs it holds.
	if (!anyPerClient)
	{
		for (int i = 0; i < 4; ++i)
			SetSentArg(command, i, ((wireMask >> i) & 1) ? refs[i].value : args[i]);
		command.sendCommandToClients();
		return;
	}
	// [Doruk-Aksoy] Clients sent the same arguments share one built command, as a broadcast's do, so a send costs a build per set, not per client.
	int32_t groups[kNetRefGroups][4];
	int groupCount = 0;
	int groupOf[MAXPLAYERS];
	for (ClientIterator it(MAXPLAYERS, SVCF_SKIP_CLIENTS_WITHOUT_FULLUPDATE); it.notAtEnd(); ++it)
	{
		int32_t sent[4];
		for (int i = 0; i < 4; ++i)
			sent[i] = ((wireMask >> i) & 1) ? ComputeNetRefSent(refs[i].value, refs[i].perClient, netsnapshot::Believes(*it, refs[i].id), refs[i].fresh) : args[i];
		groupOf[*it] = ComputeSentGroup(groups, groupCount, kNetRefGroups, sent);
	}
	for (int g = 0; g < groupCount; ++g)
	{
		for (int i = 0; i < 4; ++i)
			SetSentArg(command, i, groups[g][i]);
		NetCommand built = command.BuildNetCommand();
		for (ClientIterator it(MAXPLAYERS, SVCF_SKIP_CLIENTS_WITHOUT_FULLUPDATE); it.notAtEnd(); ++it)
			if (groupOf[*it] == g)
				built.sendCommandToOneClient(*it);
	}
}

} // namespace

int NamedExecuteRefs(AActor *activator, line_t *line, bool backSide, int scriptnum, int mask, const int *args)
{
	if (NETWORK_GetState() == NETSTATE_SERVER && ACS_IsScriptClientSide(scriptnum))
	{
		SendExecuteRefs(activator, line != nullptr ? static_cast<int>(line - lines) : -1, backSide, scriptnum, mask, args);
		return 1;
	}
	return P_StartScript(activator, line, scriptnum, nullptr, args, 4, ACS_ALWAYS | (backSide ? ACS_BACKSIDE : 0));
}

int32_t RefNetID(int32_t ref)
{
	AActor *actor = ComputeIsRef(ref) ? ActorOfRef(ref) : nullptr;
	const unsigned int id = NETWORK_InClientMode() ? netsnapshot::NetIDOf(actor) : (actor != nullptr ? actor->NetID : 0u);
	unsigned int gen = 0;
	GenerationOfID(id, gen);
	return ComputeNetRefValue(id, gen);
}

int32_t NetIDRef(int32_t value)
{
	return RefOfValue(value);
}

bool NetRefsReady(const int *args, int mask)
{
	AActor *actor = nullptr;
	for (int i = 0; i < 4; ++i)
		if (ComputeRefArgBit(mask, i) && FateOf(args[i], actor) == kNetRefWaits)
			return false;
	return true;
}

void TakeNetRefs(const int *args, int mask, int *out)
{
	for (int i = 0; i < 4; ++i)
		out[i] = ComputeRefArgBit(mask, i) ? RefOfValue(args[i]) : args[i];
}

void NoteNewBody(int playernum)
{
	if (playernum >= 0 && playernum < MAXPLAYERS)
		++g_bodyGen[playernum];
}

void SendPlayerBody(int playernum, ULONG playerExtra, ServerCommandFlags flags)
{
	if (playernum < 0 || playernum >= MAXPLAYERS)
		return;
	ServerCommands::FuaPlayerBody command;
	command.SetPlayer(playernum);
	command.SetGeneration(g_bodyGen[playernum]);
	command.sendCommandToClients(playerExtra, flags);
}

void TakePlayerBody(int playernum, int generation)
{
	if (playernum >= 0 && playernum < MAXPLAYERS)
		g_bodyGen[playernum] = static_cast<BYTE>(generation);
}

}} // namespace zx::actorrefs
