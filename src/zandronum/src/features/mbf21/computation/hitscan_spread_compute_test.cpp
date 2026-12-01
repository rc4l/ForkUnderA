// [rc4l] Tests for the MBF21 hitscan-spread math.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#include "gtest/gtest.h"

#include "features/mbf21/computation/hitscan_spread_compute.h"

using namespace zx::mbf21;

// ---- ComputeHitscanAngleBAM: spread_bam * (rnd1 - rnd2) / 255 ---------------

TEST(Mbf21Spread, EqualRollsGiveNoOffset)
{
	EXPECT_EQ(ComputeHitscanAngleBAM(255000, 128, 128), 0);
	EXPECT_EQ(ComputeHitscanAngleBAM(255000, 0, 0), 0);
	EXPECT_EQ(ComputeHitscanAngleBAM(255000, 255, 255), 0);
}

TEST(Mbf21Spread, ExtremesAreExactlyPlusMinusSpread)
{
	// rnd1=255, rnd2=0 -> spread * 255 / 255 = spread
	EXPECT_EQ(ComputeHitscanAngleBAM(255000, 255, 0), 255000);
	// rnd1=0, rnd2=255 -> -spread
	EXPECT_EQ(ComputeHitscanAngleBAM(255000, 0, 255), -255000);
}

TEST(Mbf21Spread, AntisymmetricInTheRolls)
{
	const int64_t s = 123456;
	EXPECT_EQ(ComputeHitscanAngleBAM(s, 200, 40), -ComputeHitscanAngleBAM(s, 40, 200));
}

TEST(Mbf21Spread, ConcreteValueMatchesFormula)
{
	// 255000 * (200-100) / 255 = 255000 * 100 / 255 = 100000
	EXPECT_EQ(ComputeHitscanAngleBAM(255000, 200, 100), 100000);
}

// [Doruk-Aksoy] UZDoom keeps a negative spread's sign, mirroring each roll.
TEST(Mbf21Spread, NegativeSpreadKeepsItsSign)
{
	EXPECT_EQ(ComputeHitscanAngleBAM(-255000, 255, 0), -255000);
	EXPECT_EQ(ComputeHitscanAngleBAM(-255000, 0, 255), 255000);
}

TEST(Mbf21Spread, LargeBamDoesNotOverflow)
{
	// 45 degrees ~ 0x20000000 BAM; * 255 would overflow 32-bit, but int64 keeps it exact.
	const int64_t bam45 = 0x20000000;
	EXPECT_EQ(ComputeHitscanAngleBAM(bam45, 255, 0), (int)bam45);
	EXPECT_EQ(ComputeHitscanAngleBAM(bam45, 0, 255), -(int)bam45);
}
