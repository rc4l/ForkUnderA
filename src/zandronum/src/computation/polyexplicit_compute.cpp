// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/polyexplicit_compute.h"

#include <algorithm>

namespace zx {

std::vector<unsigned> ComputeExplicitLineOrder(const std::vector<int> &orders)
{
	std::vector<unsigned> indices(orders.size());
	for (unsigned i = 0; i < indices.size(); ++i)
		indices[i] = i;
	std::stable_sort(indices.begin(), indices.end(), [&orders](unsigned a, unsigned b) { return orders[a] < orders[b]; });
	return indices;
}

} // namespace zx
