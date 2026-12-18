// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <deque>
#include <memory>
#include <utility>
#include <vector>

#include "features/hwrender/computation/userpipelines_compute.h"

using namespace zx::hwrender;

namespace {

// [Doruk-Aksoy] A pipeline is its status, which a wait moves from compiling to ready, as the device's pool would.
typedef std::shared_ptr<int> Pso;

int StatusOf(Pso &p, bool wait)
{
	if (wait && *p == kUserPipelineCompiling) *p = kUserPipelineReady;
	return *p;
}

struct Counts { int starts = 0, finishes = 0; };

} // namespace

// [Doruk-Aksoy] Started once and drawn plain while it compiles, then finished once when ready and kept.
TEST(UserPipelines, CompilingDrawsPlainThenLandsOnce)
{
	UserPipelines<Pso> table;
	Counts n;
	Pso made;
	auto start = [&]() { n.starts++; made = std::make_shared<int>(kUserPipelineCompiling); return made; };
	auto finish = [&](const std::pair<int, int> &, Pso &p) { n.finishes++; return p != nullptr; };
	const std::pair<int, int> key(1, 7);
	EXPECT_EQ(nullptr, ComputeUserPipeline(table, key, false, start, StatusOf, finish));
	EXPECT_EQ(nullptr, ComputeUserPipeline(table, key, false, start, StatusOf, finish));
	*made = kUserPipelineReady;
	Pso *got = ComputeUserPipeline(table, key, false, start, StatusOf, finish);
	ASSERT_NE(nullptr, got);
	EXPECT_TRUE(made == *got);
	EXPECT_NE(nullptr, ComputeUserPipeline(table, key, false, start, StatusOf, finish));
	EXPECT_EQ(1, n.starts);
	EXPECT_EQ(1, n.finishes);
}

// [Doruk-Aksoy] Asked for with a wait, a compiling one lands at once.
TEST(UserPipelines, AWaitLandsAtOnce)
{
	UserPipelines<Pso> table;
	auto start = []() { return std::make_shared<int>(kUserPipelineCompiling); };
	auto finish = [](const std::pair<int, int> &, Pso &) { return true; };
	EXPECT_NE(nullptr, ComputeUserPipeline(table, std::make_pair(0, 0), true, start, StatusOf, finish));
}

// [Doruk-Aksoy] A failed pipeline, or one never made, reaches finish empty and stays out without being started again.
TEST(UserPipelines, AFailureIsFinishedEmptyAndKeptOut)
{
	UserPipelines<Pso> table;
	Counts n;
	bool sawEmpty = false;
	auto fails = [&]() { n.starts++; return std::make_shared<int>(kUserPipelineFailed); };
	auto never = [&]() { n.starts++; return Pso(); };
	auto finish = [&](const std::pair<int, int> &, Pso &p) { n.finishes++; sawEmpty = p == nullptr; return true; };
	EXPECT_EQ(nullptr, ComputeUserPipeline(table, std::make_pair(2, 3), false, fails, StatusOf, finish));
	EXPECT_TRUE(sawEmpty);
	EXPECT_EQ(nullptr, ComputeUserPipeline(table, std::make_pair(2, 3), false, fails, StatusOf, finish));
	sawEmpty = false;
	EXPECT_EQ(nullptr, ComputeUserPipeline(table, std::make_pair(2, 4), false, never, StatusOf, finish));
	EXPECT_TRUE(sawEmpty);
	EXPECT_EQ(2, n.starts);
	EXPECT_EQ(2, n.finishes);
}

// [Doruk-Aksoy] One that finish refuses, as a program taking other bindings is, is left out.
TEST(UserPipelines, ARefusedOneIsLeftOut)
{
	UserPipelines<Pso> table;
	auto start = []() { return std::make_shared<int>(kUserPipelineReady); };
	auto refuse = [](const std::pair<int, int> &, Pso &) { return false; };
	EXPECT_EQ(nullptr, ComputeUserPipeline(table, std::make_pair(5, 1), false, start, StatusOf, refuse));
	EXPECT_TRUE(table.made[std::make_pair(5, 1)].pso == nullptr);
}

// [Doruk-Aksoy] Landing them all waits for each still compiling and finishes it once; a landed one is left alone.
TEST(UserPipelines, LandingAllWaitsForEachPendingOne)
{
	UserPipelines<Pso> table;
	Counts n;
	auto start = []() { return std::make_shared<int>(kUserPipelineCompiling); };
	auto ready = []() { return std::make_shared<int>(kUserPipelineReady); };
	auto finish = [&](const std::pair<int, int> &, Pso &) { n.finishes++; return true; };
	ComputeUserPipeline(table, std::make_pair(0, 1), false, ready, StatusOf, finish);
	ComputeUserPipeline(table, std::make_pair(0, 2), false, start, StatusOf, finish);
	ComputeUserPipeline(table, std::make_pair(1, 2), false, start, StatusOf, finish);
	EXPECT_EQ(1, n.finishes);
	ComputeLandAllUserPipelines(table, StatusOf, finish);
	EXPECT_EQ(3, n.finishes);
	for (auto &m : table.made) { EXPECT_FALSE(m.second.pending); EXPECT_EQ(kUserPipelineReady, *m.second.pso); }
	ComputeLandAllUserPipelines(table, StatusOf, finish);
	EXPECT_EQ(3, n.finishes);
}

