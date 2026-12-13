// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which FluidSynth library a dynamically loading build tries, and what it says when none loads.

#ifndef ZX_FLUIDSYNTH_COMPUTE_H
#define ZX_FLUIDSYNTH_COMPUTE_H

#include <string>
#include <vector>

namespace zx {

// [Doruk-Aksoy] MacOS is apart from Posix, since its libraries are .dylib files under Homebrew's prefixes.
enum class FluidSynthPlatform { Windows32, Windows64, Posix, MacOS };

// [rc4l] Adapted from zandronum@ceb98a637090235fb3948a5333969c2f23bf3e5c: the 2.2 and 2.1 libraries first, then the old names, as one list where upstream nests a fallback per name.
std::vector<std::string> ComputeFluidSynthLibraries(FluidSynthPlatform platform);

// [rc4l] The names joined for the failure line: "a", "a or b", or "a, b, or c".
std::string ComputeFluidSynthLoadFailure(const std::vector<std::string> &names);

// [Doruk-Aksoy] The soundfont every build ships beside its binary, as a path NicePath expands.
extern const char *const FLUIDSYNTH_BUNDLED_PATCHSET;

// [Doruk-Aksoy] The patch-set lists FluidSynth tries in order until one loads: the player's fluid_patchset, the bundled soundfont, then the system's.
// [Doruk-Aksoy] systemDir is the Windows system folder (empty when unknown), where Creative's drivers installed CT4MGM.SF2 and CT2MGM.SF2.
std::vector<std::string> ComputeFluidPatchsetCandidates(const std::string &setting, FluidSynthPlatform platform, const std::string &systemDir);

} // namespace zx

#endif
