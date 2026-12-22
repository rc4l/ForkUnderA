// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-flags/actorflags.h"

#include "actor.h"
#include "c_console.h"
#include "doomdata.h"
#include "g_level.h"
#include "invasion.h"
#include "network.h"
#include "thingdef/thingdef.h"
#include "features/actor-flags/computation/actorflags_compute.h"
#include "features/net-replication/actorstate.h"
#include "features/reverse-gravity/reversegravity.h"

namespace zx { namespace actorflags {

namespace {

struct WordSet
{
	void *word;
	FlagSet set;
};

const int kWordSets = 15;
// [Doruk-Aksoy] A word for every FlagSet past FLAGSET_UNKNOWN, so SetFlagWord writes each set the flag send and the move log name.
static_assert(kWordSets == FLAGSET_RENDERFLAGS2, "WordSets lists every FlagSet");

// [Doruk-Aksoy] The actor's flag words, each with the FlagSet the flag send names it by.
// [rc4l] uzdoom@ca012bc9b typed the flag words, so they compare as addresses.
void WordSets(AActor *a, WordSet out[kWordSets])
{
	const WordSet words[kWordSets] = {
		{ &a->flags, FLAGSET_FLAGS }, { &a->flags2, FLAGSET_FLAGS2 }, { &a->flags3, FLAGSET_FLAGS3 }, { &a->flags4, FLAGSET_FLAGS4 },
		{ &a->flags5, FLAGSET_FLAGS5 }, { &a->flags6, FLAGSET_FLAGS6 }, { &a->flags7, FLAGSET_FLAGS7 },
		// [MGOOOOOO] flags8 was never wired up here, so A_ChangeFlag on an MBF21 flag silently desynced clients; flags9 is ZandroX's own word.
		{ &a->flags8, FLAGSET_FLAGS8 }, { &a->flags9, FLAGSET_FLAGS9 },
		// [rc4l] Movement-model flags (see actor.h MV_*).
		{ &a->mvFlags, FLAGSET_MVFLAGS }, { &a->fua_flags, FLAGSET_FUAFLAGS }, { &a->renderflags, FLAGSET_RENDERFLAGS },
		{ &a->BounceFlags, FLAGSET_BOUNCEFLAGS }, { &a->renderflags2, FLAGSET_RENDERFLAGS2 }, { &a->STFlags, FLAGSET_FLAGSST },
	};
	for (int i = 0; i < kWordSets; ++i)
		out[i] = words[i];
}

// [Doruk-Aksoy] Which of the actor's flag words `word` is, as the flag send names it.
FlagSet FlagSetOf(AActor *a, const void *word)
{
	WordSet words[kWordSets];
	WordSets(a, words);
	for (const WordSet &w : words)
		if (w.word == word)
			return w.set;
	return FLAGSET_UNKNOWN;
}

// [Doruk-Aksoy] The flag word a FlagSet names, NULL for none.
ActorFlags *WordOf(AActor *a, int set)
{
	WordSet words[kWordSets];
	WordSets(a, words);
	for (const WordSet &w : words)
		if (w.set == set)
			return (ActorFlags *)w.word;
	return NULL;
}

// [Doruk-Aksoy] Whether the actor counts toward the map's kill, item and secret totals, before a flag change.
struct Counted
{
	bool kill, item, secret;
};

Counted CountedOf(AActor *actor)
{
	const Counted counted = { ComputeCountsKill(actor->CountsAsKill(), actor->health), (actor->flags & MF_COUNTITEM) != 0,
		(actor->flags5 & MF5_COUNTSECRET) != 0 };
	return counted;
}

// [Doruk-Aksoy] Moves the map's totals by what a flag change did to the actor's counting, and tells the clients.
void NoteCounted(AActor *actor, const Counted &before)
{
	const int kills = ComputeCountDelta(before.kill, ComputeCountsKill(actor->CountsAsKill(), actor->health));
	const int items = ComputeCountDelta(before.item, (actor->flags & MF_COUNTITEM) != 0);
	const int secrets = ComputeCountDelta(before.secret, (actor->flags5 & MF5_COUNTSECRET) != 0);
	level.total_monsters += kills;
	level.total_items += items;
	level.total_secrets += secrets;
	// [AK] Update the invasion monster count accordingly.
	if (kills != 0)
		INVASION_UpdateMonsterCount(actor, kills < 0);
	netreplication::SendMapTotals(kills != 0, items != 0, secrets != 0);
}

} // namespace

bool ChangeActorFlag(AActor *actor, const char *name, bool on, bool printError, bool localOnly)
{
	if (actor == NULL)
		return false;
	const PClass *cls = actor->GetClass();
	const FlagName parts = ComputeFlagName(name);
	FFlagDef *fd = FindFlag(cls, parts.part1.c_str(), parts.dotted ? parts.part2.c_str() : NULL);
	if (fd == NULL)
	{
		if (printError)
			DPrintf("ACS/DECORATE: '%s' is not a flag in '%s'\n", name, cls->TypeName.GetChars());	// [Doruk-Aksoy] UZDoom's developer-only message.
		return false;
	}

	const Counted before = CountedOf(actor);

	if (fd->structoffset == -1)
		HandleDeprecatedFlags(actor, cls->ActorInfo, on, fd->flagbit);
	else
	{
		// [BB] The server handles the flag change.
		// [rc4l] Ported from zandronum@873abcdc7cf96f2e1daffa583896faed4afd6bc7: a CLIENTSIDEONLY actor changes its own flags.
		if (!localOnly && NETWORK_InClientModeAndActorNotClientHandled(actor))
			return true;

		ActorFlags *flagp = (ActorFlags *)(((char *)actor) + fd->structoffset);
		// [Doruk-Aksoy] CLIENTSIDE is a class's, settled at spawn: a live actor changing sides would hold its world links and TID on the wrong side.
		if ((char *)flagp == (char *)&actor->ObjectFlags && fd->flagbit == OF_ClientSide)
			return true;
		// [EP] Store the old value in order to save bandwidth.
		const DWORD oldflag = flagp->GetValue();
		// If these 2 flags get changed we need to update the blockmap and sector links.
		const bool linkchange = flagp == &actor->flags && (fd->flagbit == MF_NOBLOCKMAP || fd->flagbit == MF_NOSECTOR);
		if (linkchange) actor->UnlinkFromWorld();
		ModActorFlag(actor, fd, on);
		if (linkchange) actor->LinkToWorld();
		// [MGOOOOOO] features/reverse-gravity: a turn of its gravity drops what it stood on.
		if ((char *)flagp == (char *)&actor->fua_flags) zx::reversegravity::FuaFlagsChanged(actor, oldflag);
		// [BB] Let the clients know about the flag change.
		if (!localOnly && flagp->GetValue() != oldflag)
			netreplication::SendThingFlags(actor, FlagSetOf(actor, flagp));
	}

	// [Doruk-Aksoy] The map's totals are the server's, so a clientside script's change leaves them alone.
	if (localOnly)
		return true;
	NoteCounted(actor, before);
	return true;
}

bool SetFlagWord(AActor *actor, int flagset, unsigned int value)
{
	ActorFlags *flagp = WordOf(actor, flagset);
	if (flagp == NULL || flagp->GetValue() == value)
		return false;
	const Counted before = CountedOf(actor);
	// [Doruk-Aksoy] NOBLOCKMAP and NOSECTOR move the actor between the blockmap and sector links, as ChangeActorFlag relinks for them.
	const bool linkchange = flagp == &actor->flags && ((flagp->GetValue() ^ value) & (MF_NOBLOCKMAP | MF_NOSECTOR)) != 0;
	if (linkchange) actor->UnlinkFromWorld();
	*flagp = ActorFlags::FromInt(value);
	if (linkchange) actor->LinkToWorld();
	netreplication::SendThingFlags(actor, flagset);
	NoteCounted(actor, before);
	return true;
}

}} // namespace zx::actorflags
