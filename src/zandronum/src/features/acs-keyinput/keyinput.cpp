// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-keyinput/keyinput.h"

#include <mutex>

// [Doruk-Aksoy] c_bind.h needs the engine's string and array types declared first.
#include "doomtype.h"
#include "doomdef.h"
#include "doomstat.h"
#include "c_dispatch.h"
#include "c_bind.h"
#include "c_console.h"
#include "chat.h"
#include "d_event.h"
#include "features/handoff/gamethread.h"
#include "features/net-session/netrole.h"

namespace zx { namespace keyinput {

static_assert(kNumKeys == NUM_KEYS, "the key codes reach as far as the engine's");
static_assert(kEscape == KEY_ESCAPE, "Escape is the menu's key");

namespace {

// [Doruk-Aksoy] Offered on the main thread and read by scripts, which may run on the game thread.
std::mutex g_lock;
KeyInputState g_state;
bool g_warned = false;

} // namespace

bool OfferEvent(const event_t *ev)
{
	if (ev->type != EV_KeyDown && ev->type != EV_KeyUp)
		return false;
	const int key = ev->data1;
	const bool reserved = ComputeKeyInRange(key) && ComputeKeyReserved(key, Bindings.GetBind(key));
	std::lock_guard<std::mutex> lock(g_lock);
	return g_state.Offer(ev->type == EV_KeyDown ? kKeyDown : kKeyUp, key, reserved, gamestate == GS_LEVEL);
}

void NoteGameHasKeys()
{
	const bool has = ComputeGameHasKeys(menuactive != MENU_Off, ConsoleState == c_down || ConsoleState == c_falling,
		CHAT_GetChatMode() != CHATMODE_NONE);
	std::lock_guard<std::mutex> lock(g_lock);
	g_state.SetGameHasKeys(has);
}

void TakeForTic()
{
	std::lock_guard<std::mutex> lock(g_lock);
	g_state.TakeForTic();
}

void Reset()
{
	std::lock_guard<std::mutex> lock(g_lock);
	g_state.ResetForLevel();
	g_warned = false;
}

int CallKeyFunction(int func, bool clientsideScript, const int *args, int argCount)
{
	const bool allowed = ComputeKeyInputAllowed(zx::net::IsServer(), clientsideScript);
	bool warn = false;
	int result;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		warn = !allowed && !g_warned;
		g_warned = g_warned || warn;
		result = ComputeKeyCall(g_state, func, args, argCount, allowed);
	}
	if (warn)
		Printf("fua_ key functions read and capture keys only in CLIENTSIDE scripts; this script gets 0.\n");
	return result;
}

std::string KeyName(int key)
{
	return ComputeKeyName(KeyNames, key);
}

int KeyFromName(const char *name)
{
	return ComputeKeyFromName(KeyNames, name);
}

int KeyForCommand(const char *command, int nth)
{
	int found = 0, first = 0, second = 0;
	// [Doruk-Aksoy] The bindings are the main thread's, which a menu may be changing.
	zx::handoff::AskMainFor([&] { found = Bindings.GetKeysForCommand(command, &first, &second); });
	return ComputeBoundKey(found, first, second, nth);
}

}} // namespace zx::keyinput
