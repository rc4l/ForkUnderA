// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/inbackground_compute.h"

#include <atomic>
#include <chrono>
#include <thread>

#include <gtest/gtest.h>

using zx::ComputeInBackground;
using zx::ComputeTakeResults;

TEST(InBackground, ResultsComeBackInTheInputsOrder)
{
	auto pending = ComputeInBackground({ "c", "bb", "a" }, [](const std::string &s) {
		// [Doruk-Aksoy] The first input finishes last, so the order is the inputs' and not the finishing one.
		std::this_thread::sleep_for(std::chrono::milliseconds(s == "c" ? 30 : 0));
		return s + "!";
	});
	const std::vector<std::string> results = ComputeTakeResults(pending);
	ASSERT_EQ(3u, results.size());
	EXPECT_EQ("c!", results[0]);
	EXPECT_EQ("bb!", results[1]);
	EXPECT_EQ("a!", results[2]);
	EXPECT_TRUE(pending.empty());
}

// [Doruk-Aksoy] Every input runs at once: each waits until all have started, which one thread could never finish.
TEST(InBackground, EachInputRunsOnAThreadOfItsOwn)
{
	std::atomic<int> started(0);
	auto pending = ComputeInBackground({ "1", "2", "3", "4" }, [&](const std::string &s) {
		started++;
		const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
		while (started.load() < 4 && std::chrono::steady_clock::now() < until) std::this_thread::yield();
		return started.load() == 4 ? s : std::string();
	});
	const std::vector<std::string> results = ComputeTakeResults(pending);
	EXPECT_EQ((std::vector<std::string>{ "1", "2", "3", "4" }), results);
}

TEST(InBackground, NothingToDoTakesNothing)
{
	auto pending = ComputeInBackground({}, [](const std::string &s) { return s; });
	EXPECT_TRUE(pending.empty());
	EXPECT_TRUE(ComputeTakeResults(pending).empty());
}
