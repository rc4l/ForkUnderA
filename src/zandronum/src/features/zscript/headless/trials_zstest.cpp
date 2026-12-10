// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include <algorithm>
#include <sstream>
#include "features/zscript/headless/harness.h"
#include "features/zscript/interface/loadreport.h"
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

namespace
{
	// [rc4l] The quoted strings of trial.json's "warnings" list, which holds no quote or escape of its own.
	std::vector<std::string> ExpectedWarnings(const std::string &json)
	{
		std::vector<std::string> out;
		const size_t key = json.find("\"warnings\"");
		if (key == std::string::npos) return out;
		const size_t close = json.find(']', key);
		for (size_t q = json.find('"', json.find('[', key)); q < close; q = json.find('"', q + 1))
		{
			const size_t end = json.find('"', q + 1);
			out.push_back(json.substr(q + 1, end - q - 1));
			q = end;
		}
		return out;
	}

	// [rc4l] Loads a trial as the only mod and compares its warnings with trial.json's, order aside, as the trial runner does in the engine.
	void ExpectTrialWarnings(const std::string &trial)
	{
		zs_harness::Files files, spec;
		for (auto &f : zs_harness::ReadDirectory(ZS_TRIALS_DIR "/" + trial)) (f.first == "trial.json" ? spec : files).push_back(f);
		ASSERT_EQ(spec.size(), 1u);
		const bool loaded = zs_harness::Reload({ { trial + ".pk3", files } });
		const std::string output = zs_headless::TakeOutput();
		ASSERT_TRUE(loaded) << output;
		std::vector<std::string> got, want = ExpectedWarnings(spec[0].second);
		for (const auto &w : zs::LoadWarnings()) got.push_back(zs::ComputeWarningText(w.Kind, w.Subject.GetChars(), w.Where.GetChars()));
		std::sort(got.begin(), got.end());
		std::sort(want.begin(), want.end());
		EXPECT_EQ(got, want) << output;
	}
}

TEST(Trials, LoadGivesExactlyItsWarnings)
{
	ExpectTrialWarnings("trial_load");
}

TEST(Trials, SandboxRefusesEachSurfaceAndStillLoads)
{
	ExpectTrialWarnings("trial_sandbox");
}

TEST(Trials, BadSyntaxIsSkippedWithAWarning)
{
	ExpectTrialWarnings("trial_badsyntax");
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
