// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Values grouped by a key in two flat arrays, so the values under one key are found without a pass over all of them.

#ifndef ZX_GROUPINDEX_COMPUTE_H
#define ZX_GROUPINDEX_COMPUTE_H

#include <vector>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] The `count` values grouped by their keys (0 to keys-1, others left out): key k's values, in input order, are entries[start[k]] up to entries[start[k + 1]].
void ComputeGroupIndex(const int *key, const int *value, int count, int keys, std::vector<int> &start, std::vector<int> &entries);
// [Doruk-Aksoy] Appends to `out` each value under one of the `count` keys, once: a value whose `visit` is `serial` is taken already, values outside `visit` are left out.
void ComputeGroupMembers(const int *keys, int count, const std::vector<int> &start, const std::vector<int> &entries, std::vector<unsigned> &visit, unsigned serial,
	std::vector<int> &out);

}} // namespace zx::gamecopy

#endif // ZX_GROUPINDEX_COMPUTE_H
