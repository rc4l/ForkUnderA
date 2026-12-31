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
#include "d_gui.h"
#include "i_system.h"   // [Doruk-Aksoy] I_WindowIsActive
#include "menu/menu.h"
#include "v_video.h"
#include "features/acs-keyinput/uicursor.h"
#include "features/acs-keyinput/uipointer.h"
#include "features/handoff/gamethread.h"
#include "features/net-session/netrole.h"

namespace zx { namespace keyinput {

static_assert(kNumKeys == NUM_KEYS, "the key codes reach as far as the engine's");
static_assert(kEscape == KEY_ESCAPE, "Escape is the menu's key");
static_assert(kGuiKeyDown == EV_GUI_KeyDown && kGuiKeyRepeat == EV_GUI_KeyRepeat && kGuiKeyUp == EV_GUI_KeyUp && kGuiChar == EV_GUI_Char
	&& kGuiMouseMove == EV_GUI_MouseMove && kGuiLButtonDown == EV_GUI_LButtonDown && kGuiRButtonDblClick == EV_GUI_RButtonDblClick
	&& kGuiWheelUp == EV_GUI_WheelUp && kGuiWheelLeft == EV_GUI_WheelLeft && kGuiBackButtonDown == EV_GUI_BackButtonDown
	&& kGuiFwdButtonUp == EV_GUI_FwdButtonUp, "the GUI events read as d_gui.h numbers them");
static_assert(kMouse1 == KEY_MOUSE1 && kMouse2 == KEY_MOUSE2 && kMouse3 == KEY_MOUSE3 && kMouse4 == KEY_MOUSE4 && kMouse5 == KEY_MOUSE5
	&& kWheelUp == KEY_MWHEELUP && kWheelUp + 3 == KEY_MWHEELLEFT, "mouse buttons and the wheel are the engine's keys");
static_assert(GKM_SHIFT == 1 && GKM_CTRL == 2 && GKM_ALT == 4 && GKM_META == 8, "the modifier bits an event keeps");

namespace {

// [Doruk-Aksoy] Offered on the main thread and read by scripts, which may run on the game thread.
std::mutex g_lock;
KeyInputState g_state;
UiCursorState g_cursor;
bool g_warned = false;

bool GameHasKeys()
{
	return ComputeGameHasKeys(menuactive != MENU_Off, ConsoleState == c_down || ConsoleState == c_falling,
		CHAT_GetChatMode() != CHATMODE_NONE);
}

bool IsReserved(int key)
{
	return ComputeKeyInRange(key) && ComputeKeyReserved(key, Bindings.GetBind(key));
}

// [Doruk-Aksoy] A GUI event while a script holds the keys; Escape and the console's key still do their jobs.
bool OfferGuiEvent(const event_t *ev)
{
	const UiEvent ui = ComputeUiEvent(ev->subtype, ev->data1);
	const bool replay = ComputeUiReplay(ui.type, ui.type == kKeyDown && IsReserved(ui.key));
	bool captured;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		if (ui.positioned && screen != nullptr)
			g_state.MoveCursor(ComputeCursorFraction(ev->data1, screen->GetWidth()), ComputeCursorFraction(ev->data2, screen->GetHeight()));
		captured = g_state.OfferUi(ui, ev->data3, gamestate == GS_LEVEL);
	}
	if (captured && replay)
	{
		// [Doruk-Aksoy] The menu opens on a raw Escape and the console's key works through its binding, so they get the raw key.
		event_t raw = {};
		raw.type = EV_KeyDown;
		raw.data1 = ui.key;
		if (!M_Responder(&raw))
			C_DoKey(&raw, &Bindings, &DoubleBindings);
	}
	return captured;
}

} // namespace

bool OfferEvent(const event_t *ev)
{
	if (ev->type == EV_GUI_Event)
		return OfferGuiEvent(ev);
	if (ev->type == EV_Mouse)
		return HoldsView();
	if (ev->type != EV_KeyDown && ev->type != EV_KeyUp)
		return false;
	const int key = ev->data1;
	const bool reserved = IsReserved(key);
	std::lock_guard<std::mutex> lock(g_lock);
	return g_state.Offer(ev->type == EV_KeyDown ? kKeyDown : kKeyUp, key, reserved, gamestate == GS_LEVEL);
}

bool WantsGui()
{
	const bool has = GameHasKeys();
	std::lock_guard<std::mutex> lock(g_lock);
	return g_state.WantsGui(gamestate == GS_LEVEL, has);
}

bool WantsCursor()
{
	const bool has = GameHasKeys();
	std::lock_guard<std::mutex> lock(g_lock);
	return g_state.WantsCursor(gamestate == GS_LEVEL, has);
}

bool WantsPointer(int *session)
{
	const bool has = GameHasKeys();
	std::lock_guard<std::mutex> lock(g_lock);
	*session = g_state.PointerSession();
	return g_state.WantsPointer(gamestate == GS_LEVEL, has);
}

bool HoldsView()
{
	std::lock_guard<std::mutex> lock(g_lock);
	return g_state.WantsGui(gamestate == GS_LEVEL, true) || g_state.WantsPointer(gamestate == GS_LEVEL, true);
}

void SetPointerAllowed(bool allowed)
{
	std::lock_guard<std::mutex> lock(g_lock);
	g_state.SetPointerAllowed(allowed);
}

bool NativeMouseGui(bool guiCapture)
{
	const bool has = GameHasKeys();
	std::lock_guard<std::mutex> lock(g_lock);
	return ComputeNativeMouseGui(guiCapture, g_state.WantsGui(gamestate == GS_LEVEL, has), g_state.WantsCursor(gamestate == GS_LEVEL, has));
}

bool PostUiKey(int key, int guiSubtype, int mods)
{
	if (key <= 0 || key >= kNumKeys)
		return false;
	const bool modifier = ComputeModifierBit(key) != 0;
	const bool has = GameHasKeys();
	bool wants;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		wants = modifier ? g_state.WantsModKeys(gamestate == GS_LEVEL, has) : g_state.WantsGui(gamestate == GS_LEVEL, has);
	}
	if (wants)
	{
		event_t ev = {};
		ev.type = EV_GUI_Event;
		ev.subtype = guiSubtype;
		ev.data1 = kGuiKeyBase + key;
		ev.data3 = mods;
		D_PostEvent(&ev);
	}
	// [Doruk-Aksoy] A modifier has no GUI key to fall back on; any other key goes the GUI way when no UI mode took it.
	return modifier || wants;
}

