// [Doruk-Aksoy] Skill HealthFactor's share of a health pickup; see healthfactor_compute.h.
#include "healthfactor_compute.h"

namespace zx
{

int ComputeHealthPickupAmount(int amount, int64_t factor)
{
	const int64_t scaled = (static_cast<int64_t>(amount) * factor) >> 16;
	return scaled < 1 ? 1 : static_cast<int>(scaled);
}

} // namespace zx
