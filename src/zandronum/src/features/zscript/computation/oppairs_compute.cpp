// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
#include "features/zscript/computation/oppairs_compute.h"
#include <algorithm>

namespace zs {

std::vector<OpPairCount> ComputeTopPairs(const uint64_t *counts, size_t n)
{
	std::vector<OpPairCount> out;
	for (int i = 0; i < 256 * 256; i++)
	{
		if (counts[i] != 0) out.push_back({ i / 256, i % 256, counts[i] });
	}
	std::stable_sort(out.begin(), out.end(), [](const OpPairCount &a, const OpPairCount &b) { return a.Count > b.Count; });
	if (n != 0 && out.size() > n) out.resize(n);
	return out;
}

} // namespace zs
