// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include <gtest/gtest.h>

#include "features/zmusic/computation/zmusic_compute.h"
#include "features/openal-sound/computation/oal_format_compute.h"

TEST(ZMusicStreamFormat, FloatSongsKeepTheLibraryBuffer)
{
	const MusicStreamFormat f = ComputeMusicStreamFormat(16384, true, false);
	EXPECT_EQ(16384, f.bufferBytes);
	EXPECT_EQ(ZX_STREAM_FLOAT, f.flags);
}

TEST(ZMusicStreamFormat, SixteenBitSongsGetTwiceTheBytesAsFloat)
{
	const MusicStreamFormat f = ComputeMusicStreamFormat(8192, false, true);
	EXPECT_EQ(16384, f.bufferBytes);
	EXPECT_EQ(ZX_STREAM_FLOAT | ZX_STREAM_MONO, f.flags);
}

TEST(ZMusicStreamFormat, ASongThatPlaysItselfGetsNoBuffer)
{
	EXPECT_EQ(0, ComputeMusicStreamFormat(0, false, false).bufferBytes);
}

TEST(ZMusicInt16ToFloat, ScalesToMinusOneToOne)
{
	const int16_t in[] = { -32768, 0, 16384, 32767 };
	float out[4];
	ComputeMusicInt16ToFloat(in, out, 4);
	EXPECT_FLOAT_EQ(-1.f, out[0]);
	EXPECT_FLOAT_EQ(0.f, out[1]);
	EXPECT_FLOAT_EQ(0.5f, out[2]);
	EXPECT_FLOAT_EQ(32767.f / 32768.f, out[3]);
}

TEST(ZMusicRelativeVolume, HeldToZeroToTwo)
{
	EXPECT_FLOAT_EQ(0.f, ComputeMusicRelativeVolume(-1.));
	EXPECT_FLOAT_EQ(1.25f, ComputeMusicRelativeVolume(1.25));
	EXPECT_FLOAT_EQ(2.f, ComputeMusicRelativeVolume(3.));
}

TEST(ZMusicDeviceFromName, EveryWriteWaveNameIgnoringCase)
{
	const struct { const char *name; int device; } cases[] =
	{
		{ "wildmidi", ZX_ZMDEV_WILDMIDI }, { "GUS", ZX_ZMDEV_GUS }, { "Timidity", ZX_ZMDEV_TIMIDITY },
		{ "timidity++", ZX_ZMDEV_TIMIDITY }, { "FluidSynth", ZX_ZMDEV_FLUIDSYNTH }, { "opl", ZX_ZMDEV_OPL },
		{ "OPN", ZX_ZMDEV_OPN }, { "adl", ZX_ZMDEV_ADL },
	};
	for (const auto &c : cases)
	{
		int device = 99;
		EXPECT_TRUE(ComputeMidiDeviceFromName(c.name, &device)) << c.name;
		EXPECT_EQ(c.device, device) << c.name;
	}
}

TEST(ZMusicDeviceFromName, AnUnknownNameIsRefused)
{
	int device = 99;
	EXPECT_FALSE(ComputeMidiDeviceFromName("SoundBlaster", &device));
	EXPECT_EQ(99, device);
}

TEST(ZMusicSndinfoDevice, EverySndinfoNameIgnoringCase)
{
	const struct { const char *name; int device; } cases[] =
	{
		{ "timidity", ZX_ZMDEV_TIMIDITY }, { "FMOD", ZX_ZMDEV_SNDSYS }, { "sndsys", ZX_ZMDEV_SNDSYS },
		{ "Standard", ZX_ZMDEV_STANDARD }, { "opl", ZX_ZMDEV_OPL }, { "default", ZX_ZMDEV_DEFAULT },
		{ "FluidSynth", ZX_ZMDEV_FLUIDSYNTH }, { "gus", ZX_ZMDEV_GUS }, { "WildMidi", ZX_ZMDEV_WILDMIDI },
		{ "adl", ZX_ZMDEV_ADL }, { "opn", ZX_ZMDEV_OPN },
	};
	for (const auto &c : cases)
	{
		int device = 99;
		EXPECT_TRUE(ComputeSndinfoMidiDevice(c.name, &device)) << c.name;
		EXPECT_EQ(c.device, device) << c.name;
	}
}

TEST(ZMusicSndinfoDevice, AnUnknownOrWriteWaveOnlyNameIsRefused)
{
	int device = 99;
	EXPECT_FALSE(ComputeSndinfoMidiDevice("timidity++", &device));
	EXPECT_FALSE(ComputeSndinfoMidiDevice("mmapi", &device));
	EXPECT_EQ(99, device);
}

