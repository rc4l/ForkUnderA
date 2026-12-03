// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Consecutive draws in one state whose vertices follow on, gathered into one draw, which keeps their primitives in the order they were asked for.

#ifndef ZX_DRAWRUN_COMPUTE_H
#define ZX_DRAWRUN_COMPUTE_H

namespace zx { namespace hwrender {

// [Doruk-Aksoy] A run of vertices to draw at once, none while count is 0.
struct DrawRun { unsigned first, count; };

// [Doruk-Aksoy] Vertices [first, first + count) added to run when they follow its last; otherwise the run so far goes to out (true when it held any) and a new one starts with them.
bool ComputeDrawRunAppend(DrawRun &run, unsigned first, unsigned count, DrawRun &out);

// [Doruk-Aksoy] The run ended, as before a state change: it goes to out (true when it held any) and run is empty.
bool ComputeDrawRunFlush(DrawRun &run, DrawRun &out);

}} // namespace zx::hwrender

#endif // ZX_DRAWRUN_COMPUTE_H
