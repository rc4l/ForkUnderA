// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Browser builds only: a file the page writes into the engine's file system, which it does asynchronously, waited for from a download's own thread.

#ifndef ZX_PAGECOPY_H
#define ZX_PAGECOPY_H

#include "features/net/zx_httpfile.h"

namespace zx
{

// [rc4l] Waits for the page's copy of that number (web/copies.js) into destPath, which is removed unless the copy ends Ok.
HttpFileResult FollowPageCopy(int copy, const char *destPath, HttpFileProgressProc onProgress, void *user);

} // namespace zx

#endif // ZX_PAGECOPY_H
