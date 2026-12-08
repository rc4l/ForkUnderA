// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] uzdoom@a663d9796: an IWAD's support WAD (id24res.wad for Doom), loaded when present.

#ifndef ZX_SUPPORTWAD_COMPUTE_H
#define ZX_SUPPORTWAD_COMPUTE_H

#include <string>
#include <vector>

namespace zx { namespace supportwad {

// [Doruk-Aksoy] uzdoom@0432a7b6d: never in a netgame, where every file must be named by the host.
bool ComputeLoadSupportWad(bool enabled, bool hosting, bool connecting);

// [Doruk-Aksoy] Whether a join may keep the running engine: not while it holds a support WAD, which a netgame must not carry.
bool ComputeJoinInPlace(bool setMatches, bool connecting, bool supportWadLoaded);

// [Doruk-Aksoy] Where to look for it, in order: beside the IWAD, then each search folder.
std::vector<std::string> ComputeSupportWadCandidates(const std::string &name, const std::string &iwadPath,
	const std::vector<std::string> &folders);

}} // namespace zx::supportwad

#endif
