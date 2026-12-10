// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/events.cpp (EventManager::Responder) and src/common/engine/d_event.cpp (FInputEvent).

#include "features/zscript/computation/inputevents_compute.h"

namespace zs {

InputEventKind ComputeInputEventKind(int type, int subtype, int data1)
{
	InputEventKind kind;
	kind.Gui = type == InputEv_Gui;
	kind.UiMouse = kind.Gui && subtype >= kGuiFirstMouseEvent && subtype <= kGuiLastMouseEvent;
	kind.InputMouse = type == InputEv_Mouse || ((type == InputEv_KeyDown || type == InputEv_KeyUp) && data1 >= kKeyMouse1 && data1 <= kKeyMouse8);
	return kind;
}

bool ComputeHandlerTakesInput(const InputEventKind &kind, bool uiProcessor, bool requireMouse)
{
	if (!kind.Gui) return !uiProcessor;
	return uiProcessor && (!kind.UiMouse || requireMouse);
}

bool ComputeInputHeldBack(const InputEventKind &kind, bool anyUiProcessor)
{
	return kind.InputMouse && anyUiProcessor;
}

InputEventFields ComputeInputEventFields(int type, int data1, int data2, int x, int y)
{
	InputEventFields f = { type, 0, 0, 0, 0 };
	if (type == InputEv_KeyDown || type == InputEv_KeyUp)
	{
		f.KeyScan = data1;
		f.KeyChar = data2;
	}
	else if (type == InputEv_Mouse)
	{
		f.MouseX = x;
		f.MouseY = y;
	}
	return f;
}

} // namespace zs
