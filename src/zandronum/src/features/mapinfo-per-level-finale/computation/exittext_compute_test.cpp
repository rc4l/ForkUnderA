// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/mapinfo-per-level-finale/computation/exittext_compute.h"

using namespace zx::finale;

TEST(ExitTextKeys, AnEndingLooksUpItsExitAlone)
{
	ExitKey keys[2];
	ASSERT_EQ(1, ComputeExitTextKeys(true, true, false, keys));
	EXPECT_EQ(ExitKey::Secret, keys[0]);
	ASSERT_EQ(1, ComputeExitTextKeys(true, false, true, keys));
	EXPECT_EQ(ExitKey::Normal, keys[0]);
	ASSERT_EQ(1, ComputeExitTextKeys(true, false, false, keys));
	EXPECT_EQ(ExitKey::Normal, keys[0]);
}

TEST(ExitTextKeys, ALevelEndLooksUpItsExitThenTheNextMap)
{
	ExitKey keys[2];
	ASSERT_EQ(2, ComputeExitTextKeys(false, true, true, keys));
	EXPECT_EQ(ExitKey::Secret, keys[0]);
	EXPECT_EQ(ExitKey::NextMap, keys[1]);
	ASSERT_EQ(2, ComputeExitTextKeys(false, false, true, keys));
	EXPECT_EQ(ExitKey::Normal, keys[0]);
	ASSERT_EQ(1, ComputeExitTextKeys(false, false, false, keys));
	EXPECT_EQ(ExitKey::NextMap, keys[0]);
}

TEST(FinaleSource, AnEndingShowsTheMapsTextThenTheClustersUnlessTurnedOff)
{
	FinaleFacts f;
	f.ending = true;
	f.singlePlayer = false;
	EXPECT_EQ(FinaleSource::ClusterExit, ComputeFinaleSource(f));
	f.mapEntryFound = true;
	EXPECT_EQ(FinaleSource::ClusterExit, ComputeFinaleSource(f));
	f.mapEntryHasText = true;
	EXPECT_EQ(FinaleSource::MapText, ComputeFinaleSource(f));
	f.mapEntryFound = false;
	f.noClusterText = true;
	EXPECT_EQ(FinaleSource::None, ComputeFinaleSource(f));
}

TEST(FinaleSource, ALevelEndShowsNothingOutsideSinglePlayer)
{
	FinaleFacts f;
	f.singlePlayer = false;
	f.mapEntryFound = f.mapEntryHasText = f.nextClusterHasEnterText = true;
	EXPECT_EQ(FinaleSource::None, ComputeFinaleSource(f));
}

TEST(FinaleSource, AFoundEntryWinsAndAClearedOneShowsNothing)
{
	FinaleFacts f;
	f.mapEntryFound = true;
	f.nextClusterHasEnterText = true;
	EXPECT_EQ(FinaleSource::None, ComputeFinaleSource(f));
	f.mapEntryHasText = true;
	EXPECT_EQ(FinaleSource::MapText, ComputeFinaleSource(f));
}

TEST(FinaleSource, ClusterTextsShowOnlyBetweenClustersUnlessForced)
{
	FinaleFacts f;
	f.nextClusterHasEnterText = f.thisClusterHasExitText = true;
	EXPECT_EQ(FinaleSource::ClusterEnter, ComputeFinaleSource(f));
	f.nextClusterHasEnterText = false;
	EXPECT_EQ(FinaleSource::ClusterExit, ComputeFinaleSource(f));
	f.thisClusterHasExitText = false;
	EXPECT_EQ(FinaleSource::None, ComputeFinaleSource(f));
	f.thisClusterHasExitText = true;
	f.sameCluster = true;
	EXPECT_EQ(FinaleSource::None, ComputeFinaleSource(f));
	f.forceClusterText = true;
	EXPECT_EQ(FinaleSource::ClusterExit, ComputeFinaleSource(f));
	f.noClusterText = true;
	EXPECT_EQ(FinaleSource::None, ComputeFinaleSource(f));
}
