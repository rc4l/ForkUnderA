// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Runs one line of script against the compiled library, for fua_zs_eval and the tests.
#pragma once

#include <string>
#include "features/zscript/compat/filesystem.h"

namespace zs {

// [rc4l] Past any lump or container a real file system numbers, so an evaluated line's namespace follows every other.
constexpr int EvalLump = 0x40000000;

// [rc4l] A lump source with one more lump, in a container of its own, over the one the compiler read before.
struct EvalLumpSource : LumpSource
{
	const LumpSource *base = nullptr;
	FString name;
	std::string text;

	int FindFullName(const char *n) const override;
	int Container(int lump) const override;
	int Length(int lump) const override;
	void Read(int lump, void *dest) const override;
	FString FullName(int lump) const override;
	FString ContainerName(int container) const override;
	std::vector<int> ScriptRoots() const override;
};

// [rc4l] Compiles the line into a class of its own after every container the lump source holds and runs it; false on an error, which is printed.
bool EvalLine(const char *line);

} // namespace zs
