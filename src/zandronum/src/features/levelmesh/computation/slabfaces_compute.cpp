// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/levelmesh/computation/slabfaces_compute.h"

namespace zx { namespace levelmesh {

void ComputeSlabFaces(long long floor, long long ceiling, const SlabPlanes *slabs, int n, SlabFaces *out)
{
	for (int k = 0; k < n; k++) out[k] = SlabFaces();

	// [Doruk-Aksoy] What faces down, from the ceiling: each must be under the last, a translucent slab's bottom leaving room for one level with it.
	long long last = ceiling;
	for (int k = 0; k < n; k++)
	{
		const SlabPlanes &s = slabs[k];
		if (!s.draws) continue;
		if (!s.topCopied && (s.invert || s.both) && s.top < last)
		{
			out[k].topDown = true;
			last = s.top;
		}
		if (!s.bottomCopied && !s.invert && s.bottom < last)
		{
			out[k].bottomDown = true;
			last = s.bottom + (s.translucent ? 1 : 0);
		}
	}

	// [Doruk-Aksoy] And what faces up, from the floor.
	last = floor;
	for (int k = n - 1; k >= 0; k--)
	{
		const SlabPlanes &s = slabs[k];
		if (!s.draws) continue;
		if (!s.bottomCopied && (s.invert || s.both) && (s.bottom > last || s.fix))
		{
			out[k].bottomUp = true;
			last = s.bottom;
		}
		if (!s.topCopied && !s.invert && s.top > last)
		{
			out[k].topUp = true;
			last = s.top - (s.translucent ? 1 : 0);
		}
	}
}

} }   // namespace zx::levelmesh
