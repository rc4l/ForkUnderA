// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-client/netclient.h"
#include "features/net-client/computation/displayplayer_compute.h"

namespace {
unsigned g_parsed = 0;
zx::netclient::DisplayPlayerRepeat g_display;
}

namespace zx { namespace netclient {

void NoteParsedPacket() { g_parsed++; }
unsigned ParsedPackets() { return g_parsed; }
void DisplayPlayerSent(int player) { g_display.Sent(player); }
bool DisplayPlayerDue(int viewing) { return g_display.Due(viewing); }

}} // namespace zx::netclient
