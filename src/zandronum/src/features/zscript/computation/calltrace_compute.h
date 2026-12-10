// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which frames an aborted script lists in its trace, so a runaway recursion prints its ends and not every call.
#pragma once

namespace zs {

// [rc4l] The innermost frames a trace lists before it elides the middle.
constexpr int TraceHeadFrames = 32;

// [rc4l] The outermost frames a trace lists after the elision.
constexpr int TraceTailFrames = 8;

enum class TraceRow
{
	Frame,   // the frame gets its own line
	Elided,  // one line stands for every frame up to the tail
	Skipped, // the elision line already counts this frame
};

// [rc4l] What the trace prints for frame index of total, counting from the innermost frame.
TraceRow ComputeTraceRow(int index, int total);

// [rc4l] How many frames the elision line stands for in a trace of total frames.
int ComputeTraceElided(int total);

} // namespace zs
