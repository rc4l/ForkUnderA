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
