// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The warnings a ZSCRIPT load gathers for each mod: what FUA stubs, refuses, ignores or left out, and where the mod met it.
#pragma once

#include "tarray.h"
#include "zstring.h"
#include "features/zscript/computation/loadreport_compute.h"

namespace zs {

struct LoadWarning
{
	int Container;
	WarnKind Kind;
	FString Subject;
	FString Where;
};

// [rc4l] Records a warning for the mod in that container, once per kind and subject; the library's own container warns about nothing.
void AddLoadWarning(int container, WarnKind kind, const FString &subject, const FString &where);

// [rc4l] Every warning of the load so far, in the order they were met.
const TArray<LoadWarning> &LoadWarnings();

// [rc4l] Forgets them, when the scripts are torn down.
void ClearLoadWarnings();

// [rc4l] A mod's name as warnings give it: its file's name without the folders.
FString ModName(int container);

// [rc4l] Prints one summary per mod to the console and each warning's line to the log only.
void PrintLoadSummaries();

// [rc4l] Prints each warning's line to the console, for fua_zs_warnings.
void PrintLoadWarnings();

} // namespace zs
