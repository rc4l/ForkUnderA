// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/dynlights/computation/linkids_compute.h"

#include <gtest/gtest.h>

#include <vector>

namespace {

struct Sub { char pad[40]; };
struct Side { char pad[24]; };
struct Sector { int pad[3]; };

Sub g_subs[4];
Side g_sides[3];
Sector g_sector;

} // namespace

TEST(ComputeLinkId, SubsectorsThenSidesPastThemAndElseNone)
{
	EXPECT_EQ(zx::dynlights::ComputeLinkId(&g_subs[0], g_subs, 4, g_sides, 3), 0);
	EXPECT_EQ(zx::dynlights::ComputeLinkId(&g_subs[3], g_subs, 4, g_sides, 3), 3);
	EXPECT_EQ(zx::dynlights::ComputeLinkId(&g_sides[0], g_subs, 4, g_sides, 3), 4);
	EXPECT_EQ(zx::dynlights::ComputeLinkId(&g_sides[2], g_subs, 4, g_sides, 3), 6);
	EXPECT_EQ(zx::dynlights::ComputeLinkId(&g_sector, g_subs, 4, g_sides, 3), -1);
	// [Doruk-Aksoy] One past each array's end is outside it.
	EXPECT_EQ(zx::dynlights::ComputeLinkId(&g_subs[0] + 4, g_subs, 4, (const Side *)NULL, 0), -1);
	EXPECT_EQ(zx::dynlights::ComputeLinkId(&g_sides[0] + 3, (const Sub *)NULL, 0, g_sides, 3), -1);
}

TEST(ComputeLinkedIds, SubsectorsAndSidesSortedOnceWithoutSectors)
{
	const std::vector<const void *> linked = { &g_sides[1], &g_subs[2], &g_sector, &g_subs[0], &g_subs[2] };
	std::vector<unsigned> out = { 99 };
	zx::dynlights::ComputeLinkedIds(linked, g_subs, 4, g_sides, 3, out);
	EXPECT_EQ(out, (std::vector<unsigned>{ 0, 2, 5 }));
	zx::dynlights::ComputeLinkedIds(std::vector<const void *>(), g_subs, 4, g_sides, 3, out);
	EXPECT_TRUE(out.empty());
}
