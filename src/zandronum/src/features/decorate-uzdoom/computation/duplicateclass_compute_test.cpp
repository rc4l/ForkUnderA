// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/decorate-uzdoom/computation/duplicateclass_compute.h"

using namespace zx::decorateuzdoom;

TEST(DuplicateClasses, FirstOrLastWithCaseIgnored)
{
	DuplicateClasses policy = kDuplicateLastWins;
	EXPECT_TRUE(ComputeDuplicateClassesFromText("First", &policy));
	EXPECT_EQ(kDuplicateFirstWins, policy);
	EXPECT_TRUE(ComputeDuplicateClassesFromText("LAST", &policy));
	EXPECT_EQ(kDuplicateLastWins, policy);
}

TEST(DuplicateClasses, OtherWordsRefusedAndThePolicyKept)
{
	DuplicateClasses policy = kDuplicateFirstWins;
	EXPECT_FALSE(ComputeDuplicateClassesFromText("firstly", &policy));
	EXPECT_FALSE(ComputeDuplicateClassesFromText("las", &policy));
	EXPECT_FALSE(ComputeDuplicateClassesFromText("", &policy));
	EXPECT_EQ(kDuplicateFirstWins, policy);
}

TEST(DuplicateClasses, RenamedOnlyWhenTheNameIsTakenAndTheFirstWins)
{
	EXPECT_TRUE(ComputeRenameDuplicateClass(true, kDuplicateFirstWins));
	EXPECT_FALSE(ComputeRenameDuplicateClass(true, kDuplicateLastWins));
	EXPECT_FALSE(ComputeRenameDuplicateClass(false, kDuplicateFirstWins));
	EXPECT_FALSE(ComputeRenameDuplicateClass(false, kDuplicateLastWins));
}

TEST(DuplicateClasses, RenamedToTheNameAtTheFileWithColonsAsAts)
{
	EXPECT_EQ("ZxDup@mod.pk3@actors/dup.txt", ComputeDuplicateClassName("ZxDup", "mod.pk3:actors/dup.txt"));
	EXPECT_EQ("ZxDup@decorate", ComputeDuplicateClassName("ZxDup", "decorate"));
}
