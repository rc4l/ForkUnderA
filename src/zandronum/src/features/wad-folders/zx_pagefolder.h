// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The folder a player gives the browser page (web/folder.js): a download looks there first and is saved there after; a desktop build has none.

#ifndef ZX_PAGEFOLDER_H
#define ZX_PAGEFOLDER_H

#include "features/net/zx_httpfile.h"

#include <string>

namespace zx { namespace wadfolders {

// [rc4l] The source a download of `name` tries first (computation/pagefolder_compute.h), or "" with no folder.
std::string PageFolderSource(const std::string &name);

// [rc4l] HttpGetToFile for such a source, which waits on the page and so runs on a worker only.
HttpFileResult CopyFromPageFolder(const std::string &source, const char *destPath, HttpFileProgressProc onProgress, void *user);

// [rc4l] Hands the page a finished download to save in the folder, where it never replaces a file.
void SaveToPageFolder(const std::string &path);

}} // namespace zx::wadfolders

#endif // ZX_PAGEFOLDER_H
