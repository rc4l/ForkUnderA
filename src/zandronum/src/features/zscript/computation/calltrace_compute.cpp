// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/calltrace_compute.h"

namespace zs {

TraceRow ComputeTraceRow(int index, int total)
{
	if (ComputeTraceElided(total) == 0 || index < TraceHeadFrames || index >= total - TraceTailFrames) return TraceRow::Frame;
	return index == TraceHeadFrames ? TraceRow::Elided : TraceRow::Skipped;
}

int ComputeTraceElided(int total)
{
	const int elided = total - TraceHeadFrames - TraceTailFrames;
	return elided > 1 ? elided : 0;
}

} // namespace zs
