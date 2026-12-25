// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] How often the server window's scoreboard is rewritten, since every monster's death asks for it and each write waits on the window.
#ifndef ZX_WINDOWREFRESH_COMPUTE_H
#define ZX_WINDOWREFRESH_COMPUTE_H

#include <cstdint>

namespace zx { namespace hosting {

// [Doruk-Aksoy] Milliseconds between two rewrites, five a second.
constexpr uint32_t kWindowRefreshMs = 200;

// [Doruk-Aksoy] Whether an asked-for rewrite is made now, the clock allowed to wrap.
bool ComputeWindowRefreshDue(bool asked, uint32_t nowMs, uint32_t lastMs);

}} // namespace zx::hosting

#endif
