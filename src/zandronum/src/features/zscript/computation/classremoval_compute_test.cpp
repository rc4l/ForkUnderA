// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/classremoval_compute.h"

TEST(ClassRemoval, ClassesBeforeTheMarkSurvive)
{
	EXPECT_TRUE(zs::ComputeSurvivesRemoval(0, 1));
	EXPECT_TRUE(zs::ComputeSurvivesRemoval(9, 10));
	EXPECT_FALSE(zs::ComputeSurvivesRemoval(10, 10));
	EXPECT_FALSE(zs::ComputeSurvivesRemoval(11, 10));
}
