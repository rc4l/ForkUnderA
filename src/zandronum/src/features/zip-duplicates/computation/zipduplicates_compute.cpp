// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/zip-duplicates/computation/zipduplicates_compute.h"

namespace zx { namespace zipduplicates {

bool ComputeRepeatInRun(DirectoryRun &run, const std::string &directory, const std::string &name)
{
	if (run.directory.empty() || run.directory != directory)
	{
		run.names.clear();
		run.directory = directory;
	}
	return !run.names.insert(name).second;
}

}} // namespace zx::zipduplicates
