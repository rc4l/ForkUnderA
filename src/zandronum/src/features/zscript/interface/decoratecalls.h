// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A script native's plan to run FUA's DECORATE action of its name, read from its prototype, which the engine's binding and the tracker's registry both take.
#pragma once

#include <cstdint>
#include <string>
#include "features/zscript/computation/decorateactions_compute.h"

class FName;

namespace zs {

class PType;
class PPrototype;
class PContainerType;
class VMFunction;

// [rc4l] The engine's binding of a library native its C++ does not export to the DECORATE action of the same name, or null; the headless tests have none.
extern VMFunction *(*BindThroughDecorate)(PContainerType *owner, FName name, PPrototype *proto, uint32_t varFlags);

// [rc4l] A parameter type's kind, as a DECORATE argument reads it.
ScriptArg ScriptArgOf(PType *type);

// [rc4l] What a prototype gives back, as a DECORATE action can supply it.
ScriptResult ScriptResultOf(const PPrototype *proto);

// [rc4l] How many arguments come before a function's own: self, and an action's invoker and state info.
int ImplicitArgCount(uint32_t varFlags);

// [rc4l] The plan for a native of these flags and prototype to run a DECORATE action of these codes.
DecorateCallPlan DecoratePlan(const PPrototype *proto, uint32_t varFlags, const std::string &codes, const std::string &action);

} // namespace zs
