// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] features/config-merge: the three-way merge a config save makes with the ini on disk.

#ifndef ZX_CONFIGMERGE_COMPUTE_H
#define ZX_CONFIGMERGE_COMPUTE_H

#include <string>
#include <vector>

namespace zx
{
namespace configmerge
{

struct ConfigEntryText
{
	std::string key;
	std::string value;
};

struct ConfigSectionText
{
	std::string name;
	std::vector<ConfigEntryText> entries;
};

typedef std::vector<ConfigSectionText> ConfigText;

// [Doruk-Aksoy] What to write when this run loaded base, now holds ours, and the file on disk holds theirs: whatever this run changed from base, over theirs.
ConfigText ComputeConfigMerge(const ConfigText &base, const ConfigText &ours, const ConfigText &theirs);

} // namespace configmerge
} // namespace zx

#endif // ZX_CONFIGMERGE_COMPUTE_H
