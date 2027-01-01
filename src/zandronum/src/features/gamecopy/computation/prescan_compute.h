// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The map's change scans found as a tic ends, on the thread that ran it, so the handoff takes only what changed instead of comparing the whole map while every frame waits.

#ifndef ZX_PRESCAN_COMPUTE_H
#define ZX_PRESCAN_COMPUTE_H

#include <vector>

namespace zx { namespace gamecopy {

// [rc4l] When a scan was found: for which fill of which level, after how many main-thread effects and thinker or sector list changes, over a map of which sizes.
struct PrescanStamp
{
	bool found;
	unsigned fill;
	int level;
	unsigned effects, lists;
	int sectors, sides, lines;
	unsigned mapWrites;   // [Doruk-Aksoy] the server's writes to the map a client parsed (NoteMapWrite)
	unsigned packets;     // [Doruk-Aksoy] the server packets a client parsed that may change the copy, an actor's state or place among it
	unsigned notes;       // [Doruk-Aksoy] a client's sectors, sides and lines noted changed, 0 elsewhere
};

// [rc4l] Whether a scan still says what the handoff must take: found for this fill of this level at the map's sizes, with no effect run since that could have changed the map, and not on a client, whose map changes between tics.
// [Doruk-Aksoy] Nor a server write parsed since, as a client's take-back parse makes after the scan, nor any change noted since, as an actor that parse spawns makes.
bool ComputePrescanFresh(const PrescanStamp &found, const PrescanStamp &now, bool client);

// [rc4l] Whether the actor list and sector links a scan made still hold: the scan is fresh and no thinker or actor joined or left a list since, which the medals ticked after the playsim do.
// [Doruk-Aksoy] Nor a server packet parsed since, as a threaded client's take-back parse does after the scan and its pre-take.
bool ComputeActorScanFresh(const PrescanStamp &found, const PrescanStamp &now, bool client);

// [Doruk-Aksoy] Whether a tic's end scans at all: not on a client, where no scan is ever fresh.
bool ComputePrescanWanted(bool client);

// [Doruk-Aksoy] Whether a fill lists the changed sectors, sides and lines and the sides holding decals itself, from their logs: on a client, whose tics leave no scan.
bool ComputeFillListsNoted(bool scanned, bool client);

// [Doruk-Aksoy] Whether the sectors, sides and lines may change between a tic's end and its fill, so their scan is not trusted: a client's, unless its tics run on the game thread.
bool ComputeMapScanUntrusted(bool client, bool ticsThreaded);

// [Doruk-Aksoy] Whether the actors may move between a tic's end and its fill: as the map's, and on a client whose ghost mirrors are posed again at every fill.
bool ComputeActorScanUntrusted(bool client, bool ticsThreaded, bool ghosts);

// [Doruk-Aksoy] What the actor list a fill holds was made at: which level, after how many thinker list changes.
struct ActorListStamp
{
	bool made = false;
	int level = 0;
	unsigned thinkerLists = 0;
};

// [Doruk-Aksoy] Whether a fill keeps the actor list the last fill held, reading only its sector links again: one was made, on this level, and no thinker joined or left a list since, which an actor's move does not do.
bool ComputeActorListKept(const ActorListStamp &made, const ActorListStamp &now);

// [rc4l] The items the handoff compares and takes: what the tic changed, what the frames blended and what they marked seen, each once, in order, and within count.
void ComputeTakeCandidates(const std::vector<int> &changed, const std::vector<int> &blended, const std::vector<int> &seen, int count,
	std::vector<int> &out);

// [Doruk-Aksoy] Whether the handoff swaps in the actor records the tic's end took: some were taken, its actor list still holds, and the console player's camera and cheats, which visibility and the icon read, are those they were taken under.
bool ComputePreTakeUsable(bool taken, bool listed, const void *cameraThen, const void *cameraNow, int cheatsThen, int cheatsNow);

}} // namespace zx::gamecopy

#endif // ZX_PRESCAN_COMPUTE_H
