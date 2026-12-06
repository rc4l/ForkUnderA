// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/jobs/threadpriority.h"

namespace zx { namespace jobs {

// [rc4l] Linux and macOS let an unprivileged process only lower its threads, and a browser has no say, so threads keep their priority there.
void RaiseThisThread() {}

// [Doruk-Aksoy] Only Direct3D's background shader workers lower themselves, and those run on Windows alone.
void LowerThisThread() {}

}} // namespace zx::jobs
