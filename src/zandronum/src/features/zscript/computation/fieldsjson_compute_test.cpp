// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include <limits>

#include "features/zscript/computation/fieldsjson_compute.h"

using zs::ComputeFieldsJson;
using zs::ComputeJsonNumber;
using zs::FieldValues;

TEST(FieldsJson, NoFieldsIsAnEmptyObject)
{
	EXPECT_EQ(ComputeFieldsJson({}), "{}");
}

TEST(FieldsJson, EachFieldListsItsValuesInOrder)
{
	const std::vector<FieldValues> fields = { { "count", { "3" } }, { "pos", { "1", "2.5", "-4" } }, { "none", {} }, { "say \"hi\"", { "\"x\"" } } };
	EXPECT_EQ(ComputeFieldsJson(fields), "{\"count\":[3],\"pos\":[1,2.5,-4],\"none\":[],\"say \\\"hi\\\"\":[\"x\"]}");
}

TEST(FieldsJson, WholeNumbersPrintWithoutAFraction)
{
	EXPECT_EQ(ComputeJsonNumber(0), "0");
	EXPECT_EQ(ComputeJsonNumber(-12), "-12");
	EXPECT_EQ(ComputeJsonNumber(4096.0), "4096");
}

TEST(FieldsJson, OtherNumbersKeepEveryDigit)
{
	EXPECT_EQ(ComputeJsonNumber(0.25), "0.25");
	EXPECT_EQ(ComputeJsonNumber(0.1), "0.10000000000000001");
	EXPECT_EQ(ComputeJsonNumber(1e300), "1.0000000000000001e+300");
}

TEST(FieldsJson, NumbersJsonCannotHoldAreNull)
{
	EXPECT_EQ(ComputeJsonNumber(std::numeric_limits<double>::infinity()), "null");
	EXPECT_EQ(ComputeJsonNumber(std::numeric_limits<double>::quiet_NaN()), "null");
}
