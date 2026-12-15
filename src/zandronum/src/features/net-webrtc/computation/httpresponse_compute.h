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

// [rc4l] The longest head a server may send before its blank line, past which the answer is taken as broken rather than held.
const size_t kMaxResponseHead = 16384;

// [rc4l] A download over a wad channel as it comes in: the head until it has all arrived, then how much of the body has.
struct FetchProgress
{
	std::string head;
	bool haveHead = false;
	long long contentLength = -1;
	long long written = 0;
};

// [rc4l] Takes what arrived into progress and leaves in body the bytes to write, counted as written; false, with result set, when the answer ends the download (result is untouched otherwise).
bool ComputeFetchTake(FetchProgress &progress, const std::string &arrived, long long maxBytes, std::string &body, HttpFileResult &result);

// [rc4l] Whether the download is over once a body is written, with result set only then: all of a Content-Length has come, or the channel closed.
bool ComputeFetchOver(const FetchProgress &progress, bool closed, HttpFileResult &result);

// [rc4l] An http:// URL's host:port and its path ("/" when it has none); false for any other scheme or an empty host.
bool ComputeSplitHttpUrl(const std::string &url, std::string &authority, std::string &path);

}} // namespace zx::webrtc

#endif // ZX_HTTPRESPONSE_COMPUTE_H