TEST(ZMusicDeviceName, EachDeviceAsZMusicNamesIt)
{
	EXPECT_STREQ("System Default", ComputeMusicDeviceName(ZX_ZMDEV_STANDARD));
	EXPECT_STREQ("OPL", ComputeMusicDeviceName(ZX_ZMDEV_OPL));
	EXPECT_STREQ("Sound system", ComputeMusicDeviceName(ZX_ZMDEV_SNDSYS));
	EXPECT_STREQ("Timidity++", ComputeMusicDeviceName(ZX_ZMDEV_TIMIDITY));
	EXPECT_STREQ("FluidSynth", ComputeMusicDeviceName(ZX_ZMDEV_FLUIDSYNTH));
	EXPECT_STREQ("GUS", ComputeMusicDeviceName(ZX_ZMDEV_GUS));
	EXPECT_STREQ("WildMidi", ComputeMusicDeviceName(ZX_ZMDEV_WILDMIDI));
	EXPECT_STREQ("ADL", ComputeMusicDeviceName(ZX_ZMDEV_ADL));
	EXPECT_STREQ("OPN", ComputeMusicDeviceName(ZX_ZMDEV_OPN));
}

TEST(ZMusicDeviceName, DefaultOrOutOfRange)
{
	EXPECT_STREQ("Default", ComputeMusicDeviceName(ZX_ZMDEV_DEFAULT));
	EXPECT_STREQ("Default", ComputeMusicDeviceName(9));
}

TEST(ZMusicDeviceSetting, AListedIdIsKept)
{
	const int ids[] = { -8, -7, -5, -3, 0 };
	const MidiDeviceCvarSetting s = ComputeMidiDeviceSetting(-3, ids, 5);
	EXPECT_EQ(-3, s.value);
	EXPECT_FALSE(s.warn);
}

TEST(ZMusicDeviceSetting, AnUnlistedIdFallsBackToFluidSynthWithAWarning)
{
	const int ids[] = { -5, -3 };
	const MidiDeviceCvarSetting s = ComputeMidiDeviceSetting(7, ids, 2);
	EXPECT_EQ(ZX_MIDI_DEFAULT_DEVICE_ID, s.value);
	EXPECT_TRUE(s.warn);
}

TEST(ZMusicDeviceSetting, ZeroAndMinusOneFallBackQuietly)
{
	const int ids[] = { -5 };
	EXPECT_FALSE(ComputeMidiDeviceSetting(0, ids, 1).warn);
	EXPECT_FALSE(ComputeMidiDeviceSetting(-1, ids, 1).warn);
	EXPECT_EQ(ZX_MIDI_DEFAULT_DEVICE_ID, ComputeMidiDeviceSetting(-1, ids, 1).value);
}

TEST(ZMusicModSampleRate, OnlyDumbsRatesOrZero)
{
	for (int rate : { 0, 11025, 22050, 44100, 48000 }) EXPECT_EQ(rate, ComputeModSampleRate(rate));
	EXPECT_EQ(0, ComputeModSampleRate(32000));
}

TEST(ZMusicSoundFontHeader, RecognisesEachKind)
{
	const uint8_t sf2[16] = { 'R','I','F','F', 1,2,3,4, 's','f','b','k','L','I','S','T' };
	EXPECT_EQ(ZX_SF_SF2, ComputeSoundFontHeaderType(sf2, 16));
	const uint8_t wopl[16] = "WOPL3-BANK";
	EXPECT_EQ(ZX_SF_WOPL, ComputeSoundFontHeaderType(wopl, 16));
	const uint8_t wopn[16] = "WOPN2-BANK";
	EXPECT_EQ(ZX_SF_WOPN, ComputeSoundFontHeaderType(wopn, 16));
	const uint8_t wopn2[16] = "WOPN2-B2NK";
	EXPECT_EQ(ZX_SF_WOPN, ComputeSoundFontHeaderType(wopn2, 16));
	const uint8_t zip[16] = { 'P','K', 3, 4 };
	EXPECT_EQ(ZX_SF_MAYBE_ZIP, ComputeSoundFontHeaderType(zip, 16));
}

