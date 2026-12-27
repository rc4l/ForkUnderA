// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <vector>

#include "features/nodeholes/computation/nodeholes_compute.h"

using namespace zx::nodeholes;

namespace {

// [Doruk-Aksoy] Twice the triangles' area, negative when they wind clockwise, each checked to.
double ClockwiseArea(const std::vector<HolePoint> &t)
{
	double sum = 0;
	for (size_t i = 0; i + 2 < t.size(); i += 3)
	{
		const double a = (t[i + 1].x - t[i].x) * (t[i + 2].y - t[i].y) - (t[i + 1].y - t[i].y) * (t[i + 2].x - t[i].x);
		EXPECT_LT(a, 0.0);
		sum += a;
	}
	return sum;
}

LooseMiniseg Loose(int v1, int v2, int sub, int sector = 1, bool drawn = true, HolePoint at = { 0, 0 })
{
	return { v1, v2, at, sub, sector, drawn };
}

// [Doruk-Aksoy] ZDCMP2's hole in sector 7177, its loop as the nodes give it with the two subsectors around it that draw.
std::vector<LooseMiniseg> CavernHole()
{
	return {
		Loose(1, 2, 38372, 7177, false, { -3008, 17784 }), Loose(2, 3, 38373, 7177, false, { -3072, 18256 }),
		Loose(4, 5, 38381, 7177, false, { -3016, 18752 }), Loose(3, 4, 38382, 7177, false, { -3024, 18656 }),
		Loose(6, 1, 38384, 7177, true, { -3494.354293823242, 18252.387268066406 }), Loose(5, 6, 38391, 7177, true, { -2954.724, 18816 }),
	};
}

}

TEST(NodeGaps, TwoSegsAlongOneAnotherArePartners)
{
	const NodeGaps g = ComputeNodeGaps({ Loose(1, 2, 0), Loose(7, 8, 1), Loose(2, 1, 2), Loose(2, 1, 3) });
	ASSERT_EQ(1u, g.partners.size());
	EXPECT_EQ(0, g.partners[0].first);
	EXPECT_EQ(2, g.partners[0].second);
	EXPECT_TRUE(g.loops.empty());
}

TEST(NodeGaps, PartnersAndLoopsStayInOneSector)
{
	EXPECT_TRUE(ComputeNodeGaps({ Loose(1, 2, 0, 1), Loose(2, 1, 1, 2) }).partners.empty());
	EXPECT_TRUE(ComputeNodeGaps({ Loose(1, 2, 0, 1), Loose(2, 3, 1, 2), Loose(3, 1, 2, 1) }).loops.empty());
}

TEST(NodeGaps, EdgesInAnyOrderMakeALoop)
{
	const NodeGaps g = ComputeNodeGaps(CavernHole());
	EXPECT_TRUE(g.partners.empty());
	ASSERT_EQ(1u, g.loops.size());
	EXPECT_EQ((std::vector<int>{ 0, 1, 3, 2, 5, 4 }), g.loops[0]);
}

TEST(NodeGaps, AnUnclosedRunIsNoHole)
{
	EXPECT_TRUE(ComputeNodeGaps({ Loose(1, 2, 0), Loose(2, 3, 1), Loose(3, 4, 2) }).loops.empty());
	EXPECT_TRUE(ComputeNodeGaps({ Loose(5, 5, 0) }).loops.empty());
	EXPECT_TRUE(ComputeNodeGaps({}).loops.empty());
}

TEST(PolygonTriangles, CoverTheAreaEitherWayRound)
{
	const std::vector<HolePoint> notched = { { 0, 0 }, { 8, 0 }, { 8, 8 }, { 4, 2 }, { 0, 8 } };
	EXPECT_DOUBLE_EQ(-80.0, ClockwiseArea(ComputePolygonTriangles(notched)));
	EXPECT_DOUBLE_EQ(-80.0, ClockwiseArea(ComputePolygonTriangles(std::vector<HolePoint>(notched.rbegin(), notched.rend()))));
	EXPECT_EQ(9u, ComputePolygonTriangles(notched).size());
}

TEST(PolygonTriangles, NoAreaGivesNone)
{
	EXPECT_TRUE(ComputePolygonTriangles({}).empty());
	EXPECT_TRUE(ComputePolygonTriangles({ { 0, 0 }, { 4, 0 } }).empty());
	EXPECT_TRUE(ComputePolygonTriangles({ { 0, 0 }, { 4, 0 }, { 8, 0 } }).empty());
}

TEST(PolygonTriangles, ACornerOnAnEdgeIsStillCovered)
{
	EXPECT_DOUBLE_EQ(-32.0, ClockwiseArea(ComputePolygonTriangles({ { 0, 0 }, { 2, 0 }, { 4, 0 }, { 4, 4 }, { 0, 4 } })));
}

TEST(HoleFills, EveryDrawnSubsectorOnTheEdgeFillsItAndOnlyOneIsFirst)
{
	const std::vector<LooseMiniseg> segs = CavernHole();
	const std::vector<HoleFill> fills = ComputeHoleFills(segs, ComputeNodeGaps(segs));
	ASSERT_EQ(2u, fills.size());
	EXPECT_EQ(38391, fills[0].subsector);
	EXPECT_TRUE(fills[0].first);
	EXPECT_EQ(38384, fills[1].subsector);
	EXPECT_FALSE(fills[1].first);
	EXPECT_EQ(12u, fills[0].triangles.size());
	EXPECT_EQ(12u, fills[1].triangles.size());
	EXPECT_LT(ClockwiseArea(fills[0].triangles), -100000.0);
}

TEST(HoleFills, ASubsectorWithTwoEdgesOnTheHoleFillsItOnce)
{
	const std::vector<LooseMiniseg> segs = { Loose(1, 2, 5, 1, true, { 0, 0 }), Loose(2, 3, 5, 1, true, { 4, 0 }), Loose(3, 1, 6, 1, false, { 0, 4 }) };
	const std::vector<HoleFill> fills = ComputeHoleFills(segs, ComputeNodeGaps(segs));
	ASSERT_EQ(1u, fills.size());
	EXPECT_EQ(5, fills[0].subsector);
}

TEST(HoleFills, AHoleOfNoAreaIsLeftAlone)
{
	const std::vector<LooseMiniseg> segs = { Loose(1, 2, 5, 1, true, { 0, 0 }), Loose(2, 3, 6, 1, true, { 4, 0 }), Loose(3, 1, 7, 1, true, { 2, 0 }) };
	EXPECT_TRUE(ComputeHoleFills(segs, ComputeNodeGaps(segs)).empty());
}

TEST(NodeGaps, AMinisegOfNoLengthIsNoPartnerOfItself)
{
	const NodeGaps g = ComputeNodeGaps({ Loose(1, 1, 0) });
	EXPECT_TRUE(g.partners.empty());
	EXPECT_TRUE(g.loops.empty());
}

TEST(NodeGaps, TwoHolesAreTwoLoops)
{
	const NodeGaps g = ComputeNodeGaps({ Loose(1, 2, 0), Loose(2, 3, 1), Loose(3, 1, 2), Loose(4, 5, 3), Loose(5, 6, 4), Loose(6, 4, 5) });
	ASSERT_EQ(2u, g.loops.size());
	EXPECT_EQ((std::vector<int>{ 0, 1, 2 }), g.loops[0]);
	EXPECT_EQ((std::vector<int>{ 3, 4, 5 }), g.loops[1]);
}
