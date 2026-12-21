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

long long zx::netsnapshot::ComputeMarkCostNs(const long long * probes, int count)
{
	const int n = std::min(count, SNAP_MARK_PROBES_MAX);
	if (n <= 0)
		return 0;
	long long sorted[SNAP_MARK_PROBES_MAX];
	std::copy(probes, probes + n, sorted);
	std::sort(sorted, sorted + n);
	return std::max(sorted[n / 2], 0LL);
}

long long zx::netsnapshot::ComputeSegNs(long long rawNs, int marks, long long markNs)
{
	return std::max(rawNs - (long long)marks * markNs, 0LL);
}
