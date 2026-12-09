// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "movementflags_compute.h"

#include <gtest/gtest.h>

using namespace zx::decorateuzdoom;

TEST(MovementFlagsCompute, AMonsterIsHurtByAFallOnlyWhenTheMapOrItsOwnFlagSaysSo)
{
	EXPECT_FALSE(ComputeMonsterFallsHurt(false, false));
	EXPECT_TRUE(ComputeMonsterFallsHurt(true, false));
	EXPECT_TRUE(ComputeMonsterFallsHurt(false, true));
	EXPECT_TRUE(ComputeMonsterFallsHurt(true, true));
}

TEST(MovementFlagsCompute, NoFrictionLiftsTheWaterAndCrouchSpeedCapsButNotWallRunning)
{
	EXPECT_FALSE(ComputeMoveSpeedCapped(false, false, false, false));
	EXPECT_TRUE(ComputeMoveSpeedCapped(false, true, false, false));
	EXPECT_TRUE(ComputeMoveSpeedCapped(false, false, true, false));
	EXPECT_FALSE(ComputeMoveSpeedCapped(false, true, false, true));
	EXPECT_FALSE(ComputeMoveSpeedCapped(false, false, true, true));
	EXPECT_TRUE(ComputeMoveSpeedCapped(true, false, false, true));
}

TEST(MovementFlagsCompute, ASpectralPuffIsNotHeldToTheSpectralInflictorRules)
{
	EXPECT_TRUE(ComputeSpectralInflictor(true, false));
	EXPECT_FALSE(ComputeSpectralInflictor(true, true));
	EXPECT_FALSE(ComputeSpectralInflictor(false, false));
	EXPECT_FALSE(ComputeSpectralInflictor(false, true));
}
