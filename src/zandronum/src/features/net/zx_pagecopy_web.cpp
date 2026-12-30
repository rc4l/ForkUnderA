// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net/zx_pagecopy.h"

#include <chrono>
#include <cstdio>
#include <thread>

#include <emscripten.h>

namespace zx
{

namespace
{

// [rc4l] A copy's states, as web/copies.js's COPY gives them.
enum CopyState { kCopying = 0, kCopied = 1, kNotThere = 2, kFailed = 3, kTooLarge = 4 };

const int kPollMs = 50;

HttpFileResult ResultOf(int state)
{
	switch (state)
	{
	case kCopied: return HttpFileResult::Ok;
	case kNotThere: return HttpFileResult::NotFound;
	case kTooLarge: return HttpFileResult::TooLarge;
	default: return HttpFileResult::NetworkError;
	}
}

} // namespace

HttpFileResult FollowPageCopy(int copy, const char *destPath, HttpFileProgressProc onProgress, void *user)
{
	HttpFileResult result = HttpFileResult::Cancelled;
	for (;;)
	{
		const int state = MAIN_THREAD_EM_ASM_INT({ return Module.fuaCopies.state($0); }, copy);
		if (state != kCopying)
		{
			result = ResultOf(state);
			break;
		}
		const double at = MAIN_THREAD_EM_ASM_DOUBLE({ return Module.fuaCopies.at($0); }, copy);
		const double total = MAIN_THREAD_EM_ASM_DOUBLE({ return Module.fuaCopies.total($0); }, copy);
		if (onProgress != nullptr && !onProgress(user, static_cast<long long>(at), static_cast<long long>(total)))
		{
			// [rc4l] Dropped before the file is removed, so a copy still running writes nothing after this.
			MAIN_THREAD_EM_ASM({ Module.fuaCopies.drop($0); }, copy);
			break;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
	}
	if (result != HttpFileResult::Ok) remove(destPath);
	return result;
}

} // namespace zx
