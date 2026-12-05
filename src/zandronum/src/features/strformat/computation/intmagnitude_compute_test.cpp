// [Doruk-Aksoy] Tests for intmagnitude_compute: every signed value's magnitude, the most negative ones included.
#include <gtest/gtest.h>

#include <climits>
#include <cstdint>

#include "features/strformat/computation/intmagnitude_compute.h"

using namespace zx::strformat;

// [Doruk-Aksoy] acsolder's FixedDiv(-1.0, 0) printed "-./,),(-*,(" on Linux: -INT_MIN overflowed and GCC dropped the guard for the one digit past INT_MAX.
TEST(IntMagnitude, IntMinIsTwoToTheThirtyFirst)
{
	EXPECT_EQ(ComputeIntMagnitude(INT_MIN), 2147483648u);
}

TEST(IntMagnitude, NegativePositiveAndZero)
{
	EXPECT_EQ(ComputeIntMagnitude(-98304), 98304u);
	EXPECT_EQ(ComputeIntMagnitude(INT_MAX), 2147483647u);
	EXPECT_EQ(ComputeIntMagnitude(0), 0u);
}

TEST(Int64Magnitude, Int64MinIsTwoToTheSixtyThird)
{
	EXPECT_EQ(ComputeInt64Magnitude(INT64_MIN), (uint64_t)1 << 63);
}

TEST(Int64Magnitude, NegativePositiveAndZero)
{
	EXPECT_EQ(ComputeInt64Magnitude(-5000000000LL), 5000000000ull);
	EXPECT_EQ(ComputeInt64Magnitude(INT64_MAX), (uint64_t)INT64_MAX);
	EXPECT_EQ(ComputeInt64Magnitude(0), 0ull);
}
