// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include <sstream>
#include "features/zscript/headless/harness.h"
#include "headless.h"

namespace
{
	// [rc4l] The trial's checks by the verdict each printed, so a failure names the check.
	std::vector<std::string> Failed(const std::string &output, size_t &passed, bool &done)
	{
		std::vector<std::string> failed;
		std::istringstream lines(output);
		std::string line;
		passed = 0;
		done = false;
		while (std::getline(lines, line))
		{
			if (line == "zstrial done") done = true;
			else if (line.rfind("zstrial ", 0) == 0 && line.size() > 5 && line.compare(line.size() - 5, 5, " pass") == 0) passed++;
			else if (line.rfind("zstrial ", 0) == 0) failed.push_back(line);
		}
		return failed;
	}
}

TEST(Trials, LibraryCompiles)
{
	const bool started = zs_harness::Start();
	EXPECT_TRUE(started) << zs_headless::TakeOutput();
}

// [rc4l] trial_lang's own root lump starts an event handler, which phase 4 brings; this root includes the checks alone.
TEST(Trials, LangPassesEveryCheck)
{
	ASSERT_TRUE(zs_harness::Start()) << zs_headless::TakeOutput();
	auto files = zs_harness::ReadDirectory(ZS_TRIALS_DIR "/trial_lang");
	for (auto &f : files)
	{
		if (f.first == "zscript.zs") f.second = "version \"4.15.1\"\n#include \"zscript/lang.zs\"\n";
	}
	zs_headless::TakeOutput();
	ASSERT_EQ(zs_harness::Compile(files, { "zscript.txt", "zscript.zs" }), 0) << zs_headless::TakeOutput();
	zs_headless::TakeOutput();
	const bool called = zs_harness::CallStatic("TrialLang", "Run");
	const std::string output = zs_headless::TakeOutput();
	ASSERT_TRUE(called) << output;
	size_t passed = 0;
	bool done = false;
	const auto failed = Failed(output, passed, done);
	EXPECT_TRUE(failed.empty()) << output;
	EXPECT_TRUE(done) << output;
	EXPECT_EQ(passed, 49u) << output;
}
