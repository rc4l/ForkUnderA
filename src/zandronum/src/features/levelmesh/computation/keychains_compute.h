// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Items by key in chains, so an item can change its key without the others being indexed again.

#ifndef ZX_KEYCHAINS_COMPUTE_H
#define ZX_KEYCHAINS_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace levelmesh {

// [Doruk-Aksoy] A key's first item and each item's next one, -1 for none; a loop over a key's items starts at First.
struct KeyChains
{
	std::vector<int> first, next;

	int First(int key) const { return key >= 0 && size_t(key) < first.size() ? first[size_t(key)] : -1; }
};

// [Doruk-Aksoy] Puts an item in no chain yet at the front of a key's.
inline void ComputeChainAdd(KeyChains &chains, int key, int item)
{
	if (chains.first.size() <= size_t(key)) chains.first.resize(size_t(key) + 1, -1);
	if (chains.next.size() <= size_t(item)) chains.next.resize(size_t(item) + 1, -1);
	chains.next[size_t(item)] = chains.first[size_t(key)];
	chains.first[size_t(key)] = item;
}

// [Doruk-Aksoy] Takes an item out of a key's chain, where it need not be.
inline void ComputeChainDrop(KeyChains &chains, int key, int item)
{
	if (chains.First(key) < 0) return;
	for (int *at = &chains.first[size_t(key)]; *at >= 0; at = &chains.next[size_t(*at)])
	{
		if (*at != item) continue;
		*at = chains.next[size_t(item)];
		chains.next[size_t(item)] = -1;
		return;
	}
}

}} // namespace zx::levelmesh

#endif
