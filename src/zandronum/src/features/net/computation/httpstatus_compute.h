// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What an HTTP status means for a file download, read the same way by curl, WinHTTP and a browser's wad channel.

#ifndef ZX_HTTPSTATUS_COMPUTE_H
#define ZX_HTTPSTATUS_COMPUTE_H

#include "features/net/zx_httpfile.h"

namespace zx { namespace net {

// [rc4l] Ok for 2xx, NotFound for 404 or 410, Busy for 503 (the host has the file but no free slot, so it is not passed over for the next mirror), else HttpError.
HttpFileResult ComputeHttpStatusResult(int status);

}} // namespace zx::net

#endif // ZX_HTTPSTATUS_COMPUTE_H
