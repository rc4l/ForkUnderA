// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "thrubits_compute.h"

namespace zx { namespace thrubits {

bool ComputeThruBitsPass(uint32_t moverBits, uint32_t moverFlags8, uint32_t otherBits, uint32_t otherFlags8)
{
	return (moverBits & otherBits) != 0 && ((moverFlags8 | otherFlags8) & kAllowThruBits) != 0;
}

PuffThru ComputePuffThru(uint32_t flags2, uint32_t flags6, uint32_t flags7, uint32_t flags8, uint32_t thruBits)
{
	if (!(flags7 & kAllowThruFlags))
		return PuffThru{ false, false, false, false, 0 };
	return PuffThru{ (flags2 & kThruActors) != 0, (flags6 & kThruSpecies) != 0, (flags2 & kThruGhost) != 0, (flags8 & kAllowThruBits) != 0, thruBits };
}

}} // namespace zx::thrubits
