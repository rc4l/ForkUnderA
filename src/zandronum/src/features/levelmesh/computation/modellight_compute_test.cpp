// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Tests for modellight_compute: who is lit per pixel, through which link, and what the piece and the lights carry.
#include <gtest/gtest.h>

#include "features/levelmesh/computation/modellight_compute.h"

using namespace zx::levelmesh;

// [Doruk-Aksoy] Each of PutSprite's conditions alone keeps a model off the per-pixel path.
TEST(ModelLight, PerPixelUnlessAnyOfUZDoomsConditionsSaysNot)
{
	EXPECT_TRUE(ComputeModelPerPixelLight(true, false, false, false, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(false, false, false, false, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, true, false, false, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, true, false, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, false, true, true, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, false, false, false, false, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, false, false, true, true, false));
	EXPECT_FALSE(ComputeModelPerPixelLight(true, false, false, false, true, false, true));
}

TEST(ModelLight, RenderRadiusIsTheLargerRadius)
{
	EXPECT_FLOAT_EQ(20.f, ComputeActorRenderRadius(20.f, 0.f));
	EXPECT_FLOAT_EQ(64.f, ComputeActorRenderRadius(20.f, 64.f));
}

// [Doruk-Aksoy] Up to 16 wide a model is lit through its subsector's link; wider, or with no subsector, by every light reaching it.
TEST(ModelLight, ANarrowModelTakesItsSubsectorsLights)
{
	EXPECT_EQ(8, ComputeModelLightLink(16.f, 7));
	EXPECT_EQ(1, ComputeModelLightLink(4.f, 0));
	EXPECT_EQ(0, ComputeModelLightLink(16.5f, 7));
	EXPECT_EQ(0, ComputeModelLightLink(8.f, -1));
}

// [Doruk-Aksoy] A per-pixel model's GPU surface carries its actor, its link and the marker 2; its CPU surface, or any other piece, the CPU's light as before.
TEST(ModelLight, APiecesActorLightWords)
{
	const float cpu[3] = { 0.25f, 0.5f, 0.75f };
	float w[4];
	ComputeActorLightWords(true, true, 41, 9, -1, 0, cpu, true, w);
	EXPECT_FLOAT_EQ(42.f, w[0]);
	EXPECT_FLOAT_EQ(9.f, w[1]);
	EXPECT_FLOAT_EQ(0.f, w[2]);
	EXPECT_FLOAT_EQ(2.f, w[3]);
	ComputeActorLightWords(true, false, 41, 9, -1, 0, cpu, true, w);
	EXPECT_FLOAT_EQ(0.25f, w[0]);
	EXPECT_FLOAT_EQ(0.75f, w[2]);
	EXPECT_FLOAT_EQ(1.f, w[3]);
	ComputeActorLightWords(false, true, 41, 9, -1, 0, cpu, false, w);
	EXPECT_FLOAT_EQ(0.5f, w[1]);
	EXPECT_FLOAT_EQ(0.f, w[3]);
}

TEST(ModelLight, ALightsActorFlagsAreBits)
{
	EXPECT_EQ(0, ComputeLightActorFlags(false, false, false));
	EXPECT_EQ(1, ComputeLightActorFlags(true, false, false));
	EXPECT_EQ(2, ComputeLightActorFlags(false, true, false));
	EXPECT_EQ(4, ComputeLightActorFlags(false, false, true));
	EXPECT_EQ(7, ComputeLightActorFlags(true, true, true));
}

// [Doruk-Aksoy] ShouldLightActor through the carried words: dontlightself skips only the carrier, dontlightothers lights only it, dontlightactors none, and no carrier is no one's.
TEST(ModelLight, TheShaderTakesALightAsShouldLightActorDoes)
{
	EXPECT_TRUE(ComputeModelTakesLight(0, 5, 5));
	EXPECT_FALSE(ComputeModelTakesLight(1, 5, 5));
	EXPECT_TRUE(ComputeModelTakesLight(1, 5, 6));
	EXPECT_TRUE(ComputeModelTakesLight(2, 5, 5));
	EXPECT_FALSE(ComputeModelTakesLight(2, 5, 6));
	EXPECT_FALSE(ComputeModelTakesLight(2, 0, 6));
	EXPECT_TRUE(ComputeModelTakesLight(1, 0, 6));
	EXPECT_FALSE(ComputeModelTakesLight(4, 5, 5));
}

// [Doruk-Aksoy] A wide model with a list carries its first word, count and 3; without one (listFirst -1), or narrow, its link and 2.
TEST(ModelLight, AWideModelCarriesItsList)
{
	const float cpu[3] = { 0.f, 0.f, 0.f };
	float w[4];
	ComputeActorLightWords(true, true, 4, 0, 1200, 3, cpu, true, w);
	EXPECT_FLOAT_EQ(5.f, w[0]);
	EXPECT_FLOAT_EQ(1200.f, w[1]);
	EXPECT_FLOAT_EQ(3.f, w[2]);
	EXPECT_FLOAT_EQ(3.f, w[3]);
	ComputeActorLightWords(true, true, 4, 0, -1, 0, cpu, true, w);
	EXPECT_FLOAT_EQ(0.f, w[1]);
	EXPECT_FLOAT_EQ(2.f, w[3]);
	ComputeActorLightWords(true, true, 4, 7, 1200, 3, cpu, true, w);
	EXPECT_FLOAT_EQ(7.f, w[1]);
	EXPECT_FLOAT_EQ(2.f, w[3]);
}

TEST(ModelLight, OnlyAVisibleWideLitModelWantsAList)
{
	EXPECT_TRUE(ComputeWantsModelLightList(true, true, 20.f, false));
	EXPECT_FALSE(ComputeWantsModelLightList(false, true, 20.f, false));
	EXPECT_FALSE(ComputeWantsModelLightList(true, false, 20.f, false));
	EXPECT_FALSE(ComputeWantsModelLightList(true, true, 16.f, false));
	EXPECT_FALSE(ComputeWantsModelLightList(true, true, 20.f, true));
}

// [Doruk-Aksoy] UZDoom's test adds the squares: a box 64 wide (half-diagonal squared 2048) is reached by a radius-10 circle 46 from its centre (2116 against 2148), not by one 47 away.
TEST(ModelLight, TheBoxTestAddsTheSquares)
{
	const float box[4] = { 64.f, 0.f, 0.f, 64.f };
	EXPECT_TRUE(ComputeBBoxCircle(box, 32.f + 46.f, 32.f, 100.f));
	EXPECT_FALSE(ComputeBBoxCircle(box, 32.f + 47.f, 32.f, 100.f));
	EXPECT_TRUE(ComputeBBoxCircle(box, 32.f, 32.f, 0.f));
}

namespace {
// [Doruk-Aksoy] Subsector 0 at x 0..64, 1 at 64..128, 2 at 200..264, all y 0..64: node 0 splits 0 from 1, the root (node 1) the pair from 2.
std::vector<WalkNode> ThreeSubsectors()
{
	std::vector<WalkNode> n(2);
	n[0] = { { { 64.f, 0.f, 0.f, 64.f }, { 64.f, 0.f, 64.f, 128.f } }, { -1, -2 } };
	n[1] = { { { 64.f, 0.f, 0.f, 128.f }, { 64.f, 0.f, 200.f, 264.f } }, { 0, -3 } };
	return n;
}

std::vector<int> Walked(const std::vector<WalkNode> &nodes, float x, float y, float r)
{
	std::vector<int> out;
	ComputeWalkCircle(nodes.data(), (int)nodes.size(), x, y, r * r, [&](int s) { out.push_back(s); });
	return out;
}
}

TEST(ModelLight, TheWalkVisitsTheSubsectorsACircleMayTouch)
{
	const std::vector<WalkNode> nodes = ThreeSubsectors();
	EXPECT_EQ((std::vector<int>{ 0 }), Walked(nodes, 32.f, 32.f, 10.f));
	EXPECT_EQ((std::vector<int>{ 0, 1, 2 }), Walked(nodes, 128.f, 32.f, 100.f));
	EXPECT_EQ((std::vector<int>{ 1 }), Walked(nodes, 100.f, 32.f, 4.f));
	EXPECT_EQ((std::vector<int>{ 0 }), Walked(std::vector<WalkNode>(), 5000.f, 0.f, 1.f));
}

// [Doruk-Aksoy] Each linked light once across subsectors, kept only when drawn, touching and let light the actor; an index past the lights is skipped.
TEST(ModelLight, AWideModelsListTakesTheLightsUZDoomGathers)
{
	const std::vector<WalkNode> nodes = ThreeSubsectors();
	const ListLight lights[] = {
		{ 32.f, 32.f, 32.f, 50.f, 0, 0, 5 },      // [Doruk-Aksoy] near, kept
		{ 40.f, 32.f, 32.f, 50.f, 0, 0, 6 },      // [Doruk-Aksoy] linked in both subsectors, kept once
		{ 32.f, 32.f, 32.f, 50.f, 0, 0, -1 },     // [Doruk-Aksoy] not drawn
		{ 500.f, 500.f, 0.f, 10.f, 0, 0, 7 },     // [Doruk-Aksoy] too far to touch
		{ 32.f, 32.f, 32.f, 50.f, 4, 0, 8 },      // [Doruk-Aksoy] dontlightactors
		{ 32.f, 32.f, 32.f, 50.f, 1, 4, 9 },      // [Doruk-Aksoy] dontlightself, carried by this actor
		{ 32.f, 32.f, 32.f, 50.f, 1, 9, 10 },     // [Doruk-Aksoy] dontlightself, carried by another
		{ 240.f, 32.f, 32.f, 50.f, 0, 0, 11 },    // [Doruk-Aksoy] near enough, but linked only in subsector 2, which the circle misses
	};
	const int sub0[] = { 0, 1, 2, 3, 4, 5, 6, 99 }, sub1[] = { 1 }, sub2[] = { 7 };
	auto lightsIn = [&](int s, int &n) -> const int * {
		if (s == 0) { n = 8; return sub0; }
		if (s == 1) { n = 1; return sub1; }
		n = 1;
		return sub2;
	};
	std::vector<unsigned> stamp(8, 0);
	std::vector<int> out;
	const ListActor actor = { 64.f, 32.f, 32.f, 20.f, 3 };
	ComputeWideModelLights(nodes.data(), (int)nodes.size(), actor, lights, 8, lightsIn, stamp.data(), 1u, out);
	EXPECT_EQ((std::vector<int>{ 5, 6, 10 }), out);
	// [Doruk-Aksoy] A new mark looks at every light again.
	out.clear();
	ComputeWideModelLights(nodes.data(), (int)nodes.size(), actor, lights, 8, lightsIn, stamp.data(), 2u, out);
	EXPECT_EQ(3u, out.size());
}

// [Doruk-Aksoy] A node on the back side is walked on into, as BSPNodeWalkCircle steps to children[1]: subsector 2 in front of the root, node 0 (subsectors 0 and 1) behind it.
TEST(ModelLight, TheWalkStepsIntoABackNode)
{
	std::vector<WalkNode> n(2);
	n[0] = { { { 64.f, 0.f, 0.f, 64.f }, { 64.f, 0.f, 64.f, 128.f } }, { -1, -2 } };
	n[1] = { { { 64.f, 0.f, 200.f, 264.f }, { 64.f, 0.f, 0.f, 128.f } }, { -3, 0 } };
	EXPECT_EQ((std::vector<int>{ 1 }), Walked(n, 100.f, 32.f, 4.f));
	EXPECT_EQ((std::vector<int>{ 2, 1 }), Walked(n, 160.f, 32.f, 100.f));
}