TEST(ZMusicSoundFontHeader, OtherOrShortFilesAreNothing)
{
	const uint8_t riffwave[16] = { 'R','I','F','F', 1,2,3,4, 'W','A','V','E','f','m','t',' ' };
	EXPECT_EQ(0, ComputeSoundFontHeaderType(riffwave, 16));
	const uint8_t sf2[16] = { 'R','I','F','F', 1,2,3,4, 's','f','b','k','L','I','S','T' };
	EXPECT_EQ(0, ComputeSoundFontHeaderType(sf2, 12));
	EXPECT_EQ(0, ComputeSoundFontHeaderType((const uint8_t *)"WOPL3-BANK", 10));
	EXPECT_EQ(0, ComputeSoundFontHeaderType((const uint8_t *)"WOPN2-BANK", 10));
	EXPECT_EQ(0, ComputeSoundFontHeaderType((const uint8_t *)"P", 1));
}

namespace
{
const SoundFontEntry fonts[] =
{
	{ "gs", "gs.wopn", ZX_SF_WOPN },
	{ "GeneralUser-GS", "GeneralUser-GS.sf2", ZX_SF_SF2 },
	{ "patches", "patches.zip", ZX_SF_GUS },
	{ "other", "other.sf2", ZX_SF_SF2 },
};
}

TEST(ZMusicSoundFontPick, ByNameWithOrWithoutExtensionIgnoringCase)
{
	EXPECT_EQ(3, ComputeSoundFontPick(fonts, 4, "OTHER", ZX_SF_SF2));
	EXPECT_EQ(3, ComputeSoundFontPick(fonts, 4, "other.sf2", ZX_SF_SF2));
	EXPECT_EQ(2, ComputeSoundFontPick(fonts, 4, "patches", ZX_SF_SF2 | ZX_SF_GUS));
}

TEST(ZMusicSoundFontPick, AnEmptyNamePicksTheFirstAllowed)
{
	EXPECT_EQ(1, ComputeSoundFontPick(fonts, 4, "", ZX_SF_SF2));
	EXPECT_EQ(0, ComputeSoundFontPick(fonts, 4, nullptr, ZX_SF_WOPN));
}

TEST(ZMusicSoundFontPick, AMissingOrWrongTypeNameFallsBackToTheFirstAllowed)
{
	EXPECT_EQ(1, ComputeSoundFontPick(fonts, 4, "nosuchfont", ZX_SF_SF2));
	EXPECT_EQ(1, ComputeSoundFontPick(fonts, 4, "gs", ZX_SF_SF2));
}

TEST(ZMusicSoundFontPick, NoneOfTheAllowedTypeIsMinusOne)
{
	EXPECT_EQ(-1, ComputeSoundFontPick(fonts, 4, "gs", ZX_SF_WOPL));
}

TEST(ZMusicAbsolutePath, SlashesAndWindowsDrives)
{
	EXPECT_TRUE(ComputeIsAbsolutePath("/usr/share/sounds", false));
	EXPECT_TRUE(ComputeIsAbsolutePath("\\server\\fonts", true));
	EXPECT_TRUE(ComputeIsAbsolutePath("C:/TIMIDITY", true));
	EXPECT_TRUE(ComputeIsAbsolutePath("d:patches", true));
}

TEST(ZMusicAbsolutePath, RelativePathsAndDrivesOffWindows)
{
	EXPECT_FALSE(ComputeIsAbsolutePath("soundfonts/gm.sf2", true));
	EXPECT_FALSE(ComputeIsAbsolutePath("C:/TIMIDITY", false));
	EXPECT_FALSE(ComputeIsAbsolutePath("\\fonts", false));
	EXPECT_FALSE(ComputeIsAbsolutePath("1:x", true));
	EXPECT_FALSE(ComputeIsAbsolutePath("ab", true));
	EXPECT_FALSE(ComputeIsAbsolutePath("", true));
}

TEST(ZMusicBundledSoundfont, ShipsInTheProgramsSoundfontsFolder)
{
	EXPECT_STREQ("$PROGDIR/soundfonts/GeneralUser-GS.sf2", ZX_BUNDLED_SOUNDFONT);
}

TEST(ZMusicBundledSoundfont, ItsNameIsTheFileWithoutExtensionThatPickFindsItBy)
{
	const SoundFontEntry bundled[] = { { ZX_BUNDLED_SOUNDFONT_NAME, "GeneralUser-GS.sf2", ZX_SF_SF2 } };
	EXPECT_EQ(0, ComputeSoundFontPick(bundled, 1, "generaluser-gs", ZX_SF_SF2));
	EXPECT_STREQ("GeneralUser-GS", ZX_BUNDLED_SOUNDFONT_NAME);
}
