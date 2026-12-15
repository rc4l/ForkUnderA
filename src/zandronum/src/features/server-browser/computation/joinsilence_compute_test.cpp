// [rc4l] Tests for joinsilence_compute: how long a join's server has been silent, and when the join gives up.
#include <gtest/gtest.h>

#include "features/server-browser/computation/joinsilence_compute.h"

#include <string>

using namespace zx;

namespace
{

TEST(JoinSilence, GrowsByEachFrameWhileTheServerIsSilent)
{
	const JoinSilence s = ComputeJoinSilence(500, true, false, 16, 1000, 15000);
	EXPECT_EQ(516, s.ms);
	EXPECT_FALSE(s.giveUp);
}

TEST(JoinSilence, HearingTheServerStartsItAgain)
{
	const JoinSilence s = ComputeJoinSilence(14000, true, true, 16, 1000, 15000);
	EXPECT_EQ(0, s.ms);
	EXPECT_FALSE(s.giveUp);
}

TEST(JoinSilence, OutsideAJoinThereIsNone)
{
	const JoinSilence s = ComputeJoinSilence(20000, false, false, 16, 1000, 15000);
	EXPECT_EQ(0, s.ms);
	EXPECT_FALSE(s.giveUp);
}

TEST(JoinSilence, ALongFrameCountsOnlyUpToTheCap)
{
	// [rc4l] A map loading for 20 seconds blocks the loop, and the packets it queued are read only after it.
	EXPECT_EQ(1000, ComputeJoinSilence(0, true, false, 20000, 1000, 15000).ms);
	EXPECT_EQ(0, ComputeJoinSilence(0, true, false, -50, 1000, 15000).ms);
	EXPECT_EQ(0, ComputeJoinSilence(0, true, false, 16, -1, 15000).ms);
}

TEST(JoinSilence, GivesUpAtTheLimit)
{
	EXPECT_FALSE(ComputeJoinSilence(14000, true, false, 999, 1000, 15000).giveUp);
	const JoinSilence s = ComputeJoinSilence(14000, true, false, 1000, 1000, 15000);
	EXPECT_EQ(15000, s.ms);
	EXPECT_TRUE(s.giveUp);
}

TEST(JoinSilence, TheReasonSaysWhetherTheServerEverAnswered)
{
	EXPECT_EQ(std::string("The server did not answer."), ComputeJoinSilenceReason(true));
	EXPECT_EQ(std::string("The connection to the server was lost."), ComputeJoinSilenceReason(false));
}

} // namespace
