// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/visibility/computation/coverage_compute.h"

namespace zx { namespace visibility {

void ComputeNodeCoverage(const int *nodeUp, const int *subUp, const int *subs, int count, unsigned char *nodeCovered)
{
	// [Doruk-Aksoy] Upward from the covered leaves only, since a pass over the whole tree was 9% of a ZDCMP2 frame whose stacked view covered a few rooms.
	for (int i = 0; i < count; i++)
		for (int up = subUp[subs[i]]; up >= 0 && !nodeCovered[up >> 1]; up = nodeUp[up >> 1]) nodeCovered[up >> 1] = 1;
}

}} // namespace zx::visibility
