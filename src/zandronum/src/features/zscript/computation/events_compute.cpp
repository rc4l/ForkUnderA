// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/events_compute.h"

namespace zs {

namespace {

// [rc4l] In EScriptEvent's order; the interface, console and network events come with the phases that bring their callers.
const ScriptEventInfo Events[EV_Count] = {
	{ "OnRegister", true },
	{ "OnUnregister", true },
	{ "OnEngineInitialize", true },
	{ "WorldLoaded", true },
	{ "WorldUnloaded", true },
	{ "WorldThingSpawned", true },
	{ "WorldThingDied", true },
	{ "WorldThingGround", false },
	{ "WorldThingRevived", true },
	{ "WorldThingDamaged", true },
	{ "WorldThingDestroyed", true },
	{ "WorldHitscanPreFired", false },
	{ "WorldRailgunPreFired", false },
	{ "WorldRailgunFired", false },
	{ "WorldHitscanFired", false },
	{ "WorldLinePreActivated", true },
	{ "WorldLineActivated", true },
	{ "WorldSectorDamaged", false },
	{ "WorldLineDamaged", false },
	{ "WorldLightning", true },
	{ "WorldTick", true },
	{ "RenderOverlay", false },
	{ "RenderUnderlay", false },
	{ "PlayerEntered", true },
	{ "PlayerSpawned", true },
	{ "PlayerRespawning", false },
	{ "PlayerRespawned", true },
	{ "PlayerDied", true },
	{ "PlayerDisconnected", true },
	{ "UiProcess", false },
	{ "InputProcess", false },
	{ "UiTick", false },
	{ "PostUiTick", false },
	{ "ConsoleProcess", false },
	{ "InterfaceProcess", false },
	{ "NetworkProcess", false },
	{ "NetworkCommandProcess", false },
	{ "CheckReplacement", true },
	{ "CheckReplacee", true },
	{ "NewGame", true },
};

} // namespace

const ScriptEventInfo &ComputeScriptEvent(EScriptEvent ev)
{
	return Events[ev];
}

std::vector<std::string> ComputeUnsentEvents(uint64_t mask)
{
	std::vector<std::string> out;
	for (int ev = 0; ev < EV_Count; ev++)
	{
		if ((mask & ComputeEventBit(EScriptEvent(ev))) != 0 && !Events[ev].Sent) out.push_back(Events[ev].Name);
	}
	return out;
}

unsigned ComputeHandlerInsertAt(const int *orders, unsigned count, int order)
{
	unsigned at = 0;
	while (at < count && orders[at] <= order) at++;
	return at;
}

int ComputeScriptConsolePlayer(const bool *ingame, int count, bool server, int consoleplayer)
{
	if (!server) return consoleplayer;
	for (int i = 0; i < count; i++)
	{
		if (ingame[i]) return i;
	}
	return 0;
}

} // namespace zs
