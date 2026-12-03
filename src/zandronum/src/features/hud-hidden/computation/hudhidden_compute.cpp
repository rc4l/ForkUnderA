#include "hudhidden_compute.h"

namespace zx { namespace hudhidden {

int ComputeHiddenParts(int parts, bool hasHud)
{
	return hasHud ? (parts & kAllParts) : 0;
}

bool ComputePartHidden(int hidden, int part)
{
	return (hidden & part) != 0;
}

}} // namespace zx::hudhidden
