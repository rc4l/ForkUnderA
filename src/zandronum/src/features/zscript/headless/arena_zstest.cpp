// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The expression arena is freed with no string constant left undeleted, whose text would leak with it.
#include <gtest/gtest.h>
#include <filesystem>
#include <string>
#include <vector>
#include "features/zscript/backend/codegen.h"
#include "features/zscript/headless/harness.h"
#include "headless.h"

namespace
{
	// [rc4l] Where each dropped string constant was written, a line each, for a failure's message.
	std::string DroppedText()
	{
		std::string out;
		for (const std::string &d : zs::DroppedExpressions()) out += d + "\n";
		return out;
	}
}

TEST(ExpressionArena, TheLibraryAndEveryTrialCompileWithNoStringConstantLeftUndeleted)
{
	zs::ClearDroppedExpressions();
	ASSERT_TRUE(zs_harness::Start());
	for (const auto &dir : std::filesystem::directory_iterator(ZS_TRIALS_DIR))
	{
		if (!dir.is_directory()) continue;
		const std::string trial = dir.path().filename().string();
		zs_harness::Files files;
		for (auto &f : zs_harness::ReadDirectory(ZS_TRIALS_DIR "/" + trial)) if (f.first != "trial.json") files.push_back(f);
		zs_harness::Reload({ { trial + ".pk3", files } });
	}
	zs_headless::TakeOutput();
	EXPECT_TRUE(zs::DroppedExpressions().empty()) << DroppedText();
}

TEST(ExpressionArena, AStringConstantLeftUndeletedIsNamedWhereItWasWrittenAndOtherExpressionsAreNot)
{
	zs::ClearDroppedExpressions();
	zs::FScriptPosition where;
	where.FileName = "leak.zs";
	where.ScriptLine = 12;
	zs::FxConstant *leaked = new zs::FxConstant(FString("leaked text"), where);
	new zs::FxConstant(7, where);
	delete new zs::FxConstant(FString("freed text"), where);
	zs::RecordDroppedExpressions();
	EXPECT_EQ(zs::DroppedExpressions(), std::vector<std::string>({ "leak.zs:12" }));
	zs::RecordDroppedExpressions();
	EXPECT_EQ(zs::DroppedExpressions().size(), 1u);
	// [rc4l] The constant left undeleted on purpose is deleted once named, so its text is not leaked for the sanitizer to find.
	delete leaked;
	zs::ClearDroppedExpressions();
	zs::FxAlloc.FreeAllBlocks();
}
