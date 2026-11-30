// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A light's links as ids, read from what its last relink linked (ADynamicLight::rcLinked) rather than by chasing its nodes.

#ifndef ZX_DYNLIGHTS_LINKIDS_COMPUTE_H
#define ZX_DYNLIGHTS_LINKIDS_COMPUTE_H

#include <algorithm>
#include <cstdint>
#include <vector>

namespace zx { namespace dynlights {

// [Doruk-Aksoy] A linked target's id: a subsector's index, numSubs plus a side's index, or -1 for anything else (a sector).
template <class Sub, class Side>
int ComputeLinkId(const void *target, const Sub *subs, unsigned numSubs, const Side *sides, unsigned numSides)
{
	const uintptr_t at = reinterpret_cast<uintptr_t>(target);
	const uintptr_t subBase = reinterpret_cast<uintptr_t>(subs);
	if (at >= subBase && at < subBase + numSubs * sizeof(Sub)) return int((at - subBase) / sizeof(Sub));
	const uintptr_t sideBase = reinterpret_cast<uintptr_t>(sides);
	if (at >= sideBase && at < sideBase + numSides * sizeof(Side)) return int(numSubs + (at - sideBase) / sizeof(Side));
	return -1;
}

// [Doruk-Aksoy] The subsector and side ids of linked, sorted and each once, as the scene shader searches them.
template <class Sub, class Side>
void ComputeLinkedIds(const std::vector<const void *> &linked, const Sub *subs, unsigned numSubs, const Side *sides, unsigned numSides, std::vector<unsigned> &out)
{
	out.clear();
	for (const void *target : linked)
	{
		const int id = ComputeLinkId(target, subs, numSubs, sides, numSides);
		if (id >= 0) out.push_back(unsigned(id));
	}
	std::sort(out.begin(), out.end());
	out.erase(std::unique(out.begin(), out.end()), out.end());
}

}} // namespace zx::dynlights

#endif // ZX_DYNLIGHTS_LINKIDS_COMPUTE_H
