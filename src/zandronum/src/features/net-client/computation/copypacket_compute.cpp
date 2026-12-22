// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-client/computation/copypacket_compute.h"
#include "network_enums.h"

namespace zx { namespace netclient {

namespace {

// [Doruk-Aksoy] Each of these only reaches the sound system, a ping's answer, or the loops net-snapshot keeps for a mirror still to enter.
bool SoundOnly(int command)
{
	switch (command)
	{
	case SVC_PING:
	case SVC_SOUND:
	case SVC_SOUNDACTOR:
	case SVC_SOUNDACTORIFNOTPLAYING:
	case SVC_SOUNDPOINT:
	case SVC_ANNOUNCERSOUND:
		return true;
	default:
		return false;
	}
}

bool SoundOnlyExtended(int command)
{
	switch (command)
	{
	case SVC2_SOUNDSECTOR:
	case SVC2_STOPSOUND:
	case SVC2_STOPORIGINLESSSOUND:
	case SVC2_SNAPSOUNDTABLE:
	case SVC2_SNAPSOUND:
	case SVC2_FUASOUNDVOLUME:
	case SVC2_FUASOUNDPITCH:
	case SVC2_FUASOUNDACTORAT:
		return true;
	default:
		return false;
	}
}

} // namespace

bool ComputeCommandChangesCopy(int command, const unsigned char *next, const unsigned char *end)
{
	if (command != SVC_EXTENDEDCOMMAND) return !SoundOnly(command);
	// [Doruk-Aksoy] An extended command cut off before its own byte is not known to be a sound.
	return next == nullptr || next >= end || !SoundOnlyExtended(*next);
}

}} // namespace zx::netclient
