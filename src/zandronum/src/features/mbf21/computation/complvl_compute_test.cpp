// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include <cstring>

#include "features/mbf21/computation/complvl_compute.h"

using namespace zx::mbf21;

namespace {

Complevel Of(const char *text) { return ComputeComplevel(text, strlen(text)); }

} // namespace

TEST(Complevel, EachNameInAnyCase)
{
	EXPECT_EQ(Complevel::Vanilla, Of("vanilla"));
	EXPECT_EQ(Complevel::Boom, Of("BOOM"));
	EXPECT_EQ(Complevel::Mbf, Of("Mbf"));
	EXPECT_EQ(Complevel::Mbf21, Of("mbf21"));
}

TEST(Complevel, TheLumpMustBeTheNameAlone)
{
	// [Doruk-Aksoy] uzdoom@a241ab97f8: whitespace around the name is stripped, so a lump saved with a newline names its level.
	EXPECT_EQ(Complevel::Mbf21, Of("mbf21\n"));
	EXPECT_EQ(Complevel::Boom, Of(" boom"));
	EXPECT_EQ(Complevel::Vanilla, Of("\t vanilla\r\n"));
	EXPECT_EQ(Complevel::None, Of("   "));
	EXPECT_EQ(Complevel::Boom, ComputeComplevel("boom\0x", 6));
	EXPECT_EQ(Complevel::None, Of("mbf 21"));
	EXPECT_EQ(Complevel::None, Of("\xa0mbf"));
	EXPECT_EQ(Complevel::None, Of("mbf2"));
	EXPECT_EQ(Complevel::None, Of("vanillaz"));
	EXPECT_EQ(Complevel::None, Of("doom2"));
	EXPECT_EQ(Complevel::None, Of(""));
	EXPECT_EQ(Complevel::Mbf, ComputeComplevel("mbf21", 3));
}

TEST(ReservedLineFlag, OffItDropsOnlyItsOwnBit)
{
	EXPECT_EQ(0x2000u | 0x1000u | 0x1u, ComputeReservedLineFlags(0x2000u | 0x1000u | kReservedLineFlag | 0x1u, false));
	EXPECT_EQ(0x2000u, ComputeReservedLineFlags(0x2000u, false));
}

TEST(ReservedLineFlag, OnItKeepsTheVanillaFlagsOfALineCarryingIt)
{
	EXPECT_EQ(0x1u | 0x100u, ComputeReservedLineFlags(0x2000u | 0x1000u | kReservedLineFlag | 0x1u | 0x100u, true));
	EXPECT_EQ(0x2000u | 0x1u, ComputeReservedLineFlags(0x2000u | 0x1u, true));
}
