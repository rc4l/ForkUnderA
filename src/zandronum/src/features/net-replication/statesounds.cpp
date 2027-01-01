// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/net-replication/statesounds.h"

#include "cl_main.h"	// CLIENT_PREDICT_IsPredicting
#include "d_player.h"
#include "s_sound.h"
#include "sv_commands.h"
#include "sv_main.h"
#include "features/net-replication/computation/statesounds_compute.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/capture.h"	// g_bSnapDetourWatch, ServerPlaysPlayerStates

namespace zx { namespace netreplication {

namespace {
// [MGOOOOOO] The innermost action open, and the sounds of all of them, each action's own from its m_first on.
StateSoundScope *g_inner = NULL;
std::vector<StateSound> g_sounds;
}

void StateSoundScope::Begin(AActor *actor)
{
	const bool told = g_bSnapDetourWatch ? actor->NetID != 0 : netsnapshot::ServerPlaysPlayerStates(actor);
	// [MGOOOOOO] A voodoo doll is no player's body, and each client's own copy of one runs its states.
	if (!told || actor->player->mo != actor)
		return;
	m_actor = actor;
	m_outer = g_inner;
	g_inner = this;
	m_first = g_sounds.size();
	m_player = int(actor->player - players);
}

void StateSoundScope::End()
{
	g_inner = m_outer;
	for (size_t i = m_first; i < g_sounds.size(); ++i)
	{
		const StateSound sound = g_sounds[i];
		if (!ComputeStateSoundOwed(sound))
			continue;
		// [MGOOOOOO] A joiner is sent a loop from the record, as BroadcastActorSound leaves it one.
		if (sound.channel & CHAN_LOOP)
			SERVER_UpdateLoopingChannels(m_actor, sound.channel, FSoundID(sound.soundId), sound.volume, sound.attenuation, false, sound.pitch);
		SERVERCOMMANDS_SoundActor(m_actor, sound.channel, S_GetName(FSoundID(sound.soundId)), sound.volume, sound.attenuation, ULONG(m_player), SVCF_SKIPTHISCLIENT,
			sound.noStop, sound.pitch);
	}
	g_sounds.resize(m_first);
}

bool StateSoundScope::Runs(const AActor *actor)
{
	return g_inner != NULL && g_inner->m_actor == actor && g_bSnapDetourWatch;
}

bool StateSoundScope::Mutes(const AActor *actor)
{
	return g_inner != NULL && g_inner->m_actor == actor && !g_bSnapDetourWatch;
}

void StateSoundScope::Played(const AActor *actor, int channel, FSoundID sound, float volume, float attenuation, int pitch, bool noStop)
{
	if (g_inner != NULL && g_inner->m_actor == actor)
		ComputeNoteStateSound(g_sounds, g_inner->m_first, { channel, int(sound), volume, attenuation, pitch, noStop, false, false });
}

void StateSoundScope::Told(const AActor *actor, int channel, const char *sound)
{
	if (g_inner != NULL && g_inner->m_actor == actor)
		ComputeNoteStateSoundTold(g_sounds, g_inner->m_first, channel, int(FSoundID(sound)));
}

void PlayPlayerCry(AActor *actor, int channel, const char *sound)
{
	// [MGOOOOOO] A client's own tic comes after the ones it replays and sees the same change, as each starts from the water level it began with.
	// [MGOOOOOO] Nor the watched player's body, which a client moves itself but whose cries the server tells it.
	const bool body = actor->player != NULL && actor->player->mo == actor;
	if (CLIENT_PREDICT_IsPredicting() || (body && netsnapshot::ServerPlaysPlayerStates(actor)))
		return;
	S_Sound(actor, channel, sound, 1, ATTN_NORM);
	if (g_bSnapDetourWatch && body)
		SERVERCOMMANDS_SoundActor(actor, channel, sound, 1, ATTN_NORM, ULONG(actor->player - players), SVCF_SKIPTHISCLIENT);
}

}} // namespace zx::netreplication
