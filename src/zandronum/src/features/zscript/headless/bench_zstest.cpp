// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The interpreter's benchmarks on the headless harness: CI checks they run to the end, and a local run with ZS_BENCH set prints their timings.

#include <gtest/gtest.h>
#include <cstdio>
#include <cstdlib>
#include "features/zscript/headless/harness.h"
#include "headless.h"

TEST(Bench, RunsToTheEnd)
{
	ASSERT_TRUE(zs_harness::Start());
	auto files = zs_harness::ReadDirectory(ZS_BENCH_DIR);
	for (auto &f : files)
	{
		if (f.first == "zscript.zs") f.second = "version \"4.15.1\"\n#include \"zscript/bench.zs\"\n";
	}
	zs_headless::TakeOutput();
	ASSERT_EQ(zs_harness::Compile(files, { "zscript.zs" }), 0) << zs_headless::TakeOutput();
	const bool called = zs_harness::CallStatic("ZsBench", "Run");
	const std::string output = zs_headless::TakeOutput();
	ASSERT_TRUE(called) << output;
	EXPECT_NE(output.find("zsbench done"), std::string::npos) << output;
	EXPECT_EQ(output.find(" -"), std::string::npos) << "a benchmark computed the wrong result:\n" << output;
	if (getenv("ZS_BENCH") != nullptr) printf("%s", output.c_str());
}
