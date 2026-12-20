// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/font-formats/computation/hexfont_compute.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace zx::fontformats;

namespace {

// [Doruk-Aksoy] An 8-wide glyph with one row's one texel set: row 3, column 2.
std::vector<uint8_t> OneTexel()
{
	std::vector<uint8_t> rows(16, 0);
	rows[3] = 0x20;
	return rows;
}

std::map<int, std::vector<uint8_t>> Parse(const std::string &text)
{
	return ComputeParseHexFont(text.data(), text.size());
}

} // namespace

TEST(HexFont, LinesGiveEachCodePointsRows)
{
	const auto glyphs = Parse("0041:0000000018242442427E424242420000\r\n00e9:" + std::string(64, 'F') + "\n");
	ASSERT_EQ(glyphs.size(), 2u);
	ASSERT_EQ(glyphs.at(0x41).size(), 16u);
	EXPECT_EQ(glyphs.at(0x41)[4], 0x18);
	EXPECT_EQ(glyphs.at(0x41)[9], 0x7E);
	EXPECT_EQ(glyphs.at(0xE9).size(), 32u);
	EXPECT_EQ(glyphs.at(0xE9)[0], 0xFF);
}

TEST(HexFont, EmptyGlyphsBadLinesAndFarCodesAreLeftOut)
{
	const auto glyphs = Parse("0020:" + std::string(32, '0') + "\nnot a glyph\n10000:FF\n0021:" + std::string(64, '0'));
	ASSERT_EQ(glyphs.size(), 1u) << "only the wide all-zero glyph, which UZDoom does not test for";
	EXPECT_EQ(glyphs.count(0x21), 1u);
}

TEST(HexFont, ConsoleGlyphsShadeByRowWithAShadow)
{
	const HexGlyph g = ComputeHexConsoleGlyph(OneTexel());
	EXPECT_EQ(g.width, 9);
	EXPECT_EQ(g.height, 16);
	EXPECT_EQ(g.indices[3 * 9 + 2], 5);
	EXPECT_EQ(g.indices[4 * 9 + 3], 1);
	int set = 0;
	for (uint8_t i : g.indices) set += i != 0;
	EXPECT_EQ(set, 2);
}

TEST(HexFont, ConsoleShadowsStopAtTheLastRowAndUnderTheNextRowsGlyph)
{
	std::vector<uint8_t> rows(16, 0);
	rows[14] = 0x80;
	rows[15] = 0x40;
	const HexGlyph g = ComputeHexConsoleGlyph(rows);
	EXPECT_EQ(g.indices[15 * 9 + 1], 17) << "row 15's glyph covers row 14's shadow";
	int set = 0;
	for (uint8_t i : g.indices) set += i != 0;
	EXPECT_EQ(set, 2) << "the last row casts none";
}

TEST(HexFont, WideGlyphsAreTwiceAcross)
{
	std::vector<uint8_t> rows(32, 0);
	rows[1] = 0x01;
	const HexGlyph console = ComputeHexConsoleGlyph(rows);
	EXPECT_EQ(console.width, 18);
	EXPECT_EQ(console.indices[15], 2);
	const HexGlyph small = ComputeHexSmallGlyph(rows);
	EXPECT_EQ(small.width, 18);
	EXPECT_EQ(ComputeHexAdvance(rows), 18);
	EXPECT_EQ(ComputeHexAdvance(OneTexel()), 9);
}

TEST(HexFont, SmallGlyphsAreOutlined)
{
	const HexGlyph g = ComputeHexSmallGlyph(OneTexel());
	EXPECT_EQ(g.width, 10);
	EXPECT_EQ(g.height, 18);
	EXPECT_EQ(g.indices[(3 + 1) * 10 + 2 + 1], 14);
	int outline = 0;
	for (uint8_t i : g.indices) outline += i == 1;
	EXPECT_EQ(outline, 8);
	EXPECT_EQ(g.indices[3 * 10 + 2], 1);
	EXPECT_EQ(g.indices[5 * 10 + 4], 1);
}

TEST(HexFont, GreysMatchUzdoomsPalettes)
{
	uint8_t console[18], small[18];
	ComputeHexConsoleGreys(console);
	ComputeHexSmallGreys(small);
	EXPECT_EQ(console[0], 0);
	EXPECT_EQ(console[1], 2);
	EXPECT_EQ(console[2], 127);
	EXPECT_EQ(console[17], 240);
	EXPECT_EQ(small[1], 15);
	EXPECT_EQ(small[14], 210);
	EXPECT_EQ(small[17], 255);
}
