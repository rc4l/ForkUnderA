// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy

#include "features/dynlights/computation/farlight_compute.h"

#include <gtest/gtest.h>

#include <vector>

using namespace zx::dynlights;

TEST(FarLightCompute, AGroupIsFoundAmongThoseALightReaches)
{
	const std::vector<FarPlace> places = { { 2, 64, 0, {} }, { 5, 0, 64, {} } };
	EXPECT_EQ(ComputeFarPlaceOf(places, 5), 1);
	EXPECT_EQ(ComputeFarPlaceOf(places, 1), -1);
	EXPECT_EQ(ComputeFarPlaceOf({}, 2), -1);
}

TEST(FarLightCompute, LinksGoToTheGroupTheyLieIn)
{
	std::vector<unsigned> links = { 1, 2, 3, 4, 5, 6 };
	std::vector<FarPlace> places = { { 1, 0, 0, {} }, { 2, 0, 0, {} } };
	ComputeSplitLinks(links, places, [](unsigned id) { return int(id % 3); });
	EXPECT_EQ(links, (std::vector<unsigned>{ 3, 6 }));
	EXPECT_EQ(places[0].links, (std::vector<unsigned>{ 1, 4 }));
	EXPECT_EQ(places[1].links, (std::vector<unsigned>{ 2, 5 }));
}

TEST(FarLightCompute, PlacesDifferByAnyMember)
{
	const FarPlace a = { 1, 2, 3, { 4 } };
	EXPECT_TRUE(a == (FarPlace{ 1, 2, 3, { 4 } }));
	EXPECT_FALSE(a == (FarPlace{ 2, 2, 3, { 4 } }));
	EXPECT_FALSE(a == (FarPlace{ 1, 9, 3, { 4 } }));
	EXPECT_FALSE(a == (FarPlace{ 1, 2, 9, { 4 } }));
	EXPECT_FALSE(a == (FarPlace{ 1, 2, 3, { 5 } }));
}
