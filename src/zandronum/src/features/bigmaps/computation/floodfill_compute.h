// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A flood fill over any graph, with a stack of its own in place of the call stack a recursive walk overflows on a large region.

#ifndef ZX_FLOODFILL_COMPUTE_H
#define ZX_FLOODFILL_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace bigmaps {

// [Doruk-Aksoy] Claims start and every node reachable from it; claim(node) marks a node and returns false when it was already marked, and neighbours(node, out) appends a node's neighbours to out.
template <typename Node, typename Claim, typename Neighbours>
void ComputeFloodFill(Node start, Claim claim, Neighbours neighbours)
{
	if (!claim(start)) return;
	std::vector<Node> pending(1, start), next;
	while (!pending.empty())
	{
		const Node node = pending.back();
		pending.pop_back();
		next.clear();
		neighbours(node, next);
		for (std::size_t i = 0; i < next.size(); ++i)
			if (claim(next[i])) pending.push_back(next[i]);
	}
}

}} // namespace zx::bigmaps

#endif
