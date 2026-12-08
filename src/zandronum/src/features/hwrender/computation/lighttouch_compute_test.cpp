// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/hwrender/computation/lighttouch_compute.h"

using namespace zx::hwrender;

namespace {

// [rc4l] Each light's ids sorted as the cache keeps them, and the pointers ComputeLightTouchLists takes.
std::vector<const std::vector<unsigned> *> Sorted(std::vector<std::vector<unsigned> > &lists)
{
	std::vector<const std::vector<unsigned> *> out;
	for (std::vector<unsigned> &l : lists) { ComputeSortedTouches(l); out.push_back(&l); }
	return out;
}

} // namespace

TEST(LightTouchCompute, ALightsIdsAreSortedOnceEach)
{
	std::vector<unsigned> ids = { 40, 7, 7, 12, 40 };
	ComputeSortedTouches(ids);
	EXPECT_EQ((std::vector<unsigned>{ 7, 12, 40 }), ids);
}

// [rc4l] WDI04's red torch sits behind a solid wall from subsector 2860, so its links name its own room and never 2860.
TEST(LightTouchCompute, ALightTouchesOnlyWhatItWasLinkedTo)
{
	std::vector<LightTouchRange> ranges;
	std::vector<unsigned> ids;
	std::vector<std::vector<unsigned> > lists = { { 40, 7, 7, 12 }, {}, { 2860 } };
	ComputeLightTouchLists(Sorted(lists), 100, ranges, ids);
	ASSERT_EQ(3u, ranges.size());
	EXPECT_EQ((std::vector<unsigned>{ 7, 12, 40, 2860 }), ids);
	EXPECT_EQ(0u, ranges[0].offset); EXPECT_EQ(3u, ranges[0].count);
	EXPECT_EQ(3u, ranges[1].offset); EXPECT_EQ(0u, ranges[1].count);
	EXPECT_EQ(3u, ranges[2].offset); EXPECT_EQ(1u, ranges[2].count);
	for (unsigned id : { 7u, 12u, 40u }) EXPECT_TRUE(ComputeLightTouches(ids, ranges[0], id)) << id;
	for (unsigned id : { 0u, 8u, 13u, 41u, 2860u }) EXPECT_FALSE(ComputeLightTouches(ids, ranges[0], id)) << id;
	EXPECT_FALSE(ComputeLightTouches(ids, ranges[1], 7));
	EXPECT_TRUE(ComputeLightTouches(ids, ranges[2], 2860));
	EXPECT_FALSE(ComputeLightTouches(ids, ranges[2], 40));
}

TEST(LightTouchCompute, ALightPastTheCapacityTouchesEverythingAndTheRestStillFit)
{
	std::vector<LightTouchRange> ranges;
	std::vector<unsigned> ids;
	std::vector<std::vector<unsigned> > lists = { { 1, 2 }, { 3, 4, 5 }, { 6 } };
	ComputeLightTouchLists(Sorted(lists), 3, ranges, ids);
	EXPECT_EQ((std::vector<unsigned>{ 1, 2, 6 }), ids);
	EXPECT_EQ(kLightTouchesAll, ranges[1].count);
	EXPECT_TRUE(ComputeLightTouches(ids, ranges[1], 999));
	EXPECT_TRUE(ComputeLightTouches(ids, ranges[2], 6));
}

TEST(LightTouchCompute, ListsStartAgainEachCall)
{
	std::vector<LightTouchRange> ranges = { { 5, 5 } };
	std::vector<unsigned> ids = { 9, 9, 9 };
	ComputeLightTouchLists({}, 10, ranges, ids);
	EXPECT_TRUE(ranges.empty());
	EXPECT_TRUE(ids.empty());
}

TEST(ComputeDynLightColor, AnAdditiveLightIsAFifthAsBright)
{
	float c[3];
	zx::hwrender::ComputeDynLightColor(255, 0, 51, false, 2.f, c);
	EXPECT_FLOAT_EQ(2.f, c[0]); EXPECT_FLOAT_EQ(0.f, c[1]); EXPECT_FLOAT_EQ(0.4f, c[2]);
	zx::hwrender::ComputeDynLightColor(255, 0, 51, true, 2.f, c);
	EXPECT_FLOAT_EQ(0.4f, c[0]);
}

// [Doruk-Aksoy] UZDoom parity: AddLightToList multiplies colour/255 by (additive ? 0.2 : 1) * GLDEFS intensity, unclamped, which the callers pass as r_lights_intensity * intensity.
TEST(ComputeDynLightColor, GldefsIntensityScalesLikeUZDoom)
{
	float c[3];
	const float kUZDoomIntensity = 2.5f;
	zx::hwrender::ComputeDynLightColor(204, 102, 51, false, 1.f * kUZDoomIntensity, c);
	EXPECT_FLOAT_EQ(204 / 255.f * 2.5f, c[0]); EXPECT_FLOAT_EQ(102 / 255.f * 2.5f, c[1]); EXPECT_FLOAT_EQ(51 / 255.f * 2.5f, c[2]);
	EXPECT_GT(c[0], 1.f);
	zx::hwrender::ComputeDynLightColor(204, 102, 51, true, 1.f * kUZDoomIntensity, c);
	EXPECT_FLOAT_EQ(204 / 255.f * 0.2f * 2.5f, c[0]);
	zx::hwrender::ComputeDynLightColor(204, 102, 51, false, 1.f * 0.5f, c);
	EXPECT_FLOAT_EQ(204 / 255.f * 0.5f, c[0]);
}

