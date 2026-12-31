// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The rules of a CLIENTSIDE script reading this machine's keys: the events each tic, held keys and capture, see ../README.md.

#ifndef ZX_KEYINPUT_COMPUTE_H
#define ZX_KEYINPUT_COMPUTE_H

#include <array>
#include <bitset>
#include <string>

namespace zx { namespace keyinput {

// [Doruk-Aksoy] The ACS functions' numbers, which mods compile in, so they never move.
enum : int
{
	kKeyEventCount = 24130,
	kKeyEvent = 24131,
	kKeyHeld = 24132,
	kCaptureKeys = 24133,
	kCaptureKey = 24134,
	kKeyName = 24135,
	kKeyFromName = 24136,
	kKeyForCommand = 24137,
	kSetUiMode = 24138,
	kUiCursor = 24139,
};

// [Doruk-Aksoy] An event's type, FUA_KEY_* in zcommon.bcs.
enum : int { kKeyDown = 1, kKeyUp = 2, kKeyRepeat = 3, kKeyChar = 4, kMouseMove = 5 };
// [Doruk-Aksoy] The fields fua_KeyEvent reads, FUA_KEV_*.
enum : int { kFieldType = 0, kFieldKey = 1, kFieldX = 2, kFieldY = 3, kFieldMods = 4 };
// [Doruk-Aksoy] What fua_SetUiMode turns on, FUA_UI_*: the keys as typing, the cursor with them, Shift, Ctrl and Alt on their own, and alone the pointer without the keys.
enum : int { kUiOff = 0, kUiKeys = 1, kUiMouse = 2, kUiModKeys = 4, kUiPointer = 8 };
// [Doruk-Aksoy] The modifier keys' codes (DIK), left and right apart, as `bind` names them shift, rshift, ctrl, rctrl, alt and ralt.
enum : int { kLShift = 0x2A, kRShift = 0x36, kLCtrl = 0x1D, kRCtrl = 0x9D, kLAlt = 0x38, kRAlt = 0xB8 };
// [Doruk-Aksoy] A GUI key event's code for a key a script's UI mode takes by its own code: this plus the key's code, inside event_t's 16-bit data1 and past every GK_ code and character.
enum : int { kGuiKeyBase = 0x4000 };
// [Doruk-Aksoy] The EV_GUI_* subtypes in d_gui.h, which the glue checks against these.
enum : int
{
	kGuiKeyDown = 1, kGuiKeyRepeat = 2, kGuiKeyUp = 3, kGuiChar = 4, kGuiMouseMove = 6,
	kGuiLButtonDown = 7, kGuiRButtonDblClick = 15,
	kGuiWheelUp = 16, kGuiWheelLeft = 19,
	kGuiBackButtonDown = 20, kGuiFwdButtonUp = 23,
};
// [Doruk-Aksoy] KEY_MOUSE1-5 and KEY_MWHEELUP in doomdef.h.
enum : int { kMouse1 = 0x100, kMouse2 = 0x101, kMouse3 = 0x102, kMouse4 = 0x103, kMouse5 = 0x104, kWheelUp = 0x198 };
// [Doruk-Aksoy] A cursor position runs from 0 to this, fixed-point 1.0, across the screen.
enum : int { kCursorOne = 65536 };
// [Doruk-Aksoy] The GKM_* modifier bits an event keeps: shift, ctrl, alt and meta.
enum : int { kModsMask = 15 };
// [Doruk-Aksoy] What capture takes from the bindings, FUA_KEYS_*.
enum : int { kCapturePass = 0, kCaptureListed = 1, kCaptureAll = 2 };
// [Doruk-Aksoy] Key codes run below the engine's NUM_KEYS, which the glue checks against this.
enum : int { kNumKeys = 0x1C4 };
// [Doruk-Aksoy] The events a tic keeps; ones past it are dropped and counted.
enum : int { kMaxEvents = 64 };
// [Doruk-Aksoy] KEY_ESCAPE in doomdef.h.
enum : int { kEscape = 0x01 };

struct KeyEvent
{
	int type;
	int key;
	int x;
	int y;
	int mods;
};

// [Doruk-Aksoy] What one EV_GUI_Event means to a script: a type (0 for none), its key or character, and whether it carries the cursor.
struct UiEvent
{
	int type;
	int key;
	bool positioned;
	bool alsoUp;
};

// [Doruk-Aksoy] Whether `key` is a code the engine has.
bool ComputeKeyInRange(int key);

// [Doruk-Aksoy] A mode a script asked for, an unknown one passing every key.
int ComputeCaptureMode(int requested);

// [Doruk-Aksoy] Whether a key going down is kept from the bindings: only in a level, never a reserved key (the console's), and as the mode says.
bool ComputeDownCaptured(int mode, bool listed, bool reserved, bool inLevel);

// [Doruk-Aksoy] Whether capture must leave `key` to the engine: Escape (the menu's) and any key bound to toggleconsole.
bool ComputeKeyReserved(int key, const char *bind);

// [Doruk-Aksoy] Whether a script may read or capture keys: a CLIENTSIDE one, on a machine that has keys.
bool ComputeKeyInputAllowed(bool server, bool clientsideScript);

// [Doruk-Aksoy] Whether the game has the keyboard, which the console, a menu or chat take from it.
bool ComputeGameHasKeys(bool menuOpen, bool consoleOpen, bool chatOpen);

// [Doruk-Aksoy] A key's name from the engine's table (`names[key]`), "#N" for one without, "" out of range.
std::string ComputeKeyName(const char *const *names, int key);

// [Doruk-Aksoy] The key a name means, case ignored, "#N" for key N; 0 for none.
int ComputeKeyFromName(const char *const *names, const char *name);

// [Doruk-Aksoy] The `nth` (0 or 1) of the two keys GetKeysForCommand found, 0 for none.
int ComputeBoundKey(int found, int first, int second, int nth);

// [Doruk-Aksoy] The key code (DIK) a GUI key event's GK_ or uppercase ASCII code means, 0 for none.
int ComputeGuiKey(int code);

// [Doruk-Aksoy] Reads an EV_GUI_Event's subtype and data1 as a script's event.
UiEvent ComputeUiEvent(int subtype, int data1);

// [Doruk-Aksoy] A UI mode a script asked for: unknown bits dropped, the cursor bringing the keys with it, and the pointer without the keys only alone, where the platform has one (`pointer`).
int ComputeUiMode(int requested, bool pointer);

// [Doruk-Aksoy] A cursor coordinate as a fraction of the screen's `size`, 0 to kCursorOne; the middle when the size is unknown.
int ComputeCursorFraction(int pos, int size);

// [Doruk-Aksoy] Whether the native-mouse rules see a GUI capture: the engine's, or a script's only when it asked for the cursor.
bool ComputeNativeMouseGui(bool guiCapture, bool scriptGui, bool scriptCursor);

// [Doruk-Aksoy] Whether a UI event's raw key goes on to the menu and bindings anyway: a reserved key going down.
bool ComputeUiReplay(int type, bool reserved);

// [Doruk-Aksoy] The GKM_ bit a modifier key sets (shift 1, ctrl 2, alt 4), 0 for any other key.
int ComputeModifierBit(int key);

// [Doruk-Aksoy] The same modifier on the keyboard's other side, 0 for any other key.
int ComputeModifierTwin(int key);

// [Doruk-Aksoy] The modifier key a Windows key message means, from its virtual key, scan code and extended bit; 0 for any other.
int ComputeWinModifierKey(int vk, int scan, bool extended);

// [Doruk-Aksoy] The key a Windows key message means, as the raw keyboard numbers it: the scan code with the extended bit as 0x80, modifiers by side, Pause and Num Lock told apart by their virtual keys; 0 for none.
int ComputeWinKey(int vk, int scan, bool extended);

// [Doruk-Aksoy] The modifier key an SDL scancode means (USB usages 224-230, left and right apart); 0 for any other.
int ComputeSdlModifierKey(int scancode);

// [Doruk-Aksoy] This machine's keys as scripts see them: offered on the main thread, taken once a tic, guarded by the glue.
class KeyInputState
{
public:
	// [Doruk-Aksoy] A key going down or up; whether it is kept from the bindings.
	bool Offer(int type, int key, bool reserved, bool inLevel);
	// [Doruk-Aksoy] A GUI event while a script's UI mode holds the keys; whether it is the script's.
	bool OfferUi(const UiEvent &event, int mods, bool inLevel);
	// [Doruk-Aksoy] The cursor moved to these screen fractions.
	void MoveCursor(int x, int y);
	// [Doruk-Aksoy] The console, a menu or chat took the keyboard (false) or gave it back: taking it lets go of every held key.
	void SetGameHasKeys(bool has);
	// [Doruk-Aksoy] The window's focus as of now: losing it lets go of every held key, whose ups go to the window that took it.
	void SetWindowActive(bool active);
	// [Doruk-Aksoy] Hands the events since the last tic to this one.
	void TakeForTic();
	// [Doruk-Aksoy] Drops capture and the events waiting, at each level's setup; held keys stay as the hands hold them.
	void ResetForLevel();

