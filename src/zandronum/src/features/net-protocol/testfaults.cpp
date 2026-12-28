// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-protocol/testfaults.h"
#include "features/net-protocol/computation/commandcapture_compute.h"
#include "features/net-protocol/computation/testfaults_compute.h"

#include "c_cvars.h"
#include "c_dispatch.h"   // [Doruk-Aksoy] C_DoCommand
#include "doomdef.h"   // [rc4l] TICRATE
#include "i_system.h"   // [rc4l] I_Sleep
#include "network_enums.h"   // [rc4l] SVC_EXTENDEDCOMMAND

// [rc4l] Server commands left unsent, as "id" or "id/extended id" (fuactl netcap names them), to prove a netgame scenario fails without them.
CVAR(String, fua_debug_netdrop, "", CVAR_FUA_DEV_MODE)

// [Kaori-Chani] How many of the next received reliable packets a client throws away before
// recording them, for the tail-recovery window: a loss nothing later reveals.
CVAR(Int, fua_debug_droppackets, 0, CVAR_FUA_DEV_MODE)

// [rc4l] Tics a client takes off the server tic it reports, as a screen that far behind would, to prove unlaggedhit fails.
CVAR(Int, fua_debug_unlagged_ticoffset, 0, CVAR_FUA_DEV_MODE)

// [rc4l] A server's tick stalls this many ms once a second, so a scenario sees what a slow tick does to ping and to its clients.
CVAR(Int, fua_debug_server_stall_ms, 0, CVAR_FUA_DEV_MODE)

// [Doruk-Aksoy] The map a server changes to as the next snapshot request arrives, once, so a join lands in the gap before the new game every time.
CVAR(String, fua_debug_map_on_join, "", CVAR_FUA_DEV_MODE)

namespace zx { namespace netprotocol {

bool DroppedForTest(const unsigned char *bytes, int length)
{
	const char *spec = fua_debug_netdrop;
	if (spec == nullptr || spec[0] == '\0') return false;
	int id, ext;
	ComputeCommandIds(bytes, length, SVC_EXTENDEDCOMMAND, id, ext);
	return ComputeNetDropMatches(spec, id, ext);
}

bool DropReceivedPacketForTest()
{
	if (fua_debug_droppackets <= 0) return false;
	fua_debug_droppackets = *fua_debug_droppackets - 1;
	return true;
}

void StallServerForTest(int tic)
{
	if (const int ms = ComputeServerStallMs(tic, TICRATE, fua_debug_server_stall_ms)) I_Sleep(ms);
}

void ChangeMapForTest()
{
	const FString map = *fua_debug_map_on_join;
	if (map.IsEmpty()) return;
	fua_debug_map_on_join = "";
	FString command;
	command.Format("map %s", map.GetChars());
	C_DoCommand(command);
}

int ReportedServerTic(int held)
{
	return ComputeReportedServerTic(held, fua_debug_unlagged_ticoffset);
}

}} // namespace zx::netprotocol
