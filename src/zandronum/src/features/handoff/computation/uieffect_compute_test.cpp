// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/handoff/computation/uieffect_compute.h"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using zx::handoff::ComputeOwnedEffect;
using zx::handoff::UIEffect;

TEST(OwnedEffect, RunsWithItsOwnCopyOfWhatTheCallerHeld)
{
	std::vector<std::string> shots;
	std::string path = "C:/temp/a long enough path to be on the heap/a.png";
	const std::string asked = path;
	const UIEffect effect = ComputeOwnedEffect([&shots, path] { shots.push_back(path); });
	path = "overwritten by the next command's arguments, just as long";
	EXPECT_TRUE(shots.empty());
	effect.run(effect.a, effect.b);
	ASSERT_EQ(1u, shots.size());
	EXPECT_EQ(asked, shots[0]);
}

TEST(OwnedEffect, TwoEffectsKeepTheirOwnValues)
{
	std::vector<int> seen;
	const auto note = [&seen](int n) { return ComputeOwnedEffect([&seen, n] { seen.push_back(n); }); };
	const UIEffect first = note(1), second = note(2);
	first.run(first.a, first.b);
	second.run(second.a, second.b);
	EXPECT_EQ((std::vector<int>{ 1, 2 }), seen);
}

TEST(OwnedEffect, FreesWhatItHeldOnceRun)
{
	auto held = std::make_shared<int>(7);
	const UIEffect effect = ComputeOwnedEffect([held] {});
	EXPECT_EQ(2, held.use_count());
	effect.run(effect.a, effect.b);
	EXPECT_EQ(1, held.use_count());
}

TEST(OwnedEffect, FreesWhatItHeldWhenTheCallThrows)
{
	auto held = std::make_shared<int>(7);
	const auto call = [held] { if (*held == 7) throw std::runtime_error("no device"); };
	const UIEffect effect = ComputeOwnedEffect(call);
	EXPECT_EQ(3, held.use_count());
	EXPECT_THROW(effect.run(effect.a, effect.b), std::runtime_error);
	EXPECT_EQ(2, held.use_count());
}
