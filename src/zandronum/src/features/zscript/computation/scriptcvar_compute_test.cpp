// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/scriptcvar_compute.h"

using namespace zx::zscript;

TEST(ScriptCVar, PlainTypesReadAsThemselves)
{
	EXPECT_EQ(ComputeScriptCVarKind(CVAR_Bool, false, false), ScriptCVarKind::Bool);
	EXPECT_EQ(ComputeScriptCVarKind(CVAR_Int, false, false), ScriptCVarKind::Int);
	EXPECT_EQ(ComputeScriptCVarKind(CVAR_Color, false, false), ScriptCVarKind::Color);
	EXPECT_EQ(ComputeScriptCVarKind(CVAR_Float, false, false), ScriptCVarKind::Float);
	EXPECT_EQ(ComputeScriptCVarKind(CVAR_String, false, false), ScriptCVarKind::String);
}

TEST(ScriptCVar, DummiesAreFlagsMasksOrUnreadable)
{
	EXPECT_EQ(ComputeScriptCVarKind(CVAR_Dummy, true, false), ScriptCVarKind::Flag);
	EXPECT_EQ(ComputeScriptCVarKind(CVAR_Dummy, false, true), ScriptCVarKind::Mask);
	EXPECT_EQ(ComputeScriptCVarKind(CVAR_Dummy, false, false), ScriptCVarKind::Unreadable);
}

TEST(ScriptCVar, GuidsAreUnreadable)
{
	EXPECT_EQ(ComputeScriptCVarKind(CVAR_GUID, false, false), ScriptCVarKind::Unreadable);
}

TEST(ScriptCVar, FlagBitNumIsTheShift)
{
	EXPECT_EQ(ComputeFlagBitNum(1u), 0);
	EXPECT_EQ(ComputeFlagBitNum(2u), 1);
	EXPECT_EQ(ComputeFlagBitNum(0x80000000u), 31);
	EXPECT_EQ(ComputeFlagBitNum(0u), 0);
}
