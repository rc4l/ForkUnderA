// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-skydefs/computation/skydefs_compute.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

using namespace zx::skydefs;

namespace {

// [Doruk-Aksoy] A lump around the given data members.
std::string Lump(const std::string &data, const std::string &head = "\"type\": \"skydefs\", \"version\": \"1.0.0\"")
{
	return "{" + head + ", \"metadata\": {}, \"data\": {" + data + "}}";
}

const char *kLayer = "\"mid\": 100, \"scrollx\": 0, \"scrolly\": 0, \"scalex\": 1, \"scaley\": 1";

std::string Sky(const std::string &body)
{
	return "\"skies\": [{" + body + "}], \"flatmapping\": null";
}

// [Doruk-Aksoy] The error a lump gives, or "ok".
std::string ErrorOf(const std::string &text)
{
	SkyDefs defs;
	std::string error;
	return ComputeSkyDefsRead(text, defs, error) ? "ok" : error;
}

} // namespace

TEST(SkyDefsRead, LegacyOfRustsFireSkyReads)
{
	SkyDefs defs;
	std::string error;
	ASSERT_TRUE(ComputeSkyDefsRead(Lump(Sky(std::string("\"type\": 1, \"name\": \"SKYX4\", ") + kLayer +
		", \"fire\": { \"updatetime\": 0.05715, \"palette\": [0, 47, 191] }, \"foregroundtex\": null")), defs, error)) << error;
	ASSERT_EQ(1u, defs.skies.size());
	EXPECT_EQ(kSkyFire, defs.skies[0].type);
	EXPECT_EQ("SKYX4", defs.skies[0].background.name);
	EXPECT_EQ((std::vector<int>{ 0, 47, 191 }), defs.skies[0].firePalette);
	EXPECT_DOUBLE_EQ(0.05715, defs.skies[0].fireUpdateTime);
	EXPECT_TRUE(defs.flatMaps.empty());
}

TEST(SkyDefsRead, ANormalSkyKeepsItsLayerNumbers)
{
	SkyDefs defs;
	std::string error;
	ASSERT_TRUE(ComputeSkyDefsRead(Lump(Sky("\"type\": 0, \"name\": \"SKY1\", \"mid\": 120, \"scrollx\": 8, \"scrolly\": -4, \"scalex\": 2, \"scaley\": 0.5")), defs, error)) << error;
	const SkyLayerDef &l = defs.skies[0].background;
	EXPECT_DOUBLE_EQ(120, l.mid);
	EXPECT_DOUBLE_EQ(8, l.scrollx);
	EXPECT_DOUBLE_EQ(-4, l.scrolly);
	EXPECT_DOUBLE_EQ(2, l.scalex);
	EXPECT_DOUBLE_EQ(0.5, l.scaley);
}

TEST(SkyDefsRead, AForegroundSkyReadsItsTopLayer)
{
	SkyDefs defs;
	std::string error;
	ASSERT_TRUE(ComputeSkyDefsRead(Lump(Sky(std::string("\"type\": 2, \"name\": \"SKY2\", ") + kLayer +
		", \"foregroundtex\": { \"name\": \"SKY3\", \"mid\": 90, \"scrollx\": 3, \"scrolly\": 0, \"scalex\": 1, \"scaley\": 1 }")), defs, error)) << error;
	EXPECT_EQ(kSkyWithForeground, defs.skies[0].type);
	EXPECT_EQ("SKY3", defs.skies[0].foreground.name);
	EXPECT_DOUBLE_EQ(90, defs.skies[0].foreground.mid);
	EXPECT_DOUBLE_EQ(3, defs.skies[0].foreground.scrollx);
}

TEST(SkyDefsRead, FlatMappingsRead)
{
	SkyDefs defs;
	std::string error;
	ASSERT_TRUE(ComputeSkyDefsRead(Lump("\"skies\": null, \"flatmapping\": [{\"flat\": \"FLOOR7_1\", \"sky\": \"SKY2\"}]"), defs, error)) << error;
	ASSERT_EQ(1u, defs.flatMaps.size());
	EXPECT_EQ("FLOOR7_1", defs.flatMaps[0].flat);
	EXPECT_EQ("SKY2", defs.flatMaps[0].sky);
	EXPECT_TRUE(defs.skies.empty());
}

TEST(SkyDefsRead, MissingSkiesAndFlatsAreNull)
{
	EXPECT_EQ("ok", ErrorOf(Lump("")));
}

