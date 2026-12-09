// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] FUA's script library in the engine, compiled the first time something needs it.
#pragma once

namespace zs {

// [rc4l] Compiles and builds the engine pk3's zscript.txt once per process; false when it did not compile.
bool EnsureScriptLibrary();

} // namespace zs
