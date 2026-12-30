// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-transport/netconditions.h"

#include "c_cvars.h"
#include "c_dispatch.h"
#include "cl_main.h"
#include "features/dev-mode/devmode.h"
#include "features/net-session/netrole.h"
#include <chrono>
#include "features/telemetry/telemetry.h"
#include <limits.h>

// [rc4l] Milliseconds added to this instance's round trip on the game's socket, for tests on loopback.
CVAR(Int, fua_net_fakeping, 0, CVAR_FUA_DEV_MODE)
// [rc4l] Percent of the packets this instance sends, and of those it receives, dropped, for tests on loopback.
CVAR(Float, fua_net_fakeloss, 0.f, CVAR_FUA_DEV_MODE)
// [rc4l] Up to this many milliseconds more each packet this instance sends or receives waits, holding up those behind it, for tests on loopback.
CVAR(Int, fua_net_fakejitter, 0, CVAR_FUA_DEV_MODE)

namespace zx { namespace nettransport {

namespace {

HeldPackets g_outbound, g_inbound;
unsigned g_dropState = 0x2545F491u;
unsigned g_jitterState = 0x9E3779B9u;

// [rc4l] A clock of its own: I_MSTime counts from a base set only once the timer is chosen, so a packet held at startup came due nine days later and every one behind it waited too.
long long ClockMs()
{
	return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// [Kaori-Chani] A condition's value now, a client's own from its connect until it is in the level,
// so the whole join runs at it.
double Value(const FBaseCVar &var, double live)
{
	const bool joining = zx::net::IsClient() && CLIENT_GetConnectionState() != CTS_ACTIVE;
	return joining ? ComputeConditionValue(zx::devmode::HeldValue(var), true, live) : live;
}

int Ping() { return (int)Value(fua_net_fakeping, fua_net_fakeping); }
float Loss() { return (float)Value(fua_net_fakeloss, fua_net_fakeloss); }
int Jitter() { return (int)Value(fua_net_fakejitter, fua_net_fakejitter); }

bool Simulating()
{
	return Ping() > 0 || Loss() > 0.f || Jitter() > 0;
}

// [rc4l] The clock packets are held against, or the end of time once the conditions are off so everything held goes.
long long Now()
{
	return Simulating() ? ClockMs() : LLONG_MAX;
}

bool Hold(HeldPackets &held, bool outbound, const unsigned char *bytes, int length, const void *address, int addressLength)
{
	if (ComputeFakeDrop(g_dropState, Loss()))
	{
		ZX_COUNT("net/fake_dropped", "packets", 1);
		return true;
	}
	ZX_COUNT("net/held", "packets", 1);
	const int delay = ComputeFakeDelayMs(Ping(), outbound)
		+ ComputeFakeJitterMs(g_jitterState, Jitter());
	ComputeHoldPacket(held, ClockMs(), delay, bytes, length,
		static_cast<const unsigned char *>(address), addressLength);
	return true;
}

}

bool ConditionsOn()
{
	return Simulating() || !g_outbound.queue.empty() || !g_inbound.queue.empty();
}

bool HoldOutbound(const unsigned char *bytes, int length, const void *address, int addressLength)
{
	// [rc4l] Still held ones go first, so a packet sent as the conditions switch off does not overtake them.
	if (!ConditionsOn()) return false;
	return Hold(g_outbound, true, bytes, length, address, addressLength);
}

bool TakeDueOutbound(HeldPacket &out)
{
	return ComputeTakeDuePacket(g_outbound, Now(), out);
}

void HoldInbound(const unsigned char *bytes, int length, const void *address, int addressLength)
{
	Hold(g_inbound, false, bytes, length, address, addressLength);
}

bool TakeDueInbound(HeldPacket &out)
{
	return ComputeTakeDuePacket(g_inbound, Now(), out);
}

}} // namespace zx::nettransport
