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

TEST(ScriptCVar, PasswordsAndPrivateServerSettingsAreHidden)
{
	EXPECT_EQ(ComputeScriptCVarAccess("sv_rconpassword", CVAR_ARCHIVE | CVAR_SENSITIVESERVERSETTING), ScriptCVarAccess::None);
	EXPECT_EQ(ComputeScriptCVarAccess("anything", CVAR_PASSWORD | CVAR_SERVERINFO), ScriptCVarAccess::None);
	EXPECT_EQ(ComputeScriptCVarAccess("cl_joinPassword", 0), ScriptCVarAccess::None);
	EXPECT_EQ(ComputeScriptCVarAccess("mod_password", CVAR_MOD), ScriptCVarAccess::None);
}

TEST(ScriptCVar, AModChangesItsOwnCVars)
{
	EXPECT_EQ(ComputeScriptCVarAccess("trial_menu_taps", CVAR_MOD | CVAR_ARCHIVE), ScriptCVarAccess::ReadWrite);
	EXPECT_EQ(ComputeScriptCVarAccess("trial_user", CVAR_MOD | CVAR_USERINFO), ScriptCVarAccess::ReadWrite);
}

TEST(ScriptCVar, PublicAndListedEngineCVarsAreReadOnly)
{
	EXPECT_EQ(ComputeScriptCVarAccess("sv_maxplayers", CVAR_SERVERINFO), ScriptCVarAccess::Read);
	EXPECT_EQ(ComputeScriptCVarAccess("name", CVAR_USERINFO | CVAR_ARCHIVE), ScriptCVarAccess::Read);
	EXPECT_EQ(ComputeScriptCVarAccess("Crosshair", CVAR_ARCHIVE), ScriptCVarAccess::Read);
	EXPECT_TRUE(ComputeEngineCVarListed("m_use_mouse"));
	EXPECT_FALSE(ComputeEngineCVarListed("m_use_mous"));
	EXPECT_FALSE(ComputeEngineCVarListed("m_use_mouse2"));
}

TEST(ScriptCVar, OtherEngineCVarsAreHidden)
{
	EXPECT_EQ(ComputeScriptCVarAccess("vid_renderer", CVAR_ARCHIVE), ScriptCVarAccess::None);
	EXPECT_EQ(ComputeScriptCVarAccess("fua_dev_mode", 0), ScriptCVarAccess::None);
}

TEST(ScriptCVar, FlagBitNumIsTheShift)
{
	EXPECT_EQ(ComputeFlagBitNum(1u), 0);
	EXPECT_EQ(ComputeFlagBitNum(2u), 1);
	EXPECT_EQ(ComputeFlagBitNum(0x80000000u), 31);
	EXPECT_EQ(ComputeFlagBitNum(0u), 0);
}
