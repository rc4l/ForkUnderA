// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "sound/computation/fluidsynth_compute.h"

using zx::ComputeFluidSynthLibraries;
using zx::ComputeFluidSynthLoadFailure;
using zx::FluidSynthPlatform;

TEST(FluidSynthLibraries, NewestFirstThenEachPlatformsOldNames)
{
	EXPECT_EQ(ComputeFluidSynthLibraries(FluidSynthPlatform::Windows64),
		(std::vector<std::string>{ "libfluidsynth-3.dll", "libfluidsynth-2.dll", "fluidsynth64.dll", "libfluidsynth64.dll" }));
	EXPECT_EQ(ComputeFluidSynthLibraries(FluidSynthPlatform::Windows32),
		(std::vector<std::string>{ "libfluidsynth-3.dll", "libfluidsynth-2.dll", "fluidsynth.dll", "libfluidsynth.dll" }));
	EXPECT_EQ(ComputeFluidSynthLibraries(FluidSynthPlatform::Posix),
		(std::vector<std::string>{ "libfluidsynth.so.3", "libfluidsynth.so.2", "libfluidsynth.so.1" }));
}

TEST(FluidSynthLibraries, TheFailureLineNamesEveryLibraryTried)
{
	EXPECT_EQ(ComputeFluidSynthLoadFailure({}), "");
	EXPECT_EQ(ComputeFluidSynthLoadFailure({ "a" }), "a");
	EXPECT_EQ(ComputeFluidSynthLoadFailure({ "a", "b" }), "a or b");
	EXPECT_EQ(ComputeFluidSynthLoadFailure({ "a", "b", "c" }), "a, b, or c");
	EXPECT_EQ(ComputeFluidSynthLoadFailure(ComputeFluidSynthLibraries(FluidSynthPlatform::Windows64)),
		"libfluidsynth-3.dll, libfluidsynth-2.dll, fluidsynth64.dll, or libfluidsynth64.dll");
}

// [Doruk-Aksoy] macOS tries the bare name dlopen searches for, then both Homebrew prefixes, never a Linux .so.
TEST(FluidSynthLibraries, MacOSTriesDylibsUnderHomebrew)
{
	EXPECT_EQ(ComputeFluidSynthLibraries(FluidSynthPlatform::MacOS),
		(std::vector<std::string>{ "libfluidsynth.3.dylib", "/opt/homebrew/lib/libfluidsynth.3.dylib", "/usr/local/lib/libfluidsynth.3.dylib" }));
}

// [Doruk-Aksoy] With no fluid_patchset the bundled soundfont comes first, before anything the system may have.
TEST(FluidPatchsetCandidates, BundledSoundfontFirstWhenNoneIsSet)
{
	EXPECT_STREQ(zx::FLUIDSYNTH_BUNDLED_PATCHSET, "$PROGDIR/soundfonts/GeneralUser-GS.sf2");
	EXPECT_EQ(zx::ComputeFluidPatchsetCandidates("", FluidSynthPlatform::MacOS, ""),
		(std::vector<std::string>{ zx::FLUIDSYNTH_BUNDLED_PATCHSET }));
	EXPECT_EQ(zx::ComputeFluidPatchsetCandidates("", FluidSynthPlatform::Posix, ""),
		(std::vector<std::string>{ zx::FLUIDSYNTH_BUNDLED_PATCHSET, "/usr/share/sounds/sf2/FluidR3_GS.sf2:/usr/share/sounds/sf2/FluidR3_GM.sf2" }));
}

// [Doruk-Aksoy] A player's own patch set is tried first, and the bundled one still stands behind it if it fails to load.
TEST(FluidPatchsetCandidates, PlayersSettingFirstThenBundled)
{
	EXPECT_EQ(zx::ComputeFluidPatchsetCandidates("mine.sf2;extra.sf2", FluidSynthPlatform::Windows64, ""),
		(std::vector<std::string>{ "mine.sf2;extra.sf2", zx::FLUIDSYNTH_BUNDLED_PATCHSET }));
}

// [Doruk-Aksoy] Windows falls back to Creative's two driver soundfonts in the system folder, only when that folder is known.
TEST(FluidPatchsetCandidates, WindowsCreativeFontsLast)
{
	EXPECT_EQ(zx::ComputeFluidPatchsetCandidates("", FluidSynthPlatform::Windows32, "C:\\Windows\\System32"),
		(std::vector<std::string>{ zx::FLUIDSYNTH_BUNDLED_PATCHSET, "C:\\Windows\\System32\\CT4MGM.SF2", "C:\\Windows\\System32\\CT2MGM.SF2" }));
	EXPECT_EQ(zx::ComputeFluidPatchsetCandidates("", FluidSynthPlatform::Windows64, "D:\\Sys"),
		(std::vector<std::string>{ zx::FLUIDSYNTH_BUNDLED_PATCHSET, "D:\\Sys\\CT4MGM.SF2", "D:\\Sys\\CT2MGM.SF2" }));
}
