// [Doruk-Aksoy] The subsectors' light lists a tic's end staged taken into the kept ones.
#include "features/gamecopy/computation/lightlists_compute.h"

namespace zx { namespace gamecopy {

void ComputeTakeStaged(const std::vector<int> &changed, StagedLists &staged, std::vector<std::vector<int>> &lists)
{
	size_t start = 0;
	for (size_t k = 0; k < staged.end.size() && k < changed.size(); k++)
	{
		const int s = changed[k];
		if (s >= 0 && s < (int)lists.size()) lists[s].assign(staged.items.begin() + start, staged.items.begin() + staged.end[k]);
		start = staged.end[k];
	}
	staged.end.clear();
	staged.items.clear();
}

}} // namespace zx::gamecopy
