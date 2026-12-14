// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/net-webrtc/computation/httpresponse_compute.h"

using namespace zx;
using namespace zx::webrtc;

TEST(HttpResponse, FindsWhereTheBodyStarts)
{
	EXPECT_EQ(std::string::npos, ComputeResponseHeadEnd("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n"));
	EXPECT_EQ(38u, ComputeResponseHeadEnd("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nabc"));
}

TEST(HttpResponse, ReadsTheStatusAndLength)
{
	int status = 0;
	long long length = 0;
	ASSERT_TRUE(ComputeParseResponseHead("HTTP/1.1 200 OK\r\nServer: x\r\ncontent-LENGTH: 12345\r\n\r\n", status, length));
	EXPECT_EQ(200, status);
	EXPECT_EQ(12345, length);
}

TEST(HttpResponse, HasNoLengthWhenNoneIsSent)
{
	int status = 0;
	long long length = 0;
	ASSERT_TRUE(ComputeParseResponseHead("HTTP/1.0 404 Not Found\r\nNoColonHere\r\n\r\n", status, length));
	EXPECT_EQ(404, status);
	EXPECT_EQ(-1, length);
	ASSERT_TRUE(ComputeParseResponseHead("HTTP/1.1 503 Busy", status, length));
	EXPECT_EQ(503, status);
}

TEST(HttpResponse, RefusesWhatIsNotHttp)
{
	int status = 0;
	long long length = 0;
	EXPECT_FALSE(ComputeParseResponseHead("SSH-2.0 x\r\n\r\n", status, length));
	EXPECT_FALSE(ComputeParseResponseHead("HTTP/1.1\r\n\r\n", status, length));
	EXPECT_FALSE(ComputeParseResponseHead("HTTP/1.1 2x0 OK\r\n\r\n", status, length));
}

TEST(HttpResponse, ReadsAStatusAsADownloadResult)
{
	EXPECT_EQ(HttpFileResult::Ok, ComputeFetchResult(200));
	EXPECT_EQ(HttpFileResult::Ok, ComputeFetchResult(206));
	EXPECT_EQ(HttpFileResult::NotFound, ComputeFetchResult(404));
	EXPECT_EQ(HttpFileResult::NotFound, ComputeFetchResult(410));
	EXPECT_EQ(HttpFileResult::Busy, ComputeFetchResult(503));
	EXPECT_EQ(HttpFileResult::HttpError, ComputeFetchResult(500));
	EXPECT_EQ(HttpFileResult::HttpError, ComputeFetchResult(199));
	EXPECT_EQ(HttpFileResult::HttpError, ComputeFetchResult(300));
}

TEST(HttpResponse, ReadsALastHeaderWithNoLineEnd)
{
	int status = 0;
	long long length = 0;
	ASSERT_TRUE(ComputeParseResponseHead("HTTP/1.1 200 OK\r\nContent-Length: 5", status, length));
	EXPECT_EQ(5, length);
}

TEST(HttpResponse, SplitsAnHttpUrl)
{
	std::string authority, path;
	ASSERT_TRUE(ComputeSplitHttpUrl("http://203.0.113.7:10666/maps/foo.pk3", authority, path));
	EXPECT_EQ("203.0.113.7:10666", authority);
	EXPECT_EQ("/maps/foo.pk3", path);
	ASSERT_TRUE(ComputeSplitHttpUrl("http://[2001:db8::1]:10666", authority, path));
	EXPECT_EQ("[2001:db8::1]:10666", authority);
	EXPECT_EQ("/", path);
}

TEST(HttpResponse, RefusesAnyOtherUrl)
{
	std::string authority, path;
	EXPECT_FALSE(ComputeSplitHttpUrl("https://example.net/x", authority, path));
	EXPECT_FALSE(ComputeSplitHttpUrl("http:///x", authority, path));
}
