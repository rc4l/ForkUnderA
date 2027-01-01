// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/lightrecord_compute.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <functional>
#include <vector>

using zx::gamecopy::ComputeLightRecordDiffers;

namespace {

// [Doruk-Aksoy] The members LightRecord holds, without the engine headers it needs.
struct FakeLight
{
	unsigned int id = 7;
	int slot = 5;
	const void *target = NULL;
	int targetRecord = 3;
	long long x = 1, y = 2, z = 3;
	unsigned int linkGeneration = 4;
	float radius = 64;
	int red = 255, green = 128, blue = 0;
	float intensity = 1;
	bool active = true, subtractive = false, additive = false, dontLightSelf = false;
	bool dontLightActors = false, dontLightOthers = false, dontLightMap = false, attenuated = false, spot = true;
	float spotDirection[3] = { 0, 1, 0 };
	float spotCosInner = 0.9f, spotCosOuter = 0.8f;
	std::vector<unsigned> links = { 1, 2, 3 };
	std::vector<int> farPlaces;
};

struct Change { const char *member; std::function<void(FakeLight &)> make; };

}

TEST(LightRecordCompute, TwoTakesOfAnUnchangedLightAgree)
{
	EXPECT_EQ(ComputeLightRecordDiffers(FakeLight(), FakeLight()), nullptr);
}

TEST(LightRecordCompute, EachMemberAChangeLeavesDifferentIsNamed)
{
	static int other;
	const Change changes[] = {
		{ "id", [](FakeLight &l) { l.id++; } }, { "slot", [](FakeLight &l) { l.slot++; } }, { "target", [](FakeLight &l) { l.target = &other; } },
		{ "targetRecord", [](FakeLight &l) { l.targetRecord = -1; } }, { "x", [](FakeLight &l) { l.x++; } },
		{ "y", [](FakeLight &l) { l.y++; } }, { "z", [](FakeLight &l) { l.z++; } },
		{ "linkGeneration", [](FakeLight &l) { l.linkGeneration++; } }, { "radius", [](FakeLight &l) { l.radius = 32; } },
		{ "red", [](FakeLight &l) { l.red = 0; } }, { "green", [](FakeLight &l) { l.green = 0; } }, { "blue", [](FakeLight &l) { l.blue = 9; } },
		{ "intensity", [](FakeLight &l) { l.intensity = 0.5f; } }, { "active", [](FakeLight &l) { l.active = false; } },
		{ "subtractive", [](FakeLight &l) { l.subtractive = true; } }, { "additive", [](FakeLight &l) { l.additive = true; } },
		{ "dontLightSelf", [](FakeLight &l) { l.dontLightSelf = true; } }, { "dontLightActors", [](FakeLight &l) { l.dontLightActors = true; } },
		{ "dontLightOthers", [](FakeLight &l) { l.dontLightOthers = true; } }, { "dontLightMap", [](FakeLight &l) { l.dontLightMap = true; } }, { "attenuated", [](FakeLight &l) { l.attenuated = true; } },
		{ "spot", [](FakeLight &l) { l.spot = false; } }, { "links", [](FakeLight &l) { l.links.push_back(9); } },
		{ "farPlaces", [](FakeLight &l) { l.farPlaces.push_back(1); } },
		{ "spotDirection[0]", [](FakeLight &l) { l.spotDirection[0] = 1; } }, { "spotDirection[1]", [](FakeLight &l) { l.spotDirection[1] = 0; } },
		{ "spotDirection[2]", [](FakeLight &l) { l.spotDirection[2] = 1; } }, { "spotCosInner", [](FakeLight &l) { l.spotCosInner = 0.5f; } },
		{ "spotCosOuter", [](FakeLight &l) { l.spotCosOuter = 0.5f; } },
	};
	for (const Change &c : changes)
	{
		FakeLight changed;
		c.make(changed);
		const char *const why = ComputeLightRecordDiffers(FakeLight(), changed);
		ASSERT_NE(why, nullptr) << c.member;
		EXPECT_STREQ(why, c.member);
	}
}

TEST(LightRecordCompute, APointLightsUnwrittenConeIsNotCompared)
{
	FakeLight a, b;
	a.spot = b.spot = false;
	b.spotDirection[0] = 5;
	b.spotCosInner = b.spotCosOuter = 0.1f;
	EXPECT_EQ(ComputeLightRecordDiffers(a, b), nullptr);
}
