// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/decorateexpr_compute.h"

#include <cctype>
#include <cstring>

namespace zx { namespace decorateuzdoom {

EqKind ComputeEqualityKind(EqOperand left, EqOperand right)
{
	const bool leftNumber = left == kEqInt || left == kEqFloat;
	const bool rightNumber = right == kEqInt || right == kEqFloat;
	if (leftNumber && rightNumber)
		return (left == kEqFloat || right == kEqFloat) ? kEqCompareFloat : kEqCompareInt;
	const bool leftText = left == kEqName || left == kEqString;
	const bool rightText = right == kEqName || right == kEqString;
	if (leftText && rightText)
		return (left == kEqName && right == kEqName) ? kEqCompareName : (left == kEqString && right == kEqString) ? kEqCompareText : kEqCompareNameText;
	if (left == right && (left == kEqSound || left == kEqColor))
		return kEqCompareRaw;
	if (left == kEqObject && right == kEqObject)
		return kEqComparePointer;
	return kEqCompareInvalid;
}

bool ComputeTextEquals(const char *left, const char *right)
{
	return strcmp(left != nullptr ? left : "", right != nullptr ? right : "") == 0;
}

bool ComputeNameTextEquals(const char *left, const char *right)
{
	const unsigned char *l = reinterpret_cast<const unsigned char *>(left != nullptr ? left : "");
	const unsigned char *r = reinterpret_cast<const unsigned char *>(right != nullptr ? right : "");
	for (; *l != 0 && std::tolower(*l) == std::tolower(*r); l++, r++)
		;
	return std::tolower(*l) == std::tolower(*r);
}

int ComputeStateByOffset(int baseIndex, int offset, int ownedStates)
{
	const int held = offset < 0 ? 0 : offset > 32767 ? 32767 : offset;
	const int target = baseIndex + held;
	return (baseIndex >= 0 && target < ownedStates) ? target : -1;
}

bool ComputeIsOldActorMethod(const char *name)
{
	static const char *const kMethods[] = { "CheckClass", "IsPointerEqual", "OverlayID" };
	for (const char *method : kMethods)
	{
		if (ComputeNameTextEquals(name, method))
			return true;
	}
	return false;
}

bool ComputeArrayIndexInBounds(int index, int size)
{
	return index >= 0 && index < size;
}

std::string ComputeRuntimeFaultText(const char *what, const char *className, const char *file, int line)
{
	std::string text = what;
	if (className != nullptr && className[0] != 0)
		text += std::string(" in class ") + className;
	if (file != nullptr && file[0] != 0)
		text += std::string(" (\"") + file + "\" line " + std::to_string(line) + ")";
	return text;
}

}} // namespace zx::decorateuzdoom
