// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/fieldreads_compute.h"

#include <gtest/gtest.h>
#include <string>

using namespace zx::decorateuzdoom;

TEST(DecorateFieldReads, FlagFieldNamesTheFlagAfterItsB)
{
	EXPECT_EQ(std::string(ComputeFlagFieldName("bSHOOTABLE")), "SHOOTABLE");
	EXPECT_EQ(std::string(ComputeFlagFieldName("BNoGravity")), "NoGravity");
	EXPECT_EQ(ComputeFlagFieldName("b"), nullptr);
	EXPECT_EQ(ComputeFlagFieldName("health"), nullptr);
	EXPECT_EQ(ComputeFlagFieldName(""), nullptr);
	EXPECT_EQ(ComputeFlagFieldName(nullptr), nullptr);
}

TEST(DecorateFieldReads, BloodColorReadsWithFullAlphaOnceSetAndZeroUnset)
{
	EXPECT_EQ(ComputeBloodColorRead(0), 0u);
	EXPECT_EQ(ComputeBloodColorRead(0x05FF0000u), 0xFFFF0000u);
	EXPECT_EQ(ComputeBloodColorRead(0x07000000u), 0xFF000000u);
}
