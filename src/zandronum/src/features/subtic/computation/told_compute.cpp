// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/subtic/computation/told_compute.h"

namespace zx { namespace subtic {

uint32_t ComputePhaseBits(uint8_t phase)
{
	if (phase == PHASE_All)
		return kAllPhaseBits;
	return phase < PHASE_Count ? 1u << phase : 0u;
}

uint32_t ComputeFrameSetAfter(uint32_t frameSet, uint8_t phase, bool scripted)
{
	const uint32_t bits = ComputePhaseBits(phase);
	return scripted ? frameSet & ~bits : frameSet | bits;
}

uint32_t ComputeToldAfterOwnSet(uint32_t told, uint8_t phase)
{
	return told & ~ComputePhaseBits(phase);
}

bool ComputeTakeTold(int32_t own[PHASE_Count], uint32_t &told, uint32_t ownFrame, const TimingTold &block, int32_t neutral)
{
	bool any = false;
	for (int p = 0; p < PHASE_Count; p++)
	{
		const uint32_t bit = 1u << p;
		if ((block.set & bit) != 0 && block.values != nullptr)
		{
			if ((block.frame & ownFrame & bit) == 0)
			{
				own[p] = block.values[p];
				told |= bit;
			}
		}
		else if ((told & bit) != 0)
		{
			own[p] = neutral;
			told &= ~bit;
		}
		any |= own[p] != neutral;
	}
	return any;
}

}} // namespace zx::subtic
