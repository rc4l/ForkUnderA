// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/attach-light/computation/attachlight_compute.h"

#include <gtest/gtest.h>

using namespace zx::attachlight;

namespace {

UserLight Light(int id, unsigned color = 0, int flags = 0)
{
	UserLight l;
	l.id = id;
	l.type = 2;
	l.color = color;
	l.radius1 = 48;
	l.radius2 = 96;
	l.flags = flags;
	return l;
}

}

TEST(ComputeDirectLightProps, TheColourSplitsIntoItsChannelsAndTheSizesKeepTheirOrder)
{
	const LightProps p = ComputeDirectLightProps(Light(1, 0xff102030u));
	EXPECT_EQ(2, p.type);
	EXPECT_EQ(0x10, p.red);
	EXPECT_EQ(0x20, p.green);
	EXPECT_EQ(0x30, p.blue);
	EXPECT_EQ(48, p.intensity);
	EXPECT_EQ(96, p.secondaryIntensity);
}

TEST(ComputeDirectLightProps, NoFlagsLeavesEveryBehaviourOff)
{
	const LightProps p = ComputeDirectLightProps(Light(1));
	EXPECT_FALSE(p.subtractive || p.additive || p.dontLightSelf || p.attenuate || p.noShadowmap);
	EXPECT_FALSE(p.dontLightActors || p.spot || p.dontLightOthers || p.dontLightMap);
}

TEST(ComputeDirectLightProps, EachUZDoomFlagBitTurnsOnItsOwnBehaviourAlone)
{
	struct Case { int bit; bool LightProps::*field; };
	const Case cases[] = {
		{ kSubtractive, &LightProps::subtractive }, { kAdditive, &LightProps::additive },
		{ kDontLightSelf, &LightProps::dontLightSelf }, { kAttenuate, &LightProps::attenuate },
		{ kNoShadowmap, &LightProps::noShadowmap }, { kDontLightActors, &LightProps::dontLightActors },
		{ kSpot, &LightProps::spot }, { kDontLightOthers, &LightProps::dontLightOthers },
		{ kDontLightMap, &LightProps::dontLightMap },
	};
	for (const Case &c : cases)
	{
		const LightProps p = ComputeDirectLightProps(Light(1, 0, c.bit));
		for (const Case &other : cases)
			EXPECT_EQ(other.bit == c.bit, p.*other.field) << c.bit << " vs " << other.bit;
	}
}

TEST(ComputeDirectLightProps, ASpotTakesUZDoomsDefaultConeAndAimsLevelWhateverItsCarriersPitch)
{
	const LightProps p = ComputeDirectLightProps(Light(1, 0, kSpot));
	EXPECT_FLOAT_EQ(10.f, p.spotInner);
	EXPECT_FLOAT_EQ(25.f, p.spotOuter);
	EXPECT_TRUE(p.explicitPitch);
	EXPECT_FLOAT_EQ(0.f, p.spotPitch);
	EXPECT_FLOAT_EQ(1.f, p.lightDefIntensity);
}

TEST(ComputeFindUserLight, FindsTheLightAttachedUnderAnIdAndNothingElse)
{
	const UserLight lights[] = { Light(7), Light(9), Light(11) };
	EXPECT_EQ(0, ComputeFindUserLight(lights, 3, 7));
	EXPECT_EQ(2, ComputeFindUserLight(lights, 3, 11));
	EXPECT_EQ(-1, ComputeFindUserLight(lights, 3, 8));
	EXPECT_EQ(-1, ComputeFindUserLight(lights, 0, 7));
}

// [Kaori-Chani] A snapshot mirror's list is set again only when the count, the order or any field
// of a light moves.
TEST(ComputeSameUserLights, ADifferentCountOrderOrFieldIsNotTheSame)
{
	const UserLight a[2] = { Light(1, 0xff102030u), Light(2, 0, kSpot) };
	UserLight b[2] = { a[0], a[1] };
	EXPECT_TRUE(ComputeSameUserLights(a, 2, b, 2));
	EXPECT_TRUE(ComputeSameUserLights(nullptr, 0, nullptr, 0));
	EXPECT_FALSE(ComputeSameUserLights(a, 2, b, 1)) << "the count";
	EXPECT_FALSE(ComputeSameUserLights(nullptr, 0, b, 1)) << "a list against none";
	const UserLight swapped[2] = { a[1], a[0] };
	EXPECT_FALSE(ComputeSameUserLights(a, 2, swapped, 2)) << "the order";
	void (*const moves[])(UserLight &) = {
		[](UserLight &l) { l.id = 9; }, [](UserLight &l) { l.def = 9; },
		[](UserLight &l) { l.type = 9; }, [](UserLight &l) { l.color = 9; },
		[](UserLight &l) { l.radius1 = 9; }, [](UserLight &l) { l.radius2 = 9; },
		[](UserLight &l) { l.flags = 9; },
	};
	for (unsigned m = 0; m < sizeof(moves) / sizeof(moves[0]); m++)
	{
		b[1] = a[1];
		moves[m](b[1]);
		EXPECT_FALSE(ComputeSameUserLights(a, 2, b, 2)) << "field " << m;
	}
}