void NoteGameHasKeys()
{
	const bool has = GameHasKeys();
	const bool active = I_WindowIsActive();
	{
		std::lock_guard<std::mutex> lock(g_lock);
		g_state.SetGameHasKeys(has);
		g_state.SetWindowActive(active);
	}
	// [Doruk-Aksoy] Each tic, so the script's pointer animates and follows the menu and console over its mode.
	UpdateUiCursor();
	CheckUiPointer();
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

int CallUiCursorFunction(int func, bool clientsideScript, const int *args, int argCount, const char *texture)
{
	const bool allowed = ComputeKeyInputAllowed(zx::net::IsServer(), clientsideScript);
	bool warn = false;
	int result;
	{
		std::lock_guard<std::mutex> lock(g_lock);
		warn = !allowed && !g_warned;
		g_warned = g_warned || warn;
		result = ComputeUiCursorCall(g_cursor, func, args, argCount, texture, allowed);
	}
	if (warn)
		Printf("fua_ key functions read and capture keys only in CLIENTSIDE scripts; this script gets 0.\n");
	return result;
}

bool ReadUiCursor(int known, UiCursorState *out, bool *changed)
{
	const bool has = GameHasKeys();
	std::lock_guard<std::mutex> lock(g_lock);
	if (!(g_state.UiMode() & (kUiMouse | kUiPointer)))
		g_cursor.Clear();
	*changed = g_cursor.Generation() != known;
	if (*changed)
		*out = g_cursor;
	return g_state.WantsCursor(gamestate == GS_LEVEL, has) || g_state.WantsPointer(gamestate == GS_LEVEL, has);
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
