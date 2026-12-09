// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] FUA's script library in the engine: loaded with the mods' ZSCRIPT from LoadActors when a mod has any, else the first time something needs it.
#pragma once

namespace zs {

// [rc4l] Whether a file past the engine's has a ZSCRIPT lump.
bool HasModScripts();

// [rc4l] From LoadActors between the engine's DECORATE and the mods': when a mod has a ZSCRIPT lump, loads the library and every mod's scripts, skipping those that fail.
void LoadModScripts();

// [rc4l] From LoadActors after the mods' DECORATE: builds the scripts' functions, which may name DECORATE's classes, as UZDoom builds them after its DECORATE.
void BuildModScripts();

// [rc4l] Loads the library unless a load is in place; false when it did not compile.
bool EnsureScriptLibrary();

} // namespace zs
