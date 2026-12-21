// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/image-formats/computation/anm_compute.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include <gtest/gtest.h>

using zx::imageformats::ComputeAnmFirstFrame;
using zx::imageformats::ComputeIsAnm;
using zx::imageformats::kAnmHeight;
using zx::imageformats::kAnmWidth;

namespace {

void Put16(std::vector<uint8_t> &v, size_t at, unsigned value)
{
	v[at] = uint8_t(value);
	v[at + 1] = uint8_t(value >> 8);
}

void Put32(std::vector<uint8_t> &v, size_t at, uint32_t value)
{
	for (int i = 0; i < 4; i++) v[at + i] = uint8_t(value >> (i * 8));
}

struct Anm
{
	unsigned base = 0, records = 1, bytes = 100;
	uint32_t frames = 1;
	bool flagged = false;
	unsigned skip = 0;
};

// [Doruk-Aksoy] An ANM of one large page whose record 0 is `frame`, laid out as animlib reads it.
std::vector<uint8_t> MakeAnm(const std::vector<uint8_t> &frame, const Anm &a = Anm())
{
	std::vector<uint8_t> v(0xB00, 0);
	memcpy(v.data(), "LPF ", 4);
	Put16(v, 6, 1);
	Put32(v, 8, a.frames);
	for (int i = 0; i < 256; i++)
	{
		v[256 + i * 4] = uint8_t(i);            // blue
		v[256 + i * 4 + 1] = uint8_t(255 - i);  // green
		v[256 + i * 4 + 2] = uint8_t(i / 2);    // red
	}
	Put16(v, 1280, a.base);
	Put16(v, 1282, a.records);
	Put16(v, 1284, a.bytes);
	// [Doruk-Aksoy] The page: its descriptor again, two bytes, the record sizes, then record 0's four-byte head.
	std::vector<uint8_t> page(8 + a.records * 2 + 4, 0);
	page[8 + a.records * 2 + 1] = a.flagged ? 1 : 0;
	page[8 + a.records * 2 + 2] = uint8_t(a.skip);
	page[8 + a.records * 2 + 3] = uint8_t(a.skip >> 8);
	v.insert(v.end(), page.begin(), page.end());
	v.insert(v.end(), a.skip + (a.skip & 1), 0xEE);
	v.insert(v.end(), frame.begin(), frame.end());
	return v;
}

struct Frame
{
	std::vector<uint8_t> pixels = std::vector<uint8_t>(kAnmWidth * kAnmHeight);
	uint8_t palette[768];
	bool ok = false;
};

Frame Decode(const std::vector<uint8_t> &file)
{
	Frame f;
	f.ok = ComputeAnmFirstFrame(file.data(), file.size(), f.pixels.data(), f.palette);
	return f;
}

} // namespace

TEST(AnmCompute, RecognisesOnlyWholeHeaders)
{
	std::vector<uint8_t> file = MakeAnm({ 0, 0 });
	EXPECT_TRUE(ComputeIsAnm(file.data(), file.size()));
	EXPECT_FALSE(ComputeIsAnm(file.data(), 1279));
	std::vector<uint8_t> wrong = file;
	wrong[0] = 'X';
	EXPECT_FALSE(ComputeIsAnm(wrong.data(), wrong.size()));
	std::vector<uint8_t> manyPages = file;
	Put16(manyPages, 6, 60000);
	EXPECT_FALSE(ComputeIsAnm(manyPages.data(), manyPages.size()));
	std::vector<uint8_t> noRecords = file;
	Put32(noRecords, 8, 0);
	EXPECT_FALSE(ComputeIsAnm(noRecords.data(), noRecords.size()));
	Put32(noRecords, 8, 0x80000000u);
	EXPECT_FALSE(ComputeIsAnm(noRecords.data(), noRecords.size()));
}

TEST(AnmCompute, NoAnmZeroesBoth)
{
	std::vector<uint8_t> junk(2000, 0x55);
	Frame f = Decode(junk);
	EXPECT_FALSE(f.ok);
	EXPECT_EQ(0, f.pixels[123]);
	EXPECT_EQ(0, f.palette[30]);
}

TEST(AnmCompute, PaletteIsStoredBlueGreenRed)
{
	Frame f = Decode(MakeAnm({ 0, 0 }));
	ASSERT_TRUE(f.ok);
	EXPECT_EQ(100 / 2, f.palette[100 * 3]);
	EXPECT_EQ(255 - 100, f.palette[100 * 3 + 1]);
	EXPECT_EQ(100, f.palette[100 * 3 + 2]);
}

TEST(AnmCompute, ShortOpsCopyRunAndSkip)
{
	// [Doruk-Aksoy] Copy 3, skip 2, run of 4 sevens, then the long stop sign.
	Frame f = Decode(MakeAnm({ 3, 10, 11, 12, 0x82, 0, 4, 7, 0x80, 0, 0 }));
	ASSERT_TRUE(f.ok);
	const uint8_t want[] = { 10, 11, 12, 0, 0, 7, 7, 7, 7, 0 };
	for (int i = 0; i < 10; i++) EXPECT_EQ(want[i], f.pixels[i]) << i;
}

