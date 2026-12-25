// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/computation/tidreport_compute.h"

#include <gtest/gtest.h>

#include <climits>
#include <string>
#include <utility>
#include <vector>

using namespace zx::actorrefs;

namespace {

using Lines = std::vector<std::string>;

Lines All(std::vector<TidHolder> holders)
{
	return ComputeTidReport(std::move(holders), INT_MIN, INT_MAX);
}

} // namespace

TEST(TidReport, NoTidsGiveOnlyTheTotal)
{
	EXPECT_EQ(All({}), (Lines{ "fua_tids: 0 actors on 0 TIDs in 0 ranges, 0 shared by the map's actors and later ones" }));
	EXPECT_EQ(All({ { 0, "DoomImp", false } }).size(), 1u) << "TID 0 is no TID";
}

TEST(TidReport, NearbyTidsAreOneRangeAndFarOnesTheirOwn)
{
	EXPECT_EQ(All({ { 200, "Clip", false }, { 5, "DoomImp", true }, { 69, "DoomImp", false }, { 134, "Clip", true }, { 5, "DoomImp", true } }),
		(Lines{ "fua_tids: 5 actors on 4 TIDs in 3 ranges, 0 shared by the map's actors and later ones",
			"  5..69: 3 actors on 2 TIDs, 2 from the map: DoomImp 3",
			"  134: 1 actor on 1 TID, 1 from the map: Clip 1",
			"  200: 1 actor on 1 TID, 0 from the map: Clip 1" }));
}

TEST(TidReport, TheIntExtremesDoNotJoin)
{
	const Lines lines = All({ { INT_MAX, "Clip", false }, { INT_MIN, "Clip", false } });
	ASSERT_EQ(lines.size(), 3u);
	EXPECT_EQ(lines[1], "  -2147483648: 1 actor on 1 TID, 0 from the map: Clip 1");
	EXPECT_EQ(lines[2], "  2147483647: 1 actor on 1 TID, 0 from the map: Clip 1");
}

TEST(TidReport, ATidTheMapAndALaterActorHoldIsNamedWithBothSides)
{
	EXPECT_EQ(All({ { 7, "MapSpot", true }, { 7, "DoomImp", false }, { 7, "DoomImp", false }, { 8, "Clip", true }, { 9, "Clip", false } }),
		(Lines{ "fua_tids: 5 actors on 3 TIDs in 1 range, 1 shared by the map's actors and later ones",
			"  7..9: 5 actors on 3 TIDs, 2 from the map: Clip 2, DoomImp 2, MapSpot 1",
			"  TID 7 is shared: the map's MapSpot 1; given later DoomImp 2" }));
}

TEST(TidReport, TheSpanCutsTidsOutsideItEitherWayRound)
{
	const std::vector<TidHolder> holders = { { 4, "A", false }, { 5, "B", false }, { 6, "C", false }, { 7, "D", false } };
	const Lines want = { "fua_tids: 2 actors on 2 TIDs in 1 range, 0 shared by the map's actors and later ones",
		"  5..6: 2 actors on 2 TIDs, 0 from the map: B 1, C 1" };
	EXPECT_EQ(ComputeTidReport(holders, 5, 6), want);
	EXPECT_EQ(ComputeTidReport(holders, 6, 5), want);
}

TEST(TidReport, ManyClassesAreCutToTheMostCommon)
{
	std::vector<TidHolder> holders = { { 1, "A", false }, { 1, "B", false }, { 1, "C", false }, { 1, "D", false }, { 1, "E", false }, { 1, "F", false }, { 1, "G", false }, { 1, "G", false } };
	EXPECT_NE(All(holders)[1].find(": G 2, A 1, B 1, C 1, D 1, E 1, and 1 more class"), std::string::npos) << All(holders)[1];
	holders.push_back({ 1, "H", false });
	EXPECT_NE(All(holders)[1].find("E 1, and 2 more classes"), std::string::npos) << All(holders)[1];
}

TEST(TidReport, SharedTidsPastTheLimitAreCounted)
{
	std::vector<TidHolder> holders;
	for (int tid = 1; tid <= kTidSharedShown + 3; ++tid)
	{
		holders.push_back({ tid, "MapSpot", true });
		holders.push_back({ tid, "Clip", false });
	}
	const Lines lines = All(holders);
	ASSERT_EQ(lines.size(), 2u + kTidSharedShown + 1);
	EXPECT_EQ(lines[1 + kTidSharedShown], "  TID 32 is shared: the map's MapSpot 1; given later Clip 1");
	EXPECT_EQ(lines.back(), "  and 3 more shared");
}
