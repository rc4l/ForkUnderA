// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Whether an ACS script is cosmetic, so an FUA_EFFECT record may run it: it finishes at once and touches nothing but its own variables and its activator's state.
#ifndef ZX_ACSSCAN_COMPUTE_H
#define ZX_ACSSCAN_COMPUTE_H

#include <cstddef>
#include <cstdint>

namespace zx { namespace effects {

// [Doruk-Aksoy] The p-codes a cosmetic script may hold, and those that make it wait, as p_acs.h numbers them (effects.cpp checks each).
enum AcsOp
{
	kAcsNop = 0, kAcsTerminate = 1, kAcsSuspend = 2, kAcsPushNumber = 3,
	kAcsAdd = 14, kAcsSubtract = 15, kAcsMultiply = 16, kAcsDivide = 17, kAcsModulus = 18,
	kAcsEq = 19, kAcsNe = 20, kAcsLt = 21, kAcsGt = 22, kAcsLe = 23, kAcsGe = 24,
	kAcsAssignScriptVar = 25, kAcsPushScriptVar = 28, kAcsAddScriptVar = 31, kAcsSubScriptVar = 34,
	kAcsMulScriptVar = 37, kAcsDivScriptVar = 40, kAcsModScriptVar = 43, kAcsIncScriptVar = 46, kAcsDecScriptVar = 49,
	kAcsGoto = 52, kAcsIfGoto = 53, kAcsDrop = 54, kAcsDelay = 55, kAcsDelayDirect = 56, kAcsRestart = 69,
	kAcsAndLogical = 70, kAcsOrLogical = 71, kAcsAndBitwise = 72, kAcsOrBitwise = 73, kAcsEorBitwise = 74,
	kAcsNegateLogical = 75, kAcsLShift = 76, kAcsRShift = 77, kAcsUnaryMinus = 78, kAcsIfNotGoto = 79,
	kAcsCaseGoto = 84, kAcsFixedMul = 136, kAcsFixedDiv = 137, kAcsPushByte = 167, kAcsPushBytes = 175,
	kAcsPush2Bytes = 176, kAcsPush3Bytes = 177, kAcsPush4Bytes = 178, kAcsPush5Bytes = 179,
	kAcsDup = 216, kAcsSwap = 217, kAcsTagString = 225, kAcsGetCVar = 255, kAcsCaseGotoSorted = 256,
	kAcsNegateBinary = 330, kAcsSetActorState = 334,
};

// [Doruk-Aksoy] Why a script is not cosmetic: it waits, holds a p-code outside the list, sets another actor's state, runs past its module, or branches past what a scan follows.
enum class ScriptFault { None, Waits, Op, OtherActor, Bounds, Complex };

// [Doruk-Aksoy] The deepest stack, and the most different stacks at one p-code, a scan follows before it calls the script complex.
const size_t kAcsScanDepth = 64, kAcsScanStates = 16;

// [Doruk-Aksoy] A scan's verdict, and the p-code at fault for Waits and Op.
struct ScriptScan { ScriptFault fault; int op; };

// [Doruk-Aksoy] Every path of the script starting at `start` in a module's `size` bytes, its p-codes one or two bytes each when `compressed` (ACSe) and four otherwise.
ScriptScan ComputeScriptScan(const uint8_t *data, size_t size, uint32_t start, bool compressed);

// [Doruk-Aksoy] The warning's reason for a fault, empty for none.
const char *ComputeScriptFaultText(ScriptFault fault);

}} // namespace zx::effects

#endif // ZX_ACSSCAN_COMPUTE_H
