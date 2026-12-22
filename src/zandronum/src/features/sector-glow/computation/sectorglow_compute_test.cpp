// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/sector-glow/computation/sectorglow_compute.h"

#include <gtest/gtest.h>

using namespace zx::sectorglow;

namespace {
const float kRed[3] = { 1.f, 0.f, 0.f };
}

TEST(SectorGlow, NoOverrideTakesTheFlatsGlowWhateverItsHeight)
{
	const Glow g = ComputePlaneGlow(kGlowFromFlat, 0.f, true, kRed, 64.f);
	EXPECT_TRUE(g.on);
	EXPECT_FLOAT_EQ(1.f, g.r);
	EXPECT_FLOAT_EQ(64.f, g.height);
	EXPECT_FALSE(ComputePlaneGlow(kGlowFromFlat, 32.f, false, kRed, 64.f).on);
	// [Doruk-Aksoy] UZDoom's texture branch glows even at height 0.
	EXPECT_TRUE(ComputePlaneGlow(kGlowFromFlat, 0.f, true, kRed, 0.f).on);
}

TEST(SectorGlow, AnOverrideIsItsOwnColourGlowingWhileItHasHeight)
{
	const Glow g = ComputePlaneGlow(0x0000ff40u, 48.f, true, kRed, 64.f);
	EXPECT_TRUE(g.on);
	EXPECT_FLOAT_EQ(0.f, g.r);
	EXPECT_FLOAT_EQ(1.f, g.g);
	EXPECT_FLOAT_EQ(64 / 255.f, g.b);
	EXPECT_FLOAT_EQ(48.f, g.height);
	EXPECT_FALSE(ComputePlaneGlow(0x00ff0000u, 0.f, true, kRed, 64.f).on);
	EXPECT_FALSE(ComputePlaneGlow(0x00ff0000u, -8.f, false, kRed, 64.f).on);
}

TEST(SectorGlow, OffHidesEvenAGlowingFlat)
{
	EXPECT_FALSE(ComputePlaneGlow(kGlowOff, 64.f, true, kRed, 64.f).on);
}

// [Doruk-Aksoy] UZDoom: red -1 is off, and black is 0, the flat's own glow.
TEST(SectorGlow, AcsColoursAreBytesRedMinusOneOff)
{
	EXPECT_EQ(0x00ff8040u, ComputeAcsGlowColor(255, 128, 64));
	EXPECT_EQ(kGlowOff, ComputeAcsGlowColor(-1, 0, 0));
	EXPECT_EQ(kGlowFromFlat, ComputeAcsGlowColor(0, 0, 0));
	EXPECT_EQ(0x00010203u, ComputeAcsGlowColor(257, 2, 3));
}

TEST(SectorGlow, SpecialColoursTurnOffOnANegativeHeight)
{
	EXPECT_EQ(0x0000ff00u, ComputeSpecialGlowColor(32, 0, 255, 0));
	EXPECT_EQ(kGlowOff, ComputeSpecialGlowColor(-1, 0, 255, 0));
	EXPECT_EQ(kGlowFromFlat, ComputeSpecialGlowColor(16, 0, 0, 0));
}

TEST(SectorGlow, FlatGlowsAreSameOnlyWhenEveryPartIs)
{
	const FlatGlow a = { true, { 1.f, 0.5f, 0.25f }, 64.f };
	FlatGlow b = a;
	EXPECT_TRUE(ComputeSameFlatGlow(a, b));
	b.glows = false;
	EXPECT_FALSE(ComputeSameFlatGlow(a, b));
	for (int i = 0; i < 3; i++)
	{
		b = a;
		b.color[i] = 0.f;
		EXPECT_FALSE(ComputeSameFlatGlow(a, b));
	}
	b = a;
	b.height = 32.f;
	EXPECT_FALSE(ComputeSameFlatGlow(a, b));
}
