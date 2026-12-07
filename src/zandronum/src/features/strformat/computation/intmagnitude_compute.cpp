// [Doruk-Aksoy] See intmagnitude_compute.h.
#include "features/strformat/computation/intmagnitude_compute.h"

namespace zx { namespace strformat {

unsigned int ComputeIntMagnitude(int v)
{
	return v < 0 ? 0u - (unsigned int)v : (unsigned int)v;
}

uint64_t ComputeInt64Magnitude(int64_t v)
{
	return v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v;
}

}} // namespace zx::strformat