TEST(SkyDefsRead, TheLumpMustBeSkydefsOfVersionOne)
{
	EXPECT_EQ("ok", ErrorOf(Lump("", "\"type\": \"skydefs\", \"version\": \"1.2.0\"")));
	EXPECT_NE("ok", ErrorOf(Lump("", "\"type\": \"interlevel\", \"version\": \"1.0.0\"")));
	EXPECT_NE("ok", ErrorOf(Lump("", "\"type\": \"skydefs\", \"version\": \"2.0.0\"")));
	EXPECT_NE("ok", ErrorOf("{\"type\": \"skydefs\", \"version\": \"1.0.0\"}"));
	EXPECT_NE("ok", ErrorOf("{\"type\": \"skydefs\", \"version\": \"1.0.0\", \"data\": []}"));
	EXPECT_NE("ok", ErrorOf("{ not json"));
}

TEST(SkyDefsRead, AnEmptyOrMistypedArrayIsAnError)
{
	EXPECT_NE("ok", ErrorOf(Lump("\"skies\": []")));
	EXPECT_NE("ok", ErrorOf(Lump("\"skies\": 3")));
	EXPECT_NE("ok", ErrorOf(Lump("\"flatmapping\": []")));
}

TEST(SkyDefsRead, ASkyMustHaveAKnownTypeANameAndEveryLayerNumber)
{
	EXPECT_NE("ok", ErrorOf(Lump(Sky(std::string("\"type\": 3, \"name\": \"SKY1\", ") + kLayer))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(std::string("\"name\": \"SKY1\", ") + kLayer))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(std::string("\"type\": 0, ") + kLayer))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky("\"type\": 0, \"name\": \"SKY1\", \"mid\": 100, \"scrollx\": 0, \"scrolly\": 0, \"scalex\": 1"))));
	EXPECT_NE("ok", ErrorOf(Lump("\"skies\": [3]")));
}

TEST(SkyDefsRead, AFireSkyNeedsAPaletteOfIndicesAndAPositiveTime)
{
	const std::string head = std::string("\"type\": 1, \"name\": \"SKYX4\", ") + kLayer;
	EXPECT_NE("ok", ErrorOf(Lump(Sky(head))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(head + ", \"fire\": null"))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(head + ", \"fire\": { \"updatetime\": 1, \"palette\": [] }"))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(head + ", \"fire\": { \"updatetime\": 1, \"palette\": [256] }"))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(head + ", \"fire\": { \"updatetime\": 1, \"palette\": [-1] }"))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(head + ", \"fire\": { \"updatetime\": 1, \"palette\": [1.5] }"))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(head + ", \"fire\": { \"updatetime\": 1, \"palette\": [\"a\"] }"))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(head + ", \"fire\": { \"updatetime\": 0, \"palette\": [1] }"))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky(head + ", \"fire\": { \"palette\": [1] }"))));
}

TEST(SkyDefsRead, OnlyAFireSkyHasFireAndOnlyAForegroundSkyAForeground)
{
	const std::string layer = std::string("\"name\": \"SKY1\", ") + kLayer;
	EXPECT_NE("ok", ErrorOf(Lump(Sky("\"type\": 0, " + layer + ", \"fire\": { \"updatetime\": 1, \"palette\": [1] }"))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky("\"type\": 0, " + layer + ", \"foregroundtex\": { \"name\": \"SKY2\" }"))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky("\"type\": 2, " + layer))));
	EXPECT_NE("ok", ErrorOf(Lump(Sky("\"type\": 2, " + layer + ", \"foregroundtex\": { \"name\": \"SKY2\" }"))));
}

TEST(SkyDefsRead, AFlatMappingNeedsBothNames)
{
	EXPECT_NE("ok", ErrorOf(Lump("\"flatmapping\": [{\"flat\": \"FLOOR7_1\"}]")));
	EXPECT_NE("ok", ErrorOf(Lump("\"flatmapping\": [{\"sky\": \"SKY2\"}]")));
}

TEST(SkyDefsFire, UpdateTicsTruncateAsWoofDoesAndNeverReachZero)
{
	EXPECT_EQ(2, ComputeFireUpdateTics(0.05715, 35));
	EXPECT_EQ(35, ComputeFireUpdateTics(1.0, 35));
	EXPECT_EQ(1, ComputeFireUpdateTics(0.001, 35));
}

TEST(SkyDefsFire, PrimingLightsTheBottomRowAndSpreadsFireUpward)
{
	FireState fire;
	ComputeFireInit(fire, 16, 32, 8);
	ASSERT_EQ(16u * 32u, fire.cells.size());
	for (int x = 0; x < 16; x++) EXPECT_EQ(7, fire.cells[31 * 16 + x]);
	// [Doruk-Aksoy] 64 steps reach at least the row above the bottom, and decay keeps the top cooler than the base.
	int lit = 0, top = 0;
	for (int x = 0; x < 16; x++) { lit += fire.cells[30 * 16 + x] > 0; top += fire.cells[x]; }
	EXPECT_GT(lit, 0);
	EXPECT_LT(top, 7 * 16);
	for (uint8_t c : fire.cells) EXPECT_LE(c, 7);
}

