// [Doruk-Aksoy] The radius a light links its surfaces by.
#include "features/dynlights/computation/linkradius_compute.h"

namespace zx { namespace dynlights {

int64_t ComputeLinkRadius(int64_t wanted, int64_t linked, bool mayKeep, int shrinkPercent)
{
	if (!mayKeep || wanted >= linked) return wanted;
	if (wanted * 100 < linked * shrinkPercent) return wanted;
	return linked;
}

} }
