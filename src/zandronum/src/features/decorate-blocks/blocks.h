// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATE_BLOCKS_H
#define ZX_DECORATE_BLOCKS_H

#include "name.h"

class AActor;
class FScanner;
class FString;
class FxExpression;
struct FScriptPosition;
struct FState;
struct PClass;
struct StateCallData;
typedef void (*actionf_p)(AActor *self, AActor *stateowner, FState *state, int parameters, StateCallData *statecall);

namespace zx { namespace decorateblocks {


// [Doruk-Aksoy] Whether the expression parser is inside a frame's { } block, where calls, assignments and ++/-- are allowed.
bool InBlock();

// [Doruk-Aksoy] A frame's { } block, its '{' just read: parsed through its '}' and made the frame's action, an empty one being none.
void ParseBlockState(FScanner &sc, PClass *cls, FState &state);

// [Doruk-Aksoy] An action function named in a block, its arguments parsed as the frame parser parses them, or nullptr for any other name.
FxExpression *ParseActionCall(FScanner &sc, const PClass *cls, FName name);

// [Doruk-Aksoy] A line special called in a block, gated on clients as A_CallSpecial is; anything else comes back as it went in.
FxExpression *GateSpecialCall(FName name, FxExpression *call);

// [Doruk-Aksoy] Whether a token assigns: '=' or one of the compound assignments.
bool IsAssignToken(int token);

// [Doruk-Aksoy] An assignment to a user variable or an element of a user array, resolved and checked when the class's expressions are.
FxExpression *MakeAssignment(FxExpression *target, int token, FxExpression *value, const FScriptPosition &pos);

// [Doruk-Aksoy] ++ or -- on a user variable, before or after it is read.
FxExpression *MakeIncrDecr(FxExpression *target, int token, bool prefix, const FScriptPosition &pos);


// [Doruk-Aksoy] A state-returning call in a running block hands its jump to the block instead of taking it; true when it did.
bool CaptureJump(AActor *self, FState *calling, FState *jumpto, unsigned int clientUpdateFlags);

// [Doruk-Aksoy] The success or count an action reports, kept as the value of the block call that made it.
void NoteResult(const AActor *self, int result);

// [rc4l] features/zscript: the actors an action spawned, which a script's call of it returns (RunActionCall's Actors).
void HandBackActors(const AActor *self, AActor *first, AActor *second);

// [Doruk-Aksoy] The action function self is running inside a block, else fallback.
actionf_p RunningAction(const AActor *self, actionf_p fallback);

// [rc4l] features/zscript: the jump an action call handed back and the success or count it noted.
struct CallOutcome
{
	FState *Jump;
	int Result;
	AActor *Actors[2];
};

// [rc4l] features/zscript: runs one action outside any block as a block's call runs it, its jump handed back rather than taken when returnsState.
CallOutcome RunActionCall(actionf_p func, AActor *self, AActor *stateowner, FState *calling, int paramIndex, StateCallData *statecall, bool returnsState);

// [Doruk-Aksoy] Takes a jump as the action that made it would have, the server sending it on (thingdef_codeptr.cpp's DoJump).
void ApplyJump(AActor *self, FState *calling, FState *jumpto, StateCallData *statecall, unsigned int clientUpdateFlags);

// [Doruk-Aksoy] Writes self's NativeField field, in DECORATE's units, as its A_ setter does, gated and sent alike (thingdef_codeptr.cpp).
void WriteNativeField(AActor *self, int field, double value);


// [Doruk-Aksoy] Whether a frame's action is a { } block.
bool IsBlockState(const FState *state);

// [Doruk-Aksoy] How many action calls a block frame makes, wherever they are in it.
int BlockCallCount(const FState *state);

// [Doruk-Aksoy] A block frame's call i as a frame of its own, with the call's function and parameters.
FState BlockCallState(const FState *state, int i);

}} // namespace zx::decorateblocks

#endif
