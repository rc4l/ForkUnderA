// [Doruk-Aksoy] Skill HealthFactor's share of a health pickup, apart from the engine.
#ifndef ZX_HEALTHFACTOR_COMPUTE_H
#define ZX_HEALTHFACTOR_COMPUTE_H

#include <cstdint>

namespace zx
{

// [Doruk-Aksoy] A positive pickup amount scaled by a 16.16 factor, at least 1, as uzdoom@f7cdb28eac's P_GiveBody gives it.
int ComputeHealthPickupAmount(int amount, int64_t factor);

} // namespace zx

#endif
