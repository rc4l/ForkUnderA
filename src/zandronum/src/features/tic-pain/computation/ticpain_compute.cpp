// [Doruk-Aksoy] features/tic-pain: PainThreshold judged once a tic, against all the damage an actor took in it.
#include "features/tic-pain/computation/ticpain_compute.h"

#include <cstdint>
#include <unordered_map>

namespace zx { namespace ticpain {

namespace {

// [Doruk-Aksoy] One victim's whole tic.
struct VictimTic
{
	int64_t damage = 0;
	int threshold = 0;
	bool hurts = false, flinched = false;
	size_t hardest = 0;
};

}

bool ComputeWaitsForTic(int threshold)
{
	return threshold > 0;
}

std::vector<size_t> ComputeTicPains(const std::vector<TicHit> &hits)
{
	std::vector<VictimTic> tics;
	std::unordered_map<const void *, size_t> placeOf;
	for (size_t i = 0; i < hits.size(); i++)
	{
		const TicHit &hit = hits[i];
		if (hit.victim == nullptr)
			continue;
		const auto place = placeOf.emplace(hit.victim, tics.size());
		if (place.second)
			tics.emplace_back();
		VictimTic &tic = tics[place.first->second];
		tic.damage += hit.damage;
		tic.threshold = hit.threshold;
		tic.flinched |= hit.flinched;
		if (hit.painful && (!tic.hurts || hit.damage > hits[tic.hardest].damage))
		{
			tic.hurts = true;
			tic.hardest = i;
		}
	}
	std::vector<size_t> pains;
	for (const VictimTic &tic : tics)
	{
		if (tic.hurts && !tic.flinched && tic.damage >= tic.threshold)
			pains.push_back(tic.hardest);
	}
	return pains;
}

} }
