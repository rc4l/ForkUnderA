// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net/computation/httpstatus_compute.h"

#include <gtest/gtest.h>

using zx::HttpFileResult;
using zx::net::ComputeHttpStatusResult;

TEST(HttpStatus, ReadsAStatusAsADownloadResult)
{
	EXPECT_EQ(HttpFileResult::Ok, ComputeHttpStatusResult(200));
	EXPECT_EQ(HttpFileResult::Ok, ComputeHttpStatusResult(206));
	EXPECT_EQ(HttpFileResult::NotFound, ComputeHttpStatusResult(404));
	EXPECT_EQ(HttpFileResult::NotFound, ComputeHttpStatusResult(410));
	EXPECT_EQ(HttpFileResult::Busy, ComputeHttpStatusResult(503));
	EXPECT_EQ(HttpFileResult::HttpError, ComputeHttpStatusResult(500));
	EXPECT_EQ(HttpFileResult::HttpError, ComputeHttpStatusResult(199));
	EXPECT_EQ(HttpFileResult::HttpError, ComputeHttpStatusResult(300));
}
