// [Doruk-Aksoy] Each subsector's light list kept from fill to fill, only those a light joined or left read again: as the tic ends into runs of their own while frames read the kept lists, then taken into those between tics.
#ifndef ZX_LIGHTLISTS_COMPUTE_H
#define ZX_LIGHTLISTS_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] One run of items an entry of a list of changed subsectors, in its order, entry k's ending at end[k].
struct StagedLists
{
	std::vector<size_t> end;
	std::vector<int> items;
};

// [Doruk-Aksoy] The runs of changed's entries from `from` on read by lightsOf(subsector, items), which appends one's list, those before it kept as they are.
template <class LightsOf>
void ComputeStageLists(const std::vector<int> &changed, size_t from, StagedLists &staged, LightsOf lightsOf)
{
	if (from < staged.end.size())
	{
		staged.items.resize(from > 0 ? staged.end[from - 1] : 0);
		staged.end.resize(from);
	}
	for (size_t k = staged.end.size(); k < changed.size(); k++)
	{
		lightsOf(changed[k], staged.items);
		staged.end.push_back(staged.items.size());
	}
}

// [Doruk-Aksoy] Each staged run put in place of its subsector's list, a subsector outside lists ignored, and nothing staged after.
void ComputeTakeStaged(const std::vector<int> &changed, StagedLists &staged, std::vector<std::vector<int>> &lists);

// [Doruk-Aksoy] Which record of count holds each slot, slotOf(record) naming a record's, -1 for a slot none holds; a record without a slot is left out.
template <class SlotOf>
void ComputePlacesOfSlots(int count, SlotOf slotOf, std::vector<int> &places)
{
	places.assign(places.size(), -1);
	for (int i = 0; i < count; i++)
	{
		const int slot = slotOf(i);
		if (slot < 0) continue;
		if (slot >= (int)places.size()) places.resize((size_t)slot + 1, -1);
		places[slot] = i;
	}
}

}} // namespace zx::gamecopy

#endif
