// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_BLOCKS_COMPUTE_H
#define ZX_BLOCKS_COMPUTE_H

namespace zx { namespace decorateblocks {

// [Doruk-Aksoy] How a statement left its block: on to the next, out of a loop, round a loop again, out of the block with or without a value, or stopped.
enum BlockSignal
{
	kBlockNext,
	kBlockBreak,
	kBlockContinue,
	kBlockReturn,
	kBlockStop,
};

// [Doruk-Aksoy] What a loop does after its body: whether it leaves, and the signal it passes on when it does.
struct LoopStep
{
	bool leave;
	BlockSignal pass;
};

// [Doruk-Aksoy] A loop's answer to its body's signal: break leaves quietly, a return or a stop leaves and goes on out, anything else loops.
LoopStep ComputeLoopStep(BlockSignal body);

// [Doruk-Aksoy] UZDoom's load error for a break or continue `loopDepth` loops deep, nullptr inside a loop.
const char *ComputeLoopJumpError(BlockSignal jump, int loopDepth);

// [Doruk-Aksoy] Whether an if is dropped whole, its condition unrun, as UZDoom's "empty if statement" is: no statements on either side, an else-if counting as one.
bool ComputeIfDropped(unsigned thenStatements, bool hasElse, bool elseIsIf, unsigned elseStatements);

// [Doruk-Aksoy] Spends one of a block run's loop rounds, false once none are left.
bool ComputeLoopBudgetSpend(int &remaining);

// [Doruk-Aksoy] How many loop rounds one run of a block may take before it is stopped, which UZDoom has no limit on.
const int kBlockLoopBudget = 1 << 20;

// [Doruk-Aksoy] Whether a returned state is taken here: a jump a call captured was already let through by its own client gate, else as A_Jump, on the server or for a client-side actor.
bool ComputeBlockTakesJump(bool inClientMode, bool clientsideOnly, bool captured);

// [Doruk-Aksoy] What a block gave back: nothing, a state (a jump or none), or a number.
enum BlockReturn
{
	kReturnNothing,
	kReturnState,
	kReturnValue,
};

// [Doruk-Aksoy] A CustomInventory chain's result for a block, as UZDoom's CallStateChain: nothing succeeds, a state never does, a number by its truth.
bool ComputeChainResult(BlockReturn kind, bool value);

// [Doruk-Aksoy] Whether a block's returns, its run off the end counted as returning nothing, all give the same kind, as UZDoom's "Return type mismatch" demands.
bool ComputeReturnsAgree(const BlockReturn *kinds, unsigned count);

// [Doruk-Aksoy] Whether a block resolved cleanly: its statements did and no error was reported meanwhile, since an unknown name reports one yet resolves to 0.
bool ComputeBlockResolved(bool statementsResolved, int errorsBefore, int errorsAfter);

// [Doruk-Aksoy] The A_ function that writes a native field a block may not assign, or nullptr when there is none to suggest.
const char *ComputeFieldWriteHint(const char *field);

// [Doruk-Aksoy] The native fields a block may assign, each written as its A_ setter writes it.
enum NativeField
{
	kNativeFieldNone,
	kNativeFieldAngle,
	kNativeFieldPitch,
	kNativeFieldRoll,
	kNativeFieldAlpha,
	kNativeFieldScaleX,
	kNativeFieldScaleY,
	kNativeFields,	// [Doruk-Aksoy] How many there are, kNativeFieldNone counted.
};

// [Doruk-Aksoy] Which assignable native field a name is, ignoring case, or kNativeFieldNone.
NativeField ComputeNativeField(const char *field);

// [Doruk-Aksoy] An angle in [0, 360) as a signed one in [-180, 180), as UZDoom holds a pitch.
double ComputeSignedDegrees(double degrees);

// [Doruk-Aksoy] Whether a block call of an action taking a state gives that state back, as UZDoom's state-returning jumps do, rather than acting on it itself as its void and bool ones (A_Overlay, the MBF21 jumps) do.
bool ComputeCallReturnsState(const char *action, bool takesState);

}} // namespace zx::decorateblocks

#endif
