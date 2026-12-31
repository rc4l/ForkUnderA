// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The system pointer over a script's UI mode: its speed (fua_uicursor_speed) and FUA_UI_POINTER's hold on it, see README.md. Main thread only.

#ifndef ZX_KEYINPUT_UIPOINTER_H
#define ZX_KEYINPUT_UIPOINTER_H

namespace zx { namespace keyinput {

// [Doruk-Aksoy] A platform's GUI mouse handler hands each message's place here: false leaves it, true gives where the pointer went at the player's speed, `still` set when it had not moved since.
bool ScaleUiPointer(int *x, int *y, bool *still);

// [Doruk-Aksoy] The platform's native-mouse check says whether the window can hold a pointer now (it has focus and the mouse plays); false gives it back, which must come before the mouse is let go.
void HoldUiPointer(bool canHold);

// [Doruk-Aksoy] Once the platform's messages are read, and before a mouse button is posted, so a click knows where it was: the held pointer's movement as an event.
void PumpUiPointer();

// [Doruk-Aksoy] Whether FUA_UI_POINTER holds the pointer now, when the mouse's movement turns no view.
bool UiPointerHeld();

// [Doruk-Aksoy] Each tic: a pointer that left the window, or no mode's, starts its speed afresh, and scripts learn whether FUA_UI_POINTER can be had.
void CheckUiPointer();

}} // namespace zx::keyinput

// [Doruk-Aksoy] What each platform does with its pointer, in its own pixels from the client area's top left.
bool I_CanPlaceUiPointer();
bool I_GetUiPointer(int *x, int *y);
bool I_PlaceUiPointer(int x, int y);
void I_GetUiPointerArea(int *width, int *height);
// [Doruk-Aksoy] The same place in render pixels, as the GUI mouse events carry it.
void I_UiPointerToRender(int *x, int *y);
// [Doruk-Aksoy] Shows the pointer over a game that goes on holding the mouse, or gives the mouse back to the view.
void I_HoldUiPointer(bool on);
// [Doruk-Aksoy] Keeps the held pointer in the window, asked each time as moving the window or another program can undo it.
void I_ConfineUiPointer();

#endif
