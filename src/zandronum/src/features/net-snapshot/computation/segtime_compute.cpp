// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: segtime_compute.cpp
//
// Description: The ghost frame's part times. See segtime_compute.h.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/segtime_compute.h"

#include <algorithm>

long long zx::netsnapshot::ComputeMarkCostNs(long long spanNs, int marks)
{
	if (marks <= 0)
		return 0;
	return std::max(spanNs / marks, 0LL);
}

long long zx::netsnapshot::ComputeSegNs(long long rawNs, int marks, long long markNs)
{
	return std::max(rawNs - (long long)marks * markNs, 0LL);
}

zx::netsnapshot::SnapVisitTime zx::netsnapshot::ComputeVisitTime(bool bAnimated, bool bSameTic,
	bool bIdle)
{
	if (bAnimated == false)
		return SNAP_VTIME_SKIP;
	if (bSameTic)
		return SNAP_VTIME_PACKET;
	return bIdle ? SNAP_VTIME_REST : SNAP_VTIME_MOVE;
}

bool zx::netsnapshot::ComputeSegSampled(unsigned int id, unsigned int run)
{
	return ((id + run + run / SNAP_SEG_SAMPLE) % SNAP_SEG_SAMPLE) == 0;
}