	int EventCount() const { return ticCount_; }
	int EventField(int index, int field) const;
	bool Held(int key) const;
	int SetCaptureMode(int mode);
	bool SetKeyCaptured(int key, bool captured);
	int CaptureMode() const { return mode_; }
	int SetUiMode(int mode);
	int UiMode() const { return ui_; }
	// [Doruk-Aksoy] Whether the platform should send GUI events (and with the cursor) for the script: in a level the game holds the keys of.
	bool WantsGui(bool inLevel, bool gameHasKeys) const;
	bool WantsCursor(bool inLevel, bool gameHasKeys) const;
	// [Doruk-Aksoy] Whether FUA_UI_POINTER holds the pointer for the script, the keys staying the player's.
	bool WantsPointer(bool inLevel, bool gameHasKeys) const;
	// [Doruk-Aksoy] Which of the FUA_UI_POINTER modes turned on so far this is, so each starts its pointer in the middle.
	int PointerSession() const { return pointerSession_; }
	// [Doruk-Aksoy] Whether this platform can hold a pointer apart from the keys; without it fua_SetUiMode drops the flag.
	void SetPointerAllowed(bool allowed) { pointerAllowed_ = allowed; }
	// [Doruk-Aksoy] Whether the platform should send Shift, Ctrl and Alt on their own as GUI keys.
	bool WantsModKeys(bool inLevel, bool gameHasKeys) const;
	// [Doruk-Aksoy] The cursor as this tic saw it, 0 for x and 1 for y.
	int Cursor(int axis) const;
	int Dropped() const { return dropped_; }

private:
	void Push(int type, int key, int mods = 0);
	void ReleaseHeld(bool modifiersOnly = false);
	int HeldModifiers() const;

	std::bitset<kNumKeys> held_, ticHeld_, downCaptured_, listed_;
	std::array<KeyEvent, kMaxEvents> pending_ {};
	std::array<KeyEvent, kMaxEvents> tic_ {};
	int pendingCount_ = 0;
	int ticCount_ = 0;
	int dropped_ = 0;
	int mode_ = kCapturePass;
	int ui_ = kUiOff;
	bool active_ = true;
	bool pointerAllowed_ = true;
	int pointerSession_ = 0;
	int cursorX_ = kCursorOne / 2, cursorY_ = kCursorOne / 2;
	int ticCursorX_ = kCursorOne / 2, ticCursorY_ = kCursorOne / 2;
};

// [Doruk-Aksoy] Runs one of the numeric functions (count, event, held, capture, UI mode, cursor) for a script; 0 for any a script may not call.
int ComputeKeyCall(KeyInputState &state, int func, const int *args, int argCount, bool allowed);

}} // namespace zx::keyinput

#endif // ZX_KEYINPUT_COMPUTE_H
