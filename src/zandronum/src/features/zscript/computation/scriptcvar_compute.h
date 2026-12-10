// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which of FUA's console variables a script can read, and as what.
#ifndef ZX_SCRIPTCVAR_COMPUTE_H
#define ZX_SCRIPTCVAR_COMPUTE_H

#include "c_cvars.h"

namespace zx { namespace zscript {

enum class ScriptCVarKind { Bool, Int, Color, Float, String, Flag, Mask, Unreadable };

// [rc4l] A cvar's kind from its real type; flag and mask cvars report CVAR_Dummy, so their own tests decide.
ScriptCVarKind ComputeScriptCVarKind(ECVarType type, bool isFlag, bool isMask);

// [rc4l] The bit a single-bit flag stands at, as a shift.
int ComputeFlagBitNum(unsigned int bitval);

enum class ScriptCVarAccess { None, Read, ReadWrite };

// [rc4l] Whether an engine cvar a mod's script may read is one FUA lists for it: menu and display settings players see anyway.
bool ComputeEngineCVarListed(const char *name);

// [rc4l] What a mod's script may do with a cvar: nothing with a password or a private server setting, change its mod's own, and read the engine's public or listed ones.
ScriptCVarAccess ComputeScriptCVarAccess(const char *name, unsigned int flags);

}} // namespace zx::zscript

#endif // ZX_SCRIPTCVAR_COMPUTE_H
