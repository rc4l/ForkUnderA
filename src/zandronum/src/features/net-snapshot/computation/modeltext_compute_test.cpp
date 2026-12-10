// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "modeltext_compute.h"
#include <gtest/gtest.h>

#include <cstring>

using namespace zx::netsnapshot;

// [Kaori-Chani] Every actor's text goes but a routed cosmetic's, whose client copy makes its own.
TEST(SnapshotModelText, SendsAtEveryLevelButForARoutedCosmetic)
{
	EXPECT_TRUE(ComputeModelTextSends(true, false));
	EXPECT_TRUE(ComputeModelTextSends(false, false));
	EXPECT_TRUE(ComputeModelTextSends(true, true));
	EXPECT_FALSE(ComputeModelTextSends(false, true));
}

// [Kaori-Chani] A net id keeps its latest text, and its own alone.
TEST(SnapshotModelText, AnIdKeepsItsLatestText)
{
	std::map<unsigned int, std::string> kept;
	EXPECT_TRUE(ComputeKeepModelText(kept, 7, "first"));
	EXPECT_TRUE(ComputeKeepModelText(kept, 7, "second"));
	EXPECT_TRUE(ComputeKeepModelText(kept, 9, "other"));
	ASSERT_NE(nullptr, ComputeKeptModelText(kept, 7));
	EXPECT_STREQ("second", ComputeKeptModelText(kept, 7));
	EXPECT_STREQ("other", ComputeKeptModelText(kept, 9));
	EXPECT_EQ(nullptr, ComputeKeptModelText(kept, 8));
}

// [Kaori-Chani] An empty text, the class's own models again, forgets the id; so does a null one.
TEST(SnapshotModelText, AnEmptyTextForgetsTheId)
{
	std::map<unsigned int, std::string> kept;
	ComputeKeepModelText(kept, 7, "first");
	ComputeKeepModelText(kept, 9, "other");
	EXPECT_TRUE(ComputeKeepModelText(kept, 7, ""));
	EXPECT_EQ(nullptr, ComputeKeptModelText(kept, 7));
	EXPECT_TRUE(ComputeKeepModelText(kept, 9, nullptr));
	EXPECT_EQ(nullptr, ComputeKeptModelText(kept, 9));
	EXPECT_TRUE(kept.empty());
	EXPECT_TRUE(ComputeKeepModelText(kept, 5, ""));
	EXPECT_TRUE(kept.empty());
}

// [Kaori-Chani] Id 0 names no actor, so nothing is kept for it and nothing it held is touched.
TEST(SnapshotModelText, IdZeroKeepsNothing)
{
	std::map<unsigned int, std::string> kept;
	ComputeKeepModelText(kept, 7, "first");
	EXPECT_FALSE(ComputeKeepModelText(kept, 0, "text"));
	EXPECT_FALSE(ComputeKeepModelText(kept, 0, ""));
	EXPECT_EQ(1u, kept.size());
	EXPECT_EQ(nullptr, ComputeKeptModelText(kept, 0));
}
