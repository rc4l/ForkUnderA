// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] FUA's way into the script compiler: UZDoom's LoadActors and ParseScripts without the actor work, which phase 3 adds.
#pragma once

namespace zs {

// [rc4l] Readies the type system and the native tables once per run, after PClass::StaticInit has registered the engine's classes.
void InitScriptSystem();

// [rc4l] Parses and compiles one ZSCRIPT lump and what it includes; returns the errors it found, after which later lumps should not be compiled.
int CompileScriptLump(int lump);

// [rc4l] Generates code for every function the compiled lumps declared, and lets the VM run once a build succeeds; returns the errors.
int BuildScriptFunctions();

// [rc4l] Drops the functions a compile that failed declared, without generating their code.
void DiscardScriptFunctions();

} // namespace zs
