// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/duplicateclass_compute.h"

#include <cctype>
#include <cstddef>

namespace zx { namespace decorateuzdoom {

static bool SameWord(const char *text, const char *word)
{
	for (; *text != 0 && *word != 0; ++text, ++word)
	{
		if (std::tolower((unsigned char)*text) != *word)
			return false;
	}
	return *text == *word;
}

bool ComputeDuplicateClassesFromText(const char *text, DuplicateClasses *policy)
{
	if (SameWord(text, "first"))
		*policy = kDuplicateFirstWins;
	else if (SameWord(text, "last"))
		*policy = kDuplicateLastWins;
	else
		return false;
	return true;
}

bool ComputeRenameDuplicateClass(bool nameDefined, DuplicateClasses policy)
{
	return nameDefined && policy == kDuplicateFirstWins;
}

std::string ComputeDuplicateClassName(const char *name, const char *file)
{
	std::string renamed = std::string(name) + '@' + file;
	for (size_t at = renamed.find(':'); at != std::string::npos; at = renamed.find(':', at))
		renamed[at] = '@';
	return renamed;
}

}} // namespace zx::decorateuzdoom
