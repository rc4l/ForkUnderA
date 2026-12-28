// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/wad-folders/computation/pagefolder_compute.h"

namespace zx
{

static const std::string kPageFolder = "folder://your folder/";

std::string ComputePageFolderSource(const std::string &name)
{
	return kPageFolder + name;
}

std::string ComputePageFolderName(const std::string &source)
{
	return source.compare(0, kPageFolder.size(), kPageFolder) == 0 ? source.substr(kPageFolder.size()) : std::string();
}

} // namespace zx
