// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] CLIENTSIDE scripts reading this machine's keys (24130-24137), see README.md.

#ifndef ZX_KEYINPUT_H
#define ZX_KEYINPUT_H

#include <string>

#include "features/acs-keyinput/computation/keyinput_compute.h"

struct event_t;

namespace zx { namespace keyinput {

// [Doruk-Aksoy] G_Responder offers each key event before the bindings; true when capture keeps it from them.
bool OfferEvent(const event_t *ev);

// [Doruk-Aksoy] D_ProcessEvents says each time whether the console, a menu or chat holds the keyboard.
void NoteGameHasKeys();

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
