// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/jobs/computation/laneonce_compute.h"

#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

using zx::jobs::LaneOnce;

TEST(LaneOnce, MakesOnceAStamp)
{
	LaneOnce once;
	int made = 0;
	EXPECT_TRUE(once.Ensure(1, [&] { made++; }));
	EXPECT_FALSE(once.Ensure(1, [&] { made++; }));
	EXPECT_EQ(made, 1);
	EXPECT_TRUE(once.Ensure(2, [&] { made++; }));
	EXPECT_EQ(made, 2);
}

TEST(LaneOnce, LanesAskingAtOnceShareOneMakeAndSeeItWhole)
{
	LaneOnce once;
	std::vector<int> item;
	std::atomic<int> made(0), wrong(0), at(0);
	const int lanes = 4;
	for (unsigned stamp = 1; stamp <= 200; stamp++)
	{
		at = 0;
		std::vector<std::thread> threads;
		for (int l = 0; l < lanes; l++)
			threads.emplace_back([&, stamp] {
				at++;
				while (at < lanes) std::this_thread::yield();
				once.Ensure(stamp, [&] { made++; item.assign(64, (int)stamp); });
				for (int v : item) if (v != (int)stamp) wrong++;
			});
		for (std::thread &t : threads) t.join();
	}
	EXPECT_EQ(made, 200);
	EXPECT_EQ(wrong, 0);
}
