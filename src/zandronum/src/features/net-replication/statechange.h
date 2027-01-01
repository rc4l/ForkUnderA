// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] net-replication: flags and sizes an actor's own state changed, told to clients whose copies, drawn from snapshots, run no states.

#ifndef ZX_STATECHANGE_H
#define ZX_STATECHANGE_H

#include "actor.h"
#include "features/net-snapshot/format.h"	// SNAP_FLAGWORDS

namespace zx { namespace netreplication {

// [MGOOOOOO] Around one of an actor's own state actions on a server: what it changed goes to every client at the tic's end, unless the action told them itself.
class StateChangeScope
{
	AActor *m_actor;
	StateChangeScope *m_outer;
	DWORD m_words[SNAP_FLAGWORDS];
	fixed_t m_radius, m_height;

	void Begin(AActor *actor);
	void End();
	void Told(unsigned changed);

public:
	StateChangeScope(AActor *actor, bool watched) : m_actor(NULL)
	{
		if (watched)
			Begin(actor);
	}
	~StateChangeScope()
	{
		if (m_actor != NULL)
			End();
	}
	StateChangeScope(const StateChangeScope &) = delete;
	StateChangeScope &operator=(const StateChangeScope &) = delete;

	// [MGOOOOOO] The actor's flag word (a FlagSet) or sizes (ACTORSIZE_*) have just gone to every client, so an action open around it owes them none of it.
	static void FlagsTold(const AActor *actor, int flagset);
	static void SizeTold(const AActor *actor, unsigned sizeFlags);
};

// [MGOOOOOO] The tic's changes to every client, from SendChanges.
void SendStateChanges();

}} // namespace zx::netreplication

#endif // ZX_STATECHANGE_H