// [Doruk-Aksoy] Landing the level's own keys waits for those alone, leaving one the frames' queue has in flight to compile on, as a level start once waited a second for those.
TEST(UserPipelines, LandingKeysLeavesOthersCompiling)
{
	UserPipelines<Pso> table;
	Counts n;
	auto start = []() { return std::make_shared<int>(kUserPipelineCompiling); };
	auto finish = [&](const std::pair<int, int> &, Pso &) { n.finishes++; return true; };
	ComputeUserPipeline(table, std::make_pair(0, 1), false, start, StatusOf, finish);
	ComputeUserPipeline(table, std::make_pair(3, 7), false, start, StatusOf, finish);
	const std::vector<std::pair<int, int>> asked = { std::make_pair(0, 1), std::make_pair(5, 5) };
	ComputeLandUserPipelines(table, asked, StatusOf, finish);
	EXPECT_EQ(1, n.finishes);
	EXPECT_FALSE(table.made[std::make_pair(0, 1)].pending);
	EXPECT_TRUE(table.made[std::make_pair(3, 7)].pending);
	EXPECT_EQ(kUserPipelineCompiling, *table.made[std::make_pair(3, 7)].pso);
	EXPECT_EQ(0u, table.made.count(std::make_pair(5, 5)));
}

// [Doruk-Aksoy] A kept pipeline made from a source since read again is started again, failed or not, and the new one kept at its version.
TEST(UserPipelines, AStaleVersionIsMadeAgain)
{
	UserPipelines<Pso> table;
	Counts n;
	auto start = [&]() { n.starts++; return std::make_shared<int>(kUserPipelineReady); };
	auto fails = [&]() { n.starts++; return std::make_shared<int>(kUserPipelineFailed); };
	auto finish = [&](const std::pair<int, int> &, Pso &p) { n.finishes++; return p != nullptr; };
	const std::pair<int, int> key(3, 1);
	EXPECT_EQ(nullptr, ComputeUserPipeline(table, key, false, fails, StatusOf, finish, 1));
	EXPECT_EQ(nullptr, ComputeUserPipeline(table, key, false, fails, StatusOf, finish, 1));
	EXPECT_NE(nullptr, ComputeUserPipeline(table, key, false, start, StatusOf, finish, 2));
	EXPECT_NE(nullptr, ComputeUserPipeline(table, key, false, start, StatusOf, finish, 2));
	EXPECT_EQ(2, n.starts);
	EXPECT_EQ(2, n.finishes);
	EXPECT_EQ(2u, table.made[key].version);
	EXPECT_EQ(1u, table.made.size());
}

// [Doruk-Aksoy] A queue starts no more than its in-flight share a frame, and more once those land.
TEST(UserPipelines, AQueueStartsAFewAtATime)
{
	UserPipelines<Pso> table;
	std::deque<std::pair<int, int>> queue = { { 0, 0 }, { 0, 1 }, { 0, 2 } };
	int finishes = 0;
	auto start = [&](const std::pair<int, int> &key) { table.made[key].pso = std::make_shared<int>(kUserPipelineCompiling); table.made[key].pending = true; };
	auto finish = [&](const std::pair<int, int> &, Pso &) { finishes++; return true; };
	EXPECT_EQ(2, ComputeStepQueuedPipelines(table, queue, 2, start, StatusOf, finish));
	EXPECT_EQ(1u, queue.size());
	EXPECT_EQ(0, ComputeStepQueuedPipelines(table, queue, 2, start, StatusOf, finish));
	*table.made[std::make_pair(0, 0)].pso = kUserPipelineReady;
	EXPECT_EQ(1, ComputeStepQueuedPipelines(table, queue, 2, start, StatusOf, finish));
	EXPECT_EQ(1, finishes);
	EXPECT_TRUE(queue.empty());
	EXPECT_FALSE(table.made[std::make_pair(0, 0)].pending);
	EXPECT_EQ(0, ComputeStepQueuedPipelines(table, queue, 2, start, StatusOf, finish));
}

// [Doruk-Aksoy] A key a draw already started is not started again from the queue.
TEST(UserPipelines, AQueuedKeyAlreadyMadeIsSkipped)
{
	UserPipelines<Pso> table;
	table.made[std::make_pair(3, 4)].pso = std::make_shared<int>(kUserPipelineReady);
	std::deque<std::pair<int, int>> queue = { { 3, 4 }, { 3, 5 } };
	int starts = 0;
	auto start = [&](const std::pair<int, int> &key) { starts++; table.made[key].pso = std::make_shared<int>(kUserPipelineReady); };
	auto finish = [](const std::pair<int, int> &, Pso &) { return true; };
	EXPECT_EQ(1, ComputeStepQueuedPipelines(table, queue, 4, start, StatusOf, finish));
	EXPECT_EQ(1, starts);
	EXPECT_TRUE(queue.empty());
}

