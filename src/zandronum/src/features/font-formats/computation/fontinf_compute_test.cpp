// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/font-formats/computation/fontinf_compute.h"

#include <gtest/gtest.h>

#include <cstring>
#include <string>

using namespace zx::fontformats;

namespace {

bool Parse(const char *text, FontInf &inf, std::string &error)
{
	return ComputeParseFontInf(text, std::strlen(text), inf, error);
}

FontInf Good(const char *text)
{
	FontInf inf;
	std::string error;
	EXPECT_TRUE(Parse(text, inf, error)) << error;
	return inf;
}

std::string Bad(const char *text)
{
	FontInf inf;
	std::string error;
	EXPECT_FALSE(Parse(text, inf, error));
	return error;
}

} // namespace

TEST(FontInf, NothingLeavesUzdoomsStartingValues)
{
	const FontInf inf = Good("  // only a comment\n/* and a block */ ");
	EXPECT_EQ(inf.kerning, 0);
	EXPECT_EQ(inf.cellWidth, 0);
	EXPECT_EQ(inf.minLum, -1);
	EXPECT_EQ(inf.maxLum, -1);
	EXPECT_EQ(inf.translationType, 0);
	EXPECT_DOUBLE_EQ(inf.scaleX, 1);
	EXPECT_FALSE(inf.lowercaseLatinOnly);
}

TEST(FontInf, EveryKeyReadsWithItsCaseIgnored)
{
	const FontInf inf = Good(
		"kerning -1\nALTFONT \"SmallFont\"\nSpaceWidth +6\nfontheight 12\n"
		"MinLuminosity 20 maxluminosity 200 TranslationType Console LowerCaseLatinOnly");
	EXPECT_EQ(inf.kerning, -1);
	EXPECT_EQ(inf.altFont, "SmallFont");
	EXPECT_EQ(inf.spaceWidth, 6);
	EXPECT_EQ(inf.fontHeight, 12);
	EXPECT_EQ(inf.minLum, 20);
	EXPECT_EQ(inf.maxLum, 200);
	EXPECT_EQ(inf.translationType, 1);
	EXPECT_TRUE(inf.lowercaseLatinOnly);
	EXPECT_EQ(Good("Translationtype console Translationtype standard").translationType, 0);
	EXPECT_EQ(Good("Altfont NewSmallFont").altFont, "NewSmallFont");
}

TEST(FontInf, CellSizeSetsTheSheetWidthAndTheFontHeight)
{
	const FontInf inf = Good("FontHeight 20 CellSize 8, 10");
	EXPECT_EQ(inf.cellWidth, 8);
	EXPECT_EQ(inf.fontHeight, 10);
}

TEST(FontInf, ScaleTakesOneValueForBothOrTwo)
{
	const FontInf same = Good("Scale 2");
	EXPECT_DOUBLE_EQ(same.scaleX, 2);
	EXPECT_DOUBLE_EQ(same.scaleY, 2);
	const FontInf both = Good("Scale 1.5, 3 Kerning 2");
	EXPECT_DOUBLE_EQ(both.scaleX, 1.5);
	EXPECT_DOUBLE_EQ(both.scaleY, 3);
	EXPECT_EQ(both.kerning, 2);
	const FontInf last = Good("Scale 0.5");
	EXPECT_DOUBLE_EQ(last.scaleY, 0.5);
}

TEST(FontInf, LuminositiesClampToAByte)
{
	const FontInf inf = Good("minluminosity -5 maxluminosity 300");
	EXPECT_EQ(inf.minLum, 0);
	EXPECT_EQ(inf.maxLum, 255);
}

TEST(FontInf, UnknownKeysAreSkippedButTheirValuesAreNotKeys)
{
	EXPECT_EQ(Good("Something Kerning 3").kerning, 3);
	EXPECT_NE(Bad("Something 3").find("expected a key"), std::string::npos);
	EXPECT_NE(Bad("\"quoted\"").find("expected a key"), std::string::npos);
}

TEST(FontInf, MissingOrWrongValuesFail)
{
	EXPECT_NE(Bad("Kerning").find("Kerning needs a whole number"), std::string::npos);
	EXPECT_NE(Bad("SpaceWidth 1.5").find("SpaceWidth"), std::string::npos);
	EXPECT_NE(Bad("FontHeight x").find("FontHeight"), std::string::npos);
	EXPECT_NE(Bad("minluminosity").find("minluminosity"), std::string::npos);
	EXPECT_NE(Bad("maxluminosity -").find("maxluminosity"), std::string::npos);
	EXPECT_NE(Bad("Scale").find("Scale needs a number"), std::string::npos);
	EXPECT_NE(Bad("Scale 1, x").find("Scale needs a number"), std::string::npos);
	EXPECT_NE(Bad("CellSize 8 10").find("comma"), std::string::npos);
	EXPECT_NE(Bad("CellSize x").find("CellSize"), std::string::npos);
	EXPECT_NE(Bad("CellSize 8,").find("CellSize"), std::string::npos);
	EXPECT_NE(Bad("Altfont").find("Altfont"), std::string::npos);
	EXPECT_NE(Bad("Translationtype 1").find("console or standard"), std::string::npos);
	EXPECT_NE(Bad("Translationtype fancy").find("Unknown translation type fancy"), std::string::npos);
}

TEST(FontInf, OpenCommentsAndStringsRunToTheEnd)
{
	EXPECT_EQ(Good("Kerning 4 /* never closed").kerning, 4);
	EXPECT_EQ(Good("Altfont \"never closed").altFont, "never closed");
	EXPECT_EQ(Good("Kerning 5 // last line").kerning, 5);
	// [Doruk-Aksoy] A lone slash is a mark, not a comment, so it fails as a key.
	EXPECT_NE(Bad("Kerning 6 /").find("expected a key, found '/'"), std::string::npos);
}
