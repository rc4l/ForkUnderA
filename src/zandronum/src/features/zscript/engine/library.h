// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] FUA's script library in the engine: loaded with the mods' ZSCRIPT from LoadActors when a mod has any, else the first time something needs it.
#pragma once

#include "features/zscript/zscript.h"

namespace zs {

// [rc4l] Loads the library unless a load is in place; false when it did not compile.
bool EnsureScriptLibrary();

} // namespace zs
