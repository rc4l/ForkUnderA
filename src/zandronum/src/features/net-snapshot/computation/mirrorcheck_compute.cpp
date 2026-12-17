// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: mirrorcheck_compute.cpp
//
// Description: A mirror's range and sight checks. See mirrorcheck_compute.h.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/mirrorcheck_compute.h"

bool zx::netsnapshot::ComputeMirrorRunsAction(bool bSpawner, bool bCheck, bool bParamsSafe)
{
	return (bSpawner || bCheck) && bParamsSafe;
}

int zx::netsnapshot::ComputeMirrorJump(bool bMirror, bool bChainLands)
{
	if (bMirror == false)
		return SNAPJUMP_RUN;
	return bChainLands ? SNAPJUMP_MIRROR : SNAPJUMP_REFUSE;
}
