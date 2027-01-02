// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

#include "features/portals/computation/portalgroups_compute.h"
#include "features/portals/computation/portals_compute.h"

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::portaltable;

namespace {

constexpr int64_t kUnit = 65536;

GroupOffset Units(int64_t x, int64_t y) { return { x * kUnit, y * kUnit }; }

} // namespace

TEST(PortalGroups, ATableStartsWithNoGroupApartFromAnother)
{
	GroupTable t;
	t.Create(0);
	EXPECT_EQ(t.Size(), 1);
	t.Create(3);
	EXPECT_EQ(t.Size(), 3);
	EXPECT_FALSE(t.IsSet(1, 2));
	EXPECT_EQ(t.Offset(1, 2), Units(0, 0));
}

TEST(PortalGroups, AnOffsetRunsOneWay)
{
	GroupTable t;
	t.Create(3);
	EXPECT_EQ(t.Add(1, 2, Units(100, -50)), GroupLink::kAdded);
	EXPECT_TRUE(t.IsSet(1, 2));
	EXPECT_FALSE(t.IsSet(2, 1));
	EXPECT_EQ(t.Offset(1, 2), Units(100, -50));
	EXPECT_EQ(t.Offset(1, 1), Units(0, 0));
}

TEST(PortalGroups, AGroupOutOfRangeStandsNowhere)
{
	GroupTable t;
	t.Create(3);
	EXPECT_EQ(t.Offset(-1, 1), Units(0, 0));
	EXPECT_EQ(t.Offset(1, 3), Units(0, 0));
	EXPECT_FALSE(t.IsSet(3, 1));
	EXPECT_FALSE(t.IsSet(1, -1));
}

TEST(PortalGroups, BadLinksAreRefused)
{
	GroupTable t;
	t.Create(3);
	EXPECT_EQ(t.Add(1, 1, Units(1, 0)), GroupLink::kSameGroup);
	EXPECT_EQ(t.Add(0, 1, Units(1, 0)), GroupLink::kInvalidGroup);
	EXPECT_EQ(t.Add(1, 0, Units(1, 0)), GroupLink::kInvalidGroup);
	EXPECT_EQ(t.Add(3, 1, Units(1, 0)), GroupLink::kInvalidGroup);
	EXPECT_EQ(t.Add(1, 3, Units(1, 0)), GroupLink::kInvalidGroup);
}

TEST(PortalGroups, ASecondPortalMustAgreeWithTheFirst)
{
	GroupTable t;
	t.Create(3);
	t.Add(1, 2, Units(10, 0));
	EXPECT_EQ(t.Add(1, 2, Units(10, 0)), GroupLink::kAdded);
	EXPECT_EQ(t.Add(1, 2, Units(10, 1)), GroupLink::kMismatch);
	EXPECT_EQ(t.Add(1, 2, Units(11, 0)), GroupLink::kMismatch);
	EXPECT_EQ(t.Offset(1, 2), Units(10, 0));
}

TEST(PortalGroups, ConnectingAddsTheWaysThroughOtherGroups)
{
	GroupTable t;
	t.Create(5);
	t.Add(1, 2, Units(10, 1));
	t.Add(2, 3, Units(20, 2));
	t.Add(3, 4, Units(30, 3));
	EXPECT_FALSE(t.Connect());
	EXPECT_EQ(t.Offset(1, 3), Units(30, 3));
	EXPECT_EQ(t.Offset(1, 4), Units(60, 6));
	EXPECT_EQ(t.Offset(2, 4), Units(50, 5));
	EXPECT_FALSE(t.IsSet(4, 1));
}

TEST(PortalGroups, ConnectingGoesOnUntilALongChainMeets)
{
	GroupTable t;
	t.Create(6);
	// [Doruk-Aksoy] Numbered against the walk's order, so one pass is not enough.
	t.Add(5, 4, Units(1, 0));
	t.Add(4, 3, Units(1, 0));
	t.Add(3, 2, Units(1, 0));
	t.Add(2, 1, Units(1, 0));
	EXPECT_FALSE(t.Connect());
	EXPECT_EQ(t.Offset(5, 1), Units(4, 0));
}

TEST(PortalGroups, WaysThatDisagreeAreReported)
{
	GroupTable t;
	t.Create(4);
	t.Add(1, 2, Units(10, 0));
	t.Add(2, 3, Units(10, 0));
	t.Add(1, 3, Units(25, 0));
	EXPECT_TRUE(t.Connect());
}

