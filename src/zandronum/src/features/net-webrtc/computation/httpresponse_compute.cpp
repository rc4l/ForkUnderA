// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-webrtc/computation/httpresponse_compute.h"
#include "features/net/computation/httpstatus_compute.h"

#include <cctype>
#include <cstdlib>

namespace zx { namespace webrtc {

size_t ComputeResponseHeadEnd(const std::string &received)
{
	const size_t blank = received.find("\r\n\r\n");
	return (blank == std::string::npos) ? std::string::npos : blank + 4;
}

bool ComputeParseResponseHead(const std::string &head, int &status, long long &contentLength)
{
	if (head.compare(0, 5, "HTTP/") != 0) return false;
	const size_t space = head.find(' ');
	if (space == std::string::npos || space + 4 > head.size()) return false;
	for (size_t i = space + 1; i < space + 4; ++i)
		if (!isdigit(static_cast<unsigned char>(head[i]))) return false;
	status = atoi(head.substr(space + 1, 3).c_str());
	contentLength = -1;
	size_t line = head.find("\r\n");
	while (line != std::string::npos && line + 2 < head.size())
	{
		const size_t start = line + 2;
		const size_t end = head.find("\r\n", start);
		const std::string header = head.substr(start, (end == std::string::npos ? head.size() : end) - start);
		const size_t colon = header.find(':');
		if (colon != std::string::npos)
		{
			std::string name = header.substr(0, colon);
			for (char &c : name) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
			if (name == "content-length") contentLength = atoll(header.c_str() + colon + 1);
		}
		line = end;
	}
	return true;
}

bool ComputeSplitHttpUrl(const std::string &url, std::string &authority, std::string &path)
{
	if (url.compare(0, 7, "http://") != 0) return false;
	const size_t slash = url.find('/', 7);
	authority = url.substr(7, (slash == std::string::npos ? url.size() : slash) - 7);
	path = (slash == std::string::npos) ? "/" : url.substr(slash);
	return !authority.empty();
}

bool ComputeFetchTake(FetchProgress &progress, const std::string &arrived, long long maxBytes, std::string &body, HttpFileResult &result)
{
	body.clear();
	if (progress.haveHead)
		body = arrived;
	else
	{
		progress.head += arrived;
		const size_t headEnd = ComputeResponseHeadEnd(progress.head);
		if (headEnd == std::string::npos)
		{
			if (progress.head.size() <= kMaxResponseHead) return true;
			result = HttpFileResult::NetworkError;
			return false;
		}
		int status = 0;
		if (!ComputeParseResponseHead(progress.head.substr(0, headEnd), status, progress.contentLength))
		{
			result = HttpFileResult::NetworkError;
			return false;
		}
		const HttpFileResult byStatus = zx::net::ComputeHttpStatusResult(status);
		if (byStatus != HttpFileResult::Ok)
		{
			result = byStatus;
			return false;
		}
		body = progress.head.substr(headEnd);
		progress.head.clear();
		progress.haveHead = true;
	}
	if (maxBytes > 0 && progress.written + static_cast<long long>(body.size()) > maxBytes)
	{
		result = HttpFileResult::TooLarge;
		return false;
	}
	progress.written += static_cast<long long>(body.size());
	return true;
}

bool ComputeFetchOver(const FetchProgress &progress, bool closed, HttpFileResult &result)
{
	if (progress.haveHead && progress.contentLength >= 0 && progress.written >= progress.contentLength)
	{
		result = HttpFileResult::Ok;
		return true;
	}
	if (!closed) return false;
	// [rc4l] A close ends a body only when no Content-Length said how long it is.
	result = (progress.haveHead && progress.contentLength < 0) ? HttpFileResult::Ok : HttpFileResult::NetworkError;
	return true;
}

}} // namespace zx::webrtc
