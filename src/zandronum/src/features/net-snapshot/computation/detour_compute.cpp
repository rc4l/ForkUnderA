// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: detour_compute.cpp
//
// Description: A zero-tic detour's decisions. See detour_compute.h.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/detour_compute.h"

bool zx::netsnapshot::ComputeDetourNoted(bool bLegacySuppressed, bool bNotedThisTic, bool bZeroTicEntry)
{
	return bLegacySuppressed && (bNotedThisTic == false) && bZeroTicEntry;
}

bool zx::netsnapshot::ComputeDetourSends(bool bNoted, bool bPresent, bool bInRange)
{
	return bNoted && bPresent && bInRange;
}

bool zx::netsnapshot::ComputeDetourApplies(int evTic, bool bRanOne, int lastRanTic)
{
	return (bRanOne == false) || (evTic != lastRanTic);
}

int zx::netsnapshot::ComputeDetourTic(int newestGameTic, unsigned short stamp)
{
	return newestGameTic - (int)(short)(unsigned short)((unsigned short)newestGameTic - stamp) - 1;
}

unsigned int zx::netsnapshot::ComputeDetourOwed(int clockTic, int detourTic, unsigned int maxOwed)
{
	if (clockTic <= detourTic)
		return 0;
	const unsigned int owed = (unsigned int)(clockTic - detourTic);
	return (owed < maxOwed) ? owed : maxOwed;
}
