// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/decorateexpr_compute.h"

#include <gtest/gtest.h>

using namespace zx::decorateuzdoom;

TEST(EqualityKind, NumbersCompareAsFloatsOnceEitherSideIsOne)
{
	EXPECT_EQ(kEqCompareInt, ComputeEqualityKind(kEqInt, kEqInt));
	EXPECT_EQ(kEqCompareFloat, ComputeEqualityKind(kEqInt, kEqFloat));
	EXPECT_EQ(kEqCompareFloat, ComputeEqualityKind(kEqFloat, kEqInt));
	EXPECT_EQ(kEqCompareFloat, ComputeEqualityKind(kEqFloat, kEqFloat));
}

TEST(EqualityKind, TwoNamesCompareByNameAndAStringByText)
{
	EXPECT_EQ(kEqCompareName, ComputeEqualityKind(kEqName, kEqName));
	EXPECT_EQ(kEqCompareText, ComputeEqualityKind(kEqString, kEqName));
	EXPECT_EQ(kEqCompareText, ComputeEqualityKind(kEqName, kEqString));
	EXPECT_EQ(kEqCompareText, ComputeEqualityKind(kEqString, kEqString));
}

TEST(EqualityKind, SoundsAndColoursCompareOnlyWithTheirOwnKind)
{
	EXPECT_EQ(kEqCompareRaw, ComputeEqualityKind(kEqSound, kEqSound));
	EXPECT_EQ(kEqCompareRaw, ComputeEqualityKind(kEqColor, kEqColor));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqSound, kEqColor));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqInt, kEqName));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqString, kEqFloat));
	EXPECT_EQ(kEqCompareInvalid, ComputeEqualityKind(kEqOther, kEqOther));
}

TEST(StateByOffset, CountsOnFromTheFrameWithinTheClassStates)
{
	EXPECT_EQ(5, ComputeStateByOffset(3, 2, 10));
	EXPECT_EQ(3, ComputeStateByOffset(3, 0, 10));
	EXPECT_EQ(9, ComputeStateByOffset(3, 6, 10));
	EXPECT_EQ(-1, ComputeStateByOffset(3, 7, 10));
}

TEST(StateByOffset, HoldsTheOffsetTo0Through32767)
{
	EXPECT_EQ(3, ComputeStateByOffset(3, -4, 10));
	EXPECT_EQ(32767, ComputeStateByOffset(0, 40000, 40000));
	EXPECT_EQ(-1, ComputeStateByOffset(-1, 0, 10));
}

TEST(TextEquals, IsCaseSensitiveAndTakesNullAsEmpty)
{
	EXPECT_TRUE(ComputeTextEquals("Doom", "Doom"));
	EXPECT_FALSE(ComputeTextEquals("Doom", "doom"));
	EXPECT_TRUE(ComputeTextEquals(nullptr, ""));
	EXPECT_TRUE(ComputeTextEquals("", nullptr));
	EXPECT_FALSE(ComputeTextEquals("a", nullptr));
}
