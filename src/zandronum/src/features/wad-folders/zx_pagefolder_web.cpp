// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The page's folder through Module.fuaFolder (web/folder.js), which the page sets once the player has given one.

#include "features/wad-folders/zx_pagefolder.h"
#include "features/wad-folders/computation/pagefolder_compute.h"
#include "features/net/zx_pagecopy.h"

#include <emscripten.h>

namespace zx { namespace wadfolders {

std::string PageFolderSource(const std::string &name)
{
	return MAIN_THREAD_EM_ASM_INT({ return Module.fuaFolder ? 1 : 0; }) ? ComputePageFolderSource(name) : std::string();
}

HttpFileResult CopyFromPageFolder(const std::string &source, const char *destPath, HttpFileProgressProc onProgress, void *user)
{
	const std::string name = ComputePageFolderName(source);
	const int copy = MAIN_THREAD_EM_ASM_INT({ return Module.fuaFolder.copy(UTF8ToString($0), UTF8ToString($1)); }, name.c_str(), destPath);
	return FollowPageCopy(copy, destPath, onProgress, user);
}

void SaveToPageFolder(const std::string &path)
{
	MAIN_THREAD_EM_ASM({ if (Module.fuaFolder) Module.fuaFolder.save(UTF8ToString($0)); }, path.c_str());
}

}} // namespace zx::wadfolders
