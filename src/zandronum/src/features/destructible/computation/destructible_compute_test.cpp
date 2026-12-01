// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/destructible/computation/destructible_compute.h"

#include <gtest/gtest.h>

using namespace zx::destructible;

TEST(Destructible, AGroupStartsAtItsFirstMembersHealthRaisedToTheHighest)
{
	const std::vector<GroupStart> g = ComputeGroupStarts({ { 3, 50 }, { 0, 99 }, { 7, 20 }, { 3, 80 }, { 3, 60 }, { 7, 20 } });
	ASSERT_EQ(2u, g.size());
	EXPECT_EQ(3, g[0].id);
	EXPECT_EQ(80, g[0].health);
	EXPECT_TRUE(g[0].mismatched);
	EXPECT_EQ(7, g[1].id);
	EXPECT_EQ(20, g[1].health);
	EXPECT_FALSE(g[1].mismatched);
	EXPECT_TRUE(ComputeGroupStarts({ { -2, 10 } }).empty());   // [Doruk-Aksoy] no group below 1
}

TEST(Destructible, DamageNeverGoesBelowZeroAndZeroDamageIsNoHit)
{
	const DamageStep hit = ComputeDamage(100, 30);
	EXPECT_EQ(70, hit.health);
	EXPECT_TRUE(hit.landed);
	EXPECT_FALSE(hit.died);
	const DamageStep kill = ComputeDamage(20, 30);
	EXPECT_EQ(0, kill.health);
	EXPECT_TRUE(kill.died);
	EXPECT_FALSE(ComputeDamage(20, 0).landed);
	EXPECT_EQ(20, ComputeDamage(20, -5).health);
}

TEST(Destructible, ALineRunsItsDamageSpecialEachHitAndItsDeathSpecialAtZero)
{
	const int dmg = 1 << 11, dth = 1 << 12;
	EXPECT_EQ(dmg, ComputeLineActivation(dmg, false, dmg, dth));
	EXPECT_EQ(dmg, ComputeLineActivation(dmg, true, dmg, dth));
	EXPECT_EQ(0, ComputeLineActivation(dth, false, dmg, dth));
	EXPECT_EQ(dth, ComputeLineActivation(dth, true, dmg, dth));
	EXPECT_EQ(dmg | dth, ComputeLineActivation(dmg | dth | 1, true, dmg, dth));
	EXPECT_EQ(0, ComputeLineActivation(1, true, dmg, dth));
}

TEST(Destructible, HorizonLinesSkyPlanesAndMissingSidesTakeNoDamage)
{
	EXPECT_TRUE(ComputeLineVulnerable(false, true));
	EXPECT_FALSE(ComputeLineVulnerable(true, true));
	EXPECT_FALSE(ComputeLineVulnerable(false, false));
	EXPECT_TRUE(ComputeSectorVulnerable(kPartFloor, false));
	EXPECT_FALSE(ComputeSectorVulnerable(kPartCeiling, true));
	EXPECT_TRUE(ComputeSectorVulnerable(kPart3D, true));
}

TEST(Destructible, AWallTierReachesTheBackSectorsPlane)
{
	EXPECT_EQ(kPartFloor, ComputeTierPart(true, false));
	EXPECT_EQ(kPartCeiling, ComputeTierPart(false, true));
	EXPECT_EQ(-1, ComputeTierPart(false, false));
}

TEST(Destructible, APartWithoutAGroupGetsItsOwnKey)
{
	EXPECT_EQ(5, ComputePartKey(5, kPartFloor, 9));
	EXPECT_EQ((int)(0x80000000u | 9), ComputePartKey(0, kPartCeiling, 9));
	EXPECT_EQ((int)(0x40000000u | 9), ComputePartKey(0, kPartFloor, 9));
	EXPECT_EQ((int)(0x20000000u | 9), ComputePartKey(-1, kPart3D, 9));
	EXPECT_NE(ComputePartKey(0, kPartFloor, 9), ComputePartKey(0, kPartCeiling, 9));
}

TEST(Destructible, TheClosestPointOnASegmentIsClampedToItsEnds)
{
	const Vec2 a = { 0, 0 }, b = { 100, 0 };
	Vec2 p = ComputeClosestPointOnLine2D({ 30, 40 }, a, b);
	EXPECT_DOUBLE_EQ(30, p.x);
	EXPECT_DOUBLE_EQ(0, p.y);
	p = ComputeClosestPointOnLine2D({ -20, 5 }, a, b);
	EXPECT_DOUBLE_EQ(0, p.x);
	p = ComputeClosestPointOnLine2D({ 150, 5 }, a, b);
	EXPECT_DOUBLE_EQ(100, p.x);
	EXPECT_DOUBLE_EQ(5, ComputeDistance({ 0, 0, 0 }, { 3, 4, 0 }));
}