TEST(PortalGroups, ThereAndBackMustBeOpposite)
{
	GroupTable t;
	t.Create(3);
	t.Add(1, 2, Units(10, 5));
	EXPECT_FALSE(t.Mismatched(1, 2));
	t.Add(2, 1, Units(-10, -5));
	EXPECT_FALSE(t.Mismatched(1, 2));
	GroupTable u;
	u.Create(3);
	u.Add(1, 2, Units(10, 5));
	u.Add(2, 1, Units(-10, 5));
	EXPECT_TRUE(u.Mismatched(1, 2));
	GroupTable v;
	v.Create(3);
	v.Add(1, 2, Units(10, 5));
	v.Add(2, 1, Units(10, -5));
	EXPECT_TRUE(v.Mismatched(1, 2));
}

TEST(PortalGroups, AMovedGroupMovesBothWays)
{
	GroupTable t;
	t.Create(4);
	t.Add(1, 2, Units(10, 0));
	t.Add(2, 1, Units(-10, 0));
	t.Connect();
	t.MoveGroup(2, Units(3, 4));
	EXPECT_EQ(t.Offset(1, 2), Units(13, 4));
	EXPECT_EQ(t.Offset(2, 1), Units(-13, -4));
	EXPECT_FALSE(t.Mismatched(1, 2));
	EXPECT_EQ(t.Offset(2, 2), Units(0, 0));
	t.MoveGroup(9, Units(1, 1));
	EXPECT_EQ(t.Offset(1, 2), Units(13, 4));
}

TEST(PortalGroups, APlaneInFrontOfItsPortalObstructsIt)
{
	EXPECT_TRUE(ComputePlaneObstructed(false, 8, 0));
	EXPECT_FALSE(ComputePlaneObstructed(false, 0, 0));
	EXPECT_FALSE(ComputePlaneObstructed(false, -8, 0));
	EXPECT_TRUE(ComputePlaneObstructed(true, -8, 0));
	EXPECT_FALSE(ComputePlaneObstructed(true, 0, 0));
	EXPECT_FALSE(ComputePlaneObstructed(true, 8, 0));
}

TEST(PortalGroups, TheCrossedPortalOffItsPlaneIsDropped)
{
	EXPECT_TRUE(ComputeDropsCeilingPortal(0, 8, 4));
	EXPECT_TRUE(ComputeDropsCeilingPortal(64, 0, 0));
	EXPECT_FALSE(ComputeDropsCeilingPortal(64, 0, 32));
}

TEST(PortalGroups, ABoxReachesGroupsThroughTheDoorsItStraddles)
{
	EXPECT_TRUE(ComputeReachedGroups(1, {}).empty());
	EXPECT_EQ(ComputeReachedGroups(1, { { 0, 1, 2 } }), (std::vector<int>{ 2 }));
	EXPECT_TRUE(ComputeReachedGroups(1, { { 0, 2, 3 } }).empty());
	EXPECT_EQ(ComputeReachedGroups(1, { { 0, 1, 2 }, { 1, 1, 2 } }), (std::vector<int>{ 2 }));
}

TEST(PortalGroups, GroupsAreFoundFromTheLastPortalBack)
{
	EXPECT_EQ(ComputeReachedGroups(1, { { 3, 1, 4 }, { 0, 1, 2 }, { 1, 2, 3 } }), (std::vector<int>{ 4, 2, 3 }));
	EXPECT_EQ(ComputeReachedGroups(1, { { 0, 2, 3 }, { 1, 1, 2 } }), (std::vector<int>{ 2, 3 }));
}

TEST(PortalGroups, TheMasksLeaveAPlainLinkedPlaneOpen)
{
	EXPECT_EQ(kPlanefLinked & kPlaneMoveMask, kPlanefLinked);
	EXPECT_NE((kPlanefLinked | kPlanefNoPass) & kPlaneMoveMask, kPlanefLinked);
	EXPECT_EQ((kPlanefLinked | kPlanefNoRender) & kPlaneMoveMask, kPlanefLinked);
	EXPECT_NE((kPlanefLinked | kPlanefNoRender) & kPlaneSightMask, kPlanefLinked);
	EXPECT_EQ((kPlanefLinked | kPlanefNoPass) & kPlaneSoundMask, kPlanefLinked);
	EXPECT_NE((kPlanefLinked | kPlanefBlockSound) & kPlaneSoundMask, kPlanefLinked);
	EXPECT_FALSE(ComputePlaneHidesPortal(kPlanefLinked | kPlanefNoPass | kPlanefBlockSound));
	for (int flag : { kPlanefNoRender, kPlanefDisabled, kPlanefObstructed })
	{
		EXPECT_TRUE(ComputePlaneHidesPortal(kPlanefLinked | flag));
		// Only linked planes heed them: a plain stack is drawn whatever its flags.
		EXPECT_FALSE(ComputePlaneHidesPortal(flag));
	}
}

