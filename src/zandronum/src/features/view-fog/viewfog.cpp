// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/view-fog/viewfog.h"
#include "features/acs-shaders/computation/acsshaders_compute.h"   // [Doruk-Aksoy] ComputeShaderRoute, the same activator and online rules
#include "features/gamecopy/level.h"   // [Doruk-Aksoy] the render copy fua_viewfog prints from while a tic may run
#include "features/handoff/effects.h"   // [Doruk-Aksoy] QueuedBesideTic
#include "features/net-session/netrole.h"

#include "actor.h"
#include "c_dispatch.h"
#include "d_player.h"
#include "doomstat.h"
#include "farchive.h"
#include "g_level.h"
#include "sv_commands.h"

#include <cstdint>
#include <memory>

namespace zx { namespace viewfog {

namespace route = zx::acsshaders;

namespace {

route::Role RoleNow()
{
	if (zx::net::IsServer()) return route::kServer;
	return zx::net::InClientMode() ? route::kClient : route::kOffline;
}

int ActivatorPlayer(AActor *activator)
{
	if (activator == NULL) return route::kActivatorNone;
	return activator->player != NULL ? int(activator->player - players) : route::kActivatorNotPlayer;
}

// [Doruk-Aksoy] Slot `slot` (-1 everyone's) sent as it stands now to every client or one.
void SendSlot(int sendTo, int slot)
{
	const FogSlot *s = ComputeFogSlot(level.fua_viewFog, slot);
	if (s == NULL) return;
	const FogWire wire = ComputeFogWire(*s, level.maptime);
	if (sendTo == route::kSendAll) SERVERCOMMANDS_FuaSetViewFog(slot != -1, wire);
	else if (sendTo >= 0) SERVERCOMMANDS_FuaSetViewFog(slot != -1, wire, sendTo, SVCF_ONLYTHISCLIENT);
}

// [Doruk-Aksoy] The render copy takes the table again only when this moves.
void Changed() { level.fua_viewFog.generation++; }

void SerializeLook(FArchive &arc, FogLook &l)
{
	arc << l.r << l.g << l.b << l.start << l.end << l.vscale << l.density;
}

void SerializeSlot(FArchive &arc, FogSlot &s)
{
	DWORD rgb = s.rgb;
	SDWORD start = s.start, end = s.end, vscale = s.vscale, fadeFrom = s.fadeFrom, fadeTics = s.fadeTics, fade = s.fade;
	SDWORD shape[7] = { s.shape.vscale, s.shape.centre, s.shape.tid, s.shape.curve, s.shape.amplitude, s.shape.scale, s.shape.speed };
	arc << s.on << s.clearing << rgb << start << end << vscale << fadeFrom << fadeTics << fade;
	SerializeLook(arc, s.from);
	SerializeLook(arc, s.to);
	for (SDWORD &v : shape) arc << v;
	if (!arc.IsLoading()) return;
	s.rgb = rgb; s.start = start; s.end = end; s.vscale = vscale; s.fadeFrom = fadeFrom; s.fadeTics = fadeTics; s.fade = fade;
	FogShape loaded;
	loaded.vscale = shape[0]; loaded.centre = shape[1]; loaded.tid = shape[2]; loaded.curve = shape[3];
	loaded.amplitude = shape[4]; loaded.scale = shape[5]; loaded.speed = shape[6];
	s.shape = loaded;
	// [Doruk-Aksoy] A broken savegame's fog loads as none rather than reaching the shaders.
	if (!ComputeFogSlotValid(s)) s = FogSlot();
}

// [Doruk-Aksoy] What the console asked, carried to the game's own time to change the level.
struct ConsoleCall
{
	int function;
	int args[6];
	int argCount;
};

void RunConsoleCall(intptr_t call, intptr_t)
{
	std::unique_ptr<ConsoleCall> c((ConsoleCall *)call);
	if (CallViewFogFunction(NULL, c->function, c->args, c->argCount) == 0) Printf("fua_viewfog: refused\n");
}

void QueueConsoleCall(ConsoleCall *call)
{
	const zx::handoff::UIEffect effect = { &RunConsoleCall, (intptr_t)call, 0 };
	if (!zx::handoff::QueuedBesideTic(effect)) effect.run(effect.a, effect.b);
}

// [Doruk-Aksoy] The tid the last missing-actor note was printed for, so it is printed once until the actor is back or the tid changes.
int g_notedTid = 0;

// [Doruk-Aksoy] Whether this map already warned of a server's reference as the centre.
bool g_refWarned = false;

} // namespace

int CallViewFogFunction(AActor *activator, int function, const int *args, int argCount)
{
	const FogCall call = ComputeFogCall(function, args, argCount);
	const route::Route r = route::ComputeShaderRoute(RoleNow(), call.activatorOnly, ActivatorPlayer(activator), consoleplayer);
	FogSlot *slot = r.apply ? ComputeFogSlot(level.fua_viewFog, r.player) : NULL;
	if (!call.ok || slot == NULL) return 0;
	if (ComputeFogRefRefused(call, RoleNow() == route::kServer))
	{
		if (!g_refWarned) Printf("fua_SetViewFogMode: an actor reference names an actor on one machine only, so a server refuses it; give the centre a TID.\n");
		g_refWarned = true;
		return 0;
	}
	if (ComputeApplyFogCall(*slot, call, level.maptime))
	{
		Changed();
		SendSlot(r.sendTo, r.player);
	}
	return 1;
}

void ApplyViewFogWire(bool own, const FogWire &wire)
{
	FogSlot *slot = ComputeFogSlot(level.fua_viewFog, own ? consoleplayer : -1);
	if (slot != NULL && ComputeApplyFogWire(*slot, wire, level.maptime)) Changed();
}

void SendViewFogTo(int player)
{
	for (int slot : ComputeJoinSlots(level.fua_viewFog, player)) SendSlot(player, slot);
}

void DropPlayerViewFog(int player) { ComputeDropFogPlayer(level.fua_viewFog, player); }

void ResetLevelViewFog()
{
	ComputeClearFogTable(level.fua_viewFog);
	g_refWarned = false;
}

void SerializeLevelViewFog(FArchive &arc)
{
	if (SaveVersion < 4580) return;
	FogTable &table = level.fua_viewFog;
	SerializeSlot(arc, table.everyone);
	for (FogSlot &s : table.players) SerializeSlot(arc, s);
	if (arc.IsLoading()) Changed();
}

AActor *ViewFogCentreActor(int player)
{
	const FogSlot *slot = ComputeDrawnSlot(level.fua_viewFog, player, level.maptime);
	if (slot == NULL || slot->shape.centre != kCentreActor) return NULL;
	const int tid = slot->shape.tid;
	FActorIterator it(tid);
	AActor *actor = tid != 0 ? it.Next() : NULL;
	if (actor != NULL)
	{
		g_notedTid = 0;
		return actor;
	}
	if (g_notedTid != tid) Printf("fua_viewfog: no actor with tid %d, so the fog is measured from the player\n", tid);
	g_notedTid = tid;
	return NULL;
}

// [Doruk-Aksoy] The render copy finds the fog's centre through this, so gamecopy never includes view-fog.
const bool g_centreInstalled = (zx::gamecopy::SetViewFogCentreSource(&ViewFogCentreActor), true);

}} // namespace zx::viewfog

