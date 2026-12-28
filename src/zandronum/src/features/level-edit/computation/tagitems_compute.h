// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_TAGITEMS_COMPUTE_H
#define ZX_TAGITEMS_COMPUTE_H

#include <cstddef>

namespace zx { namespace leveledit {

// [Doruk-Aksoy] Drops every item with no target, a removed one or an old end marker, and says anew where each target's own start; how many are left.
template <class Item>
size_t ComputePackedTags(Item *items, size_t count, int *starts, size_t targets)
{
	for (size_t i = 0; i < targets; i++)
		starts[i] = -1;
	size_t kept = 0;
	for (size_t i = 0; i < count; i++)
	{
		const Item item = items[i];
		if (item.target < 0)
			continue;
		if (starts[item.target] < 0)
			starts[item.target] = int(kept);
		items[kept++] = item;
	}
	return kept;
}

}} // namespace zx::leveledit

#endif
