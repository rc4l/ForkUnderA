// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] A light that reaches past linked portals: where each portal group it reaches sees it, and the links it has there.

#ifndef ZX_DYNLIGHTS_FARLIGHT_COMPUTE_H
#define ZX_DYNLIGHTS_FARLIGHT_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace dynlights {

// [Doruk-Aksoy] A group past a portal: what takes the light there, in raw fixed point, and the subsectors and sides it lights there, sorted.
struct FarPlace
{
	int group;
	long long dx, dy;
	std::vector<unsigned> links;

	bool operator==(const FarPlace &o) const { return group == o.group && dx == o.dx && dy == o.dy && links == o.links; }
};

// [Doruk-Aksoy] The place a group has among `far`, -1 for the light's own group or one it does not reach.
inline int ComputeFarPlaceOf(const std::vector<FarPlace> &places, int group)
{
	for (size_t i = 0; i < places.size(); i++)
		if (places[i].group == group) return int(i);
	return -1;
}

// [Doruk-Aksoy] The links in each place's group moved to it, the rest left as the light's own, all still sorted.
template <class GroupOf>
void ComputeSplitLinks(std::vector<unsigned> &links, std::vector<FarPlace> &places, GroupOf groupOf)
{
	size_t kept = 0;
	for (const unsigned id : links)
	{
		const int place = ComputeFarPlaceOf(places, groupOf(id));
		if (place >= 0) places[size_t(place)].links.push_back(id);
		else links[kept++] = id;
	}
	links.resize(kept);
}

}} // namespace zx::dynlights

#endif // ZX_DYNLIGHTS_FARLIGHT_COMPUTE_H
