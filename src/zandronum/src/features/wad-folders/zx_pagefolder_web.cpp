// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The page's folder through Module.fuaFolder (web/folder.js), which the page sets once the player has given one; its reads are asynchronous, so a copy is started and then asked after.

#include "features/wad-folders/zx_pagefolder.h"
#include "features/wad-folders/computation/pagefolder_compute.h"

#include <chrono>
#include <cstdio>
#include <thread>

#include <emscripten.h>

namespace zx { namespace wadfolders {

namespace
{

// [rc4l] A copy's states, as web/folder.js's COPY gives them.
enum CopyState { kCopying = 0, kCopied = 1, kNotThere = 2 };

const int kPollMs = 50;

} // namespace

std::string PageFolderSource(const std::string &name)
{
	return MAIN_THREAD_EM_ASM_INT({ return Module.fuaFolder ? 1 : 0; }) ? ComputePageFolderSource(name) : std::string();
}

HttpFileResult CopyFromPageFolder(const std::string &source, const char *destPath, HttpFileProgressProc onProgress, void *user)
{
	const std::string name = ComputePageFolderName(source);
	const int copy = MAIN_THREAD_EM_ASM_INT({ return Module.fuaFolder.copy(UTF8ToString($0), UTF8ToString($1)); }, name.c_str(), destPath);
	for (;;)
	{
		const int state = MAIN_THREAD_EM_ASM_INT({ return Module.fuaFolder.state($0); }, copy);
		if (state == kCopied) return HttpFileResult::Ok;
		if (state == kNotThere) return HttpFileResult::NotFound;
		if (onProgress != nullptr && !onProgress(user, 0, -1))
		{
			// [rc4l] Dropped first, so a copy still being read writes nothing after this.
			MAIN_THREAD_EM_ASM({ Module.fuaFolder.drop($0); }, copy);
			remove(destPath);
			return HttpFileResult::Cancelled;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
	}
}

void SaveToPageFolder(const std::string &path)
{
	MAIN_THREAD_EM_ASM({ if (Module.fuaFolder) Module.fuaFolder.save(UTF8ToString($0)); }, path.c_str());
}

}} // namespace zx::wadfolders