TEST(SkyDefsFire, AnUnlitFireStaysOutAndAnEmptyOneIsHarmless)
{
	FireState fire;
	ComputeFireInit(fire, 4, 4, 1);
	for (uint8_t c : fire.cells) EXPECT_EQ(0, c);
	FireState none;
	ComputeFireInit(none, -1, -1, 0);
	EXPECT_TRUE(none.cells.empty());
	ComputeFireInit(none, 4, 0, 4);
	EXPECT_TRUE(none.cells.empty());
}

TEST(SkyDefsFire, AStepChangesTheFire)
{
	FireState fire;
	ComputeFireInit(fire, 32, 32, 16);
	const std::vector<uint8_t> before = fire.cells;
	ComputeFireStep(fire);
	EXPECT_NE(before, fire.cells);
}

TEST(SkyDefsFire, StepsComeDueWithTheClock)
{
	int next = 0;
	EXPECT_EQ(1, ComputeFireStepsDue(0, next, 2, 8));
	EXPECT_EQ(2, next);
	EXPECT_EQ(0, ComputeFireStepsDue(1, next, 2, 8));
	EXPECT_EQ(2, ComputeFireStepsDue(4, next, 2, 8));
	EXPECT_EQ(6, next);
}

TEST(SkyDefsFire, ANewLevelsClockStartsOverAndALongWaitIsCapped)
{
	int next = 1000;
	EXPECT_EQ(1, ComputeFireStepsDue(0, next, 2, 8));
	EXPECT_EQ(2, next);
	EXPECT_EQ(8, ComputeFireStepsDue(100, next, 2, 8));
	EXPECT_EQ(102, next);
	int zero = 0;
	EXPECT_EQ(1, ComputeFireStepsDue(0, zero, 0, 8));
	EXPECT_EQ(1, zero);
}

TEST(SkyDefsFire, PixelsComeOutColumnByColumnThroughThePalette)
{
	FireState fire;
	fire.width = 2; fire.height = 2;
	fire.cells = { 0, 1, 2, 3 };   // [Doruk-Aksoy] rows (0,1) then (2,3)
	uint8_t px[4];
	ComputeFirePixels(fire, { 10, 20, 30 }, px);
	EXPECT_EQ(10, px[0]);   // [Doruk-Aksoy] column 0, row 0
	EXPECT_EQ(30, px[1]);   // [Doruk-Aksoy] column 0, row 1
	EXPECT_EQ(20, px[2]);
	EXPECT_EQ(30, px[3]);   // [Doruk-Aksoy] cell 3 past a palette of three takes its last
	ComputeFirePixels(fire, {}, px);
	EXPECT_EQ(0, px[3]);
}

TEST(SkyDefsLayer, TheDefaultLayerDrawsAsTheLevelsSky)
{
	const SkyLayerDraw d = ComputeSkyLayerDraw(SkyLayerDef(), 5000, 128);
	EXPECT_FLOAT_EQ(0.f, d.xOffset);
	EXPECT_FLOAT_EQ(0.f, d.yRaise);
	EXPECT_FLOAT_EQ(1.f, d.uScale);
	EXPECT_FLOAT_EQ(1.f, d.vScale);
	EXPECT_FALSE(d.wrapV);
}

TEST(SkyDefsLayer, MidScaleAndScrollMoveTheLayer)
{
	SkyLayerDef l;
	l.mid = 120; l.scrollx = 256; l.scrolly = 10; l.scalex = 2; l.scaley = 0.5;
	const SkyLayerDraw d = ComputeSkyLayerDraw(l, 1000, 128);
	EXPECT_FLOAT_EQ(90.f, d.xOffset);   // [Doruk-Aksoy] 256 texels of the 1024 a turn spans
	EXPECT_FLOAT_EQ(30.f, d.yRaise);    // [Doruk-Aksoy] 20 for the mid and 10 scrolled
	EXPECT_FLOAT_EQ(0.5f, d.uScale);
	EXPECT_FLOAT_EQ(2.f, d.vScale);
	EXPECT_TRUE(d.wrapV);
	EXPECT_FLOAT_EQ(20.f + 72.f, ComputeSkyLayerDraw(l, 20000, 128).yRaise);   // [Doruk-Aksoy] 200 texels scrolled wrap to 72
}

TEST(SkyDefsLayer, AZeroScaleIsOneAndNoHeightScrollsNothing)
{
	SkyLayerDef l;
	l.scalex = 0; l.scaley = 0; l.scrolly = 10;
	const SkyLayerDraw d = ComputeSkyLayerDraw(l, 1000, 0);
	EXPECT_FLOAT_EQ(1.f, d.uScale);
	EXPECT_FLOAT_EQ(1.f, d.vScale);
	EXPECT_FLOAT_EQ(0.f, d.yRaise);
}
