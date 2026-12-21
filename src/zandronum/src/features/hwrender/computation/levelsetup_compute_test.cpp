// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/levelsetup_compute.h"

#include <gtest/gtest.h>

using namespace zx::hwrender;

// [Doruk-Aksoy] A TITLEMAP's title is a level like a played one, which the backend drew black when it set up only those.
TEST(LevelSetup, APlayedLevelAndATitleLevelAreBothShown)
{
	EXPECT_TRUE(ComputeLevelShown(true, false));
	EXPECT_TRUE(ComputeLevelShown(false, true));
	EXPECT_FALSE(ComputeLevelShown(false, false));
}

// [Doruk-Aksoy] A scene left from the level before is not this one's: fua_diligent_shot drew it at a title never set up and crashed on its freed materials.
TEST(LevelSetup, OnlyThisLevelsFinishedSetupIsCurrent)
{
	LevelSetup s = ComputeLevelSetupStart();
	ComputeLevelSetupForLevel(s, 5);
	EXPECT_FALSE(ComputeLevelSetupCurrent(s, 5));
	ComputeLevelSetupBaked(s);
	EXPECT_FALSE(ComputeLevelSetupCurrent(s, 5));
	ComputeLevelSetupUploaded(s, true);
	EXPECT_TRUE(ComputeLevelSetupCurrent(s, 5));
	EXPECT_FALSE(ComputeLevelSetupCurrent(s, 6));
}

TEST(LevelSetup, ANewLevelBakesThenUploads)
{
	LevelSetup s = ComputeLevelSetupStart();
	ComputeLevelSetupForLevel(s, 3);
	EXPECT_EQ(kSetupArm, s.state);
	ComputeLevelSetupBaked(s);
	EXPECT_EQ(kSetupBaked, s.state);
	ComputeLevelSetupUploaded(s, true);
	EXPECT_EQ(kSetupReady, s.state);
	// [rc4l] The same level again changes nothing; a new one starts over.
	ComputeLevelSetupForLevel(s, 3);
	EXPECT_EQ(kSetupReady, s.state);
	ComputeLevelSetupForLevel(s, 4);
	EXPECT_EQ(kSetupArm, s.state);
	EXPECT_EQ(0, s.tries);
}

TEST(LevelSetup, AFailedUploadRearmsUntilItGivesUp)
{
	LevelSetup s = ComputeLevelSetupStart();
	ComputeLevelSetupForLevel(s, 1);
	for (int i = 1; i < kSetupMaxTries; i++)
	{
		ComputeLevelSetupUploaded(s, false);
		EXPECT_EQ(kSetupArm, s.state);
	}
	ComputeLevelSetupUploaded(s, false);
	EXPECT_EQ(kSetupGaveUp, s.state);
}

TEST(LevelSetup, GivingUpIsFatalOnlyWithNothingElseToDrawTheLevel)
{
	LevelSetup s = ComputeLevelSetupStart();
	EXPECT_FALSE(ComputeLevelSetupFatal(s, true));
	s.state = kSetupReady;
	EXPECT_FALSE(ComputeLevelSetupFatal(s, true));
	s.state = kSetupGaveUp;
	EXPECT_TRUE(ComputeLevelSetupFatal(s, true));
	EXPECT_FALSE(ComputeLevelSetupFatal(s, false));
}
