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
