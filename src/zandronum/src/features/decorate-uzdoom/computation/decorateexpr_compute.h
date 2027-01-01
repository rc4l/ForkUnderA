// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATEEXPR_COMPUTE_H
#define ZX_DECORATEEXPR_COMPUTE_H

#include <cstdint>
#include <set>
#include <string>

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
	kEqObject,	// [Doruk-Aksoy] A pointer: self, invoker or stateinfo.
	kEqState,	// [Doruk-Aksoy] A state, such as FindState gives.
	kEqClass,	// [Doruk-Aksoy] A class, such as GetReplacement gives.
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
	kEqComparePointer,	// [Doruk-Aksoy] Two pointers, by what they point at.
	kEqCompareSoundText,	// [Doruk-Aksoy] A sound with the text naming it, as ZScript compares them.
	kEqCompareColorText,	// [Doruk-Aksoy] A colour with the text naming it, by red, green and blue alone.
	kEqCompareClassText,	// [Doruk-Aksoy] A class with the text naming it, as UZDoom casts the text to the class.
};

// [Doruk-Aksoy] The comparison two sides take, invalid where UZDoom's DECORATE has none.
EqKind ComputeEqualityKind(EqOperand left, EqOperand right);

// [Doruk-Aksoy] Whether a colour is the one text names, by red, green and blue, since its alpha byte holds what the engine keeps there and text has none.
bool ComputeColorTextEquals(std::uint32_t colour, std::uint32_t named);

// [Doruk-Aksoy] Whether text reads as a colour by digits: #RGB, #RRGGBB, RRGGBB or up to three hex numbers between spaces.
bool ComputeColorDigitsReadable(const char *text);

// [Doruk-Aksoy] Whether the two texts are equal, case-sensitively.
bool ComputeTextEquals(const char *left, const char *right);

// [Doruk-Aksoy] Whether the two texts are the same name, case-insensitively as FName holds them.
bool ComputeNameTextEquals(const char *left, const char *right);

// [Doruk-Aksoy] Which of its class's states state(N) gives from the frame at baseIndex, N held to 0..32767 as UZDoom's
// FxRuntimeStateIndex holds it, or -1 past the class's own states, where UZDoom's VerifyJumpTarget refuses it.
int ComputeStateByOffset(int baseIndex, int offset, int ownedStates);

// [Doruk-Aksoy] Whether name is one of ZDoom's older expression functions that UZDoom's Actor has as a method, which its DECORATE calls when named without parentheses.
bool ComputeIsOldActorMethod(const char *name);

// [Doruk-Aksoy] Whether index lies inside an array of size elements, the check UZDoom makes on a constant index at load.
bool ComputeArrayIndexInBounds(int index, int size);

// [Doruk-Aksoy] A fault met while a script runs, as printed: what went wrong, the class it ran in and the script line it came from.
std::string ComputeRuntimeFaultText(const char *what, const char *className, const char *file, int line);

// [Doruk-Aksoy] What to print for a jump to a label className lacks, empty once told holds that class and label.
std::string ComputeMissingJumpText(std::set<std::string> &told, const char *label, const char *className);

}} // namespace zx::decorateuzdoom

#endif // ZX_DECORATEEXPR_COMPUTE_H
