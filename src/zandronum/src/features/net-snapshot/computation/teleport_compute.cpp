// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: teleport_compute.cpp
//
// Description: A move the server makes in a tic. See teleport_compute.h.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/teleport_compute.h"

bool zx::netsnapshot::ComputeTeleportSends(bool bScripted, bool bMovedBefore, int lastMoveTic,
	int tic)
{
	if (bScripted == false)
		return true;
	return (bMovedBefore == false) || ((tic - lastMoveTic) > SNAP_TELEPORT_SERIES_TICS);
}

bool zx::netsnapshot::ComputeTeleportGoesTo(bool bPlayer, double units, int cullUnits)
{
	return bPlayer || ((int)units <= cullUnits);
}

bool zx::netsnapshot::ComputeTeleportReached(bool bHave, int teleportTic, int posTic)
{
	return bHave && (posTic >= teleportTic);
}

bool zx::netsnapshot::ComputeTeleportSplits(bool bHave, int teleportTic, int oldPosTic,
	int newPosTic)
{
	return bHave && (oldPosTic < teleportTic) && (newPosTic >= teleportTic);
}
