#include "features/join-admission/computation/admission_compute.h"

#include <cstddef>
#include <vector>

namespace zx { namespace joinadmission {

Admission ComputeAdmission(const std::vector<SlotFacts> &slots, int maxPerAddress, int maybeGoneTics, int goneTics)
{
	int others = 0;
	int longestSilence = -1;
	for (const SlotFacts &slot : slots)
	{
		if (!slot.taken || !slot.sameHost || slot.own)
			continue;
		++others;
		if (slot.proven && !slot.extra && slot.silentTics > longestSilence)
			longestSilence = slot.silentTics;
	}
	if (maxPerAddress <= 0 || others < maxPerAddress)
		return Admission::Normal;
	if (others > maxPerAddress || longestSilence < maybeGoneTics)
		return Admission::Refuse;
	return longestSilence >= goneTics ? Admission::Extra : Admission::EarlyExtra;
}

int ComputeWhoYields(const std::vector<SlotFacts> &slots, bool joinerIsExtra)
{
	int oldest = -1;
	for (size_t i = 0; i < slots.size(); ++i)
	{
		const SlotFacts &slot = slots[i];
		if (!slot.taken)
			continue;
		if (slot.extra && !joinerIsExtra)
			return static_cast<int>(i);
		if (slot.proven || slot.waitedTics < kProveTics)
			continue;
		if (oldest < 0 || slot.waitedTics > slots[oldest].waitedTics)
			oldest = static_cast<int>(i);
	}
	return oldest;
}

bool ComputeExtraExpired(const SlotFacts &slot)
{
	return slot.taken && slot.extra && !slot.proven && slot.waitedTics >= kProveTics;
}

bool ComputeOverLimit(const std::vector<SlotFacts> &slots, int extra, int replaced, int maxPerAddress)
{
	int others = 0;
	for (int i = 0; i < static_cast<int>(slots.size()); ++i)
		if (i != extra && i != replaced && slots[i].taken && slots[i].sameHost)
			++others;
	return maxPerAddress > 0 && others >= maxPerAddress;
}

}} // namespace zx::joinadmission
