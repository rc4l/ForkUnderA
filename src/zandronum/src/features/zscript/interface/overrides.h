// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The engine's C++ virtuals a script class overrides, which the engine's call sites check by a bit of the class.
#pragma once

#include "features/zscript/zscript.h"

class DObject;
struct PClass;

namespace zs {

class VMFunction;
struct VMValue;
struct VMReturn;

// [rc4l] The engine class's own function for a virtual its script declares, null when the library does not declare it.
VMFunction *FindBaseVirtual(const char *className, const char *function);

// [rc4l] After a load builds: finds each engine virtual's slot and marks every script class that overrides one.
void FindScriptOverrides();

// [rc4l] Forgets the slots, as a restart frees the classes they were found in.
void ClearScriptOverrides();

// [rc4l] The function a class runs for the engine virtual, which its script override put in its virtual table.
VMFunction *ScriptOverride(const PClass *cls, EScriptOverride which);

// [rc4l] Calls a class's script override with its parameters, self first; a script abort ends the game, as on UZDoom.
void CallOverride(DObject *self, EScriptOverride which, VMValue *params, int count, VMReturn *ret, int numret);

// [rc4l] Calls a class's script override with self and args as the engine holds them, its return value going where result says.
void CallOverrideWith(DObject *self, EScriptOverride which, std::initializer_list<OverrideArg> args, OverrideResult result);

} // namespace zs
