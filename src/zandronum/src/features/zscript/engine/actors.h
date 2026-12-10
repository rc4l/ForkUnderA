// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script actor classes on FUA's DECORATE machinery.
#pragma once

#include "features/zscript/zscript.h"

struct FState;
struct PClass;

namespace zs {

// [rc4l] The script's FStateParamInfo, laid out as the library declares it.
struct FStateParamInfo
{
	FState *CallingState;
	int StateType;
	int PSPIndex;
};

// [rc4l] Points the compiler's actor hooks at FUA's DECORATE machinery, before a load.
void InstallActorHooks();

// [rc4l] Forgets what the last load kept of its actor classes, whose classes a restart or a failed mod frees.
void ForgetActorClasses();

// [rc4l] The state a script's state label names in a class.
FState *ResolveStateLabel(int label, PClass *cls);

// [rc4l] Lets the library's natives FUA's C++ does not export run the DECORATE action of their name, before a load.
void InstallDecorateCalls();

// [rc4l] Forgets the natives bound to DECORATE actions and their parameter slots, before the scripts go.
void ForgetDecorateCalls();

} // namespace zs
