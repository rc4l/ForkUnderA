// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Input to script event handlers without the engine: which handler an engine event goes to, which ones the engine holds back, and the InputEvent a script reads.
#pragma once

namespace zs {

// [rc4l] The engine's event types and the bounds this needs, as d_event.h, d_gui.h and doomdef.h number them; the engine checks they agree.
enum InputEventType { InputEv_None, InputEv_KeyDown, InputEv_KeyUp, InputEv_Mouse, InputEv_Gui, InputEv_DeviceChange };
constexpr int kGuiFirstMouseEvent = 5;
constexpr int kGuiLastMouseEvent = 24;
constexpr int kKeyMouse1 = 0x100;
constexpr int kKeyMouse8 = 0x107;

// [rc4l] What an engine event is to script handlers: a GUI event, a GUI event of the mouse, or game input from the mouse.
struct InputEventKind
{
	bool Gui;
	bool UiMouse;
	bool InputMouse;
};

InputEventKind ComputeInputEventKind(int type, int subtype, int data1);

// [rc4l] Whether a handler is offered the event: a UI processor GUI events, those of the mouse only when it requires the mouse, any other handler the rest.
bool ComputeHandlerTakesInput(const InputEventKind &kind, bool uiProcessor, bool requireMouse);

// [rc4l] Whether a list of handlers swallows the event unseen: game input from the mouse while one of them is a UI processor, as UZDoom holds it back.
bool ComputeInputHeldBack(const InputEventKind &kind, bool anyUiProcessor);

struct InputEventFields
{
	int Type;
	int KeyScan;
	int KeyChar;
	int MouseX;
	int MouseY;
};

// [rc4l] A game event as a script's InputEvent holds it, as UZDoom's FInputEvent reads it: keys their scan code and character, the mouse its movement.
InputEventFields ComputeInputEventFields(int type, int data1, int data2, int x, int y);

} // namespace zs
