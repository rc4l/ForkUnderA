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
int BuildScriptFunctions(bool stubModBodies = false);

// [rc4l] Compiles FUA's library and every mod's ZSCRIPT lumps in load order and builds them; a mod lump that does not compile is skipped with a warning, taken back by loading again without it. False when the library fails, which leaves nothing loaded.
// [rc4l] Compiles the library and mods' scripts, leaving out each mod that fails; with build false their functions wait for BuildLoadedScripts, as UZDoom builds them after DECORATE.
bool LoadScripts(bool build = true);
// [rc4l] Builds the functions a load left for later, if any.
void BuildLoadedScripts();

// [rc4l] Frees everything a load made but its classes, which PClass::ClearRuntimeData frees on a restart; does nothing when nothing is loaded.
void UnloadScripts();

// [rc4l] Whether a load is in place, until UnloadScripts.
bool ScriptsLoaded();

// [rc4l] Drops the functions a compile that failed declared, without generating their code.
void DiscardScriptFunctions();

} // namespace zs
