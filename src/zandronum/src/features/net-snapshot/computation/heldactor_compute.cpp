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

bool ComputeHoldOwesState(unsigned short edge, unsigned short toldAt)
{
	if (edge == 0)
		return false;
	return toldAt == 0 || (short)(unsigned short)(edge - toldAt) > 0;
}

unsigned short ComputeHoldEdge(unsigned int frame)
{
	const unsigned short low = (unsigned short)(frame & 0xFFFF);
	return low != 0 ? low : 1;
}

int ComputeUnheldAge(int age, int heldTics, bool held)
{
	return held || age < heldTics ? 0 : age - heldTics;
}

int ComputeReleasedRun(int mirrorLeaves, int recordLeaves)
{
	return mirrorLeaves < 0 || recordLeaves < 0 || mirrorLeaves < recordLeaves ? -1 : mirrorLeaves - recordLeaves;
}

}} // namespace zx::netsnapshot
