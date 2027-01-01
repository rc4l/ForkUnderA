// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-replication/actorstate.h"

#include "actor.h"
#include "d_netinf.h"
#include "d_player.h"
#include "g_level.h"   // [Doruk-Aksoy] level, for SendChangedTotals
#include "network.h"
#include "a_pickups.h"   // [Doruk-Aksoy] AInventory, for SendModelData
#include "p_acs.h"   // [Kaori-Chani] APROP_Alpha, for SendFadedAlpha
#include "p_local.h"
#include "network/servercommands.h"   // [MGOOOOOO] FuaSetThingMaster, for SendHiddenFrom
#include "sv_commands.h"
#include "sv_main.h"

#include "features/net-replication/computation/actorstate_compute.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/capture.h"   // [Doruk-Aksoy] SuppressesLegacy, for SendDeathHealth
#include "features/sticky/computation/sticky_compute.h"   // [MGOOOOOO] WireStick, for SendThingStick
#include "features/attach-light/computation/attachlight_compute.h"   // [Doruk-Aksoy] UserLight, for SendUserLight
#include "features/decorate-blocks/computation/blocks_compute.h"   // [Doruk-Aksoy] FieldSend, for SendActorField

#include <vector>

namespace {
std::vector<int> g_wounded;
zx::netreplication::MapTotals g_sentTotals = { 0, 0 };
}

