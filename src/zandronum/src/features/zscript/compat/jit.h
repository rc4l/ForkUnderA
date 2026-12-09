// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] FUA runs ZScript on the interpreter alone, so UZDoom's JIT switches read false and HAVE_VM_JIT stays undefined.
#pragma once

#include "zstring.h"

namespace zs {

constexpr bool vm_jit = false;
constexpr bool vm_jit_aot = false;

FString JitCaptureStackTrace(int framesToSkip, bool includeNativeFrames, int maxFrames = -1);
void JitRelease();

} // namespace zs
