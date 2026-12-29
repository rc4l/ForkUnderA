// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/computation/setting_compute.h"

#include <gtest/gtest.h>

using namespace zx::smartchase;

TEST(SmartChaseSetting, KeyCountsAsTheCvarDoes)
{
	Who who = Who::Unset;
	EXPECT_TRUE(ComputeWhoFromKey(0, who));
	EXPECT_EQ(who, Who::Nobody);
	EXPECT_TRUE(ComputeWhoFromKey(1, who));
	EXPECT_EQ(who, Who::Flagged);
	EXPECT_TRUE(ComputeWhoFromKey(2, who));
	EXPECT_EQ(who, Who::Everyone);
}

TEST(SmartChaseSetting, OtherNumbersLeaveTheChoiceAlone)
{
	Who who = Who::Flagged;
	EXPECT_FALSE(ComputeWhoFromKey(-1, who));
	EXPECT_FALSE(ComputeWhoFromKey(3, who));
	EXPECT_EQ(who, Who::Flagged);
}

TEST(SmartChaseSetting, MapThenGameThenServer)
{
	EXPECT_EQ(ComputeSetting(Who::Unset, Who::Unset, 1), 1);
	EXPECT_EQ(ComputeSetting(Who::Unset, Who::Unset, 0), 0);
	EXPECT_EQ(ComputeSetting(Who::Unset, Who::Everyone, 0), 2);
	EXPECT_EQ(ComputeSetting(Who::Nobody, Who::Everyone, 2), 0);
	EXPECT_EQ(ComputeSetting(Who::Flagged, Who::Unset, 2), 1);
	EXPECT_EQ(ComputeSetting(Who::Everyone, Who::Nobody, 0), 2);
}
