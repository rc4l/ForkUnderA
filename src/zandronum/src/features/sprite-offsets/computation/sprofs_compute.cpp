// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sprite-offsets/computation/sprofs_compute.h"

#include <cctype>
#include <cstdint>

namespace zx { namespace spriteoffsets {

namespace {

bool EqualsNoCase(const char *a, const char *b)
{
	for (; *a != 0 && *b != 0; a++, b++)
	{
		if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b)) return false;
	}
	return *a == *b;
}

} // namespace

SprofsScope ComputeSprofsScope(const char *option)
{
	SprofsScope scope = { false, false };
	if (option == nullptr) return scope;
	if (EqualsNoCase(option, "iwad")) scope.iwadOnly = true;
	if (EqualsNoCase(option, "iwadforced")) scope.iwadOnly = scope.forced = true;
	return scope;
}

uint32_t ComputeSpriteKey(const char *name)
{
	uint32_t key = 0;
	for (int i = 0; i < 4 && name[i] != 0; i++)
	{
		key |= (uint32_t)(unsigned char)name[i] << (i * 8);
	}
	return key;
}

bool ComputeSprofsApplies(SprofsScope scope, int spriteFile, int sprofsFile, int iwadFirst, int iwadLast, bool partlyReplaced)
{
	const bool inIwad = spriteFile >= iwadFirst && spriteFile <= iwadLast;
	if (scope.iwadOnly ? !inIwad : spriteFile != sprofsFile) return false;
	// [Doruk-Aksoy] A sprite a later file replaces only some frames of keeps the IWAD's offsets, unless the entry forces them.
	return !(scope.iwadOnly && !scope.forced && partlyReplaced);
}

int ComputeSpriteOffset(int base, int adjusted, bool hasAdjusted, int spriteAdjust)
{
	return hasAdjusted && (spriteAdjust & 2) ? adjusted : base;
}

}} // namespace zx::spriteoffsets
