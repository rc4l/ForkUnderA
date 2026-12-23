// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: segtime_compute.h
//
// Description: The ghost frame's sampled part times: an empty mark's cost,
// timed on each run, and a part's time with its marks' cost taken off.
// Pure: ghostactor.cpp reads the clock and owns the counters.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_SEGTIME_COMPUTE_H__
#define __SNAP_SEGTIME_COMPUTE_H__

// [Kaori-Chani] The empty marks a run times back to back, as the clock's tick can outlast one.
#define SNAP_MARK_PROBES	64

namespace zx { namespace netsnapshot {

// [Kaori-Chani] An empty mark's cost in ns, the span over marks back to back divided among them, 0
// for no marks or a span below 0.
long long ComputeMarkCostNs(long long spanNs, int marks);

// [Kaori-Chani] A part's time in ns with each of its marks' cost taken off, 0 where less is left.
long long ComputeSegNs(long long rawNs, int marks, long long markNs);

}} // namespace zx::netsnapshot

#endif // __SNAP_SEGTIME_COMPUTE_H__
