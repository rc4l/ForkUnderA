// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The pair counts fua_zs_pairs prints, and the pairs they picked to run fused.
#include "features/zscript/vm/vmpairs.h"
#include "features/zscript/vm/vmintern.h"
#include "features/zscript/computation/fusion_compute.h"
#include <algorithm>
#include <iterator>

namespace zs {

bool PairCounting = false;

namespace {

uint64_t Counts[256 * 256];
// [rc4l] The last instruction run on this thread and its opcode, kept so freed code is never read.
thread_local const VMOP *Last = nullptr;
thread_local int LastOp = 0;

const char *const Names[] =
{
#define xx(op, name, mode, alt, kreg, ktype) #op,
#include "features/zscript/vm/vmops.h"
};

// [rc4l] The pairs fua_zs_pairs counted most on the trials (scenarios/zscriptpairs.mjs): a call's arguments, and an int or double field read for a compound assignment and an int one stored after an increment.
const FusedPair Fused[] =
{
	{ OP_PARAM, OP_PARAM, OP_PARAM_PARAM },
	{ OP_PARAM, OP_CALL_K, OP_PARAM_CALL_K },
	{ OP_ADDA_RK, OP_LW, OP_ADDA_RK_LW },
	{ OP_ADDA_RK, OP_LDP, OP_ADDA_RK_LDP },
	{ OP_ADDI, OP_SW, OP_ADDI_SW },
};

} // namespace

void FuseCode(VMOP *code, size_t size)
{
	std::vector<uint8_t> ops(size);
	for (size_t i = 0; i < size; i++) ops[i] = code[i].op;
	ComputeFuseCode(ops, Fused, std::size(Fused));
	for (size_t i = 0; i < size; i++) code[i].op = ops[i];
}

int UnfusedOp(int op)
{
	return ComputeUnfusedOp(op, Fused, std::size(Fused));
}

void CountPair(const VMOP *pc)
{
	if (Last != nullptr && pc == Last + 1) Counts[LastOp * 256 + pc->op]++;
	Last = pc;
	LastOp = pc->op;
}

const uint64_t *PairCounts()
{
	return Counts;
}

void ClearPairs()
{
	std::fill(std::begin(Counts), std::end(Counts), 0);
	Last = nullptr;
}

const char *OpcodeName(int op)
{
	return op >= 0 && op < NUM_OPS ? Names[op] : "";
}

} // namespace zs
