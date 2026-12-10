// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The parser fuzz: FUA's script library and the trial mods, edited at random, parse or are rejected but never crash; the README's Fuzzing section lists the variables that widen or replay a local run.

#include <gtest/gtest.h>
#include <cstdio>
#include <cstdlib>
#include "features/zscript/computation/fuzzmutate_compute.h"
#include "features/zscript/headless/harness.h"
#include "headless.h"

namespace
{
	unsigned long long EnvOr(const char *name, unsigned long long fallback)
	{
		const char *value = getenv(name);
		return value != nullptr ? strtoull(value, nullptr, 10) : fallback;
	}

	bool IsScript(const std::string &name)
	{
		const size_t dot = name.rfind('.');
		const std::string ext = dot == std::string::npos ? std::string() : name.substr(dot);
		return ext == ".zs" || ext == ".zsc" || name == "zscript.txt" || name.size() > 12 && name.compare(name.size() - 12, 12, "/zscript.txt") == 0;
	}

	void AddScripts(std::vector<std::string> &corpus, const std::string &dir)
	{
		for (const auto &f : zs_harness::ReadDirectory(dir))
		{
			if (IsScript(f.first)) corpus.push_back(f.second);
		}
	}

	// [rc4l] Writes the input about to be parsed, so a crash leaves it behind.
	void KeepLast(const char *path, const std::string &text)
	{
		if (FILE *f = fopen(path, "wb"))
		{
			fwrite(text.data(), 1, text.size(), f);
			fclose(f);
		}
	}
}

TEST(ParserFuzz, EditedScriptsNeverCrashTheParser)
{
	ASSERT_TRUE(zs_harness::Start());
	std::vector<std::string> corpus;
	AddScripts(corpus, ZS_LIBRARY_DIR "/zscript");
	AddScripts(corpus, ZS_TRIALS_DIR);
	if (const char *extra = getenv("ZS_FUZZ_CORPUS")) AddScripts(corpus, extra);
	ASSERT_GT(corpus.size(), 4u);

	const unsigned long long seed = EnvOr("ZS_FUZZ_SEED", 1);
	const unsigned long long iterations = EnvOr("ZS_FUZZ_ITERATIONS", 3000);
	const unsigned long long from = EnvOr("ZS_FUZZ_FROM", 0);
	const char *last = getenv("ZS_FUZZ_LAST");
	zs::FuzzRng rng{ seed };
	unsigned long long parsed = 0, rejected = 0;
	for (unsigned long long i = 0; i < iterations; i++)
	{
		const std::string text = zs::ComputeFuzzMutation(corpus[rng.Below(unsigned(corpus.size()))], rng);
		if (i < from) continue;
		if (last != nullptr) KeepLast(last, text);
		if (zs_harness::Parse(text)) parsed++;
		else rejected++;
		zs_headless::TakeOutput();
	}
	if (from == 0)
	{
		EXPECT_GT(parsed, 0u);
		EXPECT_GT(rejected, 0u);
	}
}
