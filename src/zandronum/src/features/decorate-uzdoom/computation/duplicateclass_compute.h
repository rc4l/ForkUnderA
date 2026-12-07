// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DUPLICATECLASS_COMPUTE_H
#define ZX_DUPLICATECLASS_COMPUTE_H

#include <string>

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Which of two DECORATE classes of one name keeps the name.
enum DuplicateClasses
{
	kDuplicateFirstWins,	// [Doruk-Aksoy] UZDoom's: the later one is renamed name@file.
	kDuplicateLastWins,	// [Doruk-Aksoy] Zandronum's: the later one takes the name.
};

// [Doruk-Aksoy] The policy GAMEINFO's fua_duplicateclasses names, "first" or "last" with case ignored, or false for any other word.
bool ComputeDuplicateClassesFromText(const char *text, DuplicateClasses *policy);

// [Doruk-Aksoy] Whether a definition whose name a defined class already holds is renamed, a placeholder being filled in instead.
bool ComputeRenameDuplicateClass(bool nameDefined, DuplicateClasses policy);

// [Doruk-Aksoy] The name a renamed definition takes, uzdoom@d819aafcf3's name@file with each ':' of the file as '@'.
std::string ComputeDuplicateClassName(const char *name, const char *file);

}} // namespace zx::decorateuzdoom

#endif // ZX_DUPLICATECLASS_COMPUTE_H
