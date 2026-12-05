// [Doruk-Aksoy] Which sector's chain an actor's back-link heads.
#include "features/gamecopy/computation/actorchains_compute.h"
#include "features/gamecopy/computation/elementindex_compute.h"

namespace zx { namespace gamecopy {

int ComputeChainHead(uintptr_t prev, uintptr_t firstHead, size_t stride, int numSectors)
{
	if (prev == 0 || prev == kUnlinkedPrev) return kChainNone;
	const ptrdiff_t s = ComputeElementIndex(prev, firstHead, stride, numSectors);
	return s >= 0 ? (int)s : kChainAfterActor;
}

void ComputeChainLinksBegin(size_t places, int numSectors, std::vector<int> &firstIn, std::vector<int> &next)
{
	firstIn.assign(numSectors > 0 ? numSectors : 0, -1);
	next.assign(places, -1);
}

bool ComputeChainLinksWhole(const std::vector<RangeCount> &counts)
{
	size_t chained = 0, linked = 0;
	for (const RangeCount &c : counts)
	{
		chained += c.value.chained;
		linked += c.value.linked;
	}
	return linked == chained;
}

}} // namespace zx::gamecopy
