// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/font-formats/computation/fontglyph_compute.h"

#include <gtest/gtest.h>

#include <map>
#include <vector>

using namespace zx::fontformats;

TEST(FontGlyph, FolderKeysAreTheFirstFolderUnderFonts)
{
	EXPECT_EQ(ComputeFontFolderKey("fonts/BigFont/0041.png"), "bigfont");
	EXPECT_EQ(ComputeFontFolderKey("FONTS/a/b/0041.png"), "a");
	EXPECT_EQ(ComputeFontFolderKey("fonts/0041.png"), "");
	EXPECT_EQ(ComputeFontFolderKey("fonts//0041.png"), "");
	EXPECT_EQ(ComputeFontFolderKey("graphics/fonts/a/x.png"), "");
	EXPECT_EQ(ComputeFontFolderKey("font"), "");
}

TEST(FontGlyph, FileBasesAreHexCodePoints)
{
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/myfont/0041.png", false), 0x41);
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/myfont/20ac.lmp", false), 0x20AC);
	EXPECT_EQ(ComputeFolderGlyphCode("0042", false), 0x42);
	// [Doruk-Aksoy] A whole base below '!' is taken, as UZDoom takes it.
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/myfont/0020.png", false), 0x20);
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/myfont/font.inf", false), -1);
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/myfont/a1x.png", false), -1);
}

TEST(FontGlyph, ADottedBaseNeedsACodeInRange)
{
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/f/0041.v2.png", false), 0x41);
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/f/0010.v2.png", false), -1);
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/f/0010.v2.png", true), 0x10);
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/f/ffff.v2.png", true), -1);
	EXPECT_EQ(ComputeFolderGlyphCode("fonts/f/-1.v2.png", true), -1);
}

TEST(FontGlyph, BytesShowLatin1ExceptTheWindows1252Block)
{
	EXPECT_EQ(ComputeByteCodepoint('A'), 'A');
	EXPECT_EQ(ComputeByteCodepoint(0x7F), 0x7F);
	EXPECT_EQ(ComputeByteCodepoint(0x80), 0x20AC);
	EXPECT_EQ(ComputeByteCodepoint(0x81), 0x81);
	EXPECT_EQ(ComputeByteCodepoint(0x9F), 0x178);
	EXPECT_EQ(ComputeByteCodepoint(0xA0), 0xA0);
	EXPECT_EQ(ComputeByteCodepoint(0xFF), 0xFF);
}

TEST(FontGlyph, AFolderFontsBytesFindTheirCodePoints)
{
	const std::map<int, int> glyphs = { { 'A', 1 }, { 0x20AC, 2 }, { 0x80, 3 }, { 0xE9, 4 }, { 0x400, 5 } };
	int out[256];
	ComputeByteGlyphs(glyphs, false, 'A', 0x20AC, out);
	EXPECT_EQ(out['A'], 1);
	EXPECT_EQ(out[0x80], 2) << "the euro, not the C1 control's own glyph";
	EXPECT_EQ(out[0xE9], 4);
	EXPECT_EQ(out['B'], -1);
}

TEST(FontGlyph, ASheetMovesItsWindows1252CellsWhereTheyAreFree)
{
	const std::map<int, int> glyphs = { { 0x41, 1 }, { 0x80, 2 }, { 0x81, 3 }, { 0x82, 4 }, { 0x201A, 9 }, { 0xA0, 5 } };
	int out[256];
	ComputeByteGlyphs(glyphs, true, 0x20, 0xFF, out);
	EXPECT_EQ(out[0x80], 2) << "moved to 0x20AC, which the byte shows";
	EXPECT_EQ(out[0x81], 3) << "0x81 stands for itself";
	EXPECT_EQ(out[0x82], 9) << "0x201A had its own glyph, so the cell stays where the byte cannot reach it";
	EXPECT_EQ(out[0xA0], 5);
}

TEST(FontGlyph, ASheetMovesNothingUnlessItSpansTheBlock)
{
	const std::map<int, int> glyphs = { { 0x80, 2 } };
	int out[256];
	ComputeByteGlyphs(glyphs, true, 0x80, 0x9F, out);
	EXPECT_EQ(out[0x80], -1) << "the cell stays at 0x80, which the byte does not show";
	ComputeByteGlyphs(glyphs, true, 0x20, 0x9F, out);
	EXPECT_EQ(out[0x80], -1);
}

TEST(FontGlyph, SheetCellsRunRowByRow)
{
	const std::vector<SheetCell> cells = ComputeSheetCells(17, 20, 8, 10, 0x20);
	ASSERT_EQ(cells.size(), 4u);
	EXPECT_EQ(cells[1].code, 0x21);
	EXPECT_EQ(cells[1].x, 8);
	EXPECT_EQ(cells[2].code, 0x22);
	EXPECT_EQ(cells[2].y, 10);
	EXPECT_TRUE(ComputeSheetCells(7, 20, 8, 10, 0).empty());
	EXPECT_TRUE(ComputeSheetCells(16, 20, 8, 0, 0).empty());
	EXPECT_TRUE(ComputeSheetCells(16, 20, 0, 10, 0).empty());
}

TEST(FontGlyph, HeightsAndSpacesFollowUzdoom)
{
	EXPECT_EQ(ComputeGlyphFontHeight(7.0, -2.0), 9);
	EXPECT_EQ(ComputeGlyphFontHeight(7.4, 0.0), 7);
	EXPECT_EQ(ComputeGlyphFontHeight(7.5, 0.0), 8);
	EXPECT_EQ(ComputeFolderSpaceWidth(3, 7, true, 10), 3);
	EXPECT_EQ(ComputeFolderSpaceWidth(0, 7, true, 10), 7);
	EXPECT_EQ(ComputeFolderSpaceWidth(0, -1, true, 9), 5);
	EXPECT_EQ(ComputeFolderSpaceWidth(0, -1, false, 9), 4);
}

TEST(FontGlyph, AFolderWinsOnlyFromALaterFile)
{
	EXPECT_EQ(ComputeFontSource(true, 2, true, 50, true, 2), FontSource::SingleLump);
	EXPECT_EQ(ComputeFontSource(true, 1, false, -1, true, 2), FontSource::Folder);
	EXPECT_EQ(ComputeFontSource(true, 1, true, 50, true, 2), FontSource::Picture) << "UZDoom weighs a picture's lump number against the folder's file";
	EXPECT_EQ(ComputeFontSource(false, -1, true, 1, true, 2), FontSource::Folder);
	EXPECT_EQ(ComputeFontSource(false, -1, false, -1, false, -1), FontSource::None);
	EXPECT_EQ(ComputeFontSource(false, -1, true, 7, false, -1), FontSource::Picture);
}

TEST(FontGlyph, APictureWithNoFolderIsTheFontWhateverItsLump)
{
	EXPECT_EQ(ComputeFontSource(false, -1, true, -1, false, -1), FontSource::Picture);
	EXPECT_EQ(ComputeFontSource(false, -1, true, -842150451, false, -1), FontSource::Picture);
	EXPECT_EQ(ComputeFontSource(false, -1, true, -842150451, true, 2), FontSource::Folder);
}
