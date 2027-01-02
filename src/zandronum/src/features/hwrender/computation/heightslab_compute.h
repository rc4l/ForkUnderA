// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The part of a wall's triangles between two heights, which the translucent pass draws apart when a see-through floor or ceiling lies across the wall.

#ifndef ZX_HEIGHTSLAB_COMPUTE_H
#define ZX_HEIGHTSLAB_COMPUTE_H

#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] Where the edge from a to b meets height y, worked out from its lower end whichever way it is given, so the parts either side of a height meet without a seam.
template <typename V>
V ComputeEdgeAtHeight(const V &a, const V &b, float y)
{
	const V &low = a.y <= b.y ? a : b, &high = a.y <= b.y ? b : a;
	const float t = (y - low.y) / (high.y - low.y);
	V at = low;
	at.x += (high.x - low.x) * t;
	at.y = y;
	at.z += (high.z - low.z) * t;
	at.u += (high.u - low.u) * t;
	at.v += (high.v - low.v) * t;
	return at;
}

// [Doruk-Aksoy] The part of a convex outline of n corners on one side of height y, above it or below, into out, and how many corners it has.
template <typename V>
int ComputeOutlineBeside(const V *in, int n, float y, bool above, V *out)
{
	const auto inside = [&](const V &v) { return above ? v.y >= y : v.y <= y; };
	int count = 0;
	for (int i = 0; i < n; i++)
	{
		const V &a = in[i], &b = in[(i + 1) % n];
		if (inside(a)) out[count++] = a;
		if (inside(a) != inside(b)) out[count++] = ComputeEdgeAtHeight(a, b, y);
	}
	return count;
}

// [Doruk-Aksoy] Appends to out the triangles of in, n vertices, cut to heights lo..hi, each wound as it was, with its other fields the lower end's.
template <typename V>
void ComputeHeightSlab(const V *in, unsigned n, float lo, float hi, std::vector<V> &out)
{
	for (unsigned i = 0; i + 2 < n; i += 3)
	{
		V up[4], part[5];
		const int k = ComputeOutlineBeside(in + i, 3, lo, true, up);
		const int m = ComputeOutlineBeside(up, k, hi, false, part);
		for (int c = 2; c < m; c++)
		{
			out.push_back(part[0]);
			out.push_back(part[c - 1]);
			out.push_back(part[c]);
		}
	}
}

}} // namespace zx::hwrender

#endif // ZX_HEIGHTSLAB_COMPUTE_H