// [Doruk-Aksoy] The shader reads bit 1 as subtractive, bit 2 as attenuated (UZDoom's sign bit) and bit 4 as a spot (its lightType), so each of the eight kinds is its own value.
TEST(ComputeDynLightKind, EachFlagItsOwnBit)
{
	EXPECT_FLOAT_EQ(0.f, zx::hwrender::ComputeDynLightKind(false, false, false, false));
	EXPECT_FLOAT_EQ(1.f, zx::hwrender::ComputeDynLightKind(true, false, false, false));
	EXPECT_FLOAT_EQ(2.f, zx::hwrender::ComputeDynLightKind(false, true, false, false));
	EXPECT_FLOAT_EQ(3.f, zx::hwrender::ComputeDynLightKind(true, true, false, false));
	EXPECT_FLOAT_EQ(4.f, zx::hwrender::ComputeDynLightKind(false, false, true, false));
	EXPECT_FLOAT_EQ(7.f, zx::hwrender::ComputeDynLightKind(true, true, true, false));
}

// [Doruk-Aksoy] uzdoom@62afe5f0 hw_dynlightdata.cpp AddLightToList: an additive light goes in list 2, added after the texture, unless it is subtractive, which list 1 takes; bit 8 says list 2.
TEST(ComputeDynLightKind, AnAdditiveLightUnlessSubtractive)
{
	EXPECT_FLOAT_EQ(8.f, zx::hwrender::ComputeDynLightKind(false, false, false, true));
	EXPECT_FLOAT_EQ(14.f, zx::hwrender::ComputeDynLightKind(false, true, true, true));
	EXPECT_FLOAT_EQ(1.f, zx::hwrender::ComputeDynLightKind(true, false, false, true));
	EXPECT_FLOAT_EQ(7.f, zx::hwrender::ComputeDynLightKind(true, true, true, true));
}

// [Doruk-Aksoy] uzdoom@31fa78d7c9: a DONTLIGHTMAP light carries bit 16, which the shader's walls and flats skip, beside its other bits.
TEST(ComputeDynLightKind, ALightThatLightsNoMapHasItsOwnBit)
{
	EXPECT_FLOAT_EQ(16.f, zx::hwrender::ComputeDynLightKind(false, false, false, false, true));
	EXPECT_FLOAT_EQ(17.f, zx::hwrender::ComputeDynLightKind(true, false, false, true, true));
	EXPECT_FLOAT_EQ(30.f, zx::hwrender::ComputeDynLightKind(false, true, true, true, true));
}

// [Doruk-Aksoy] uzdoom@62afe5f0 hw_dynlightdata.cpp: r, g, b become length - r, length - g, length - b, so a red light takes green and blue away and a grey one a little of each.
TEST(ComputeSubtractiveLightColor, EachChannelFromTheColoursLength)
{
	float red[3] = { 1.f, 0.f, 0.f };
	zx::hwrender::ComputeSubtractiveLightColor(red);
	EXPECT_FLOAT_EQ(0.f, red[0]); EXPECT_FLOAT_EQ(1.f, red[1]); EXPECT_FLOAT_EQ(1.f, red[2]);
	float white[3] = { 0.5f, 0.5f, 0.5f };
	zx::hwrender::ComputeSubtractiveLightColor(white);
	const float len = 0.5f * 1.7320508f;
	EXPECT_NEAR(len - 0.5f, white[0], 1e-6f); EXPECT_NEAR(len - 0.5f, white[1], 1e-6f); EXPECT_NEAR(len - 0.5f, white[2], 1e-6f);
	float orange[3] = { 0.6f, 0.8f, 0.f };
	zx::hwrender::ComputeSubtractiveLightColor(orange);
	EXPECT_NEAR(0.4f, orange[0], 1e-6f); EXPECT_NEAR(0.2f, orange[1], 1e-6f); EXPECT_NEAR(1.f, orange[2], 1e-6f);
}

TEST(ComputeLightLinksStale, AnotherLightOrAnotherLinkGeneration)
{
	const zx::hwrender::LightLinkKey kept = { 7u, 3u };
	zx::hwrender::LightLinkKey now = kept;
	EXPECT_FALSE(zx::hwrender::ComputeLightLinksStale(kept, now));
	now.light = 8u; EXPECT_TRUE(zx::hwrender::ComputeLightLinksStale(kept, now)); now = kept;
	now.generation = 4u; EXPECT_TRUE(zx::hwrender::ComputeLightLinksStale(kept, now));
}

TEST(ComputeLightsDue, OncePerTicAndAgainOnANewLevelOrSwitch)
{
	zx::hwrender::LightsStamp kept = { -1, -1, -1 };
	bool newLevel = false;
	EXPECT_TRUE(zx::hwrender::ComputeLightsDue(kept, 10, 1, 3, newLevel));
	EXPECT_TRUE(newLevel);
	EXPECT_FALSE(zx::hwrender::ComputeLightsDue(kept, 10, 1, 3, newLevel));
	EXPECT_FALSE(newLevel);
	EXPECT_TRUE(zx::hwrender::ComputeLightsDue(kept, 11, 1, 3, newLevel));
	EXPECT_FALSE(newLevel);
	EXPECT_TRUE(zx::hwrender::ComputeLightsDue(kept, 11, 1, 1, newLevel));
	EXPECT_TRUE(zx::hwrender::ComputeLightsDue(kept, 11, 2, 1, newLevel));
	EXPECT_TRUE(newLevel);
}
