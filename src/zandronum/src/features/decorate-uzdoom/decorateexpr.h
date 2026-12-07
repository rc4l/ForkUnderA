// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATEEXPR_H
#define ZX_DECORATEEXPR_H

#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] A call to one of UZDoom's DECORATE math builtins or actor queries that ours lacked, or NULL when the name is none of them.
FxExpression *CreateGlobalCall(FName name, FArgumentList *args, const FScriptPosition &pos);

// [Doruk-Aksoy] Whether name is an expression function UZDoom's Actor has as a method, which its DECORATE calls when named without parentheses.
bool IsActorMethodName(FName name);

// [Doruk-Aksoy] Whether a call's first argument names a class or a cvar, which UZDoom reads as a string, a bare word included.
bool TakesNameFirst(FName name);

// [Doruk-Aksoy] The index among its class's states of the frame whose action is being parsed, -1 outside one.
void SetParsingStateIndex(int index);
int ParsingStateIndex();

// [Doruk-Aksoy] uzdoom@62afe5f0a9: state(N), N frames on from the frame being parsed, a constant 0 being no state.
FxExpression *CreateStateByOffset(FxExpression *index, const FScriptPosition &pos);

// [Doruk-Aksoy] uzdoom@db9f4c1385: a jump parameter given as an expression, not a quoted label: a state taken as it is, else a frame offset, a constant
// [Doruk-Aksoy] one placed now and any other counted when the action runs; NULL outside a frame's action, after an error for a negative or non-numeric one.
FxExpression *CreateJumpOffset(FxExpression *index, const FScriptPosition &pos);

}} // namespace zx::decorateuzdoom

#endif // ZX_DECORATEEXPR_H
