// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The order a polyobject's Polyobj_ExplicitLine sides join it in.

#ifndef ZX_POLYEXPLICIT_COMPUTE_H
#define ZX_POLYEXPLICIT_COMPUTE_H

#include <vector>

namespace zx {

// [Doruk-Aksoy] uzdoom@62afe5f0a9: the indices of the lines by their order numbers, as UZDoom's SpawnPolyobj sorts them, so a skipped number is no gap; lines of one number keep the map's order.
std::vector<unsigned> ComputeExplicitLineOrder(const std::vector<int> &orders);

} // namespace zx

#endif
