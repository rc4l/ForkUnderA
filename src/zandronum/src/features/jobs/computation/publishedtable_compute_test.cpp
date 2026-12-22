// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/jobs/computation/publishedtable_compute.h"

#include <gtest/gtest.h>

#include <atomic>
#include <thread>

using zx::jobs::PublishedTable;

namespace {

struct Pair
{
	int a;
	int b;
};

} // namespace

TEST(PublishedTable, ReadsWhatWasPublishedAndNothingOutsideTheTable)
{
	PublishedTable<int> t;
	int v = 0;
	EXPECT_EQ(t.Slots(), 0);
	EXPECT_FALSE(t.Read(0, v));
	t.Reserve(4);
	EXPECT_EQ(t.Slots(), 4);
	EXPECT_FALSE(t.Read(2, v));
	t.Publish(2, 7);
	t.Publish(-1, 8);
	t.Publish(4, 9);
	ASSERT_TRUE(t.Read(2, v));
	EXPECT_EQ(v, 7);
	EXPECT_FALSE(t.Read(-1, v));
	EXPECT_FALSE(t.Read(4, v));
	t.Publish(2, 11);
	ASSERT_TRUE(t.Read(2, v));
	EXPECT_EQ(v, 11);
}

TEST(PublishedTable, GrowingKeepsWhatWasPublishedAndNeverShrinks)
{
	PublishedTable<int> t;
	t.Reserve(2);
	t.Publish(1, 5);
	t.Reserve(1);
	EXPECT_EQ(t.Slots(), 2);
	t.Reserve(6);
	EXPECT_EQ(t.Slots(), 6);
	int v = 0;
	ASSERT_TRUE(t.Read(1, v));
	EXPECT_EQ(v, 5);
	EXPECT_FALSE(t.Read(5, v));
}

TEST(PublishedTable, ForgetEmptiesTheSlotsNamedAndClearEmptiesAll)
{
	PublishedTable<int> t;
	t.Reserve(3);
	t.Publish(0, 1);
	t.Publish(1, 2);
	t.Publish(2, 1);
	t.Forget([](int x) { return x == 1; });
	int v = 0;
	EXPECT_FALSE(t.Read(0, v));
	EXPECT_TRUE(t.Read(1, v));
	EXPECT_FALSE(t.Read(2, v));
	t.Clear();
	EXPECT_FALSE(t.Read(1, v));
	EXPECT_EQ(t.Slots(), 3);
}

TEST(PublishedTable, ALaneReadsEitherNothingOrAWholeValueWhileItIsPublished)
{
	PublishedTable<Pair> t;
	t.Reserve(64);
	std::atomic<bool> done(false);
	std::atomic<int> torn(0);
	std::thread lane([&] {
		while (!done.load())
			for (int s = 0; s < 64; s++)
			{
				Pair p = { 0, 0 };
				if (t.Read(s, p) && p.b != p.a * 3) torn.fetch_add(1);
			}
	});
	for (int round = 1; round <= 200; round++)
		for (int s = 0; s < 64; s++) t.Publish(s, Pair{ round, round * 3 });
	done.store(true);
	lane.join();
	EXPECT_EQ(torn.load(), 0);
}
