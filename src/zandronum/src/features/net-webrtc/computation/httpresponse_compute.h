// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Reading wad-serve's HTTP answer when a browser fetches a file over a data channel instead of curl.

#ifndef ZX_HTTPRESPONSE_COMPUTE_H
#define ZX_HTTPRESPONSE_COMPUTE_H

#include "features/net/zx_httpfile.h"

#include <string>

namespace zx { namespace webrtc {

// [rc4l] The answer's head is everything up to the first blank line, so headEnd is where its body starts; npos while the head has not all arrived.
size_t ComputeResponseHeadEnd(const std::string &received);

// [rc4l] The status and Content-Length (-1 when absent) of a head; false when its status line is not HTTP's.
bool ComputeParseResponseHead(const std::string &head, int &status, long long &contentLength);

// [rc4l] What a status means for the download, the same way zx_httpfile reads curl's.
HttpFileResult ComputeFetchResult(int status);

// [rc4l] An http:// URL's host:port and its path ("/" when it has none); false for any other scheme or an empty host.
bool ComputeSplitHttpUrl(const std::string &url, std::string &authority, std::string &path);

}} // namespace zx::webrtc

#endif // ZX_HTTPRESPONSE_COMPUTE_H
