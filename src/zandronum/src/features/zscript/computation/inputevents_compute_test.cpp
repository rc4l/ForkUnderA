// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/zscript/computation/inputevents_compute.h"

using namespace zs;

TEST(InputEvents, AGuiEventIsGuiAndOfTheMouseOnlyInsideTheMouseRange)
{
	const InputEventKind key = ComputeInputEventKind(InputEv_Gui, 1, 'a');
	EXPECT_TRUE(key.Gui);
	EXPECT_FALSE(key.UiMouse);
	EXPECT_FALSE(key.InputMouse);
	EXPECT_FALSE(ComputeInputEventKind(InputEv_Gui, kGuiFirstMouseEvent - 1, 0).UiMouse);
	EXPECT_TRUE(ComputeInputEventKind(InputEv_Gui, kGuiFirstMouseEvent, 0).UiMouse);
	EXPECT_TRUE(ComputeInputEventKind(InputEv_Gui, kGuiLastMouseEvent, 0).UiMouse);
	EXPECT_FALSE(ComputeInputEventKind(InputEv_Gui, kGuiLastMouseEvent + 1, 0).UiMouse);
}

TEST(InputEvents, MouseMovementAndMouseButtonsAreGameInputFromTheMouse)
{
	EXPECT_TRUE(ComputeInputEventKind(InputEv_Mouse, 0, 0).InputMouse);
	EXPECT_TRUE(ComputeInputEventKind(InputEv_KeyDown, 0, kKeyMouse1).InputMouse);
	EXPECT_TRUE(ComputeInputEventKind(InputEv_KeyUp, 0, kKeyMouse8).InputMouse);
	EXPECT_FALSE(ComputeInputEventKind(InputEv_KeyDown, 0, kKeyMouse1 - 1).InputMouse);
	EXPECT_FALSE(ComputeInputEventKind(InputEv_KeyUp, 0, kKeyMouse8 + 1).InputMouse);
	EXPECT_FALSE(ComputeInputEventKind(InputEv_DeviceChange, 0, kKeyMouse1).InputMouse);
	EXPECT_FALSE(ComputeInputEventKind(InputEv_Mouse, 0, 0).Gui);
}

TEST(InputEvents, UiProcessorsTakeGuiEventsAndOtherHandlersTheRest)
{
	const InputEventKind key = ComputeInputEventKind(InputEv_KeyDown, 0, 'k');
	EXPECT_TRUE(ComputeHandlerTakesInput(key, false, false));
	EXPECT_FALSE(ComputeHandlerTakesInput(key, true, true));
	const InputEventKind guiKey = ComputeInputEventKind(InputEv_Gui, 1, 'k');
	EXPECT_FALSE(ComputeHandlerTakesInput(guiKey, false, true));
	EXPECT_TRUE(ComputeHandlerTakesInput(guiKey, true, false));
	const InputEventKind guiMouse = ComputeInputEventKind(InputEv_Gui, kGuiFirstMouseEvent + 1, 0);
	EXPECT_FALSE(ComputeHandlerTakesInput(guiMouse, true, false));
	EXPECT_TRUE(ComputeHandlerTakesInput(guiMouse, true, true));
}

TEST(InputEvents, AUiProcessorHoldsBackGameInputFromTheMouseOnly)
{
	EXPECT_TRUE(ComputeInputHeldBack(ComputeInputEventKind(InputEv_Mouse, 0, 0), true));
	EXPECT_FALSE(ComputeInputHeldBack(ComputeInputEventKind(InputEv_Mouse, 0, 0), false));
	EXPECT_FALSE(ComputeInputHeldBack(ComputeInputEventKind(InputEv_KeyDown, 0, 'k'), true));
}

TEST(InputEvents, AKeyCarriesItsScanAndCharacterAndTheMouseItsMovement)
{
	const InputEventFields key = ComputeInputEventFields(InputEv_KeyUp, 0x25, 'k', 9, 9);
	EXPECT_EQ(InputEv_KeyUp, key.Type);
	EXPECT_EQ(0x25, key.KeyScan);
	EXPECT_EQ('k', key.KeyChar);
	EXPECT_EQ(0, key.MouseX);
	const InputEventFields mouse = ComputeInputEventFields(InputEv_Mouse, 5, 6, -3, 4);
	EXPECT_EQ(0, mouse.KeyScan);
	EXPECT_EQ(-3, mouse.MouseX);
	EXPECT_EQ(4, mouse.MouseY);
	const InputEventFields change = ComputeInputEventFields(InputEv_DeviceChange, 5, 6, 7, 8);
	EXPECT_EQ(InputEv_DeviceChange, change.Type);
	EXPECT_EQ(0, change.KeyScan + change.KeyChar + change.MouseX + change.MouseY);
}
