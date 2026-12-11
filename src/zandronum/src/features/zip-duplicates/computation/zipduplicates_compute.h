// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A zip's lump named twice in one run of a directory, as FZipFile::Open reports it, found by a hash set rather than against every earlier name.

#ifndef ZX_ZIPDUPLICATES_COMPUTE_H
#define ZX_ZIPDUPLICATES_COMPUTE_H

#include <string>
#include <unordered_set>

namespace zx { namespace zipduplicates {

// [Doruk-Aksoy] The directory the central directory's entries are in now, and the names met since it began.
struct DirectoryRun
{
	std::string directory;
	std::unordered_set<std::string> names;
};

// [Doruk-Aksoy] Whether `name` was met already in this run of `directory`; a new or empty directory starts a new run, as [AK]'s check clears its list. Both are lowercase, as the zip's names are made before this.
bool ComputeRepeatInRun(DirectoryRun &run, const std::string &directory, const std::string &name);

}} // namespace zx::zipduplicates

#endif // ZX_ZIPDUPLICATES_COMPUTE_H
