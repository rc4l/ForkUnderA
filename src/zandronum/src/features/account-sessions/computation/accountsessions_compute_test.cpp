#include "features/account-sessions/computation/accountsessions_compute.h"

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

using namespace zx::accounts;
using State = zx::DatabaseSessionState;

TEST(ComputeJoinStep, AnAccountNobodyHasComesInAtOnce)
{
	EXPECT_EQ(ComputeJoinStep(JoinFacts()), JoinStep::Admit);
}

TEST(ComputeJoinStep, AnotherConnectionIsRefusedForUntilItGoesSilent)
{
	JoinFacts facts;
	facts.otherSilentTics = 0;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::RefuseInUse);
	facts.otherSilentTics = kMaybeGoneTics - 1;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::RefuseInUse);
	facts.otherSilentTics = kMaybeGoneTics;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Wait);
	facts.otherSilentTics = kGoneTics - 1;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Wait);
	facts.otherSilentTics = kGoneTics;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::ReplaceOther);
}

TEST(ComputeJoinStep, AnEarlyExtraWaitsAndIsRefusedAsTheLimitDoes)
{
	JoinFacts facts;
	facts.early = true;
	facts.otherSilentTics = kMaybeGoneTics;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Wait);
	facts.otherSilentTics = kGoneTics;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::ReplaceOther);
	facts.otherSilentTics = 0;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::RefuseTooMany);
	facts.otherSilentTics = -1;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Admit);
}

TEST(ComputeJoinStep, OnePastItsAddressLimitIsRefusedWhateverItsAccountDoes)
{
	JoinFacts facts;
	facts.overLimit = true;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::RefuseTooMany);
	facts.leaving = true;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::RefuseTooMany);
	facts.otherSilentTics = kGoneTics;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::RefuseTooMany);
}

TEST(ComputeJoinStep, LeaveScriptsFinishBeforeTheAccountPlaysAgain)
{
	JoinFacts facts;
	facts.leaving = true;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Wait);
	facts.recorded = true;
	facts.session = State::Held;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Wait);
}

TEST(ComputeJoinStep, ARecordedAccountIsAskedForAndWaitedForAWhile)
{
	JoinFacts facts;
	facts.recorded = true;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Ask);
	facts.session = State::Releasing;
	EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Ask);
	for (const State state : { State::Asked, State::Elsewhere })
	{
		facts.session = state;
		facts.askedTics = kElsewhereTics - 1;
		EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Wait);
		facts.askedTics = kElsewhereTics;
		EXPECT_EQ(ComputeJoinStep(facts), JoinStep::RefuseElsewhere);
	}
	for (const State state : { State::Held, State::Unrecorded })
	{
		facts.session = state;
		EXPECT_EQ(ComputeJoinStep(facts), JoinStep::Admit);
	}
}

TEST(ComputeEmptyRunTic, TheGameGoesOnForAMomentAfterTheLastClient)
{
	EmptyRun run;
	EXPECT_FALSE(ComputeEmptyRunTic(run, false, 3)) << "a server nobody has joined yet stays idle";
	EXPECT_TRUE(ComputeEmptyRunTic(run, true, 3));
	EXPECT_TRUE(ComputeEmptyRunTic(run, false, 3));
	EXPECT_TRUE(ComputeEmptyRunTic(run, false, 3));
	EXPECT_TRUE(ComputeEmptyRunTic(run, false, 3));
	EXPECT_FALSE(ComputeEmptyRunTic(run, false, 3));
	EXPECT_FALSE(ComputeEmptyRunTic(run, false, 3));
}

TEST(ComputeEmptyRunTic, AJoinerStartsItAnewAndZeroStopsAtOnce)
{
	EmptyRun run;
	ComputeEmptyRunTic(run, true, 2);
	EXPECT_TRUE(ComputeEmptyRunTic(run, false, 2));
	EXPECT_TRUE(ComputeEmptyRunTic(run, true, 2));
	EXPECT_TRUE(ComputeEmptyRunTic(run, false, 2));
	EXPECT_TRUE(ComputeEmptyRunTic(run, false, 2));
	EXPECT_FALSE(ComputeEmptyRunTic(run, false, 2));
	EXPECT_TRUE(ComputeEmptyRunTic(run, true, 0));
	EXPECT_FALSE(ComputeEmptyRunTic(run, false, 0));
}

TEST(ComputeLeaveTics, ScriptsGetTheEmptyServersTimeOrASecond)
{
	EXPECT_EQ(ComputeLeaveTics(70), 70);
	EXPECT_EQ(ComputeLeaveTics(0), kSecond);
}

TEST(ComputeLeavesTic, EachAccountIsDoneWhenItsTimeIsUp)
{
	std::map<std::string, int> leaves = { { "a", 2 }, { "b", 1 }, { "c", 0 } };
	EXPECT_EQ(ComputeLeavesTic(leaves), (std::vector<std::string>{ "b", "c" }));
	EXPECT_EQ(leaves.size(), 1u);
	EXPECT_EQ(ComputeLeavesTic(leaves), (std::vector<std::string>{ "a" }));
	EXPECT_TRUE(leaves.empty());
	EXPECT_TRUE(ComputeLeavesTic(leaves).empty());
}
