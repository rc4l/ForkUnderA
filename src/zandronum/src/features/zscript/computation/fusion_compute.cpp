// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
#include "features/zscript/computation/fusion_compute.h"

namespace zs {

void ComputeFuseCode(std::vector<uint8_t> &ops, const FusedPair *pairs, size_t count)
{
	for (size_t i = 0; i + 1 < ops.size(); i++)
	{
		for (size_t p = 0; p < count; p++)
		{
			if (ops[i] == pairs[p].First && ops[i + 1] == pairs[p].Second)
			{
				ops[i] = uint8_t(pairs[p].Fused);
				break;
			}
		}
	}
}

int ComputeUnfusedOp(int op, const FusedPair *pairs, size_t count)
{
	for (size_t p = 0; p < count; p++)
	{
		if (pairs[p].Fused == op) return pairs[p].First;
	}
	return op;
}

} // namespace zs