TEST(Destructible, RadiusDamageFallsOffPastTheFullDamageDistance)
{
	EXPECT_EQ(128, ComputeRadiusDamage(0, 128, 128, 0, false, 1.f));
	EXPECT_EQ(64, ComputeRadiusDamage(64, 128, 128, 0, false, 1.f));
	EXPECT_EQ(0, ComputeRadiusDamage(128, 128, 128, 0, false, 1.f));
	EXPECT_EQ(128, ComputeRadiusDamage(32, 128, 128, 64, false, 1.f));   // [Doruk-Aksoy] inside the full-damage distance
	EXPECT_EQ(64, ComputeRadiusDamage(96, 128, 128, 64, false, 1.f));
	EXPECT_EQ(32, ComputeRadiusDamage(64, 128, 128, 0, true, 0.5f));    // [Doruk-Aksoy] the source's own blast, by the splash factor
	EXPECT_EQ(100, ComputeRadiusDamage(10, 100, 64, 64, false, 1.f));   // [Doruk-Aksoy] UZDoom's divide by zero, full damage here
	EXPECT_EQ(0, ComputeRadiusDamage(70, 100, 64, 64, false, 1.f));
}

TEST(Destructible, AnExplosionLandsOnTheLinesPartItFaces)
{
	double z = 0;
	EXPECT_TRUE(ComputeLineImpactZ(300, 128, 0, 0, 0, true, z));
	EXPECT_DOUBLE_EQ(128, z);                                  // [Doruk-Aksoy] a one-sided line, its full height clamped
	EXPECT_TRUE(ComputeLineImpactZ(40, 128, 0, 96, 32, false, z));
	EXPECT_DOUBLE_EQ(32, z);                                   // [Doruk-Aksoy] in the opening, the nearer of its edges
	EXPECT_TRUE(ComputeLineImpactZ(90, 128, 0, 96, 32, false, z));
	EXPECT_DOUBLE_EQ(96, z);
	EXPECT_TRUE(ComputeLineImpactZ(16, 128, 0, 96, 32, false, z));
	EXPECT_DOUBLE_EQ(16, z);                                   // [Doruk-Aksoy] facing the lower part
	EXPECT_TRUE(ComputeLineImpactZ(110, 128, 0, 96, 32, false, z));
	EXPECT_DOUBLE_EQ(110, z);                                  // [Doruk-Aksoy] facing the upper part
	EXPECT_FALSE(ComputeLineImpactZ(200, 128, 0, 300, -50, false, z));   // [Doruk-Aksoy] above both, with the other side's opening the whole wall
	EXPECT_TRUE(ComputeLineImpactZ(64, 128, 0, 300, -50, false, z));
	EXPECT_DOUBLE_EQ(0, z);                                    // [Doruk-Aksoy] the other side's opening clamped to its own, a tie going to the bottom
}

TEST(Destructible, TheNearestPointPerKeyIsKeptAndTiesKeepTheFirst)
{
	std::vector<Nearest> t;
	const Vec3 blast = { 0, 0, 0 };
	const int a = 1, b = 2;
	ComputeKeepNearest(t, { 7, { 50, 0, 0 }, &a, nullptr, -1 }, blast);
	ComputeKeepNearest(t, { 7, { 20, 0, 0 }, &b, nullptr, -1 }, blast);
	ComputeKeepNearest(t, { 7, { 0, 20, 0 }, &a, nullptr, -1 }, blast);
	ComputeKeepNearest(t, { 9, { 90, 0, 0 }, nullptr, &a, kPartFloor }, blast);
	ASSERT_EQ(2u, t.size());
	EXPECT_EQ(&b, t[0].line);
	EXPECT_DOUBLE_EQ(20, t[0].pos.x);
	EXPECT_EQ(9, t[1].key);
	EXPECT_EQ(kPartFloor, t[1].part);
}

// [Doruk-Aksoy] The cell gate sees a flagged cell anywhere in the blast's box, and a grid it does not fit answers yes, so it never hides a line.
TEST(Destructible, TheCellGateFindsAFlaggedCellInTheBlastsBox)
{
	std::vector<unsigned char> cells(4 * 3, 0);
	EXPECT_FALSE(ComputeAnyCellSet(cells, 4, 3, 0, 3, 0, 2));
	ComputeMarkCells(cells, 4, 3, 2, 2, 1, 1);
	EXPECT_TRUE(ComputeAnyCellSet(cells, 4, 3, 1, 3, 0, 2));
	EXPECT_FALSE(ComputeAnyCellSet(cells, 4, 3, 0, 1, 0, 2));
	EXPECT_FALSE(ComputeAnyCellSet(cells, 4, 3, 3, 3, 0, 2));
	ComputeMarkCells(cells, 4, 3, -5, 0, -5, 0);   // [Doruk-Aksoy] clamped to the grid
	EXPECT_TRUE(ComputeAnyCellSet(cells, 4, 3, -1, 0, -1, 0));
	ComputeMarkCells(cells, 4, 3, 9, 12, 9, 12);   // [Doruk-Aksoy] wholly outside it, nothing
	EXPECT_FALSE(ComputeAnyCellSet(cells, 4, 3, 3, 3, 2, 2));
	std::vector<unsigned char> wrong(5, 0);
	EXPECT_TRUE(ComputeAnyCellSet(wrong, 4, 3, 0, 0, 0, 0));
	ComputeMarkCells(wrong, 4, 3, 0, 0, 0, 0);
	EXPECT_EQ(0, wrong[0]);
}
