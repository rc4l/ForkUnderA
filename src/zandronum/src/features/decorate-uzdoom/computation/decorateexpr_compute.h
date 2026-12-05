// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATEEXPR_COMPUTE_H
#define ZX_DECORATEEXPR_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] What one side of an == or != holds, as the comparison sees it.
enum EqOperand
{
	kEqInt,
	kEqFloat,
	kEqName,
	kEqString,
	kEqSound,
	kEqColor,
	kEqOther,
};

// [Doruk-Aksoy] How the two sides compare.
enum EqKind
{
	kEqCompareInvalid,
	kEqCompareInt,
	kEqCompareFloat,
	kEqCompareName,	// [Doruk-Aksoy] Two names, by name, so case-insensitively.
	kEqCompareText,	// [Doruk-Aksoy] Two strings, by text, case-sensitively as UZDoom's string ==.
	kEqCompareNameText,	// [Doruk-Aksoy] A string with a name, the string made a name as UZDoom's compare makes it, so case-insensitively.
	kEqCompareRaw,	// [Doruk-Aksoy] Two sounds or two colours, by their numbers.
};

// [Doruk-Aksoy] The comparison two sides take, invalid where UZDoom's DECORATE has none.
EqKind ComputeEqualityKind(EqOperand left, EqOperand right);

// [Doruk-Aksoy] Whether the two texts are equal, case-sensitively.
bool ComputeTextEquals(const char *left, const char *right);

// [Doruk-Aksoy] Whether the two texts are the same name, case-insensitively as FName holds them.
bool ComputeNameTextEquals(const char *left, const char *right);

// [Doruk-Aksoy] Which of its class's states state(N) gives from the frame at baseIndex, N held to 0..32767 as UZDoom's
// FxRuntimeStateIndex holds it, or -1 past the class's own states, where UZDoom's VerifyJumpTarget refuses it.
int ComputeStateByOffset(int baseIndex, int offset, int ownedStates);

}} // namespace zx::decorateuzdoom

#endif // ZX_DECORATEEXPR_COMPUTE_H
