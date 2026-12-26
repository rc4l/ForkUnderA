// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida
//
// Description: An actor's end. See ended_compute.h.
//

#include "features/net-snapshot/computation/ended_compute.h"

bool zx::netsnapshot::ComputeEndRuns(bool bArrives, bool bRanOne, unsigned int ranGen,
	unsigned int gen)
{
	return (bArrives == false) && ((bRanOne == false) || (ranGen != gen));
}

bool zx::netsnapshot::ComputeEndHides(bool bArrives, unsigned int posAheadMS)
{
	return (bArrives == false) && (posAheadMS == 0);
}

bool zx::netsnapshot::ComputeEndKept(bool bCarried, bool bFlown, bool bDiedNow, bool bRuns)
{
	return ((bCarried == false) && bFlown) || (bDiedNow && bRuns);
}

bool zx::netsnapshot::ComputeEndDrops(unsigned int captures, unsigned int told)
{
	return (told > SNAP_END_LINGER) || (captures >= SNAP_END_HOLD);
}

unsigned char zx::netsnapshot::ComputeEndSpawnAge(int now, int spawnTic, bool bFlown, int most)
{
	const int age = now - spawnTic;
	if (age <= 0)
		return 0;
	if (age <= most)
		return (unsigned char)age;
	return bFlown ? (unsigned char)most : (unsigned char)0;
}
