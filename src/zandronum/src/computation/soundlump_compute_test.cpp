// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/soundlump_compute.h"

#include <cstdint>
#include <cstring>
#include <vector>

#include <gtest/gtest.h>

using zx::sound::ComputeSoundLumpKind;
using zx::sound::SoundLumpKind;

namespace {

// [Doruk-Aksoy] A DMX lump: format 3, an 11025 Hz rate, then its sample count and that many bytes.
std::vector<uint8_t> Dmx(int32_t count, int samples)
{
	std::vector<uint8_t> lump = { 3, 0, 0x11, 0x2b, (uint8_t)count, (uint8_t)(count >> 8), (uint8_t)(count >> 16), (uint8_t)(count >> 24) };
	lump.resize(8 + samples, 0x80);
	return lump;
}

std::vector<uint8_t> Text(const char *s, int pad)
{
	std::vector<uint8_t> lump(s, s + strlen(s));
	lump.resize(lump.size() + pad, 0);
	return lump;
}

} // namespace

TEST(SoundLump, ACreativeVoiceFileIsVoc)
{
	const std::vector<uint8_t> voc = Text("Creative Voice File\x1a", 20);
	EXPECT_EQ(SoundLumpKind::Voc, ComputeSoundLumpKind(voc.data(), (int)voc.size(), false));
	EXPECT_EQ(SoundLumpKind::Voc, ComputeSoundLumpKind(voc.data(), (int)voc.size(), true));
}

TEST(SoundLump, ADmxLumpWhoseCountFitsIsRaw)
{
	const std::vector<uint8_t> fits = Dmx(100, 100);
	EXPECT_EQ(SoundLumpKind::Raw, ComputeSoundLumpKind(fits.data(), (int)fits.size(), false));
	const std::vector<uint8_t> negative = Dmx(-1, 4);
	EXPECT_EQ(SoundLumpKind::Raw, ComputeSoundLumpKind(negative.data(), (int)negative.size(), false));
}

TEST(SoundLump, ADmxCountPastTheLumpIsADecodersFile)
{
	const std::vector<uint8_t> overlong = Dmx(101, 100);
	EXPECT_EQ(SoundLumpKind::Decoded, ComputeSoundLumpKind(overlong.data(), (int)overlong.size(), false));
	std::vector<uint8_t> wrongFormat = Dmx(10, 10);
	wrongFormat[1] = 1;
	EXPECT_EQ(SoundLumpKind::Decoded, ComputeSoundLumpKind(wrongFormat.data(), (int)wrongFormat.size(), false));
	wrongFormat[0] = 2;
	wrongFormat[1] = 0;
	EXPECT_EQ(SoundLumpKind::Decoded, ComputeSoundLumpKind(wrongFormat.data(), (int)wrongFormat.size(), false));
}

TEST(SoundLump, ASoundAskedRawIsRawWhateverItHolds)
{
	const std::vector<uint8_t> ogg = Text("OggS", 60);
	EXPECT_EQ(SoundLumpKind::Raw, ComputeSoundLumpKind(ogg.data(), (int)ogg.size(), true));
	EXPECT_EQ(SoundLumpKind::Decoded, ComputeSoundLumpKind(ogg.data(), (int)ogg.size(), false));
}

// [Doruk-Aksoy] A lump too short for either header is read as a decoder's file, never past its end.
TEST(SoundLump, AShortLumpIsADecodersFile)
{
	const uint8_t tiny[] = { 3, 0, 1 };
	EXPECT_EQ(SoundLumpKind::Decoded, ComputeSoundLumpKind(tiny, 3, false));
	const uint8_t creative[] = { 'C', 'r', 'e' };
	EXPECT_EQ(SoundLumpKind::Decoded, ComputeSoundLumpKind(creative, 3, false));
	EXPECT_EQ(SoundLumpKind::Decoded, ComputeSoundLumpKind(nullptr, 0, false));
}
