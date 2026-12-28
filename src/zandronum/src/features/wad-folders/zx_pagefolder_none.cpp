// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A desktop build reads the player's folders itself (zx_wadfolders.cpp), so it has no page's folder.

#include "features/wad-folders/zx_pagefolder.h"

namespace zx { namespace wadfolders {

std::string PageFolderSource(const std::string &)
{
	return std::string();
}

HttpFileResult CopyFromPageFolder(const std::string &, const char *, HttpFileProgressProc, void *)
{
	return HttpFileResult::NotFound;
}

void SaveToPageFolder(const std::string &)
{
}

}} // namespace zx::wadfolders
