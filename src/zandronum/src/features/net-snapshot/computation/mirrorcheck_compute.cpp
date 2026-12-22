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

bool zx::netsnapshot::ComputeMirrorTakesJump(bool bMirror, bool bChainLands)
{
	return (bMirror == false) || bChainLands;
}
