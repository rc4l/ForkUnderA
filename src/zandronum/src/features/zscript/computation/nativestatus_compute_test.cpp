// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/zscript/computation/nativestatus_compute.h"

using namespace zs;

TEST(NativeStatusCompute, NetsafeRefusesEvenWhatIsExported)
{
	EXPECT_EQ(ComputeNativeStatus("CVar", "SaveConfig", true, false), NativeStatus::Refused);
	EXPECT_EQ(ComputeNativeStatus("cvar", "saveconfig", false, true), NativeStatus::Refused);
	EXPECT_EQ(ComputeNativeStatus("SavegameManager", "DoSave", false, true), NativeStatus::Refused);
	EXPECT_EQ(ComputeNativeStatus("JoystickConfig", "SetAxisScale", false, true), NativeStatus::Refused);
	EXPECT_EQ(ComputeNativeStatus("JoystickConfig", "Reset", false, true), NativeStatus::Refused);
}

TEST(NativeStatusCompute, AnExportIsBound)
{
	EXPECT_EQ(ComputeNativeStatus("CVar", "GetInt", true, false), NativeStatus::Bound);
	EXPECT_EQ(ComputeNativeStatus("JoystickConfig", "GetSensitivity", true, true), NativeStatus::Bound);
}

TEST(NativeStatusCompute, AStubIsCosmeticInUiScopeOrByRule)
{
	EXPECT_EQ(ComputeNativeStatus("JoystickConfig", "GetSensitivity", false, true), NativeStatus::StubCosmetic);
	EXPECT_EQ(ComputeNativeStatus("Screen", "DrawText", false, false), NativeStatus::StubCosmetic);
	EXPECT_EQ(ComputeNativeStatus("System", "StopMusic", false, false), NativeStatus::StubCosmetic);
	EXPECT_EQ(ComputeNativeStatus("System", "GetTimeFrac", false, false), NativeStatus::StubGameplay);
	EXPECT_EQ(ComputeNativeStatus("TexMan", "CheckForTexture", false, false), NativeStatus::StubGameplay);
}

TEST(NativeStatusCompute, APatternTakesItsPrefixOnly)
{
	const NativeRule rule = { "JoystickConfig", "Set*", NativeStatus::Refused };
	EXPECT_TRUE(ComputeRuleMatches(rule, "JoystickConfig", "Set"));
	EXPECT_TRUE(ComputeRuleMatches(rule, "joystickconfig", "setenabled"));
	EXPECT_FALSE(ComputeRuleMatches(rule, "JoystickConfig", "GetEnabled"));
	EXPECT_FALSE(ComputeRuleMatches(rule, "JoystickConfig", "Se"));
	EXPECT_FALSE(ComputeRuleMatches(rule, "Joystick", "SetEnabled"));
	const NativeRule exact = { "KeyBindings", "SetBind", NativeStatus::Refused };
	EXPECT_FALSE(ComputeRuleMatches(exact, "KeyBindings", "SetBinding"));
	EXPECT_FALSE(ComputeRuleMatches(exact, "KeyBindings", "SetBin"));
}

TEST(NativeStatusCompute, EveryRuleIsRefusalOrCosmetic)
{
	int count = 0;
	const NativeRule *rules = ComputeNativeRules(count);
	ASSERT_GT(count, 0);
	for (int i = 0; i < count; i++)
	{
		EXPECT_TRUE(rules[i].status == NativeStatus::Refused || rules[i].status == NativeStatus::StubCosmetic) << rules[i].owner << "." << rules[i].name;
	}
}

TEST(NativeStatusCompute, NamesAreTheTrackersStatuses)
{
	EXPECT_STREQ(ComputeNativeStatusName(NativeStatus::Bound), "bound");
	EXPECT_STREQ(ComputeNativeStatusName(NativeStatus::StubCosmetic), "stub-cosmetic");
	EXPECT_STREQ(ComputeNativeStatusName(NativeStatus::StubGameplay), "stub-gameplay");
	EXPECT_STREQ(ComputeNativeStatusName(NativeStatus::Refused), "refused");
}
