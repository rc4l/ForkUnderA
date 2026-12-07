// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/pngdecode_compute.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

using zx::png::ComputePngTrueColorPalette;
using zx::png::PngColor;

namespace {

// [Doruk-Aksoy] A PNG's signature and IHDR, 33 bytes the palette never reads.
std::vector<uint8_t> Head()
{
	return std::vector<uint8_t>(33, 0xAB);
}

// [Doruk-Aksoy] A chunk appended as a file holds it: its length, id, body and a CRC, or a length that claims more than the body when claimed is set.
void Chunk(std::vector<uint8_t> &png, const char *id, const std::vector<uint8_t> &body, size_t claimed = 0)
{
	const uint32_t len = uint32_t(claimed ? claimed : body.size());
	png.insert(png.end(), { uint8_t(len >> 24), uint8_t(len >> 16), uint8_t(len >> 8), uint8_t(len) });
	png.insert(png.end(), id, id + 4);
	png.insert(png.end(), body.begin(), body.end());
	if (!claimed) png.insert(png.end(), { 0, 0, 0, 0 });
}

bool Same(const PngColor &c, int r, int g, int b, int a)
{
	return c.r == r && c.g == g && c.b == b && c.a == a;
}

} // namespace

TEST(PngDecode, NoChunksLeavesTheGreyPalette)
{
	PngColor pal[256];
	std::vector<uint8_t> png = Head();
	EXPECT_FALSE(ComputePngTrueColorPalette(png.data(), png.size(), pal));
	EXPECT_TRUE(Same(pal[0], 0, 0, 0, 255));
	EXPECT_TRUE(Same(pal[200], 200, 200, 200, 255));
}

TEST(PngDecode, PaletteAndAlphasBeforeTheFirstIdat)
{
	PngColor pal[256];
	std::vector<uint8_t> png = Head();
	Chunk(png, "gAMA", { 1, 2, 3, 4 });
	Chunk(png, "PLTE", { 10, 20, 30, 40, 50, 60 });
	Chunk(png, "tRNS", { 0, 255 });
	Chunk(png, "IDAT", { 9 });
	Chunk(png, "PLTE", { 99, 99, 99 });
	EXPECT_FALSE(ComputePngTrueColorPalette(png.data(), png.size(), pal));
	EXPECT_TRUE(Same(pal[0], 10, 20, 30, 0));
	EXPECT_TRUE(Same(pal[1], 40, 50, 60, 255));
	EXPECT_TRUE(Same(pal[2], 2, 2, 2, 255));
}

TEST(PngDecode, APartialAlphaIsTranslucent)
{
	PngColor pal[256];
	std::vector<uint8_t> png = Head();
	Chunk(png, "tRNS", { 255, 128 });
	EXPECT_TRUE(ComputePngTrueColorPalette(png.data(), png.size(), pal));
	EXPECT_EQ(pal[1].a, 128);
}

TEST(PngDecode, IendEndsTheChunks)
{
	PngColor pal[256];
	std::vector<uint8_t> png = Head();
	Chunk(png, "IEND", {});
	Chunk(png, "tRNS", { 7 });
	EXPECT_FALSE(ComputePngTrueColorPalette(png.data(), png.size(), pal));
	EXPECT_EQ(pal[0].a, 255);
}

TEST(PngDecode, NoMoreThan256EntriesAreRead)
{
	PngColor pal[256];
	std::vector<uint8_t> png = Head();
	Chunk(png, "PLTE", std::vector<uint8_t>(257 * 3, 5));
	Chunk(png, "tRNS", std::vector<uint8_t>(300, 9));
	EXPECT_TRUE(ComputePngTrueColorPalette(png.data(), png.size(), pal));
	EXPECT_TRUE(Same(pal[255], 5, 5, 5, 9));
}

TEST(PngDecode, AChunkLongerThanTheFileReadsWhatIsThere)
{
	PngColor pal[256];
	std::vector<uint8_t> png = Head();
	Chunk(png, "PLTE", { 1, 2, 3, 4, 5 }, 600);
	EXPECT_FALSE(ComputePngTrueColorPalette(png.data(), png.size(), pal));
	EXPECT_TRUE(Same(pal[0], 1, 2, 3, 255));
	EXPECT_TRUE(Same(pal[1], 1, 1, 1, 255));
}

TEST(PngDecode, ACutChunkHeaderIsIgnored)
{
	PngColor pal[256];
	std::vector<uint8_t> png = Head();
	png.insert(png.end(), { 0, 0, 0, 3, 'P', 'L' });
	EXPECT_FALSE(ComputePngTrueColorPalette(png.data(), png.size(), pal));
	EXPECT_TRUE(Same(pal[3], 3, 3, 3, 255));
}
