// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gc-pace/computation/gcpace_compute.h"

#include <algorithm>

namespace zx { namespace gcpace {

size_t ComputeThreshold(size_t estimate, int pause)
{
	const size_t whole = (estimate / 100) * (size_t)pause;
	return std::min(whole, estimate + kMostGrowth);
}

size_t ComputeTicWork(size_t lastWork, unsigned tic)
{
	return std::max(kLeastWork, lastWork / kCycleTics) * (1 + tic / kCycleTics);
}

} }
