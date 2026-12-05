// [Doruk-Aksoy] A signed integer's magnitude as its unsigned type, for FString's %d (zstrformat.cpp), whose -INT_MIN overflowed.
#ifndef ZX_INTMAGNITUDE_COMPUTE_H
#define ZX_INTMAGNITUDE_COMPUTE_H

#include <cstdint>

namespace zx { namespace strformat {

// [Doruk-Aksoy] v's magnitude, negated in unsigned arithmetic so INT_MIN gives 2147483648 rather than an overflow GCC may assume away.
unsigned int ComputeIntMagnitude(int v);

// [Doruk-Aksoy] ComputeIntMagnitude for 64 bits, INT64_MIN giving 2^63.
uint64_t ComputeInt64Magnitude(int64_t v);

}} // namespace zx::strformat

#endif
