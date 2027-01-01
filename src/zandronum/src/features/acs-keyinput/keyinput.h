// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] CLIENTSIDE scripts reading this machine's keys and typing (24130-24139), and their UI mode's pointer (24140-24141), see README.md.

#ifndef ZX_KEYINPUT_H
#define ZX_KEYINPUT_H

#include <string>

#include "features/acs-keyinput/computation/keyinput_compute.h"
#include "features/acs-keyinput/computation/uicursor_compute.h"

struct event_t;

namespace zx { namespace keyinput {

// [Doruk-Aksoy] G_Responder offers each key, GUI and mouse event before the bindings; true when a script keeps it from them.
bool OfferEvent(const event_t *ev);

// [Doruk-Aksoy] I_CheckGUICapture asks whether a script's UI mode wants the keys as GUI events (main thread).
bool WantsGui();

// [Doruk-Aksoy] Whether a script's UI mode wants the cursor shown (main thread).
bool WantsCursor();

// [Doruk-Aksoy] Whether FUA_UI_POINTER wants the pointer while the player keeps the keys, `session` telling one such mode from the next (main thread).
bool WantsPointer(int *session);

// [Doruk-Aksoy] Whether a script's UI mode keeps the mouse's movement from the view.
bool HoldsView();

// [Doruk-Aksoy] Whether fua_SetUiMode may grant FUA_UI_POINTER on this platform.
void SetPointerAllowed(bool allowed);

// [Doruk-Aksoy] The GUI capture the native-mouse rules should see: the engine's own, or a script's that wants the cursor.
bool NativeMouseGui(bool guiCapture);

// [Doruk-Aksoy] A platform's GUI key handler hands each key (`key` its raw code) here: posted by that code while a UI mode holds the keys, Shift, Ctrl and Alt only when it asked for them.
// True when it was posted, or was a modifier, which has no GUI key; false sends it the GUI way.
bool PostUiKey(int key, int guiSubtype, int mods);

// [Doruk-Aksoy] D_ProcessEvents says each time whether the console, a menu or chat holds the keyboard, and whether the window has focus.
void NoteGameHasKeys();

// [Doruk-Aksoy] fua_SetUiCursorFrame (`texture` its name) and fua_SetUiCursor, for CLIENTSIDE scripts only.
int CallUiCursorFunction(int func, bool clientsideScript, const int *args, int argCount, const char *texture);

// [Doruk-Aksoy] Main thread: lets go of the script's pointer once its mode has no cursor, copies it to `out` when its generation is no longer `known` (setting `changed`), and says whether the mode holds the cursor now.
bool ReadUiCursor(int known, UiCursorState *out, bool *changed);

// [Doruk-Aksoy] P_Ticker hands the events since the last tic to this one's scripts.
void TakeForTic();

// [Doruk-Aksoy] P_SetupLevel drops capture and the events waiting.
void Reset();

// [Doruk-Aksoy] fua_KeyEventCount, fua_KeyEvent, fua_KeyHeld, fua_CaptureKeys and fua_CaptureKey for a script.
int CallKeyFunction(int func, bool clientsideScript, const int *args, int argCount);

// [Doruk-Aksoy] fua_KeyName, fua_KeyFromName and fua_KeyForCommand, which any script may call.
std::string KeyName(int key);
int KeyFromName(const char *name);
int KeyForCommand(const char *command, int nth);

}} // namespace zx::keyinput

#endif // ZX_KEYINPUT_H
