// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include <set>

#include "features/zscript/computation/fuzzmutate_compute.h"

TEST(FuzzMutateCompute, TheStreamIsSplitMix64)
{
	zs::FuzzRng rng{ 0 };
	EXPECT_EQ(rng.Next(), 0xE220A8397B1DCDAFull);
	EXPECT_EQ(rng.Next(), 0x6E789E6AA1B965F4ull);
}

TEST(FuzzMutateCompute, BelowStaysUnderItsBound)
{
	zs::FuzzRng rng{ 7 };
	for (int i = 0; i < 1000; i++) EXPECT_LT(rng.Below(5), 5u);
	EXPECT_EQ(rng.Below(0), 0u);
}

TEST(FuzzMutateCompute, ASeedGivesTheSameEditsEveryTime)
{
	const std::string text = "class C { void F() { int a = 1; } }";
	zs::FuzzRng a{ 42 }, b{ 42 };
	for (int i = 0; i < 50; i++) EXPECT_EQ(zs::ComputeFuzzMutation(text, a), zs::ComputeFuzzMutation(text, b));
}

TEST(FuzzMutateCompute, EditsChangeTheText)
{
	const std::string text = "class C { void F() { int a = 1; } }";
	zs::FuzzRng rng{ 3 };
	std::set<std::string> seen;
	for (int i = 0; i < 200; i++) seen.insert(zs::ComputeFuzzMutation(text, rng));
	EXPECT_GT(seen.size(), 150u);
}

TEST(FuzzMutateCompute, EveryKindOfEditHappens)
{
	const std::string text = "0123456789abcdefghijklmnopqrstuvwxyz0123456789abcdefghijklmnopqrstuvwxyz";
	zs::FuzzRng rng{ 11 };
	bool shorter = false, longer = false, same = false, cut = false;
	for (int i = 0; i < 2000; i++)
	{
		const std::string out = zs::ComputeFuzzMutation(text, rng);
		shorter |= out.size() < text.size();
		longer |= out.size() > text.size();
		same |= out.size() == text.size() && out != text;
		cut |= out.size() < text.size() && text.compare(0, out.size(), out) == 0;
	}
	EXPECT_TRUE(shorter);
	EXPECT_TRUE(longer);
	EXPECT_TRUE(same);
	EXPECT_TRUE(cut);
}

TEST(FuzzMutateCompute, AnEmptyTextOnlyGrows)
{
	zs::FuzzRng rng{ 5 };
	for (int i = 0; i < 200; i++) EXPECT_LE(zs::ComputeFuzzMutation("", rng).size(), 64u);
}