TEST(PortalGroups, AGroupsSpanLiesBetweenItsNearestPlanes)
{
	GroupSpan span;
	EXPECT_TRUE(span.Holds(INT64_MIN, INT64_MAX));
	span.Narrow(true, 256);
	span.Narrow(true, 512);
	span.Narrow(false, 0);
	span.Narrow(false, -128);
	EXPECT_TRUE(span.Holds(0, 256));
	EXPECT_FALSE(span.Holds(-1, 56));
	EXPECT_FALSE(span.Holds(0, 257));
}

TEST(PortalGroups, ABoxOfCellsHoldsAMarkOnlyWhereOneIs)
{
	// a 4 by 3 grid: mark 1 at (2, 1), mark 2 at (0, 2)
	std::vector<uint8_t> cells(12, 0);
	cells[1 * 4 + 2] = 1;
	cells[2 * 4 + 0] = 2;
	const std::vector<int> ones = ComputeMarkedSums(cells, 4, 3, 1), both = ComputeMarkedSums(cells, 4, 3, 3);
	for (int y1 = 0; y1 < 3; y1++) for (int y2 = y1; y2 < 3; y2++)
	for (int x1 = 0; x1 < 4; x1++) for (int x2 = x1; x2 < 4; x2++)
	{
		const bool one = x1 <= 2 && x2 >= 2 && y1 <= 1 && y2 >= 1, two = x1 == 0 && y2 == 2;
		EXPECT_EQ(one, ComputeAnyMarked(ones, 4, 3, x1, y1, x2, y2));
		EXPECT_EQ(one || two, ComputeAnyMarked(both, 4, 3, x1, y1, x2, y2));
	}
}

TEST(PortalGroups, MarksSpreadToTheCellsRoundThem)
{
	// a 4 by 3 grid: mark 1 in a corner, mark 2 in the middle of the far side
	std::vector<uint8_t> cells(12, 0);
	cells[0] = 1;
	cells[1 * 4 + 3] = 2;
	EXPECT_EQ(ComputeSpreadMarks(cells, 4, 3), (std::vector<uint8_t>{ 1, 1, 2, 2, 1, 1, 2, 2, 0, 0, 2, 2 }));
}

TEST(PortalGroups, ABoxOfCellsIsCutToTheGrid)
{
	std::vector<uint8_t> cells(4, 1);
	const std::vector<int> sums = ComputeMarkedSums(cells, 2, 2, 1);
	EXPECT_TRUE(ComputeAnyMarked(sums, 2, 2, -5, -5, 9, 9));
	EXPECT_FALSE(ComputeAnyMarked(sums, 2, 2, -5, 0, -1, 1));
	EXPECT_FALSE(ComputeAnyMarked(sums, 2, 2, 2, 0, 5, 1));
	EXPECT_FALSE(ComputeAnyMarked(sums, 2, 2, 0, -3, 1, -1));
	EXPECT_FALSE(ComputeAnyMarked(sums, 2, 2, 0, 2, 1, 5));
	EXPECT_FALSE(ComputeAnyMarked(std::vector<int>(), 2, 2, 0, 0, 1, 1));
}

TEST(PortalGroups, TheTableIsListedRowByRow)
{
	GroupTable t;
	t.Create(3);
	EXPECT_EQ(ComputeGroupTableJson(t), "[]");
	t.Add(1, 2, { 10 * kUnit + kUnit / 2, -kUnit });
	t.Add(2, 1, { -10 * kUnit - kUnit / 2, kUnit });
	EXPECT_EQ(ComputeGroupTableJson(t), "[{\"from\":1,\"to\":2,\"dx\":10.5000,\"dy\":-1.0000},{\"from\":2,\"to\":1,\"dx\":-10.5000,\"dy\":1.0000}]");
}

TEST(PortalGroups, ASpriteShowsPastAPlaneWithin64UnitsOfIt)
{
	const int64_t unit = 1 << 16;
	// A thing 56 tall on a floor at 0 under a ceiling.
	EXPECT_TRUE(ComputeSpriteReachesPlane(true, 0, 56 * unit, 120 * unit));
	EXPECT_FALSE(ComputeSpriteReachesPlane(true, 0, 56 * unit, 120 * unit + 1));
	// And over a floor.
	EXPECT_TRUE(ComputeSpriteReachesPlane(false, 64 * unit, 120 * unit, 0));
	EXPECT_FALSE(ComputeSpriteReachesPlane(false, 64 * unit + 1, 120 * unit, 0));
}
