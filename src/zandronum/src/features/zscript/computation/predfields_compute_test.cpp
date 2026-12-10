// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/predfields_compute.h"

using zs::ComputeSpansIn;
using zs::ComputeSpansOut;
using zs::FieldSpan;
using zs::PredictedFieldRing;

TEST(PredFields, SpansGoOutInOrderAndBackInPlace)
{
	uint8_t object[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
	const std::vector<FieldSpan> spans = { { 4, 2 }, { 0, 1 }, { 7, 0 } };
	std::vector<uint8_t> blob = { 9 };
	ComputeSpansOut(object, spans, blob);
	EXPECT_EQ((std::vector<uint8_t>{ 5, 6, 1 }), blob);
	uint8_t other[8] = {};
	EXPECT_TRUE(ComputeSpansIn(other, spans, blob));
	EXPECT_EQ((std::vector<uint8_t>{ 1, 0, 0, 0, 5, 6, 0, 0 }), std::vector<uint8_t>(other, other + 8));
}

TEST(PredFields, ABlobOfAnotherSizeWritesNothing)
{
	uint8_t object[4] = { 1, 2, 3, 4 };
	EXPECT_FALSE(ComputeSpansIn(object, { { 0, 2 } }, { 7 }));
	EXPECT_FALSE(ComputeSpansIn(object, { { 0, 2 } }, { 7, 7, 7 }));
	EXPECT_EQ((std::vector<uint8_t>{ 1, 2, 3, 4 }), std::vector<uint8_t>(object, object + 4));
}

TEST(PredFields, TheRingGivesATicOnlyItsOwnBlob)
{
	PredictedFieldRing ring(4);
	EXPECT_EQ(nullptr, ring.At(0));
	ring.Save(5, { 1 });
	ASSERT_NE(nullptr, ring.At(5));
	EXPECT_EQ((std::vector<uint8_t>{ 1 }), *ring.At(5));
	EXPECT_EQ(nullptr, ring.At(9));
	EXPECT_EQ(nullptr, ring.At(6));
	ring.Save(9, { 2 });
	EXPECT_EQ(nullptr, ring.At(5));
	EXPECT_EQ((std::vector<uint8_t>{ 2 }), *ring.At(9));
	ring.Clear();
	EXPECT_EQ(nullptr, ring.At(9));
}
