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

bool zx::netsnapshot::ComputeDetourNoted(bool bLegacySuppressed, bool bOwnTick, bool bNotedThisTic, bool bZeroTicEntry)
{
	return bLegacySuppressed && (bOwnTick == false) && (bNotedThisTic == false) && bZeroTicEntry;
}

bool zx::netsnapshot::ComputeDetourSends(bool bNoted, bool bBranched, bool bPresent, bool bInRange)
{
	return bNoted && (bBranched == false) && bPresent && bInRange;
}

bool zx::netsnapshot::ComputeDetourApplies(int evTic, bool bRanOne, int lastRanTic)
{
	return (bRanOne == false) || (evTic != lastRanTic);
}
