// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script actor classes on FUA's DECORATE machinery.
#pragma once

#include "features/zscript/zscript.h"

namespace zs {

// [rc4l] Points the compiler's actor hooks at FUA's DECORATE machinery, before a load.
void InstallActorHooks();

// [rc4l] Forgets what the last load kept of its actor classes, whose classes a restart or a failed mod frees.
void ForgetActorClasses();

} // namespace zs
