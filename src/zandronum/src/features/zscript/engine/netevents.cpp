// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script network events on the engine's side: SendNetworkEvent and the netevent command run NetworkProcess on the server at its next tic, with the sender's player, and SendInterfaceEvent reaches one player's InterfaceProcess.
#include "features/zscript/engine/netevents.h"

#include <vector>
#include "c_dispatch.h"
#include "cl_commands.h"
#include "d_player.h"
#include "doomstat.h"
#include "features/net-replication/effects.h"
#include "features/net-session/netrole.h"
#include "features/zscript/engine/events.h"

// [rc4l] DECORATE's action macro of the same name, which the engine headers bring; these natives are the VM's.
#undef DEFINE_ACTION_FUNCTION

#include "features/zscript/zscript.h"
#include "features/zscript/computation/netevent_compute.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/core/types.h"
#include "features/zscript/interface/loader.h"

namespace zs {

namespace {

// [rc4l] A client's events waiting to go out, and per sending client the newest sequence number the server took.
NetEventOutbox Outbox;
uint16_t LastSeq[MAXPLAYERS];
bool HaveSeq[MAXPLAYERS];

// [rc4l] The events NetworkProcess runs at the next tic, with their senders.
struct WaitingEvent
{
	int Player;
	NetEventCall Call;
};
std::vector<WaitingEvent> Waiting;

FConsoleEvent ConsoleEventOf(int player, const NetEventCall &call)
{
	FConsoleEvent e;
	e.Player = player;
	e.Name = call.Name.c_str();
	for (int i = 0; i < 3; i++) e.Args[i] = call.Args[i];
	e.IsManual = call.IsManual;
	return e;
}

void QueueNetworkEvent(int player, const NetEventCall &call)
{
	unsigned fromPlayer = 0;
	for (const WaitingEvent &w : Waiting) fromPlayer += w.Player == player;
	if (ComputeNetEventAdmitted(fromPlayer)) Waiting.push_back({ player, call });
}

void RunHere(EScriptEvent ev, const NetEventCall &call)
{
	FConsoleEvent e = ConsoleEventOf(-1, call);
	SendEventHere(ev, &e);
}

NetEventCall CallOf(const FString &name, int a1, int a2, int a3, bool manual)
{
	NetEventCall call;
	call.Name = name.GetChars();
	call.Args[0] = a1;
	call.Args[1] = a2;
	call.Args[2] = a3;
	call.IsManual = manual;
	return call;
}

bool CommandCall(FCommandLine &argv, NetEventCall &call)
{
	std::vector<std::string> words;
	for (int i = 1; i < argv.argc(); i++) words.push_back(argv[i]);
	call.IsManual = true;
	return ComputeEventCommand(words, call);
}

} // namespace

void SendNetworkEvent(const NetEventCall &call)
{
	if (!ScriptsLoaded()) return;
	if (zx::net::InClientMode()) Outbox.Add(call);
	else QueueNetworkEvent(zx::net::IsServer() ? -1 : consoleplayer, call);
}

void SendInterfaceEvent(int player, const NetEventCall &call)
{
	if (!ScriptsLoaded()) return;
	if (zx::net::IsServer())
	{
		zx::netreplication::SendInterfaceEvent(player, call.Name.c_str(), call.Args);
		return;
	}
	if (player == consoleplayer) RunHere(EV_InterfaceProcess, call);
}

void RunNetworkEvents()
{
	if (Waiting.empty()) return;
	std::vector<WaitingEvent> run;
	run.swap(Waiting);
	for (const WaitingEvent &w : run)
	{
		FConsoleEvent e = ConsoleEventOf(w.Player, w.Call);
		SendEventHere(EV_NetworkProcess, &e);
	}
}

void WriteNetEvents()
{
	for (const NetEventOutbox::Item &item : Outbox.TakePacket()) CLIENTCOMMANDS_FuaNetEvent(item.Seq, item.Call);
}

void ReadNetEvent(int player, BYTESTREAM_s *stream)
{
	uint16_t seq = 0;
	NetEventCall call;
	if (!ComputeReadNetEvent(*stream, seq, call)) return;
	if (player < 0 || player >= MAXPLAYERS || !ScriptsLoaded()) return;
	if (HaveSeq[player] && !ComputeNetEventFresh(LastSeq[player], seq)) return;
	HaveSeq[player] = true;
	LastSeq[player] = seq;
	QueueNetworkEvent(player, call);
}

void InterfaceEventArrived(const char *name, int a1, int a2, int a3)
{
	if (ScriptsLoaded()) RunHere(EV_InterfaceProcess, CallOf(name, a1, a2, a3, false));
}

void ForgetNetEvents(int player)
{
	if (player >= 0 && player < MAXPLAYERS) HaveSeq[player] = false;
	if (player < 0)
	{
		Outbox.Clear();
		Waiting.clear();
	}
}

// [rc4l] UZDoom's commands: event runs ConsoleProcess here, netevent sends a network event as a key bound to it does.
CCMD(event)
{
	NetEventCall call;
	if (!CommandCall(argv, call))
	{
		Printf("Usage: event <name> [arg1] [arg2] [arg3]\n");
		return;
	}
	if (ScriptsLoaded()) RunHere(EV_ConsoleProcess, call);
}

CCMD(netevent)
{
	NetEventCall call;
	if (!CommandCall(argv, call))
	{
		Printf("Usage: netevent <name> [arg1] [arg2] [arg3]\n");
		return;
	}
	SendNetworkEvent(call);
}

DEFINE_ACTION_FUNCTION(DEventHandler, SendNetworkEvent)
{
	PARAM_PROLOGUE;
	PARAM_STRING(name);
	PARAM_INT(a1);
	PARAM_INT(a2);
	PARAM_INT(a3);
	SendNetworkEvent(CallOf(name, a1, a2, a3, false));
	return 0;
}

DEFINE_ACTION_FUNCTION(DEventHandler, SendInterfaceEvent)
{
	PARAM_PROLOGUE;
	PARAM_INT(player);
	PARAM_STRING(name);
	PARAM_INT(a1);
	PARAM_INT(a2);
	PARAM_INT(a3);
	SendInterfaceEvent(player, CallOf(name, a1, a2, a3, false));
	return 0;
}

DEFINE_FIELD_X(ConsoleEvent, FConsoleEvent, Player)
DEFINE_FIELD_X(ConsoleEvent, FConsoleEvent, Name)
DEFINE_FIELD_X(ConsoleEvent, FConsoleEvent, Args)
DEFINE_FIELD_X(ConsoleEvent, FConsoleEvent, IsManual)

} // namespace zs
