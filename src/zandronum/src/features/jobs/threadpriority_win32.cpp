// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/jobs/threadpriority.h"

#include <cstdint>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace zx { namespace jobs {

void RaiseThisThread()
{
	// [rc4l] Above normal, not higher: it outranks a build or a browser at normal priority without starving input or audio threads.
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
}

void LowerThisThread()
{
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
}

void PinThisThread(uint64_t mask)
{
	if (mask != 0) SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)mask);
}

}} // namespace zx::jobs