namespace zx { namespace netreplication {

void NoteDamaged(AActor *target)
{
	if (target == NULL || !zx::net::IsServer()) return;
	if (ComputeSendsWoundedHealth(target->player != NULL, target->health)) ComputeAddPendingHealth(g_wounded, target->NetID);
}

void SendWoundedHealth()
{
	for (int netId : g_wounded)
	{
		AActor *actor = g_ActorNetIDList.findPointerByID(netId);
		// [rc4l] One that died later in the tic sent its death instead.
		if (actor != NULL && ComputeSendsWoundedHealth(actor->player != NULL, actor->health)) SERVERCOMMANDS_SetThingHealth(actor);
	}
	g_wounded.clear();
}

void SendChangedTotals()
{
	const MapTotals now = { level.total_monsters, level.total_items };
	const TotalsSend send = ComputeTotalsSend(g_sentTotals, now);
	SendMapTotals(send.monsters, send.items, false);
	g_sentTotals = now;
}

void SendFloorClip(AActor *actor)
{
	if (actor != NULL && zx::net::IsServer()) SERVERCOMMANDS_SetThingFloorClip(actor);
}

void SendThingAngle(AActor *actor, bool evenZero)
{
	if (actor == NULL || !zx::net::IsServer())
		return;
	if (ComputeAngleNeedsExact(actor->angle))
		SERVERCOMMANDS_SetThingAngleExact(actor);
	else if (evenZero || actor->angle != 0)
		SERVERCOMMANDS_SetThingAngle(actor);
}

void SendThingProperty(AActor *actor, int property)
{
	if (actor != NULL && zx::net::IsServer()) SERVERCOMMANDS_SetThingProperty(actor, property);
}

void SendThingGravity(AActor *actor)
{
	if (actor != NULL && zx::net::IsServer()) SERVERCOMMANDS_SetThingGravity(actor);
}

void SendHiddenFrom(AActor *actor, int client)
{
	if (actor == NULL || !zx::net::IsServer() || actor->NetID == 0 || (actor->flags8 & MF8_MASTERNOSEE) == 0
		|| zx::netsnapshot::SuppressesLegacy(actor, SNAPLEGACY_ANIM))
		return;
	ServerCommands::FuaSetThingMaster command;
	command.SetActor(actor);
	command.SetMaster(actor->master);
	if (client < 0)
		command.sendCommandToClients();
	else
		command.sendCommandToClients(client, SVCF_ONLYTHISCLIENT);
}

void SendFadedAlpha(AActor *actor)
{
	if (actor == NULL || !zx::net::IsServer())
		return;
	SERVERCOMMANDS_SetThingProperty(actor, APROP_Alpha);
	zx::netsnapshot::ForgetAlphaMark(actor);
}

void SendPlayerField(AActor *actor, int field, int element, int value, const char *text, int client)
{
	if (actor == NULL || !zx::net::IsServer())
		return;
	if (client < 0)
		SERVERCOMMANDS_FuaSetPlayerField(actor, field, element, value, text);
	else
		SERVERCOMMANDS_FuaSetPlayerField(actor, field, element, value, text, ULONG(client), SVCF_ONLYTHISCLIENT);
}

void SendThingTranslation(AActor *actor)
{
	if (actor != NULL && zx::net::IsServer()) SERVERCOMMANDS_SetThingTranslation(actor);
}

void SendThingFlags(AActor *actor, int flagset)
{
	if (actor != NULL && zx::net::IsServer()) SERVERCOMMANDS_SetThingFlags(actor, static_cast<FlagSet>(flagset));
}

void SendMapTotals(bool monsters, bool items, bool secrets)
{
	if (!zx::net::IsServer())
		return;
	if (monsters) SERVERCOMMANDS_SetMapNumTotalMonsters();
	if (items) SERVERCOMMANDS_SetMapNumTotalItems();
	if (secrets) SERVERCOMMANDS_SetMapNumTotalSecrets();
}

void SendDeathHealth(AActor *actor)
{
	if (actor == NULL || !zx::net::IsServer())
		return;
	const bool suppressed = zx::netsnapshot::SuppressesLegacy(actor, SNAPLEGACY_ANIM);
	if (ComputeSendsDeathHealth(actor->player != NULL, suppressed))
		SERVERCOMMANDS_SetThingHealth(actor);
	if (ComputeSendsDeathKillCount(actor->player != NULL, suppressed, actor->CountsAsKill()))
		SERVERCOMMANDS_SetMapNumKilledMonsters();
}

void SendThingFrame(AActor *actor, FState *state, bool callFunction)
{
	if (actor != NULL && state != NULL && zx::net::IsServer()) SERVERCOMMANDS_SetThingFrame(actor, state, MAXPLAYERS, 0, callFunction);
}

void SendDestroyedThing(AActor *actor)
{
	if (actor != NULL && zx::net::IsServer()) SERVERCOMMANDS_DestroyThing(actor);
}

void SendThingTid(AActor *actor)
{
	if (actor != NULL && zx::net::IsServer()) SERVERCOMMANDS_SetThingTID(actor);
}

void SendThingStringProperty(AActor *actor, int property)
{
	if (actor != NULL && zx::net::IsServer()) SERVERCOMMANDS_SetThingStringProperty(actor, property);
}

void SendSpawnedThing(AActor *actor)
{
	if (actor != NULL && zx::net::IsServer())
		SERVERCOMMANDS_SpawnThing(actor);
}

void SendSpawnedMovingThing(AActor *actor)
{
	if (actor == NULL || !zx::net::IsServer())
		return;
	SERVERCOMMANDS_SpawnThing(actor);
	SERVER_SetThingNonZeroAngleAndVelocity(actor);
}

void SendSpawnedMissile(AActor *missile)
{
	if (missile != NULL && zx::net::IsServer())
		SERVERCOMMANDS_SpawnMissileExact(missile);
}

void SendBlockedStop(AActor *actor, bool wasMoving)
{
	// [Doruk-Aksoy] Whole, not trimmed: the place it stopped at is the one last sent, which a client that moved on is no longer at.
	if (actor != NULL && zx::net::IsServer() && ComputeSendsBlockedStop(actor->player != NULL, wasMoving))
		SERVERCOMMANDS_MoveThingExactWhole(actor, CM_X | CM_Y | CM_VELX | CM_VELY);
}

void SendThingBurrow(AActor *actor, int client)
{
	// [Kaori-Chani] Not at level 3, where a client holds the missile only as a mirror.
	if (actor == NULL || !zx::net::IsServer()
		|| zx::netsnapshot::SuppressesLegacy(actor, SNAPLEGACY_EXISTENCE))
		return;
	const zx::burrow::WireRun run = zx::burrow::ComputeRunToWire(actor->Ext().BurrowRun);
	if (client < 0)
		SERVERCOMMANDS_FuaThingBurrow(actor, run);
	else
		SERVERCOMMANDS_FuaThingBurrow(actor, run, ULONG(client), SVCF_ONLYTHISCLIENT);
}

void SendThingStick(AActor *actor, const zx::sticky::WireStick &stick, int client)
{
	if (actor == NULL || !zx::net::IsServer())
		return;
	if (client < 0)
	{
		SERVERCOMMANDS_FuaThingStick(actor, stick);
		return;
	}
	// [MGOOOOOO] A joiner's copy was spawned in its first state, so it is shown the one the server's is in.
	SERVERCOMMANDS_FuaThingStick(actor, stick, ULONG(client), SVCF_ONLYTHISCLIENT);
	SERVERCOMMANDS_SetThingFrame(actor, actor->state, ULONG(client), SVCF_ONLYTHISCLIENT, false);
}

void SendUnstuck(AActor *actor)
{
	if (actor != NULL && zx::net::IsServer())
		SERVERCOMMANDS_MoveThingExactWhole(actor, CM_X | CM_Y | CM_Z | CM_VELX | CM_VELY | CM_VELZ);
}

void SendUserLight(AActor *actor, const zx::attachlight::UserLight &light, int client)
{
	if (actor == NULL || !zx::net::IsServer() || (actor->NetworkFlags & NETFL_CLIENTSIDEONLY))
		return;
	if (client < 0)
		SERVERCOMMANDS_FuaThingUserLight(actor, light);
	else
		SERVERCOMMANDS_FuaThingUserLight(actor, light, ULONG(client), SVCF_ONLYTHISCLIENT);
}

void SendUserLightRemoved(AActor *actor, const char *id)
{
	if (actor != NULL && zx::net::IsServer() && !(actor->NetworkFlags & NETFL_CLIENTSIDEONLY))
		SERVERCOMMANDS_FuaRemoveThingUserLight(actor, id);
}

void SendModelData(AActor *actor, const char *text, int client)
{
	if (actor == NULL || !zx::net::IsServer() || (actor->NetworkFlags & NETFL_CLIENTSIDEONLY))
		return;
	const ULONG extra = client < 0 ? MAXPLAYERS : ULONG(client);
	ServerCommandFlags flags = 0;
	if (client >= 0)
		flags = SVCF_ONLYTHISCLIENT;
	// [Doruk-Aksoy] A client spawns the items a player carries without net ids, so those go by player and class.
	AInventory *item = actor->IsKindOf(RUNTIME_CLASS(AInventory)) ? static_cast<AInventory *>(actor) : NULL;
	if (item != NULL && item->Owner != NULL && item->Owner->player != NULL)
		SERVERCOMMANDS_FuaPlayerItemModelData(ULONG(item->Owner->player - players), item->GetClass(), text, extra, flags);
	else
		SERVERCOMMANDS_FuaThingModelData(actor, text, extra, flags);
}

void SendBurrowedOut(AActor *actor)
{
	// [MGOOOOOO] Whole, as a client whose copy came out on its own may have come out a rounding apart.
	// [Kaori-Chani] Not at level 3, where no copy burrowed and the snapshot places the mirror.
	if (actor != NULL && zx::net::IsServer()
		&& !zx::netsnapshot::SuppressesLegacy(actor, SNAPLEGACY_EXISTENCE))
		SERVERCOMMANDS_MoveThingExactWhole(actor, CM_X | CM_Y | CM_Z | CM_VELX | CM_VELY | CM_VELZ);
}

void SendWalkerTurned(AActor *actor)
{
	// [Doruk-Aksoy] As every other dropped direction in P_Move's callers, so a client stops walking the old way.
	if (actor != NULL && zx::net::IsServer())
		SERVERCOMMANDS_MoveThing(actor, CM_X | CM_Y | CM_Z | CM_MOVEDIR);
}

void SendSoared(AActor *actor)
{
	// [Doruk-Aksoy] As the engine's own floating sends it.
	if (actor != NULL && zx::net::IsServer())
		SERVERCOMMANDS_MoveThingExact(actor, CM_Z | CM_VELZ);
}

void SendCorpseSlide(AActor *actor)
{
	// [Doruk-Aksoy] Whole, as the client's copy never took the push that moved it.
	if (actor != NULL && zx::net::IsServer())
		SERVERCOMMANDS_MoveThingExactWhole(actor, CM_X | CM_Y | CM_Z | CM_VELX | CM_VELY);
}

void SendThingOrigin(AActor *actor)
{
	// [Doruk-Aksoy] Whole, as a script may put it where the last send already said.
	if (actor != NULL && zx::net::IsServer())
		SERVERCOMMANDS_MoveThingExactWhole(actor, CM_X | CM_Y | CM_Z);
}

void SendMovedThing(AActor *actor, const MoveThingData &before)
{
	// [Doruk-Aksoy] A client-handled actor moves on each client by itself, as DECORATE's A_Warp always left it.
	if (actor != NULL && zx::net::IsServer() && !NETWORK_IsActorClientHandled(actor))
		SERVERCOMMANDS_MoveThingIfChanged(actor, before);
}

void SendThingSize(AActor *actor, bool radius, bool height)
{
	if (actor == NULL || !zx::net::IsServer() || NETWORK_IsActorClientHandled(actor) || !(radius || height))
		return;
	SERVERCOMMANDS_SetThingSize(actor, (radius ? ACTORSIZE_RADIUS : 0) | (height ? ACTORSIZE_HEIGHT : 0));
}

void SendAttackBox(AActor *actor, int sizeflags)
{
	// [MGOOOOOO] SERVERCOMMANDS_SetThingSize drops these bits unless the debug feed is on, so ordinary play never sends them.
	if (actor != NULL && zx::net::IsServer())
		SERVERCOMMANDS_SetThingSize(actor, sizeflags);
}

// [rc4l] Ported from zandronum@7d12f80d364050901f782f5e013f780956202611: the send P_SpawnPuff made, on its own so a rail sends its puff once the puff survived the sky.
void SendPuff(AActor *puff, AActor *source, unsigned state, int flags)
{
	// [rc4l] Theirs also returns for no source, which sent such a puff to no client at all.
	if (puff == NULL || !zx::net::IsServer()) return;
	const bool obituary = puff->GetClass()->Meta.GetMetaString(AMETA_Obituary) != NULL && (flags & PF_TEMPORARY);
	const int send = ComputePuffSend(state == STATE_SPAWN, (flags & PF_HITTHING) && puff->Ext().SeeSound != 0, puff->Ext().AttackSound != 0, obituary);
	if (send == kPuffNoNetID)
	{
		SERVERCOMMANDS_SpawnPuffNoNetID(puff, state, false);
		return;
	}
	if (send == kPuffWithNetID)
	{
		// [rc4l] Its sounds play by its net id.
		if (puff->NetID == 0)
		{
			puff->NetID = g_ActorNetIDList.getNewID();
			g_ActorNetIDList.useID(puff->NetID, puff);
		}
		SERVERCOMMANDS_SpawnPuff(puff);
		return;
	}
	// [CK] It is always sent when fired from a non-player.
	if (source == NULL || source->player == NULL)
	{
		SERVERCOMMANDS_SpawnPuff(puff);
		return;
	}
	const unsigned shooter = static_cast<unsigned>(source->player - players);
	const bool clientSide = (source->player->userinfo.GetClientFlags() & CLIENTFLAGS_CLIENTSIDEPUFFS) != 0;
	for (unsigned player = 0; player < MAXPLAYERS; player++)
	{
		if (!SERVER_IsValidClient(player)) continue;
		if (ComputeSkipsPuffFor(player == shooter, (puff->NetworkFlags & NETFL_NONETID) != 0, clientSide)) continue;
		// [BB] If the puff has a net ID, it must be spawned with one.
		SERVERCOMMANDS_SpawnPuff(puff, player, SVCF_ONLYTHISCLIENT);
	}
}

void SendActorField(AActor *actor, zx::decorateblocks::FieldSend send)
{
	using namespace zx::decorateblocks;
	if (actor == NULL || !zx::net::IsServer() || (actor->NetworkFlags & NETFL_CLIENTSIDEONLY))
		return;
	switch (send)
	{
	case kSendSpeed: SERVERCOMMANDS_SetThingProperty(actor, APROP_Speed); break;
	case kSendFriction: SERVERCOMMANDS_SetThingProperty(actor, APROP_Friction); break;
	case kSendMaxStepHeight: SERVERCOMMANDS_SetThingProperty(actor, APROP_MaxStepHeight); break;
	case kSendMaxDropOffHeight: SERVERCOMMANDS_SetThingProperty(actor, APROP_MaxDropOffHeight); break;
	case kSendThruBits: SERVERCOMMANDS_SetThingProperty(actor, APROP_FUA_ThruBits); break;
	case kSendHealth: SERVERCOMMANDS_SetThingHealth(actor); break;
	case kSendSpecial: SERVERCOMMANDS_SetThingSpecial(actor); break;
	case kSendArgs: SERVERCOMMANDS_SetThingArguments(actor); break;
	case kSendTics: SERVERCOMMANDS_SetThingTics(actor); break;
	case kSendReactionTime: SERVERCOMMANDS_SetThingReactionTime(actor); break;
	case kSendGravity: SERVERCOMMANDS_SetThingGravity(actor); break;
	case kSendFloorClip: SERVERCOMMANDS_SetThingFloorClip(actor); break;
	case kSendHeight: SERVERCOMMANDS_SetThingSize(actor, ACTORSIZE_HEIGHT); break;
	case kSendBounceFactor: SERVERCOMMANDS_SetThingProperty(actor, APROP_FUA_BounceFactor); break;
	case kSendWallBounceFactor: SERVERCOMMANDS_SetThingProperty(actor, APROP_FUA_WallBounceFactor); break;
	case kSendNone: break;
	}
}

}} // namespace zx::netreplication
