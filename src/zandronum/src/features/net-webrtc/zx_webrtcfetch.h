// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A browser build fetching a file from a server's download server over its WebRTC connection, on a reliable channel carrying the HTTP that wad-serve speaks.

#ifndef ZX_WEBRTCFETCH_H
#define ZX_WEBRTCFETCH_H

#include "features/net/zx_httpfile.h"

#include <string>

struct NETADDRESS_s;

namespace zx { namespace webrtc {

// [rc4l] GETs path from the server whose game address is server into destPath, as HttpGetToFile does; blocking, so from a worker thread.
HttpFileResult FetchFromServer(const NETADDRESS_s &server, const std::string &path, const char *destPath, long long maxBytes,
	HttpFileProgressProc onProgress, void *user);

}} // namespace zx::webrtc

#endif // ZX_WEBRTCFETCH_H
