// [Doruk-Aksoy] The radius a light links its surfaces by, kept a while as the light shrinks, so a size that changes with its carrier's frames does not walk again each time.
#ifndef ZX_LINKRADIUS_COMPUTE_H
#define ZX_LINKRADIUS_COMPUTE_H

#include <cstdint>

namespace zx { namespace dynlights {

// [Doruk-Aksoy] The share of the linked radius a light may shrink to and keep its surfaces, in percent.
constexpr int kLinkShrinkPercent = 75;

// [Doruk-Aksoy] The wanted radius when it grows, when keeping is off, or below shrinkPercent of the linked one; else the linked one, whose extra surfaces lie past the drawn light and take none of it.
int64_t ComputeLinkRadius(int64_t wanted, int64_t linked, bool mayKeep, int shrinkPercent);

} }

#endif
