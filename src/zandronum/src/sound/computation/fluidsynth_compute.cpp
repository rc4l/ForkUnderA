// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "sound/computation/fluidsynth_compute.h"

namespace zx {

const char *const FLUIDSYNTH_BUNDLED_PATCHSET = "$PROGDIR/soundfonts/GeneralUser-GS.sf2";

std::vector<std::string> ComputeFluidSynthLibraries(FluidSynthPlatform platform)
{
	switch (platform)
	{
	case FluidSynthPlatform::Windows32: return { "libfluidsynth-3.dll", "libfluidsynth-2.dll", "fluidsynth.dll", "libfluidsynth.dll" };
	case FluidSynthPlatform::Windows64: return { "libfluidsynth-3.dll", "libfluidsynth-2.dll", "fluidsynth64.dll", "libfluidsynth64.dll" };
	// [Doruk-Aksoy] dlopen searches the default paths for a bare name, then Apple Silicon's and Intel's Homebrew prefixes.
	case FluidSynthPlatform::MacOS: return { "libfluidsynth.3.dylib", "/opt/homebrew/lib/libfluidsynth.3.dylib", "/usr/local/lib/libfluidsynth.3.dylib" };
	case FluidSynthPlatform::Posix: break;
	}
	return { "libfluidsynth.so.3", "libfluidsynth.so.2", "libfluidsynth.so.1" };
}

std::string ComputeFluidSynthLoadFailure(const std::vector<std::string> &names)
{
	std::string text;
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (i > 0)
			text += (names.size() > 2) ? ", " : " ";
		if (i > 0 && i + 1 == names.size())
			text += "or ";
		text += names[i];
	}
	return text;
}

std::vector<std::string> ComputeFluidPatchsetCandidates(const std::string &setting, FluidSynthPlatform platform, const std::string &systemDir)
{
	std::vector<std::string> out;
	if (!setting.empty())
		out.push_back(setting);
	out.push_back(FLUIDSYNTH_BUNDLED_PATCHSET);
	switch (platform)
	{
	case FluidSynthPlatform::Posix:
		// This is the standard location on Ubuntu.
		out.push_back("/usr/share/sounds/sf2/FluidR3_GS.sf2:/usr/share/sounds/sf2/FluidR3_GM.sf2");
		break;
	case FluidSynthPlatform::Windows32:
	case FluidSynthPlatform::Windows64:
		// On Windows, look for the 4 megabyte patch set installed by Creative's drivers, then the 2 megabyte one.
		if (!systemDir.empty())
		{
			out.push_back(systemDir + "\\CT4MGM.SF2");
			out.push_back(systemDir + "\\CT2MGM.SF2");
		}
		break;
	case FluidSynthPlatform::MacOS:
		break;
	}
	return out;
}

} // namespace zx
