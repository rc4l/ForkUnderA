// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: anim_compute.cpp
//
// Description: The client's animation decisions. See anim_compute.h.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/anim_compute.h"

using namespace zx::netsnapshot;

int zx::netsnapshot::ComputeMsEarlyBudget(int ageTics, int owedTics)
{
	const int window = (SNAP_MS_BEHIND > SNAP_MS_SLACK) ? SNAP_MS_BEHIND : SNAP_MS_SLACK;
	return ageTics + window + owedTics;
}

bool zx::netsnapshot::ComputeMsAdvanceSpawns(bool recordPending, bool wireKnown, bool seeded,
	bool restsAhead, bool resyncs, bool reachable)
{
	return (recordPending == false) || (wireKnown == false) || seeded || restsAhead || resyncs
		|| reachable;
}

bool zx::netsnapshot::ComputeMsEarlySeeded(bool seed, bool fresh, unsigned int count)
{
	return (count == 0) || (seed && (fresh == false));
}

unsigned int zx::netsnapshot::ComputeShadowBucket(int gapTics)
{
	const int gapMS = (int)((double)gapTics * 28.57);
	return (gapMS < 100) ? 0 : (gapMS < 250) ? 1
		: (gapMS < 500) ? 2 : (gapMS < 1000) ? 3 : 4;
}
