// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/pngdecode_compute.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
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

TEST(PngDecode, SupportedFormatsMatchUzdoom)
{
	using zx::png::ComputePngFormatSupported;
	for (int depth : { 1, 2, 4, 8 })
	{
		for (int type : { 0, 2, 3, 4, 6 }) EXPECT_TRUE(ComputePngFormatSupported(depth, type)) << depth << " " << type;
	}
	for (int type : { 0, 2, 4, 6 }) EXPECT_TRUE(ComputePngFormatSupported(16, type)) << type;
	EXPECT_FALSE(ComputePngFormatSupported(16, 3));
	EXPECT_FALSE(ComputePngFormatSupported(3, 0));
	EXPECT_FALSE(ComputePngFormatSupported(32, 6));
	EXPECT_FALSE(ComputePngFormatSupported(8, 1));
	EXPECT_FALSE(ComputePngFormatSupported(8, 5));
	EXPECT_FALSE(ComputePngFormatSupported(8, 7));
	EXPECT_FALSE(ComputePngFormatSupported(8, -1));
}

TEST(PngDecode, BytesPerPixelDoubleAtSixteenBits)
{
	using zx::png::ComputePngBytesPerPixel;
	EXPECT_EQ(1, ComputePngBytesPerPixel(8, 0));
	EXPECT_EQ(1, ComputePngBytesPerPixel(4, 3));
	EXPECT_EQ(3, ComputePngBytesPerPixel(8, 2));
	EXPECT_EQ(2, ComputePngBytesPerPixel(8, 4));
	EXPECT_EQ(4, ComputePngBytesPerPixel(8, 6));
	EXPECT_EQ(2, ComputePngBytesPerPixel(16, 0));
	EXPECT_EQ(6, ComputePngBytesPerPixel(16, 2));
	EXPECT_EQ(4, ComputePngBytesPerPixel(16, 4));
	EXPECT_EQ(8, ComputePngBytesPerPixel(16, 6));
}

TEST(PngDecode, TransparentKeyReadsBigEndianSamples)
{
	using zx::png::ComputePngTransparentKey16;
	uint16_t key[3] = {};
	const uint8_t grey[] = { 0x12, 0x34 };
	ASSERT_TRUE(ComputePngTransparentKey16(grey, 2, 0, key));
	EXPECT_EQ(0x1234, key[0]);
	const uint8_t rgb[] = { 0xAB, 0xCD, 0x00, 0x01, 0xFF, 0xFE };
	ASSERT_TRUE(ComputePngTransparentKey16(rgb, 6, 2, key));
	EXPECT_EQ(0xABCD, key[0]);
	EXPECT_EQ(0x0001, key[1]);
	EXPECT_EQ(0xFFFE, key[2]);
	EXPECT_FALSE(ComputePngTransparentKey16(grey, 1, 0, key));
	EXPECT_FALSE(ComputePngTransparentKey16(rgb, 5, 2, key));
	EXPECT_FALSE(ComputePngTransparentKey16(rgb, 6, 4, key));
	EXPECT_FALSE(ComputePngTransparentKey16(rgb, 6, 6, key));
}

TEST(PngDecode, SixteenBitGreyKeepsHighBytesAndKeysAtFullDepth)
{
	using zx::png::ComputePng16ToRgba8;
	// [Doruk-Aksoy] Three grey pixels: the key, one off the key in the low byte only, and white.
	const uint8_t rows[] = { 0x80, 0x10, 0x80, 0x11, 0xFF, 0xFF };
	const uint16_t key[1] = { 0x8010 };
	uint8_t rgba[12];
	ComputePng16ToRgba8(rows, 3, 1, 0, key, rgba);
	const uint8_t want[] = { 0x80, 0x80, 0x80, 0, 0x80, 0x80, 0x80, 255, 0xFF, 0xFF, 0xFF, 255 };
	EXPECT_EQ(0, memcmp(want, rgba, sizeof(want)));
	ComputePng16ToRgba8(rows, 1, 3, 0, nullptr, rgba);
	EXPECT_EQ(255, rgba[3]);
}

TEST(PngDecode, SixteenBitGreyAlphaTakesItsAlphaSample)
{
	using zx::png::ComputePng16ToRgba8;
	const uint8_t rows[] = { 0x40, 0x99, 0x7F, 0xFF, 0x00, 0x00, 0x80, 0x00 };
	const uint16_t key[1] = { 0x4099 };
	uint8_t rgba[8];
	ComputePng16ToRgba8(rows, 2, 1, 4, key, rgba);
	const uint8_t want[] = { 0x40, 0x40, 0x40, 0x7F, 0, 0, 0, 0x80 };
	EXPECT_EQ(0, memcmp(want, rgba, sizeof(want)));
}

TEST(PngDecode, SixteenBitRgbKeysOnEveryChannel)
{
	using zx::png::ComputePng16ToRgba8;
	// [Doruk-Aksoy] The key, then pixels differing from it in green only and in blue only.
	const uint8_t rows[] = {
		0x10, 0x01, 0x20, 0x02, 0x30, 0x03,
		0x10, 0x01, 0x20, 0x00, 0x30, 0x03,
		0x10, 0x01, 0x20, 0x02, 0x30, 0x00,
	};
	const uint16_t key[3] = { 0x1001, 0x2002, 0x3003 };
	uint8_t rgba[12];
	ComputePng16ToRgba8(rows, 3, 1, 2, key, rgba);
	const uint8_t want[] = { 0x10, 0x20, 0x30, 0, 0x10, 0x20, 0x30, 255, 0x10, 0x20, 0x30, 255 };
	EXPECT_EQ(0, memcmp(want, rgba, sizeof(want)));
	const uint16_t otherred[3] = { 0x1000, 0x2002, 0x3003 };
	ComputePng16ToRgba8(rows, 1, 1, 2, otherred, rgba);
	EXPECT_EQ(255, rgba[3]);
}

TEST(PngDecode, SixteenBitRgbaTakesItsAlphaSample)
{
	using zx::png::ComputePng16ToRgba8;
	const uint8_t rows[] = { 0xFE, 0x00, 0x01, 0xFF, 0x7F, 0x80, 0x33, 0x44 };
	uint8_t rgba[4];
	ComputePng16ToRgba8(rows, 1, 1, 6, nullptr, rgba);
	const uint8_t want[] = { 0xFE, 0x01, 0x7F, 0x33 };
	EXPECT_EQ(0, memcmp(want, rgba, sizeof(want)));
}
