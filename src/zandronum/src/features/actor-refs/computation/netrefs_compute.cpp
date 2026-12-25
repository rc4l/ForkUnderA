// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/computation/netrefs_compute.h"

namespace zx { namespace actorrefs {

int32_t ComputeNetRefValue(unsigned int netID, unsigned int generation)
{
	if (netID == 0 || netID > 0xFFFFu)
		return 0;
	return kNetRefMark | static_cast<int32_t>((generation & 0xFFu) << 16) | static_cast<int32_t>(netID);
}

unsigned int ComputeNetRefID(int32_t value)
{
	// [Doruk-Aksoy] Anything above bit 24 or below 0, refs included, names no net id.
	if (value <= 0 || (value & ~(kNetRefMark | 0xFFFFFF)) != 0)
		return 0;
	// [Doruk-Aksoy] A bare net id has no generation bits, so one with them but no mark is refused.
	if ((value & kNetRefMark) == 0 && value > 0xFFFF)
		return 0;
	return static_cast<unsigned int>(value) & 0xFFFFu;
}

int ComputeSentGroup(int32_t (*groups)[4], int &count, int capacity, const int32_t *sent)
{
	for (int g = 0; g < count; ++g)
		if (groups[g][0] == sent[0] && groups[g][1] == sent[1] && groups[g][2] == sent[2] && groups[g][3] == sent[3])
			return g;
	if (count >= capacity)
		return -1;
	for (int i = 0; i < 4; ++i)
		groups[count][i] = sent[i];
	return count++;
}

NetRefFate ComputeNetRefFate(bool haveActor, netsnapshot::ESnapGeneration generation, bool mayEnter)
{
	if (generation == netsnapshot::SNAPGEN_GONE)
		return kNetRefNone;
	if (generation == netsnapshot::SNAPGEN_SAME && haveActor)
		return kNetRefActor;
	return mayEnter ? kNetRefWaits : kNetRefNone;
}

}} // namespace zx::actorrefs
