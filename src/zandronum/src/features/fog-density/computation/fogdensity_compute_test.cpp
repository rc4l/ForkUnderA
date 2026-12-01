// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fog-density/computation/fogdensity_compute.h"

#include <gtest/gtest.h>

using namespace zx::fogdensity;

TEST(FogDensity, AScriptsArgumentIsHalvedThenHeldToAByte)
{
	EXPECT_EQ(0, ComputeAcsFogDensity(0));
	EXPECT_EQ(0, ComputeAcsFogDensity(1));
	EXPECT_EQ(64, ComputeAcsFogDensity(128));
	EXPECT_EQ(255, ComputeAcsFogDensity(510));
	EXPECT_EQ(255, ComputeAcsFogDensity(4000));
	EXPECT_EQ(0, ComputeAcsFogDensity(-300));
}

TEST(FogDensity, AMapsKeyIsHeldTo512ThenHalved)
{
	EXPECT_EQ(0, ComputeUdmfFogDensity(0));
	EXPECT_EQ(50, ComputeUdmfFogDensity(100));
	EXPECT_EQ(50, ComputeUdmfFogDensity(101));
	EXPECT_EQ(256, ComputeUdmfFogDensity(512));
	EXPECT_EQ(256, ComputeUdmfFogDensity(9000));
	EXPECT_EQ(0, ComputeUdmfFogDensity(-40));
}
