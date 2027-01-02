// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: segtime_compute.h
//
// Description: The ghost frame's sampled part times: an empty mark's cost,
// timed on each run, a part's time with its marks' cost taken off, and which
// kind of visit a mirror's time counts as.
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

// [Kaori-Chani] What a visit's time counts as: one over before its animation, a packet pass's, or
// a tic fill's to a mirror that moved or changed, or to a resting one (ComputeTicIdle), or the
// pass over one asleep (rest_compute).
enum SnapVisitTime
{
	SNAP_VTIME_SKIP, SNAP_VTIME_PACKET, SNAP_VTIME_MOVE, SNAP_VTIME_REST, SNAP_VTIME_SLEEP,
	SNAP_VTIME_COUNT
};
SnapVisitTime ComputeVisitTime(bool bAnimated, bool bSameTic, bool bIdle);

// [Kaori-Chani] The one mirror in so many whose main-loop parts a run times.
#define SNAP_SEG_SAMPLE		16

// [Kaori-Chani] Whether a run times this mirror, its turn moved on once more each 16 runs, so it
// can't stay in step with the far skip's every other tic.
bool ComputeSegSampled(unsigned int id, unsigned int run);

}} // namespace zx::netsnapshot

#endif // __SNAP_SEGTIME_COMPUTE_H__