TEST(AnmCompute, LongOpsSkipRunAndCopy)
{
	// [Doruk-Aksoy] Long skip of 320, long run of 300 nines, long copy of 2, stop.
	Frame f = Decode(MakeAnm({ 0x80, 0x40, 0x01, 0x80, 0x2C, 0xC1, 9, 0x80, 0x02, 0x80, 5, 6, 0x80, 0, 0 }));
	ASSERT_TRUE(f.ok);
	EXPECT_EQ(0, f.pixels[319]);
	EXPECT_EQ(9, f.pixels[320]);
	EXPECT_EQ(9, f.pixels[619]);
	EXPECT_EQ(5, f.pixels[620]);
	EXPECT_EQ(6, f.pixels[621]);
	EXPECT_EQ(0, f.pixels[622]);
}

TEST(AnmCompute, FlaggedRecordSkipsItsExtraBytes)
{
	Anm a;
	a.flagged = true;
	a.skip = 3;
	Frame f = Decode(MakeAnm({ 1, 42, 0x80, 0, 0 }, a));
	ASSERT_TRUE(f.ok);
	EXPECT_EQ(42, f.pixels[0]);
}

TEST(AnmCompute, NoPageForRecordZeroLeavesItBlank)
{
	Anm a;
	a.base = 5;
	Frame f = Decode(MakeAnm({ 1, 42 }, a));
	EXPECT_TRUE(f.ok);
	EXPECT_EQ(0, f.pixels[0]);
	a.base = 0;
	a.records = 0;
	f = Decode(MakeAnm({ 1, 42 }, a));
	EXPECT_EQ(0, f.pixels[0]);
}

TEST(AnmCompute, EmptyPageLeavesItBlank)
{
	Anm a;
	a.bytes = 0;
	Frame f = Decode(MakeAnm({ 1, 42 }, a));
	EXPECT_TRUE(f.ok);
	EXPECT_EQ(0, f.pixels[0]);
}

TEST(AnmCompute, FrameBeyondTheFileLeavesItBlank)
{
	std::vector<uint8_t> file = MakeAnm({});
	file.resize(0xB00 + 8);
	Frame f = Decode(file);
	EXPECT_TRUE(f.ok);
	EXPECT_EQ(0, f.pixels[0]);
	Anm a;
	a.flagged = true;
	a.skip = 0x7000;
	file = MakeAnm({}, a);
	file.resize(0xB00 + 8 + 2 + 4 + 10);
	f = Decode(file);
	EXPECT_EQ(0, f.pixels[0]);
}

TEST(AnmCompute, TruncatedOpsStopAtTheFileEnd)
{
	for (const std::vector<uint8_t> &ops : std::vector<std::vector<uint8_t>>{
		{ 5, 1, 2 },          // short copy past the end
		{ 0, 3 },             // short run missing its colour
		{ 0x80, 0x10 },       // long op missing a byte
		{ 0x80, 0x05, 0xC0 }, // long run missing its colour
		{ 0x80, 0x05, 0x80, 1, 2 }, // long copy past the end
	})
	{
		Frame f = Decode(MakeAnm(ops));
		EXPECT_TRUE(f.ok);
		EXPECT_EQ(ops[0] == 5 || ops.size() == 5 ? 1 : 0, f.pixels[0]);
		EXPECT_EQ(0, f.pixels[3]);
	}
}

TEST(AnmCompute, WritesStopAtTheImageBuffer)
{
	// [Doruk-Aksoy] Long skips to just short of 64K, then a run and a copy running past it.
	std::vector<uint8_t> ops;
	for (int i = 0; i < 2; i++) ops.insert(ops.end(), { 0x80, 0xF0, 0x7F });
	ops.insert(ops.end(), { 0x80, 0x00, 0xC1, 3 });
	Frame f = Decode(MakeAnm(ops));
	EXPECT_TRUE(f.ok);
	EXPECT_EQ(0, f.pixels[kAnmWidth * kAnmHeight - 1]);
	ops.resize(6);
	ops.insert(ops.end(), { 0x80, 0x00, 0x81 });
	ops.insert(ops.end(), 256, 4);
	f = Decode(MakeAnm(ops));
	EXPECT_EQ(0, f.pixels[kAnmWidth * kAnmHeight - 1]);
}

TEST(AnmCompute, ReachesTheLastPixel)
{
	// [Doruk-Aksoy] Long skips of 32767 and 31232 pixels, then copy one: the 320x200 picture's last.
	Frame f = Decode(MakeAnm({ 0x80, 0xFF, 0x7F, 0x80, 0x00, 0x7A, 1, 77, 0x80, 0, 0 }));
	ASSERT_TRUE(f.ok);
	EXPECT_EQ(77, f.pixels[kAnmWidth * kAnmHeight - 1]);
}
