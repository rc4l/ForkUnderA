// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] When the garbage collector starts and how much of its work each tic does, so no tic does a collection's worth.

#ifndef ZX_GCPACE_COMPUTE_H
#define ZX_GCPACE_COMPUTE_H

#include <cstddef>

namespace zx { namespace gcpace {

// [Doruk-Aksoy] The tics a collection is spread over, the least work a tic does of one, and the most the heap may grow between two.
constexpr unsigned kCycleTics = 70;
constexpr size_t kLeastWork = 64 * 1024;
constexpr size_t kMostGrowth = 64 * 1024 * 1024;

// [Doruk-Aksoy] The heap size that starts the next collection: `pause` percent of what the last one left, but at most kMostGrowth over it, since a level's geometry counts as heap and never is garbage.
size_t ComputeThreshold(size_t estimate, int pause);

// [Doruk-Aksoy] The work tic number `tic` of a collection does, when the last one took `lastWork` in all; past kCycleTics it grows, so a collection always ends.
size_t ComputeTicWork(size_t lastWork, unsigned tic);

} }

#endif
