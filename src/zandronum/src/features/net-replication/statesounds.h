// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO
//
// [MGOOOOOO] net-replication: what a player's own body plays, told to the other clients, whose hidden copies of that player run no states under snapshots.

#ifndef ZX_STATESOUNDS_H
#define ZX_STATESOUNDS_H

#include <cstddef>

#include "actor.h"

class FSoundID;

namespace zx { namespace netreplication {

// [MGOOOOOO] Around one of a player's own state actions: a server tells every other client what it plays and doesn't send itself, and a client whose server does leaves another player's to that word.
class StateSoundScope
{
	AActor *m_actor;
	StateSoundScope *m_outer;
	size_t m_first;
	int m_player;

	void Begin(AActor *actor);
	void End();

public:
	explicit StateSoundScope(AActor *actor) : m_actor(NULL)
	{
		if (actor->player != NULL)
			Begin(actor);
	}
	~StateSoundScope()
	{
		if (m_actor != NULL)
			End();
	}
	StateSoundScope(const StateSoundScope &) = delete;
	StateSoundScope &operator=(const StateSoundScope &) = delete;

	// [MGOOOOOO] Whether this actor is a player's body whose own state action a server is running, told to the others.
	static bool Runs(const AActor *actor);
	// [MGOOOOOO] Whether a client leaves this actor's sound, or print, to the server, its own copy of another player having made it.
	static bool Mutes(const AActor *actor);
	// [MGOOOOOO] A sound a server played and sent to nobody, and one a send of its own named.
	static void Played(const AActor *actor, int channel, FSoundID sound, float volume, float attenuation, int pitch, bool noStop);
	static void Told(const AActor *actor, int channel, const char *sound);
};

// [MGOOOOOO] A cry a player's own movement makes and nothing else sends (*dive, *surface, *gasp): played here, though not again for each tic a client replays, and, by a server that sends snapshots, told to every other client.
void PlayPlayerCry(AActor *actor, int channel, const char *sound);

}} // namespace zx::netreplication

#endif // ZX_STATESOUNDS_H
