// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

#include "features/hwrender/computation/shaderjob_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] Only the first claim of a queued job wins.
TEST(ShaderJob, OneThreadClaimsAJob)
{
	std::atomic<int> state(kShaderJobQueued);
	EXPECT_TRUE(ComputeClaimShaderJob(state));
	EXPECT_EQ(kShaderJobMaking, state.load());
	EXPECT_FALSE(ComputeClaimShaderJob(state));
}

// [Doruk-Aksoy] A worker makes a queued job and marks it made, and skips one another thread took.
TEST(ShaderJob, AWorkerMakesOnlyAJobNoOneTook)
{
	std::atomic<int> state(kShaderJobQueued);
	int made = 0;
	EXPECT_TRUE(ComputeShaderJobInTurn(state, [&]() { made++; }));
	EXPECT_TRUE(ComputeShaderJobMade(state));
	EXPECT_FALSE(ComputeShaderJobInTurn(state, [&]() { made++; }));
	EXPECT_EQ(1, made);
}

// [Doruk-Aksoy] A job needed now is made on the spot when still queued, and never made twice.
TEST(ShaderJob, ANeededJobStillQueuedIsMadeHere)
{
	std::atomic<int> state(kShaderJobQueued);
	int made = 0, idles = 0;
	EXPECT_TRUE(ComputeShaderJobNow(state, [&]() { made++; }, [&]() { idles++; }));
	EXPECT_FALSE(ComputeShaderJobNow(state, [&]() { made++; }, [&]() { idles++; }));
	EXPECT_EQ(1, made);
	EXPECT_EQ(0, idles);
}

// [Doruk-Aksoy] A job needed now that a worker is making is waited for, not made again.
TEST(ShaderJob, ANeededJobBeingMadeIsWaitedFor)
{
	std::atomic<int> state(kShaderJobMaking);
	int made = 0, idles = 0;
	EXPECT_FALSE(ComputeShaderJobMade(state));
	EXPECT_FALSE(ComputeShaderJobNow(state, [&]() { made++; }, [&]() { if (++idles == 3) state.store(kShaderJobMade); }));
	EXPECT_EQ(0, made);
	EXPECT_EQ(3, idles);
}

// [Doruk-Aksoy] A free worker takes a wanted queued job before an earlier unwanted one, and none once all are taken.
TEST(ShaderJob, AWantedJobGoesFirst)
{
	std::atomic<int> state[3];
	std::atomic<bool> wanted[3];
	for (int i = 0; i < 3; i++) { state[i].store(kShaderJobQueued); wanted[i].store(false); }
	state[0].store(kShaderJobMade);
	EXPECT_EQ(1, ComputeNextShaderJob(state, wanted, 3));
	wanted[2].store(true);
	EXPECT_EQ(2, ComputeNextShaderJob(state, wanted, 3));
	state[1].store(kShaderJobMaking);
	state[2].store(kShaderJobMade);
	EXPECT_EQ(-1, ComputeNextShaderJob(state, wanted, 3));
	EXPECT_EQ(-1, ComputeNextShaderJob(state, wanted, 0));
}

// [Doruk-Aksoy] All the threads but the main and game threads' work a batch, at least one, never more than its jobs.
TEST(ShaderJob, WorkersFollowTheThreadsWithinTheJobs)
{
	EXPECT_EQ(30, ComputeShaderJobWorkers(32, 400));
	EXPECT_EQ(5, ComputeShaderJobWorkers(32, 5));
	EXPECT_EQ(1, ComputeShaderJobWorkers(2, 400));
	EXPECT_EQ(1, ComputeShaderJobWorkers(1, 400));
	EXPECT_EQ(0, ComputeShaderJobWorkers(32, 0));
}

// [Doruk-Aksoy] Ready asks not taken yet come in order, at most a call's share, with the rest said to wait.
TEST(ShaderJob, ReadyAsksAreTakenAFewAtATime)
{
	bool left = true;
	EXPECT_EQ((std::vector<int>{ 0, 2, 3 }), ComputeAsksToTake({ true, false, true, true }, {}, -1, left));
	EXPECT_FALSE(left);
	EXPECT_EQ((std::vector<int>{ 2 }), ComputeAsksToTake({ true, false, true, true }, { true }, 1, left));
	EXPECT_TRUE(left);
	EXPECT_EQ((std::vector<int>{ 3 }), ComputeAsksToTake({ true, false, true, true }, { true, false, true }, 1, left));
	EXPECT_FALSE(left);
	EXPECT_TRUE(ComputeAsksToTake({}, {}, 0, left).empty());
}

// [Doruk-Aksoy] Many threads at one job make it once between them.
TEST(ShaderJob, ManyThreadsMakeAJobOnce)
{
	std::atomic<int> state(kShaderJobQueued), made(0);
	std::thread others[4];
	for (std::thread &t : others) t = std::thread([&]() { ComputeShaderJobNow(state, [&]() { made++; }, []() { std::this_thread::yield(); }); });
	for (std::thread &t : others) t.join();
	EXPECT_EQ(1, made.load());
	EXPECT_TRUE(ComputeShaderJobMade(state));
}
