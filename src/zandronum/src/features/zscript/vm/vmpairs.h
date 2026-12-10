// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which instruction pairs the interpreter runs one after the other, counted in diagnostics builds for fua_zs_pairs, and the ones it runs fused.
#pragma once
#include <cstddef>
#include <cstdint>

namespace zs {

union VMOP;

// [rc4l] Whether the interpreter counts its pairs, which fua_zs_countpairs sets.
extern bool PairCounting;

// [rc4l] Counts the instruction at pc with the one run before it on this thread when that one was its neighbour, so only pairs run back to back count.
void CountPair(const VMOP *pc);

// [rc4l] The counts, 256 by 256 with the first instruction's opcode major.
const uint64_t *PairCounts();

// [rc4l] Forgets the counts.
void ClearPairs();

// [rc4l] Gives a compiled function's pairs the trials run most their fused opcodes (Fused in vmpairs.cpp).
void FuseCode(VMOP *code, size_t size);

// [rc4l] The instruction a fused opcode starts with, or op itself when it is none.
int UnfusedOp(int op);

// [rc4l] An opcode's name as vmops.h spells it, "ADDF_RR", or "" for a number that is none.
const char *OpcodeName(int op);

} // namespace zs
