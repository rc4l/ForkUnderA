// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Fused instructions: a pair the trials run back to back most, run as one instruction whose second half stays in place.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace zs {

struct FusedPair
{
	int First, Second, Fused;
};

// [rc4l] Gives each instruction followed by its pair's second the fused opcode, left to right on the opcodes as compiled; the second keeps its own, so a jump to it still runs it alone.
void ComputeFuseCode(std::vector<uint8_t> &ops, const FusedPair *pairs, size_t count);

// [rc4l] The instruction a fused opcode starts with, or op itself when it is none.
int ComputeUnfusedOp(int op, const FusedPair *pairs, size_t count);

} // namespace zs
