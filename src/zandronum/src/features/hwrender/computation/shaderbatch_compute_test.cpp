// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/shaderbatch_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] A kept shader and a repeat within the batch are left out; the same text at another stage is its own.
TEST(ShaderBatch, EachUnkeptShaderIsMadeOnce)
{
	ShaderCache<int> cache;
	ComputeCachedShader(cache, 1, "kept", []() { return 7; });
	const std::vector<int> stages = { 1, 1, 1, 2, 1 };
	const std::vector<std::string> texts = { "kept", "a", "a", "a", "b" };
	EXPECT_EQ(std::vector<int>({ 1, 3, 4 }), ComputeShadersToMake(cache, stages, texts));
	EXPECT_TRUE(ComputeShadersToMake(cache, {}, {}).empty());
}

// [Doruk-Aksoy] Making stops at the first input not in yet, however many after it are.
TEST(ShaderBatch, ReadyPrefixStopsAtTheFirstNotReady)
{
	const std::vector<int> ready = { 1, 1, 0, 1 };
	auto isReady = [&](int i) { return ready[i] != 0; };
	EXPECT_EQ(2, ComputeReadyPrefix(4, 0, isReady));
	EXPECT_EQ(2, ComputeReadyPrefix(4, 2, isReady));
	EXPECT_EQ(4, ComputeReadyPrefix(4, 3, isReady));
	EXPECT_EQ(2, ComputeReadyPrefix(4, -5, isReady));
	EXPECT_EQ(0, ComputeReadyPrefix(0, 0, isReady));
}

// [Doruk-Aksoy] One worker per spare hardware thread, two kept back, never more than the shaders need nor fewer than none.
TEST(ShaderBatch, TranslateWorkersFollowTheMachineAndTheBatch)
{
	EXPECT_EQ(30, ComputeTranslateWorkers(32, 200));
	EXPECT_EQ(9, ComputeTranslateWorkers(32, 10));
	EXPECT_EQ(0, ComputeTranslateWorkers(32, 1));
	EXPECT_EQ(0, ComputeTranslateWorkers(32, 0));
	EXPECT_EQ(0, ComputeTranslateWorkers(2, 200));
	EXPECT_EQ(0, ComputeTranslateWorkers(1, 200));
}

// [Doruk-Aksoy] Every item is asked each round until it settles, never again after, with an idle between rounds only while any is left.
TEST(ShaderBatch, ItemsSettleSideBySide)
{
	std::vector<int> left = { 3, 1, 2 }, asked(3, 0);
	int idles = 0;
	const int rounds = ComputeSettleAll(3, [&](int i) { asked[i]++; return --left[i] <= 0; }, [&]() { idles++; });
	EXPECT_EQ(3, rounds);
	EXPECT_EQ(2, idles);
	EXPECT_EQ(std::vector<int>({ 3, 1, 2 }), asked);
}

// [Doruk-Aksoy] Nothing to settle takes no round and no idle.
TEST(ShaderBatch, NothingToSettle)
{
	int idles = 0;
	EXPECT_EQ(0, ComputeSettleAll(0, [](int) { return true; }, [&]() { idles++; }));
	EXPECT_EQ(0, ComputeSettleAll(-1, [](int) { return true; }, [&]() { idles++; }));
	EXPECT_EQ(0, idles);
}

// [Doruk-Aksoy] A GLDEFS shader is in once each of its own programs and every shared one (-1) has settled, and none is while a shared one compiles.
TEST(ShaderBatch, AShaderIsInOnceItsOwnAndTheSharedProgramsAre)
{
	const std::vector<int> owner = { -1, -1, 0, 0, 1, 1, 2 };
	std::vector<bool> settled = { true, true, true, false, true, true, true };
	EXPECT_EQ(std::vector<bool>({ false, true, true }), ComputeUserShadersSettled(3, owner, settled));
	settled[1] = false;
	EXPECT_EQ(std::vector<bool>({ false, false, false }), ComputeUserShadersSettled(3, owner, settled));
	settled = std::vector<bool>(7, true);
	EXPECT_EQ(std::vector<bool>({ true, true, true, true }), ComputeUserShadersSettled(4, owner, settled));
	EXPECT_EQ(std::vector<bool>({ true }), ComputeUserShadersSettled(1, { 5, -1 }, { false, true }));
	EXPECT_EQ(std::vector<bool>(), ComputeUserShadersSettled(0, owner, settled));
	EXPECT_EQ(std::vector<bool>({ true, true }), ComputeUserShadersSettled(2, { 0, 1, 1 }, { true }));
}

// [Doruk-Aksoy] Ready items are kept up to the limit in order, failed ones dropped, and compiling or over-limit ones left for the next call.
TEST(ShaderBatch, SettledItemsAreKeptAFewAtATime)
{
	std::vector<int> pending = { 1, 2, 3, 4, 5, 6 };
	// [Doruk-Aksoy] Odd items are ready, 4 failed, the rest still compiling.
	auto status = [](int v) { return v == 4 ? ShaderSettle::Failed : (v % 2 ? ShaderSettle::Ready : ShaderSettle::Compiling); };
	std::vector<int> kept;
	EXPECT_EQ(2, ComputeKeepSettled(pending, 2, status, [&](int v) { kept.push_back(v); }));
	EXPECT_EQ((std::vector<int>{ 1, 3 }), kept);
	EXPECT_EQ((std::vector<int>{ 2, 5, 6 }), pending);
	EXPECT_EQ(1, ComputeKeepSettled(pending, 2, status, [&](int v) { kept.push_back(v); }));
	EXPECT_EQ((std::vector<int>{ 2, 6 }), pending);
	EXPECT_EQ(0, ComputeKeepSettled(pending, 0, status, [&](int v) { kept.push_back(v); }));
	EXPECT_EQ((std::vector<int>{ 1, 3, 5 }), kept);
}
