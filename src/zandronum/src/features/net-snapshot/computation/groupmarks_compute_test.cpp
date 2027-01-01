// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include <gtest/gtest.h>
#include "groupmarks_compute.h"

using namespace zx::netsnapshot;

// [MGOOOOOO] Groups add up, and an id's are its own.
TEST(SnapshotGroupMarks, AMarkAddsToAnIdsGroups)
{
	SnapGroupMarks marks(16);
	EXPECT_FALSE(marks.Any());
	marks.Mark(3, 0x1);
	marks.Mark(3, 0x4);
	marks.Mark(15, 0x200000);
	EXPECT_TRUE(marks.Any());
	EXPECT_EQ(0x5u, marks.Of(3));
	EXPECT_EQ(0x200000u, marks.Of(15));
	EXPECT_EQ(0u, marks.Of(4));
}

// [MGOOOOOO] A record of no group marks nothing.
TEST(SnapshotGroupMarks, NoGroupIsNoMark)
{
	SnapGroupMarks marks(4);
	marks.Mark(1, 0);
	EXPECT_FALSE(marks.Any());
}

// [MGOOOOOO] Emptied, nothing is marked, an id unmarked and marked again included.
TEST(SnapshotGroupMarks, ClearLeavesNothing)
{
	SnapGroupMarks marks(8);
	marks.Mark(2, 0x3);
	marks.Mark(5, 0x3);
	marks.Unmark(2, 0x3);
	marks.Mark(2, 0x8);
	marks.Clear();
	EXPECT_FALSE(marks.Any());
	EXPECT_EQ(0u, marks.Of(2));
	EXPECT_EQ(0u, marks.Of(5));
}

// [MGOOOOOO] On a line that keeps losing datagrams something is always marked, and the ids listed stay as many as were ever marked at all.
TEST(SnapshotGroupMarks, MarksThatComeAndGoListAnIdOnce)
{
	SnapGroupMarks marks(8);
	marks.Mark(7, 0x1);
	for (int i = 0; i < 1000; ++i)
	{
		marks.Mark(1 + i % 3, 0x3);
		marks.Unmark(1 + i % 3, 0x3);
	}
	EXPECT_TRUE(marks.Any());
	EXPECT_EQ(4u, marks.Listed());
	marks.Unmark(7, 0x1);
	EXPECT_FALSE(marks.Any());
	EXPECT_EQ(0u, marks.Listed());
	marks.Mark(2, 0x4);
	EXPECT_EQ(1u, marks.Listed());
	marks.Clear();
	EXPECT_EQ(0u, marks.Of(2));
	EXPECT_EQ(0u, marks.Listed());
}

// [MGOOOOOO] Only the groups named go, and an id with none left is marked no more.
TEST(SnapshotGroupMarks, UnmarkTakesTheGroupsNamed)
{
	SnapGroupMarks marks(8);
	marks.Mark(2, 0x7);
	marks.Unmark(2, 0x2);
	EXPECT_EQ(0x5u, marks.Of(2));
	EXPECT_TRUE(marks.Any());
	marks.Unmark(2, 0xFFFFFFFFu);
	EXPECT_EQ(0u, marks.Of(2));
	EXPECT_FALSE(marks.Any());
	marks.Unmark(2, 0x1);
	EXPECT_FALSE(marks.Any());
}
