// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: generation_compute.cpp
//
// Description: An id's generation's decisions. See generation_compute.h.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/generation_compute.h"

zx::netsnapshot::ESnapGeneration zx::netsnapshot::ComputeGenerationOf(unsigned int refGen,
	unsigned int heldGen, bool bHeldSeen)
{
	const int d = (int)(signed char)(unsigned char)(refGen - heldGen);
	if ((bHeldSeen == false) || (d == 0))
		return SNAPGEN_SAME;
	return (d < 0) ? SNAPGEN_GONE : SNAPGEN_PENDING;
}

bool zx::netsnapshot::ComputeOccupantChanged(bool bWasPresent, unsigned int wasGen,
	unsigned int nowGen)
{
	return bWasPresent && ((unsigned char)wasGen != (unsigned char)nowGen);
}
