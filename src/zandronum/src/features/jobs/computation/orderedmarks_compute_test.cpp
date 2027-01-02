// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

#include "features/jobs/computation/orderedmarks_compute.h"

#include <gtest/gtest.h>

using zx::jobs::OrderedMarks;

namespace {

std::vector<size_t> Take(OrderedMarks &marks)
{
	std::vector<size_t> out;
	marks.ComputeTake([&out](size_t i) { out.push_back(i); });
	return out;
}

} // namespace

TEST(OrderedMarks, TakenOnceEachInOrderThenGone)
{
	OrderedMarks marks;
	marks.Grow(200);
	for (size_t i : { 199, 64, 0, 63, 64, 17, 130, 1 }) marks.Mark(i);
	EXPECT_EQ((std::vector<size_t>{ 0, 1, 17, 63, 64, 130, 199 }), Take(marks));
	EXPECT_TRUE(Take(marks).empty());
}

TEST(OrderedMarks, GrowingKeepsTheMarksAndClearDropsThem)
{
	OrderedMarks marks;
	EXPECT_TRUE(Take(marks).empty());
	marks.Grow(1);
	marks.Mark(0);
	marks.Grow(300);
	marks.Grow(5);
	marks.Mark(299);
	EXPECT_EQ((std::vector<size_t>{ 0, 299 }), Take(marks));
	marks.Mark(3);
	marks.Clear();
	marks.Grow(10);
	EXPECT_TRUE(Take(marks).empty());
}
