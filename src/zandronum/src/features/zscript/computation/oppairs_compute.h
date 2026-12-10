// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The instruction pairs the interpreter ran most, from its 256 by 256 table of counts, which pick the pairs worth fusing.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace zs {

struct OpPairCount
{
	int First, Second;
	uint64_t Count;
};

// [rc4l] The n pairs run most, most first and ties in opcode order, every pair run when n is 0.
std::vector<OpPairCount> ComputeTopPairs(const uint64_t *counts, size_t n);

} // namespace zs
