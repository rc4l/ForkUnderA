// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-replication/effects.h"
#include "features/net-replication/actorstate.h"	// [MGOOOOOO] SendFadedAlpha, SendThingProperty
#include "features/net-session/netrole.h"
#include "features/acs-parity/computation/acsparity_compute.h"
#include "features/decorate-uzdoom/computation/actionparams_compute.h"	// [Doruk-Aksoy] ComputeSetsMugShot
#include "features/telemetry/telemetry.h"

#include "d_player.h"
#include "doomstat.h"
#include "p_acs.h"	// [MGOOOOOO] APROP_RenderStyle
#include "sv_commands.h"
#include "sv_main.h"
#include "s_sound.h"

namespace zx { namespace netreplication {

namespace {

// [Doruk-Aksoy] How many particles each client got in the tic gametic was then.
int g_sent[MAXPLAYERS];
int g_sentTic = -1;

// [Doruk-Aksoy] Whether a server sends a networked actor's own state to its clients.
bool SendsActor(const AActor *actor)
{
	return actor != NULL && zx::net::IsServer() && !(actor->NetworkFlags & NETFL_CLIENTSIDEONLY);
}

} // namespace

void PlayLocalSound(AActor *viewed, int channel, FSoundID sound, float volume, int pitch, float startTime)
{
	if (viewed == NULL)
		return;
	if (!zx::net::IsServer())
	{
		if (viewed->CheckLocalView(consoleplayer))
			S_Sound(channel, sound, volume, ATTN_NONE, false, pitch, startTime);
		return;
	}
	for (ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++)
	{
		if (SERVER_IsValidClient(ulIdx) && viewed->CheckLocalView(ulIdx))
			SERVERCOMMANDS_Sound(channel, S_GetName(sound), volume, ATTN_NONE, ulIdx, SVCF_ONLYTHISCLIENT, pitch, startTime);
	}
}

void SendMugShotState(AActor *viewer, const char *name, bool needsLocalView)
{
	if (!zx::net::IsServer())
		return;
	for (ULONG ulIdx = 0; ulIdx < MAXPLAYERS; ulIdx++)
	{
		if (SERVER_IsValidClient(ulIdx) && ComputeSetsMugShot(needsLocalView, viewer != NULL && viewer->CheckLocalView(ulIdx)))
			SERVERCOMMANDS_SetMugShotState(name, ulIdx, SVCF_ONLYTHISCLIENT);
	}
}

void SendCopiedLook(AActor *actor, bool ontoCaller)
{
	if (!SendsActor(actor))
		return;
	if (ontoCaller)
		SERVERCOMMANDS_SetThingFrame(actor, actor->state, MAXPLAYERS, 0, false);
	SERVERCOMMANDS_SetThingSpriteFrame(actor);
}

void SendTakenLook(AActor *actor, bool picture, bool alpha, bool style, bool roll)
{
	if (!SendsActor(actor))
		return;
	if (picture)
		SERVERCOMMANDS_SetThingSpriteFrame(actor);
	if (alpha)
		SendFadedAlpha(actor);
	if (style)
		SendThingProperty(actor, APROP_RenderStyle);
	if (roll)
		SERVERCOMMANDS_SetThingSpriteOrientation(actor, SPRITEORIENT_ROLL);
}

void SendSpriteOffset(AActor *actor)
{
	if (SendsActor(actor))
		SERVERCOMMANDS_SetThingSpriteOrientation(actor, SPRITEORIENT_OFFSET);
}

void SendSpriteAngles(AActor *actor)
{
	if (SendsActor(actor))
		SERVERCOMMANDS_SetThingSpriteOrientation(actor, SPRITEORIENT_SPRITEANGLES);
}

void SendVisibleRotation(AActor *actor)
{
	if (SendsActor(actor))
		SERVERCOMMANDS_SetThingSpriteOrientation(actor, SPRITEORIENT_VISIBLEROTATION);
}

void SendViewAngles(AActor *actor, bool ownerRan)
{
	if (!SendsActor(actor))
		return;
	if (ownerRan && actor->player != NULL)
		SERVERCOMMANDS_SetThingViewAngles(actor, ULONG(actor->player - players), SVCF_SKIPTHISCLIENT);
	else
		SERVERCOMMANDS_SetThingViewAngles(actor);
}

void SendSoundVolume(AActor *actor, int channel, float volume)
{
	if (actor == NULL || !zx::net::IsServer())
		return;
	SERVER_SetLoopingVolume(actor, channel, volume);
	SERVERCOMMANDS_FuaSoundVolume(actor, channel, volume);
}

void SendSoundPitch(AActor *actor, int channel, int pitch)
{
	if (actor == NULL || !zx::net::IsServer())
		return;
	SERVER_SetLoopingPitch(actor, channel, pitch);
	SERVERCOMMANDS_FuaSoundPitch(actor, channel, pitch);
}

void SendSoundAt(AActor *actor, int channel, FSoundID sound, float volume, float attenuation, int pitch, float startTime, bool ifNotPlaying)
{
	if (actor == NULL || !zx::net::IsServer())
		return;
	SERVERCOMMANDS_FuaSoundActorAt(actor, channel, S_GetName(sound), volume, attenuation, pitch, startTime, ifNotPlaying);
}

void SendPolyobjSoundStop(int polyNum)
{
	if (zx::net::IsServer())
		SERVERCOMMANDS_StopPolyobjSound(polyNum);
}

void SendLineMapped(int line)
{
	if (zx::net::IsServer())
		SERVERCOMMANDS_SetLineMapped(line);
}

void SendParticle(const acsparity::ParticleSpawn &particle)
{
	if (!zx::net::IsServer())
		return;
	if (g_sentTic != gametic)
	{
		g_sentTic = gametic;
		for (int &n : g_sent) n = 0;
	}
	const double px = particle.pos[0] / 65536.0, py = particle.pos[1] / 65536.0, pz = particle.pos[2] / 65536.0;
	for (unsigned player = 0; player < MAXPLAYERS; player++)
	{
		if (!SERVER_IsValidClient(player)) continue;
		const AActor *view = players[player].camera != NULL ? players[player].camera : players[player].mo;
		if (view == NULL) continue;
		const double dx = view->x.Raw() / 65536.0 - px, dy = view->y.Raw() / 65536.0 - py, dz = view->z.Raw() / 65536.0 - pz;
		if (!acsparity::ComputeSendsParticle(dx, dy, dz, g_sent[player]))
		{
			ZX_COUNT("net/particles_unsent", "particles", 1);
			continue;
		}
		g_sent[player]++;
		SERVERCOMMANDS_SpawnParticle(particle, player, SVCF_ONLYTHISCLIENT);
	}
}

}} // namespace zx::netreplication
