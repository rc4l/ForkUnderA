// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-client/netclient.h"
#include "features/net-client/computation/parseclock_compute.h"

#include "i_system.h"   // [Doruk-Aksoy] I_MSTime

#include <atomic>

namespace {
std::atomic<unsigned> g_parsed(0);   // [Doruk-Aksoy] read by the tic's end scan on the game thread too
std::atomic<unsigned> g_mapWrites(0);   // [Doruk-Aksoy] noted by a parse or a linked sector's write, read by the scan on the game thread
bool g_fromSocket = false;      // [Doruk-Aksoy] whether a datagram off the socket is being parsed
unsigned g_arrivalMS = 0;       // [Doruk-Aksoy] and when it arrived
}

namespace zx { namespace netclient {

void NoteParsedPacket() { g_parsed.fetch_add(1, std::memory_order_relaxed); }
unsigned ParsedPackets() { return g_parsed.load(std::memory_order_relaxed); }
void NoteMapWrite() { g_mapWrites.fetch_add(1, std::memory_order_relaxed); }
unsigned MapWrites() { return g_mapWrites.load(std::memory_order_relaxed); }

SocketParseScope::SocketParseScope(unsigned arrivalMS)
{
	g_fromSocket = true;
	g_arrivalMS = arrivalMS;
}

SocketParseScope::~SocketParseScope() { g_fromSocket = false; }

unsigned ParseClockMS() { return ComputeParseClockMS(g_fromSocket, g_arrivalMS, I_MSTime()); }

}} // namespace zx::netclient