// [Doruk-Aksoy] A queued key whose programs are not in yet goes behind the rest and starts on a later frame, never holding up one behind it that is ready.
TEST(UserPipelines, AQueuedOneWaitsBehindTheRestUntilItsProgramsAreIn)
{
	UserPipelines<Pso> table;
	std::deque<std::pair<int, int>> queue = { { 1, 0 }, { 1, 1 }, { 1, 2 } };
	std::vector<int> started;
	bool shaderZeroIn = false;
	auto ready = [&](const std::pair<int, int> &key) { return key.second != 0 || shaderZeroIn; };
	auto start = [&](const std::pair<int, int> &key) { started.push_back(key.second); table.made[key].pso = std::make_shared<int>(kUserPipelineReady); };
	auto finish = [](const std::pair<int, int> &, Pso &) { return true; };
	EXPECT_EQ(2, ComputeStepQueuedPipelines(table, queue, 4, ready, start, StatusOf, finish));
	EXPECT_EQ(std::vector<int>({ 1, 2 }), started);
	EXPECT_EQ((std::deque<std::pair<int, int>>({ { 1, 0 } })), queue);
	EXPECT_EQ(0, ComputeStepQueuedPipelines(table, queue, 4, ready, start, StatusOf, finish));
	EXPECT_EQ(1u, queue.size());
	shaderZeroIn = true;
	EXPECT_EQ(1, ComputeStepQueuedPipelines(table, queue, 4, ready, start, StatusOf, finish));
	EXPECT_EQ(std::vector<int>({ 1, 2, 0 }), started);
	EXPECT_TRUE(queue.empty());
}

// [Doruk-Aksoy] Keys not ready still count against nothing in flight, and a full flight stops the step before it looks at them.
TEST(UserPipelines, AFullFlightLeavesTheQueueAlone)
{
	UserPipelines<Pso> table;
	table.made[std::make_pair(9, 9)].pso = std::make_shared<int>(kUserPipelineCompiling);
	table.made[std::make_pair(9, 9)].pending = true;
	std::deque<std::pair<int, int>> queue = { { 1, 0 } };
	int asked = 0;
	auto ready = [&](const std::pair<int, int> &) { asked++; return true; };
	auto start = [](const std::pair<int, int> &) {};
	auto finish = [](const std::pair<int, int> &, Pso &) { return true; };
	EXPECT_EQ(0, ComputeStepQueuedPipelines(table, queue, 1, ready, start, StatusOf, finish));
	EXPECT_EQ(0, asked);
	EXPECT_EQ(1u, queue.size());
}

// [Doruk-Aksoy] Asking whether one is in neither starts nor lands it: absent and compiling ones are out, landed ones in whether made or left out.
TEST(UserPipelines, AskingWhetherOneIsInTouchesNothing)
{
	UserPipelines<Pso> table;
	const std::pair<int, int> key(1, 7), other(2, 7);
	EXPECT_FALSE(ComputeUserPipelineIn(table, key));
	EXPECT_TRUE(table.made.empty());
	table.made[key].pso = std::make_shared<int>(kUserPipelineReady);
	table.made[key].pending = true;
	EXPECT_FALSE(ComputeUserPipelineIn(table, key));
	EXPECT_TRUE(table.made[key].pending);
	table.made[key].pending = false;
	EXPECT_TRUE(ComputeUserPipelineIn(table, key));
	table.made[other].pending = false;
	EXPECT_TRUE(ComputeUserPipelineIn(table, other));
}

// [Doruk-Aksoy] Keys are landed without a wait each time they are asked after, and are all in only once every one is in the table and done.
TEST(UserPipelines, KeysLandWithoutAWaitAndAreInOnceAllAre)
{
	UserPipelines<Pso> table;
	Counts n;
	auto finish = [&](const std::pair<int, int> &, Pso &) { n.finishes++; return true; };
	const std::vector<std::pair<int, int>> keys = { { 4, 8 }, { 5, 8 } };
	EXPECT_FALSE(ComputeUserPipelinesLanded(table, keys, StatusOf, finish));
	table.made[keys[0]].pso = std::make_shared<int>(kUserPipelineCompiling);
	table.made[keys[0]].pending = true;
	table.made[keys[1]].pso = std::make_shared<int>(kUserPipelineReady);
	table.made[keys[1]].pending = true;
	EXPECT_FALSE(ComputeUserPipelinesLanded(table, keys, StatusOf, finish));
	EXPECT_TRUE(table.made[keys[0]].pending);
	EXPECT_FALSE(table.made[keys[1]].pending);
	*table.made[keys[0]].pso = kUserPipelineReady;
	EXPECT_TRUE(ComputeUserPipelinesLanded(table, keys, StatusOf, finish));
	EXPECT_TRUE(ComputeUserPipelinesLanded(table, keys, StatusOf, finish));
	EXPECT_EQ(2, n.finishes);
}
