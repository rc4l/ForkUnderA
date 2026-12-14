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

TEST(HttpResponse, TakesAHeadInPiecesThenItsBody)
{
	FetchProgress progress;
	std::string body;
	HttpFileResult result = HttpFileResult::Cancelled;
	ASSERT_TRUE(ComputeFetchTake(progress, "HTTP/1.1 200 OK\r\nContent-Len", 0, body, result));
	EXPECT_TRUE(body.empty());
	EXPECT_FALSE(ComputeFetchOver(progress, false, result));
	ASSERT_TRUE(ComputeFetchTake(progress, "gth: 5\r\n\r\nab", 0, body, result));
	EXPECT_EQ("ab", body);
	EXPECT_TRUE(progress.haveHead);
	EXPECT_EQ(5, progress.contentLength);
	EXPECT_FALSE(ComputeFetchOver(progress, false, result));
	ASSERT_TRUE(ComputeFetchTake(progress, "cde", 0, body, result));
	EXPECT_EQ("cde", body);
	EXPECT_EQ(HttpFileResult::Cancelled, result);		// untouched while the download goes on
	ASSERT_TRUE(ComputeFetchOver(progress, false, result));
	EXPECT_EQ(HttpFileResult::Ok, result);
}

TEST(HttpResponse, GivesUpOnAHeadThatNeverEnds)
{
	FetchProgress progress;
	std::string body;
	HttpFileResult result = HttpFileResult::Ok;
	ASSERT_TRUE(ComputeFetchTake(progress, std::string(kMaxResponseHead, 'x'), 0, body, result));
	EXPECT_FALSE(ComputeFetchTake(progress, "x", 0, body, result));
	EXPECT_EQ(HttpFileResult::NetworkError, result);
}

TEST(HttpResponse, StopsOnABadHeadOrAFailingStatus)
{
	FetchProgress progress;
	std::string body;
	HttpFileResult result = HttpFileResult::Ok;
	EXPECT_FALSE(ComputeFetchTake(progress, "SPDY 200\r\n\r\n", 0, body, result));
	EXPECT_EQ(HttpFileResult::NetworkError, result);

	FetchProgress missing;
	EXPECT_FALSE(ComputeFetchTake(missing, "HTTP/1.1 404 Not Found\r\n\r\n", 0, body, result));
	EXPECT_EQ(HttpFileResult::NotFound, result);
}

TEST(HttpResponse, StopsABodyPastTheCap)
{
	FetchProgress progress;
	std::string body;
	HttpFileResult result = HttpFileResult::Ok;
	ASSERT_TRUE(ComputeFetchTake(progress, "HTTP/1.1 200 OK\r\n\r\nabc", 4, body, result));
	EXPECT_EQ(3, progress.written);
	EXPECT_FALSE(ComputeFetchTake(progress, "de", 4, body, result));
	EXPECT_EQ(HttpFileResult::TooLarge, result);
}

TEST(HttpResponse, AClosedChannelEndsOnlyABodyOfNoStatedLength)
{
	HttpFileResult result = HttpFileResult::Cancelled;
	FetchProgress open;
	open.haveHead = true;
	open.written = 7;
	ASSERT_TRUE(ComputeFetchOver(open, true, result));
	EXPECT_EQ(HttpFileResult::Ok, result);

	FetchProgress cutShort;
	cutShort.haveHead = true;
	cutShort.contentLength = 10;
	cutShort.written = 7;
	ASSERT_TRUE(ComputeFetchOver(cutShort, true, result));
	EXPECT_EQ(HttpFileResult::NetworkError, result);

	FetchProgress noHead;
	result = HttpFileResult::Cancelled;
	ASSERT_TRUE(ComputeFetchOver(noHead, true, result));
	EXPECT_EQ(HttpFileResult::NetworkError, result);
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