using namespace zx::viewfog;

// [Doruk-Aksoy] What this machine draws: everyone's fog and the local player's own, from the render copy.
DIAG_ONLY_CCMD(fua_viewfog)
{
	const FogTable &table = zx::gamecopy::LevelViewFog();
	const double now = zx::gamecopy::Level().maptime;
	Printf("%s\n", ComputeFogStateLine("everyone's", table.everyone, now).c_str());
	const FogSlot *own = ComputeFogSlot(table, consoleplayer);
	if (own != NULL) Printf("%s\n", ComputeFogStateLine("own", *own, now).c_str());
	const FogSlot *drawn = ComputeDrawnSlot(table, consoleplayer, now);
	Printf("fua_viewfog: drawing %s\n", drawn == NULL ? "none" : drawn == own ? "own" : "everyone's");
}

DIAG_ONLY_CCMD(fua_viewfog_set)
{
	const char *words[5] = { NULL, NULL, NULL, NULL, NULL };
	const int count = argv.argc() - 1 < 5 ? argv.argc() - 1 : 5;
	for (int i = 0; i < count; i++) words[i] = argv[i + 1];
	ConsoleCall *call = new ConsoleCall{ kSetViewFog, { 0, 0, 0, 0, 0, 0 }, 6 };
	if (!ComputeConsoleSetArgs(words, count, call->args))
	{
		delete call;
		Printf("Usage: fua_viewfog_set <rgb> <start> <end> [fadeTics [fadeStyle]]\n");
		return;
	}
	QueueConsoleCall(call);
}

DIAG_ONLY_CCMD(fua_viewfog_clear)
{
	const char *words[2] = { NULL, NULL };
	const int count = argv.argc() - 1 < 2 ? argv.argc() - 1 : 2;
	for (int i = 0; i < count; i++) words[i] = argv[i + 1];
	ConsoleCall *call = new ConsoleCall{ kClearViewFog, { 0, 0, 0, 0, 0, 0 }, 3 };
	if (!ComputeConsoleClearArgs(words, count, call->args))
	{
		delete call;
		Printf("Usage: fua_viewfog_clear [fadeTics [fadeStyle]]\n");
		return;
	}
	QueueConsoleCall(call);
}
