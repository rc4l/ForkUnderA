// [Doruk-Aksoy] Tests for the savegame snapshot name form.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "snapnames_compute.h"

#include <gtest/gtest.h>

namespace {

// [Doruk-Aksoy] Every save from MINSAVEVER (4507) through 4512 carries the old fixed-width name.
TEST(SnapNames, SavesBefore4513UseTheFixedWidthName)
{
	EXPECT_FALSE(zx::ComputeSnapshotNamesAreStrings(4507));
	EXPECT_FALSE(zx::ComputeSnapshotNamesAreStrings(4512));
}

// [Doruk-Aksoy] 4513 and every later save carry the full string.
TEST(SnapNames, SavesFrom4513UseTheFullString)
{
	EXPECT_TRUE(zx::ComputeSnapshotNamesAreStrings(4513));
	EXPECT_TRUE(zx::ComputeSnapshotNamesAreStrings(4565));
}

} // namespace
