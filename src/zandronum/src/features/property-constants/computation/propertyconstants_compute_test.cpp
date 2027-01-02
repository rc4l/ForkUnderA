// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/property-constants/computation/propertyconstants_compute.h"

#include <gtest/gtest.h>

#include <string>

namespace
{

TEST(PropertyConstants, AnIntegerConstantGivesTheValue)
{
	EXPECT_EQ(nullptr, zx::ComputePropertyConstantProblem(zx::PropertyConstantKind::Int));
}

TEST(PropertyConstants, EveryOtherNameSaysWhy)
{
	EXPECT_EQ(std::string("is not a known constant"), zx::ComputePropertyConstantProblem(zx::PropertyConstantKind::Missing));
	EXPECT_EQ(std::string("is not a constant"), zx::ComputePropertyConstantProblem(zx::PropertyConstantKind::NotConstant));
	EXPECT_EQ(std::string("is a float constant, where an integer is needed"), zx::ComputePropertyConstantProblem(zx::PropertyConstantKind::Float));
}

TEST(PropertyConstants, AnUnlistedKindGivesNoProblem)
{
	EXPECT_EQ(nullptr, zx::ComputePropertyConstantProblem(static_cast<zx::PropertyConstantKind>(99)));
}

TEST(PropertyConstants, OnlyTheEmptyStringIsAnEmptyNumber)
{
	EXPECT_TRUE(zx::ComputeIsEmptyPropertyNumber(""));
	EXPECT_FALSE(zx::ComputeIsEmptyPropertyNumber(" "));
	EXPECT_FALSE(zx::ComputeIsEmptyPropertyNumber("0"));
	EXPECT_FALSE(zx::ComputeIsEmptyPropertyNumber("DMG_FIRE"));
}

} // namespace
