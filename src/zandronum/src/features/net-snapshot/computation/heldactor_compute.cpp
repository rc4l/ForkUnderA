// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/heldactor_compute.h"

namespace zx { namespace netsnapshot {

int ComputeMirrorHoldTics(int recordTics, int stateTics)
{
	if (stateTics < 0)
		return -1;
	return recordTics > 0 ? recordTics : 1;
}

unsigned short ComputeHoldEdge(unsigned short edge, bool sameActor, bool wasHeld, bool held)
{
	return sameActor && wasHeld != held ? (unsigned short)(edge + 1) : edge;
}

bool ComputeHoldOwesState(unsigned short edge, unsigned short told)
{
	return edge != told;
}

bool ComputeMirrorHeld(bool flagged, bool died, int diedTic, int flagsTic)
{
	return flagged && !(died && diedTic > flagsTic);
}

bool ComputeHeldRunsLast(int end, int told, bool removalTold, int unheard)
{
	return end <= told && (removalTold || end <= unheard);
}

int ComputeUnheldAge(int age, int heldTics, bool held)
{
	return held || age < heldTics ? 0 : age - heldTics;
}

bool ComputeHeldStateRan(bool newMirror, bool ran, int spawnAge, int owed)
{
	return newMirror && (ran || spawnAge <= 0 || spawnAge > owed);
}

int ComputeReleasedRun(int mirrorLeaves, int recordLeaves)
{
	return mirrorLeaves < 0 || recordLeaves < 0 || mirrorLeaves < recordLeaves ? -1 : mirrorLeaves - recordLeaves;
}

int ComputeLappedStay(int mirrorLeaves, int recordLeaves, int clock)
{
	return mirrorLeaves < 0 || recordLeaves <= clock || mirrorLeaves >= recordLeaves ? -1 : recordLeaves - clock;
}

}} // namespace zx::netsnapshot
