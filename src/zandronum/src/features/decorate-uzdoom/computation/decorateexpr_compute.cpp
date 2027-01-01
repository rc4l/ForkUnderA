// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/decorateexpr_compute.h"

#include <cctype>
#include <cstddef>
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
	if ((left == kEqSound && rightText) || (right == kEqSound && leftText))
		return kEqCompareSoundText;
	if ((left == kEqColor && rightText) || (right == kEqColor && leftText))
		return kEqCompareColorText;
	if ((left == kEqClass && rightText) || (right == kEqClass && leftText))
		return kEqCompareClassText;
	if (left == right && (left == kEqObject || left == kEqState || left == kEqClass))
		return kEqComparePointer;
	return kEqCompareInvalid;
}

bool ComputeColorTextEquals(std::uint32_t colour, std::uint32_t named)
{
	return ((colour ^ named) & 0xFFFFFFu) == 0;
}

static bool IsHexDigits(const char *from, const char *to)
{
	for (; from != to; from++)
		if (!std::isxdigit(static_cast<unsigned char>(*from)))
			return false;
	return true;
}

bool ComputeColorDigitsReadable(const char *text)
{
	if (text == nullptr)
		return false;
	const size_t len = strlen(text);
	if (text[0] == '#')
		return (len == 4 || len == 7) && IsHexDigits(text + 1, text + len);
	int numbers = 0;
	for (const char *p = text; *p != 0;)
	{
		if (*p == ' ' || *p == '\t')
		{
			p++;
			continue;
		}
		const char *end = p;
		while (*end != 0 && *end != ' ' && *end != '\t')
			end++;
		if (!IsHexDigits(p, end) || ++numbers > 3)
			return false;
		p = end;
	}
	return numbers > 0;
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

std::string ComputeMissingJumpText(std::set<std::string> &told, const char *label, const char *className)
{
	const std::string text = std::string("Jump target '") + label + "' not found in " + className + "\n";
	return told.insert(text).second ? text : std::string();
}

}} // namespace zx::decorateuzdoom
