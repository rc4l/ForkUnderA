// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "d_gui.h"
#include "features/zscript/computation/menus_compute.h"

using namespace zs;

TEST(ScriptMenus, AKeywordNamesItsOptionMenuItemClass)
{
	EXPECT_EQ(ComputeMenuItemClassName("Option"), "OptionMenuItemOption");
	EXPECT_EQ(ComputeMenuItemClassName("TrialCounter"), "OptionMenuItemTrialCounter");
}

TEST(ScriptMenus, IntArgumentsTakeBooleansAndNumbersInAnyBase)
{
	constexpr int untranslated = 99;
	EXPECT_EQ(ComputeMenuIntArg("TRUE", untranslated, untranslated).Value, 1);
	EXPECT_EQ(ComputeMenuIntArg("false", untranslated, untranslated).Value, 0);
	EXPECT_EQ(ComputeMenuIntArg("42", untranslated, untranslated).Value, 42);
	EXPECT_EQ(ComputeMenuIntArg("0x10", untranslated, untranslated).Value, 16);
	EXPECT_EQ(ComputeMenuIntArg("-3", untranslated, untranslated).Value, -3);
	EXPECT_TRUE(ComputeMenuIntArg("7", untranslated, untranslated).Ok);
}

TEST(ScriptMenus, AnIntArgumentThatIsNoNumberIsAMarkedColourRange)
{
	constexpr int untranslated = 99;
	const MenuIntArg gold = ComputeMenuIntArg("Gold", 5, untranslated);
	EXPECT_TRUE(gold.Ok);
	EXPECT_EQ(gold.Value, 5 | MenuColorRangeMark);
	const MenuIntArg plain = ComputeMenuIntArg("Untranslated", untranslated, untranslated);
	EXPECT_TRUE(plain.Ok);
	EXPECT_EQ(plain.Value, untranslated | MenuColorRangeMark);
	EXPECT_FALSE(ComputeMenuIntArg("Golden", untranslated, untranslated).Ok);
	EXPECT_FALSE(ComputeMenuIntArg("12abc", untranslated, untranslated).Ok);
}

TEST(ScriptMenus, FloatArgumentsMustBeOneWholeNumber)
{
	double value = 0;
	EXPECT_TRUE(ComputeMenuFloatArg("2.5", value));
	EXPECT_DOUBLE_EQ(value, 2.5);
	EXPECT_TRUE(ComputeMenuFloatArg("-1e2", value));
	EXPECT_DOUBLE_EQ(value, -100.0);
	EXPECT_FALSE(ComputeMenuFloatArg("2.5x", value));
}

TEST(ScriptMenus, ArgumentsEndWhereTheItemDoesOrAnError)
{
	EXPECT_EQ(ComputeMenuArgStep(true, 1, 3, false), MenuArgStep::Next);
	EXPECT_EQ(ComputeMenuArgStep(true, 3, 3, false), MenuArgStep::TooMany);
	EXPECT_EQ(ComputeMenuArgStep(false, 3, 3, false), MenuArgStep::Done);
	EXPECT_EQ(ComputeMenuArgStep(false, 1, 3, true), MenuArgStep::Done);
	EXPECT_EQ(ComputeMenuArgStep(false, 1, 3, false), MenuArgStep::TooFew);
}

TEST(ScriptMenus, KeyEventsCarryTheirKeyAndModifiers)
{
	const UiEventFields ev = ComputeUiEventFields(EV_GUI_KeyDown, 'a', 'A', GKM_SHIFT | GKM_ALT);
	EXPECT_EQ(ev.Type, EV_GUI_KeyDown);
	EXPECT_EQ(ev.KeyChar, 'a');
	EXPECT_TRUE(ev.IsShift);
	EXPECT_FALSE(ev.IsCtrl);
	EXPECT_TRUE(ev.IsAlt);
	EXPECT_EQ(ev.MouseX, 0);
	EXPECT_TRUE(ComputeUiEventFields(EV_GUI_KeyUp, 'b', 'b', GKM_CTRL).IsCtrl);
}

TEST(ScriptMenus, CharEventsTakeAltFromTheirSecondDatum)
{
	const UiEventFields ev = ComputeUiEventFields(EV_GUI_Char, 0x263a, 1, GKM_SHIFT);
	EXPECT_EQ(ev.KeyChar, 0x263a);
	EXPECT_TRUE(ev.IsAlt);
	EXPECT_FALSE(ev.IsShift);
}

TEST(ScriptMenus, MouseEventsCarryTheirPosition)
{
	const UiEventFields ev = ComputeUiEventFields(EV_GUI_LButtonDown, 120, 80, GKM_CTRL);
	EXPECT_EQ(ev.MouseX, 120);
	EXPECT_EQ(ev.MouseY, 80);
	EXPECT_EQ(ev.KeyChar, 0);
	EXPECT_TRUE(ev.IsCtrl);
}

TEST(ScriptMenus, ANoneEventCarriesNothing)
{
	const UiEventFields ev = ComputeUiEventFields(EV_GUI_None, 5, 6, GKM_SHIFT);
	EXPECT_EQ(ev.KeyChar, 0);
	EXPECT_EQ(ev.MouseX, 0);
	EXPECT_FALSE(ev.IsShift);
	const GuiEventData back = ComputeGuiEventData(ev);
	EXPECT_EQ(back.Subtype, EV_GUI_None);
	EXPECT_EQ(back.Data1, 0);
}

TEST(ScriptMenus, AUiEventGoesBackToTheGuiEventItCameFrom)
{
	const GuiEventData key = ComputeGuiEventData(ComputeUiEventFields(EV_GUI_KeyRepeat, 'q', 'q', GKM_SHIFT | GKM_CTRL));
	EXPECT_EQ(key.Subtype, EV_GUI_KeyRepeat);
	EXPECT_EQ(key.Data1, 'q');
	EXPECT_EQ(key.Data3, GKM_SHIFT | GKM_CTRL);
	const GuiEventData chr = ComputeGuiEventData(ComputeUiEventFields(EV_GUI_Char, 'z', 1, 0));
	EXPECT_EQ(chr.Data1, 'z');
	EXPECT_EQ(chr.Data2, 1);
	const GuiEventData plainChr = ComputeGuiEventData(ComputeUiEventFields(EV_GUI_Char, 'y', 0, 0));
	EXPECT_EQ(plainChr.Data2, 0);
	const GuiEventData wheel = ComputeGuiEventData(ComputeUiEventFields(EV_GUI_WheelDown, 10, 20, GKM_ALT));
	EXPECT_EQ(wheel.Data1, 10);
	EXPECT_EQ(wheel.Data2, 20);
	EXPECT_EQ(wheel.Data3, GKM_ALT);
}
