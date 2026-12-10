// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "gtest/gtest.h"
#include "features/zscript/computation/floatliteral_compute.h"

TEST(FloatLiteral, FourDecimalsAndASingleSuffix)
{
	EXPECT_EQ(zs::ComputeFloatLiteral(0.5, false), "0.5000");
	EXPECT_EQ(zs::ComputeFloatLiteral(-2.25, true), "-2.2500f");
}

// [rc4l] UZDoom's library has defaults this large, whose digits overran the printer's 32-byte buffer under AddressSanitizer.
TEST(FloatLiteral, AValueLongerThanAnyFixedBufferIsWrittenWhole)
{
	const std::string text = zs::ComputeFloatLiteral(1e300, true);
	ASSERT_EQ(text.size(), 301u + 5u + 1u);
	EXPECT_EQ(text.substr(0, 1), "1");
	EXPECT_EQ(text.substr(text.size() - 6), ".0000f");
}
