// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script event handlers without the engine: the events, which of them FUA sends, where a handler joins the order, and what consoleplayer means.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace zs {

// [rc4l] The events of StaticEventHandler, in the order events.zs declares their virtuals.
enum EScriptEvent : uint8_t
{
	EV_OnRegister,
	EV_OnUnregister,
	EV_OnEngineInitialize,
	EV_WorldLoaded,
	EV_WorldUnloaded,
	EV_WorldThingSpawned,
	EV_WorldThingDied,
	EV_WorldThingGround,
	EV_WorldThingRevived,
	EV_WorldThingDamaged,
	EV_WorldThingDestroyed,
	EV_WorldHitscanPreFired,
	EV_WorldRailgunPreFired,
	EV_WorldRailgunFired,
	EV_WorldHitscanFired,
	EV_WorldLinePreActivated,
	EV_WorldLineActivated,
	EV_WorldSectorDamaged,
	EV_WorldLineDamaged,
	EV_WorldLightning,
	EV_WorldTick,
	EV_RenderOverlay,
	EV_RenderUnderlay,
	EV_PlayerEntered,
	EV_PlayerSpawned,
	EV_PlayerRespawning,
	EV_PlayerRespawned,
	EV_PlayerDied,
	EV_PlayerDisconnected,
	EV_UiProcess,
	EV_InputProcess,
	EV_UiTick,
	EV_PostUiTick,
	EV_ConsoleProcess,
	EV_InterfaceProcess,
	EV_NetworkProcess,
	EV_NetworkCommandProcess,
	EV_CheckReplacement,
	EV_CheckReplacee,
	EV_NewGame,
	EV_Count
};

// [rc4l] An event's virtual and whether FUA sends it yet.
struct ScriptEventInfo
{
	const char *Name;
	bool Sent;
};

const ScriptEventInfo &ComputeScriptEvent(EScriptEvent ev);

constexpr uint64_t ComputeEventBit(EScriptEvent ev)
{
	return uint64_t(1) << ev;
}

// [rc4l] The events in a handler class's mask that FUA never sends, by name, for the load warning.
std::vector<std::string> ComputeUnsentEvents(uint64_t mask);

// [rc4l] Where a handler of the given order joins a list kept in order: after every handler of the same or a lower order, as UZDoom links it.
unsigned ComputeHandlerInsertAt(const int *orders, unsigned count, int order);

// [rc4l] What consoleplayer reads as in play code: on a server, which runs play code for every player, the lowest player in the game, else 0; elsewhere this machine's player.
int ComputeScriptConsolePlayer(const bool *ingame, int count, bool server, int consoleplayer);

} // namespace zs
