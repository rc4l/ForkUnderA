// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Every call the engine makes into script: an abort ends the game naming what failed, and diagnostics builds time it under zscript/.
#pragma once

struct PClass;

namespace zs {

class VMFunction;
struct VMValue;
struct VMReturn;

// [rc4l] Whose code a call runs: an actor class's override or state, or an event handler's event.
enum class ScriptCallKind
{
	Class,
	Handler,
};

// [rc4l] Calls func for cls, timed as zscript/class/<cls> or zscript/handler/<cls>; on a script abort prints the trace and ends the game with "Script error in <cls>.<member>".
void CallScript(VMFunction *func, VMValue *params, int numparams, VMReturn *ret, int numret, const PClass *cls, ScriptCallKind kind, const char *member);

} // namespace zs
