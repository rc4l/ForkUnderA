// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/zscript/computation/loadreport_compute.h"

using namespace zs;

TEST(LoadReportCompute, KindsAreSpelledAsTrialsSpellThem)
{
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::Refused), "refused");
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::StubGameplay), "stub-gameplay");
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::StubCosmetic), "stub-cosmetic");
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::Shadow), "shadow");
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::StandIn), "standin");
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::Body), "body");
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::Skipped), "skipped");
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::NeverRuns), "never-runs");
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::ConsolePlayer), "consoleplayer");
	EXPECT_STREQ(ComputeWarnKindName(WarnKind::NetField), "netfield");
}

TEST(LoadReportCompute, ALineNamesTheModTheKindAndThePlace)
{
	EXPECT_EQ(ComputeWarningLine("mod.pk3", WarnKind::Refused, "CVar.SaveConfig", "zscript.zs:12"), "zscript warning: mod.pk3: refused CVar.SaveConfig (zscript.zs:12)");
	EXPECT_EQ(ComputeWarningLine("mod.pk3", WarnKind::Skipped, "zscript.txt", ""), "zscript warning: mod.pk3: skipped zscript.txt");
	EXPECT_EQ(ComputeWarningText(WarnKind::Shadow, "gameaction", "zscript.zs:4"), "shadow gameaction (zscript.zs:4)");
}

TEST(LoadReportCompute, ASummaryCountsOnlyWhatHappened)
{
	int counts[int(WarnKind::Count)] = {};
	EXPECT_EQ(ComputeLoadSummary("mod.pk3", counts), "");
	counts[int(WarnKind::Refused)] = 1;
	counts[int(WarnKind::StubGameplay)] = 2;
	counts[int(WarnKind::Skipped)] = 1;
	EXPECT_EQ(ComputeLoadSummary("mod.pk3", counts), "zscript: mod.pk3: 1 refused call, 2 gameplay stubs, 1 skipped lump; fua_zs_warnings lists them");
}

TEST(LoadReportCompute, TheCountsAreTheSummaryWithoutItsModAndHint)
{
	int counts[int(WarnKind::Count)] = {};
	EXPECT_EQ(ComputeLoadCounts(counts), "");
	counts[int(WarnKind::Refused)] = 1;
	counts[int(WarnKind::StubGameplay)] = 2;
	EXPECT_EQ(ComputeLoadCounts(counts), "1 refused call, 2 gameplay stubs");
}

TEST(LoadReportCompute, EveryKindHasItsWords)
{
	int counts[int(WarnKind::Count)];
	for (int i = 0; i < int(WarnKind::Count); i++) counts[i] = 2;
	const std::string summary = ComputeLoadSummary("m", counts);
	EXPECT_NE(summary.find("2 refused calls"), std::string::npos);
	EXPECT_NE(summary.find("2 cosmetic stubs"), std::string::npos);
	EXPECT_NE(summary.find("2 fields the engine ignores"), std::string::npos);
	EXPECT_NE(summary.find("2 classes FUA never runs"), std::string::npos);
	EXPECT_NE(summary.find("2 functions that failed to compile"), std::string::npos);
}

TEST(LoadReportCompute, APlaceDropsTheContainerItsPathStartsWith)
{
	EXPECT_EQ(ComputeWarningPlace("F:\\mods\\sandbox.pk3:zscript/run.zs", 12), "zscript/run.zs:12");
	EXPECT_EQ(ComputeWarningPlace("zscript.zs", 3), "zscript.zs:3");
}

TEST(LoadReportCompute, AStubSaysWhyItDoesNothing)
{
	EXPECT_EQ(ComputeStubMessage(WarnKind::Refused, "CVar.SaveConfig"), "zscript: CVar.SaveConfig is refused by NetsafeZScript, so it does nothing");
	EXPECT_EQ(ComputeStubMessage(WarnKind::Body, "Mod.Run"), "zscript: Mod.Run failed to compile, so it does nothing");
	EXPECT_EQ(ComputeStubMessage(WarnKind::StubGameplay, "TexMan.GetName"), "zscript: TexMan.GetName is not in FUA yet, so it does nothing");
	EXPECT_EQ(ComputeStubMessage(WarnKind::StubCosmetic, "Screen.DrawText"), "zscript: Screen.DrawText is not in FUA yet, so it does nothing");
}
