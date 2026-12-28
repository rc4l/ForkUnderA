// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The folder a player gives the browser page, as one of the sources a WAD download tries.

#ifndef ZX_PAGEFOLDER_COMPUTE_H
#define ZX_PAGEFOLDER_COMPUTE_H

#include <string>

namespace zx
{

// [rc4l] The source that names `name` in the page's folder, which the console calls "your folder" (DownloadSourceName).
std::string ComputePageFolderSource(const std::string &name);

// [rc4l] The file such a source names, or "" for a site's URL.
std::string ComputePageFolderName(const std::string &source);

} // namespace zx

#endif // ZX_PAGEFOLDER_COMPUTE_H
