// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/server-browser/computation/joinrecheck_compute.h"

#include <gtest/gtest.h>

using zx::ComputeJoinRecheckStep;
using zx::JoinRecheckStep;

TEST(ComputeJoinRecheckStep, WaitsWhileTheQuestionIsOut)
{
	EXPECT_EQ(JoinRecheckStep::Wait, ComputeJoinRecheckStep(true, true, 0, 5000));
	EXPECT_EQ(JoinRecheckStep::Wait, ComputeJoinRecheckStep(true, true, 4999, 5000));
}

TEST(ComputeJoinRecheckStep, JoinsOnceTheServerAnswered)
{
	// [Doruk-Aksoy] The Eviternity II report: the fresh answer, not the session's first, decides the files.
	EXPECT_EQ(JoinRecheckStep::Join, ComputeJoinRecheckStep(false, true, 120, 5000));
}

TEST(ComputeJoinRecheckStep, JoinsOnWhatItLastHeardWhenTheServerIsSilent)
{
	EXPECT_EQ(JoinRecheckStep::Join, ComputeJoinRecheckStep(true, true, 5000, 5000));
	EXPECT_EQ(JoinRecheckStep::Join, ComputeJoinRecheckStep(false, true, 4000, 5000));
}

TEST(ComputeJoinRecheckStep, ARowThatLeftTheListIsGone)
{
	EXPECT_EQ(JoinRecheckStep::Gone, ComputeJoinRecheckStep(false, false, 4000, 5000));
	EXPECT_EQ(JoinRecheckStep::Gone, ComputeJoinRecheckStep(true, false, 5000, 5000));
}
