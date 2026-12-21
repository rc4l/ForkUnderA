// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/image-formats/computation/startupimage_compute.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::imageformats;

TEST(StartupImage, NamesSizesAndKindsAreUzdooms)
{
	StartupLump s = ComputeStartupLump("STARTUP");
	EXPECT_EQ(StartupKind::HexenPage, s.kind);
	EXPECT_EQ(640, s.width);
	EXPECT_EQ(480, s.height);
	EXPECT_EQ(153648u, s.size);
	s = ComputeStartupLump("notch");
	EXPECT_EQ(StartupKind::Notch, s.kind);
	EXPECT_EQ(184u, s.size);
	s = ComputeStartupLump("NETNOTCH");
	EXPECT_EQ(4, s.width);
	EXPECT_EQ(32u, s.size);
	s = ComputeStartupLump("STARTUP0");
	EXPECT_EQ(StartupKind::StrifeBackground, s.kind);
	EXPECT_EQ(64000u, s.size);
	s = ComputeStartupLump("STRTBOT");
	EXPECT_EQ(StartupKind::StrifePicture, s.kind);
	EXPECT_EQ(48 * 48u, s.size);
	EXPECT_EQ(StartupKind::StrifePicture, ComputeStartupLump("strtlz2").kind);
	EXPECT_EQ(StartupKind::None, ComputeStartupLump("STARTUP1").kind);
	EXPECT_EQ(StartupKind::None, ComputeStartupLump("START").kind);
	EXPECT_EQ(StartupKind::None, ComputeStartupLump("").kind);
}

TEST(StartupImage, LumpNamesCompareEightCharacters)
{
	// [Doruk-Aksoy] An unterminated eight-character name, as a WAD directory holds it.
	const char name[8] = { 'N', 'E', 'T', 'N', 'O', 'T', 'C', 'H' };
	EXPECT_EQ(StartupKind::Notch, ComputeStartupLump(name).kind);
}

TEST(StartupImage, RawPageNeedsItsExactSize)
{
	std::vector<uint8_t> page(64000, 0);
	EXPECT_TRUE(ComputeLooksLikeRawPage(page.data(), page.size(), 64000));
	EXPECT_FALSE(ComputeLooksLikeRawPage(page.data(), 63999, 64000));
	EXPECT_TRUE(ComputeLooksLikeRawPage(page.data(), 4, 4));
}

TEST(StartupImage, PatchShapedPagesAreRawUnlessEveryColumnStartsAfterTheDirectory)
{
	std::vector<uint8_t> page(64000, 0);
	page[0] = 2;  // width 2
	page[2] = 10; // height 10
	page[8] = 16; // column 0 at 2 * 4 + 8
	page[12] = 16;
	EXPECT_FALSE(ComputeLooksLikeRawPage(page.data(), page.size(), 64000));
	page[12] = 40;
	EXPECT_TRUE(ComputeLooksLikeRawPage(page.data(), page.size(), 64000));
}

TEST(StartupImage, ImpossiblePatchDimensionsAreRaw)
{
	std::vector<uint8_t> page(64000, 0);
	page[0] = 1;
	EXPECT_TRUE(ComputeLooksLikeRawPage(page.data(), page.size(), 64000));   // height 0
	page[2] = 0xFE;
	page[3] = 0x01;                                                         // height 510
	EXPECT_TRUE(ComputeLooksLikeRawPage(page.data(), page.size(), 64000));
	page[2] = 1;
	page[3] = 0;
	page[0] = 0;
	EXPECT_TRUE(ComputeLooksLikeRawPage(page.data(), page.size(), 64000));   // width 0
	page[0] = 0x7D;
	page[1] = 0x3E;                                                         // width 15997
	EXPECT_TRUE(ComputeLooksLikeRawPage(page.data(), page.size(), 64000));
}

TEST(StartupImage, DirectoryPastTheLumpIsRaw)
{
	std::vector<uint8_t> notch(184, 0);
	notch[0] = 100; // 100 columns need 408 bytes of directory
	notch[2] = 1;
	EXPECT_TRUE(ComputeLooksLikeRawPage(notch.data(), notch.size(), 184));
}

TEST(StartupImage, PaletteWidensSixBitComponents)
{
	std::vector<uint8_t> lump(48, 0);
	lump[0] = 63;
	lump[1] = 32;
	lump[2] = 1;
	uint8_t rgb[48];
	ComputeStartupPalette(lump.data(), rgb);
	EXPECT_EQ(255, rgb[0]);
	EXPECT_EQ(130, rgb[1]);
	EXPECT_EQ(4, rgb[2]);
	EXPECT_EQ(0, rgb[47]);
}

TEST(StartupImage, PlanarBitsBuildFourBitIndices)
{
	// [Doruk-Aksoy] 16x1 pixels: two bytes a plane; plane 1 is the low bit, plane 4 the high.
	const uint8_t planes[8] = { 0x80, 0x01, 0x40, 0x00, 0x20, 0x00, 0x10, 0x81 };
	uint8_t px[16];
	ComputePlanarToChunky(planes, 16, 1, px);
	EXPECT_EQ(1, px[0]);
	EXPECT_EQ(2, px[1]);
	EXPECT_EQ(4, px[2]);
	EXPECT_EQ(8, px[3]);
	EXPECT_EQ(0, px[4]);
	EXPECT_EQ(8, px[8]);
	EXPECT_EQ(9, px[15]);
}

TEST(StartupImage, NotchHighNibbleFirst)
{
	const uint8_t lump[2] = { 0x3A, 0xF0 };
	uint8_t px[4];
	ComputeNotchIndices(lump, 4, px);
	EXPECT_EQ(3, px[0]);
	EXPECT_EQ(10, px[1]);
	EXPECT_EQ(15, px[2]);
	EXPECT_EQ(0, px[3]);
}

TEST(StartupImage, StrifeBackgroundMovesNinetyFiveRows)
{
	std::vector<uint8_t> lump(64000);
	for (size_t i = 0; i < lump.size(); i++) lump[i] = uint8_t(i / 320);
	std::vector<uint8_t> page(64000);
	ComputeStrifeStartupBackground(lump.data(), lump.size(), page.data());
	EXPECT_EQ(0xF0, page[40 * 320 + 5]);
	EXPECT_EQ(57, page[41 * 320]);
	EXPECT_EQ(57 + 94, page[135 * 320 + 319]);
	EXPECT_EQ(0xF0, page[136 * 320]);
}

TEST(StartupImage, StrifeBackgroundOfAShortLumpKeepsWhatItHas)
{
	std::vector<uint8_t> lump(57 * 320 + 10, 7);
	std::vector<uint8_t> page(64000);
	ComputeStrifeStartupBackground(lump.data(), lump.size(), page.data());
	EXPECT_EQ(7, page[41 * 320 + 9]);
	EXPECT_EQ(0xF0, page[41 * 320 + 10]);
	ComputeStrifeStartupBackground(lump.data(), 100, page.data());
	EXPECT_EQ(0xF0, page[41 * 320]);
}
