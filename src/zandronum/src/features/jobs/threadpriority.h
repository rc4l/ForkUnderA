// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Raising or lowering a thread's scheduling priority, one file per platform behind this header (threadpriority_win32.cpp, threadpriority_none.cpp).

#ifndef ZX_THREADPRIORITY_H
#define ZX_THREADPRIORITY_H

#include <cstdint>

namespace zx { namespace jobs {

// [rc4l] Raises the calling thread above normal priority where a process may do so unprivileged (Windows); nothing elsewhere.
void RaiseThisThread();

// [Doruk-Aksoy] Lowers the calling thread below normal priority, so work behind the frames gives way to them (Windows); nothing elsewhere.
void LowerThisThread();

// [Doruk-Aksoy] Keeps the calling thread to the logical CPUs in mask, none leaving it where the system puts it (Windows); nothing elsewhere.
void PinThisThread(uint64_t mask);

}} // namespace zx::jobs

#endif // ZX_THREADPRIORITY_H
