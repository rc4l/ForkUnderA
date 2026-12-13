// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Tests for ComputeMidiDeviceDefault — the extracted MIDI-device-selection logic.
#include "gtest/gtest.h"
#include "sound/computation/midi_device_compute.h"

namespace
{
// [rc4l] An explicitly requested (non-default) device is always honored verbatim.
TEST(ComputeMidiDeviceDefault, HonorsExplicitDevice)
{
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_OPL, -1, false, false), ZX_MDEV_OPL);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_TIMIDITY, -3, true, true), ZX_MDEV_TIMIDITY);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_OPL, -5, true, true), ZX_MDEV_OPL);
}

// [Doruk-Aksoy] A song naming the removed FMOD synth gets whatever synth is the default, whatever snd_mididevice says.
TEST(ComputeMidiDeviceDefault, SoundSystemDeviceIsTheDefaultSynth)
{
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_SNDSYS, -1, true, false), ZX_MDEV_FLUIDSYNTH);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_SNDSYS, -3, true, true), ZX_MDEV_FLUIDSYNTH);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_SNDSYS, -1, false, false), ZX_MDEV_OPL);
}

// [Doruk-Aksoy] snd_mididevice -1 is FluidSynth when it is compiled in, and the OPL synth otherwise.
TEST(ComputeMidiDeviceDefault, DefaultSynthIsFluidSynthWhenBuiltIn)
{
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -1, true, false), ZX_MDEV_FLUIDSYNTH);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -1, true, true), ZX_MDEV_FLUIDSYNTH);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -1, false, false), ZX_MDEV_OPL);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -1, false, true), ZX_MDEV_OPL);
}

// [rc4l] The fixed negative cvar values map to their synths.
TEST(ComputeMidiDeviceDefault, FixedNegativeValues)
{
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -2, false, false), ZX_MDEV_TIMIDITY);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -3, true, false), ZX_MDEV_OPL);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -4, false, false), ZX_MDEV_GUS);
}

// [rc4l] -5 is FluidSynth only when compiled in; otherwise it falls through like any
// other value to the platform default (MMAPI on Windows, else the default synth).
TEST(ComputeMidiDeviceDefault, FluidSynthCase)
{
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -5, /*hasFluidsynth=*/true, false), ZX_MDEV_FLUIDSYNTH);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -5, /*hasFluidsynth=*/false, /*isWin32=*/true), ZX_MDEV_MMAPI);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, -5, /*hasFluidsynth=*/false, /*isWin32=*/false), ZX_MDEV_OPL);
}

// [rc4l] Any other value (>=0 or unknown negative) is the platform default: Windows MM
// API, else the default synth.
TEST(ComputeMidiDeviceDefault, PlatformDefaultForOtherValues)
{
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, 0, false, /*isWin32=*/true), ZX_MDEV_MMAPI);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, 7, false, /*isWin32=*/false), ZX_MDEV_OPL);
	EXPECT_EQ(ComputeMidiDeviceDefault(ZX_MDEV_DEFAULT, 7, true, /*isWin32=*/false), ZX_MDEV_FLUIDSYNTH);
}

// [Doruk-Aksoy] The default synth and its label agree on what "Default" plays.
TEST(ComputeMidiDefaultSynth, FluidSynthWhenBuiltInElseOpl)
{
	EXPECT_EQ(ComputeMidiDefaultSynth(true), ZX_MDEV_FLUIDSYNTH);
	EXPECT_EQ(ComputeMidiDefaultSynth(false), ZX_MDEV_OPL);
	EXPECT_STREQ(ComputeMidiDefaultLabel(true), "Default (FluidSynth)");
	EXPECT_STREQ(ComputeMidiDefaultLabel(false), "Default (OPL)");
}

// [Doruk-Aksoy] Every device that fails to open falls back to the OPL synth, and a failed OPL ends the chain.
TEST(ComputeMidiDeviceFallback, EveryDeviceFallsBackToOplOnce)
{
	EXPECT_EQ(ComputeMidiDeviceFallback(ZX_MDEV_FLUIDSYNTH), ZX_MDEV_OPL);
	EXPECT_EQ(ComputeMidiDeviceFallback(ZX_MDEV_GUS), ZX_MDEV_OPL);
	EXPECT_EQ(ComputeMidiDeviceFallback(ZX_MDEV_TIMIDITY), ZX_MDEV_OPL);
	EXPECT_EQ(ComputeMidiDeviceFallback(ZX_MDEV_MMAPI), ZX_MDEV_OPL);
	EXPECT_EQ(ComputeMidiDeviceFallback(ZX_MDEV_SNDSYS), ZX_MDEV_OPL);
	EXPECT_EQ(ComputeMidiDeviceFallback(ZX_MDEV_OPL), ZX_MDEV_DEFAULT);
}
// [Doruk-Aksoy] Each device has a console name, and anything else reads as the default device.
TEST(ComputeMidiDeviceName, NamesEveryDevice)
{
	EXPECT_STREQ(ComputeMidiDeviceName(ZX_MDEV_MMAPI), "Windows MIDI");
	EXPECT_STREQ(ComputeMidiDeviceName(ZX_MDEV_OPL), "OPL");
	EXPECT_STREQ(ComputeMidiDeviceName(ZX_MDEV_SNDSYS), "Sound system synth");
	EXPECT_STREQ(ComputeMidiDeviceName(ZX_MDEV_TIMIDITY), "TiMidity++");
	EXPECT_STREQ(ComputeMidiDeviceName(ZX_MDEV_FLUIDSYNTH), "FluidSynth");
	EXPECT_STREQ(ComputeMidiDeviceName(ZX_MDEV_GUS), "GUS");
	EXPECT_STREQ(ComputeMidiDeviceName(ZX_MDEV_DEFAULT), "Default MIDI device");
	EXPECT_STREQ(ComputeMidiDeviceName(42), "Default MIDI device");
}
} // namespace
