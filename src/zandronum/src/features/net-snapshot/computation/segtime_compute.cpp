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
