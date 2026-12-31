// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-keyinput/computation/keyinput_compute.h"

#include <cctype>
#include <cstdlib>

namespace zx { namespace keyinput {

namespace {

bool SameName(const char *a, const char *b)
{
	for (; *a != '\0' && *b != '\0'; ++a, ++b)
	{
		if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b)))
			return false;
	}
	return *a == *b;
}

} // namespace

bool ComputeKeyInRange(int key)
{
	return key > 0 && key < kNumKeys;
}

int ComputeCaptureMode(int requested)
{
	return requested == kCaptureListed || requested == kCaptureAll ? requested : kCapturePass;
}

bool ComputeDownCaptured(int mode, bool listed, bool reserved, bool inLevel)
{
	if (!inLevel || reserved)
		return false;
	return mode == kCaptureAll || (mode == kCaptureListed && listed);
}

bool ComputeKeyReserved(int key, const char *bind)
{
	return key == kEscape || (bind != nullptr && SameName(bind, "toggleconsole"));
}

bool ComputeKeyInputAllowed(bool server, bool clientsideScript)
{
	return !server && clientsideScript;
}

bool ComputeGameHasKeys(bool menuOpen, bool consoleOpen, bool chatOpen)
{
	return !menuOpen && !consoleOpen && !chatOpen;
}

std::string ComputeKeyName(const char *const *names, int key)
{
	if (!ComputeKeyInRange(key))
		return std::string();
	if (names[key] != nullptr)
		return names[key];
	return "#" + std::to_string(key);
}

int ComputeKeyFromName(const char *const *names, const char *name)
{
	if (name == nullptr || name[0] == '\0')
		return 0;
	// [Doruk-Aksoy] "#N" names key N, as the bind command reads it.
	if (name[0] == '#')
	{
		const int key = std::atoi(name + 1);
		return ComputeKeyInRange(key) ? key : 0;
	}
	for (int key = 1; key < kNumKeys; key++)
	{
		if (names[key] != nullptr && SameName(names[key], name))
			return key;
	}
	return 0;
}

int ComputeBoundKey(int found, int first, int second, int nth)
{
	if (nth == 0 && found >= 1)
		return first;
	if (nth == 1 && found >= 2)
		return second;
	return 0;
}

int ComputeGuiKey(int code)
{
	// [Doruk-Aksoy] Letters and digits by their keyboard rows, as DirectInput numbers them.
	static const char *const kRows[] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
	static const int kRowStart[] = { 0x02, 0x10, 0x1E, 0x2C };
	if (code > kGuiKeyBase && code < kGuiKeyBase + kNumKeys)
		return code - kGuiKeyBase;
	const int upper = std::toupper(static_cast<unsigned char>(code & 0xFF));
	if (code > 0 && code < 128)
	{
		for (int row = 0; row < 4; row++)
		{
			for (int i = 0; kRows[row][i] != '\0'; i++)
			{
				if (kRows[row][i] == upper)
					return kRowStart[row] + i;
			}
		}
	}
	if (code >= 14 && code <= 23)
		return 0x3B + (code - 14);  // [Doruk-Aksoy] GK_F1-GK_F10.
	switch (code)
	{
	case 1: return 0xD1;    // [Doruk-Aksoy] GK_PGDN.
	case 2: return 0xC9;    // [Doruk-Aksoy] GK_PGUP.
	case 3: return 0xC7;    // [Doruk-Aksoy] GK_HOME.
	case 4: return 0xCF;    // [Doruk-Aksoy] GK_END.
	case 5: return 0xCB;    // [Doruk-Aksoy] GK_LEFT.
	case 6: return 0xCD;    // [Doruk-Aksoy] GK_RIGHT.
	case 8: return 0x0E;    // [Doruk-Aksoy] GK_BACKSPACE.
	case 9: return 0x0F;    // [Doruk-Aksoy] GK_TAB.
	case 10: return 0xD0;   // [Doruk-Aksoy] GK_DOWN.
	case 11: return 0xC8;   // [Doruk-Aksoy] GK_UP.
	case 13: return 0x1C;   // [Doruk-Aksoy] GK_RETURN.
	case 24: return 0x57;   // [Doruk-Aksoy] GK_F11.
	case 25: return 0x58;   // [Doruk-Aksoy] GK_F12.
	case 26: return 0xD3;   // [Doruk-Aksoy] GK_DEL.
	case 27: return kEscape;
	case 30: return 0xEA;   // [Doruk-Aksoy] GK_BACK, the browser's back key.
	case ' ': return 0x39;
	case '\'': return 0x28;
	case '*': return 0x37;
	case '+': return 0x4E;
	case ',': return 0x33;
	case '-': return 0x0C;
	case '.': return 0x34;
	case '/': return 0x35;
	case ';': return 0x27;
	case '=': return 0x0D;
	case '[': return 0x1A;
	case '\\': return 0x2B;
	case ']': return 0x1B;
	case '`': return 0x29;
	default: return 0;
	}
}

UiEvent ComputeUiEvent(int subtype, int data1)
{
	UiEvent none { 0, 0, false, false };
	switch (subtype)
	{
	case kGuiKeyDown:
	case kGuiKeyRepeat:
	case kGuiKeyUp:
	{
		const int key = ComputeGuiKey(data1);
		// [Doruk-Aksoy] A held modifier's auto-repeat is dropped: it would fill a tic while Alt is held and says nothing new.
		if (key == 0 || (subtype == kGuiKeyRepeat && ComputeModifierBit(key) != 0))
			return none;
		const int type = subtype == kGuiKeyDown ? kKeyDown : subtype == kGuiKeyUp ? kKeyUp : kKeyRepeat;
		return UiEvent { type, key, false, false };
	}
	case kGuiChar:
		return data1 > 0 ? UiEvent { kKeyChar, data1, false, false } : none;
	case kGuiMouseMove:
		return UiEvent { kMouseMove, 0, true, false };
	default:
		break;
	}
	// [Doruk-Aksoy] Left, middle and right come as down, up and double-click; a double-click is a down.
	if (subtype >= kGuiLButtonDown && subtype <= kGuiRButtonDblClick)
	{
		static const int kButtons[] = { kMouse1, kMouse3, kMouse2 };
		const int step = subtype - kGuiLButtonDown;
		return UiEvent { step % 3 == 1 ? kKeyUp : kKeyDown, kButtons[step / 3], true, false };
	}
	// [Doruk-Aksoy] A wheel step is a press and a release at once, as the raw wheel posts it.
	if (subtype >= kGuiWheelUp && subtype <= kGuiWheelLeft)
		return UiEvent { kKeyDown, kWheelUp + (subtype - kGuiWheelUp), false, true };
	if (subtype >= kGuiBackButtonDown && subtype <= kGuiFwdButtonUp)
	{
		const int step = subtype - kGuiBackButtonDown;
		return UiEvent { step % 2 == 1 ? kKeyUp : kKeyDown, step < 2 ? kMouse4 : kMouse5, true, false };
	}
	return none;
}

int ComputeUiMode(int requested, bool pointer)
{
	const int mode = requested & (kUiKeys | kUiMouse | kUiModKeys);
	if (mode != 0)
		return mode | kUiKeys;
	return pointer ? requested & kUiPointer : kUiOff;
}

int ComputeModifierBit(int key)
{
	switch (key)
	{
	case kLShift: case kRShift: return 1;
	case kLCtrl: case kRCtrl: return 2;
	case kLAlt: case kRAlt: return 4;
	default: return 0;
	}
}

int ComputeModifierTwin(int key)
{
	switch (key)
	{
	case kLShift: return kRShift;
	case kRShift: return kLShift;
	case kLCtrl: return kRCtrl;
	case kRCtrl: return kLCtrl;
	case kLAlt: return kRAlt;
	case kRAlt: return kLAlt;
	default: return 0;
	}
}

int ComputeWinModifierKey(int vk, int scan, bool extended)
{
	// [Doruk-Aksoy] VK_SHIFT tells its side by scan code, VK_CONTROL and VK_MENU by the extended bit; VK_LSHIFT-VK_RMENU name it.
	switch (vk)
	{
	case 0x10: return scan == kRShift ? kRShift : kLShift;
	case 0x11: return extended ? kRCtrl : kLCtrl;
	case 0x12: return extended ? kRAlt : kLAlt;
	case 0xA0: return kLShift;
	case 0xA1: return kRShift;
	case 0xA2: return kLCtrl;
	case 0xA3: return kRCtrl;
	case 0xA4: return kLAlt;
	case 0xA5: return kRAlt;
	default: return 0;
	}
}

int ComputeWinKey(int vk, int scan, bool extended)
{
	const int modifier = ComputeWinModifierKey(vk, scan, extended);
	if (modifier != 0)
		return modifier;
	// [Doruk-Aksoy] Pause and Num Lock both send scan code 0x45, Num Lock with the extended bit: VK_PAUSE is DIK_PAUSE, VK_NUMLOCK DIK_NUMLOCK.
	if (vk == 0x13)
		return 0xC5;
	if (vk == 0x90)
		return 0x45;
	if (scan <= 0 || scan > 0x7F)
		return 0;
	return extended ? scan | 0x80 : scan;
}

int ComputeSdlModifierKey(int scancode)
{
	switch (scancode)
	{
	case 224: return kLCtrl;
	case 225: return kLShift;
	case 226: return kLAlt;
	case 228: return kRCtrl;
	case 229: return kRShift;
	case 230: return kRAlt;
	default: return 0;
	}
}

int ComputeCursorFraction(int pos, int size)
{
	if (size <= 0)
		return kCursorOne / 2;
	if (pos <= 0)
		return 0;
	if (pos >= size)
		return kCursorOne;
	return static_cast<int>(static_cast<long long>(pos) * kCursorOne / size);
}

bool ComputeNativeMouseGui(bool guiCapture, bool scriptGui, bool scriptCursor)
{
	return (guiCapture && !scriptGui) || scriptCursor;
}

bool ComputeUiReplay(int type, bool reserved)
{
	return reserved && type == kKeyDown;
}

void KeyInputState::Push(int type, int key, int mods)
{
	// [Doruk-Aksoy] Moves between two other events fold into the last, so a moving mouse cannot fill the tic.
	if (type == kMouseMove && pendingCount_ > 0 && pending_[pendingCount_ - 1].type == kMouseMove)
	{
		pending_[pendingCount_ - 1] = KeyEvent { type, key, cursorX_, cursorY_, mods };
		return;
	}
	if (pendingCount_ == kMaxEvents)
	{
		dropped_++;
		return;
	}
	pending_[pendingCount_++] = KeyEvent { type, key, cursorX_, cursorY_, mods };
}

void KeyInputState::ReleaseHeld(bool modifiersOnly)
{
	for (int key = 1; key < kNumKeys; key++)
	{
		if (held_[key] && (!modifiersOnly || ComputeModifierBit(key) != 0))
		{
			held_[key] = false;
			Push(kKeyUp, key);
		}
	}
}

int KeyInputState::HeldModifiers() const
{
	int mods = 0;
	for (const int key : { kLShift, kRShift, kLCtrl, kRCtrl, kLAlt, kRAlt })
	{
		if (held_[key])
			mods |= ComputeModifierBit(key);
	}
	return mods;
}

bool KeyInputState::OfferUi(const UiEvent &event, int mods, bool inLevel)
{
	// [Doruk-Aksoy] With the keys left to the game only the pointer's moves come this way, the modifiers held being the raw keys'.
	if ((ui_ & kUiPointer) && inLevel && event.type == kMouseMove)
	{
		Push(kMouseMove, 0, HeldModifiers());
		return true;
	}
	if (!(ui_ & kUiKeys) || !inLevel)
		return false;
	// [Doruk-Aksoy] The mouse is the script's only with the cursor; without it, as on Windows, clicks and the wheel go nowhere.
	if ((event.positioned || event.alsoUp) && !(ui_ & kUiMouse))
		return true;
	const int bit = event.type == kKeyDown || event.type == kKeyUp ? ComputeModifierBit(event.key) : 0;
	// [Doruk-Aksoy] Shift, Ctrl and Alt on their own are the script's only when it asked for them.
	if (bit != 0 && !(ui_ & kUiModKeys))
		return true;
	mods &= kModsMask;
	switch (event.type)
	{
	case kKeyDown:
		// [Doruk-Aksoy] The bindings never saw this down, so they must not see its up either.
		downCaptured_[event.key] = true;
		held_[event.key] = true;
		Push(kKeyDown, event.key, bit != 0 ? mods | bit : mods);
		if (event.alsoUp)
		{
			held_[event.key] = false;
			downCaptured_[event.key] = false;
			Push(kKeyUp, event.key, mods);
		}
		break;
	case kKeyUp:
		downCaptured_[event.key] = false;
		if (held_[event.key])
		{
			held_[event.key] = false;
			// [Doruk-Aksoy] A modifier's bit after its up stays set only while the other side's key is down.
			if (bit != 0)
				mods = held_[ComputeModifierTwin(event.key)] ? mods | bit : mods & ~bit;
			Push(kKeyUp, event.key, mods);
		}
		break;
	case kKeyRepeat:
	case kKeyChar:
	case kMouseMove:
		Push(event.type, event.key, mods);
		break;
	default:
		break;
	}
	return true;
}

void KeyInputState::MoveCursor(int x, int y)
{
	cursorX_ = x;
	cursorY_ = y;
}

int KeyInputState::SetUiMode(int mode)
{
	const int before = ui_;
	ui_ = ComputeUiMode(mode, pointerAllowed_);
	if ((ui_ & kUiPointer) && !(before & kUiPointer))
	{
		// [Doruk-Aksoy] The script reads the middle in the very tic it turns the mode on.
		pointerSession_++;
		cursorX_ = cursorY_ = ticCursorX_ = ticCursorY_ = kCursorOne / 2;
	}
	// [Doruk-Aksoy] Keys switch between the raw and GUI streams here, and neither will send the other's ups.
	if ((before & kUiKeys) != (ui_ & kUiKeys))
		ReleaseHeld();
	// [Doruk-Aksoy] Without the flag no modifier's up reaches the script, so dropping it lets go of the ones held.
	else if ((before & kUiModKeys) != (ui_ & kUiModKeys))
		ReleaseHeld(true);
	return before;
}

void KeyInputState::SetWindowActive(bool active)
{
	if (active_ && !active)
		ReleaseHeld();
	active_ = active;
}

bool KeyInputState::WantsModKeys(bool inLevel, bool gameHasKeys) const
{
	return (ui_ & kUiModKeys) != 0 && WantsGui(inLevel, gameHasKeys);
}

bool KeyInputState::WantsGui(bool inLevel, bool gameHasKeys) const
{
	return (ui_ & kUiKeys) != 0 && inLevel && gameHasKeys;
}

bool KeyInputState::WantsCursor(bool inLevel, bool gameHasKeys) const
{
	return (ui_ & kUiMouse) != 0 && WantsGui(inLevel, gameHasKeys);
}

bool KeyInputState::WantsPointer(bool inLevel, bool gameHasKeys) const
{
	return (ui_ & kUiPointer) != 0 && inLevel && gameHasKeys;
}

int KeyInputState::Cursor(int axis) const
{
	if (axis == 0)
		return ticCursorX_;
	return axis == 1 ? ticCursorY_ : 0;
}

bool KeyInputState::Offer(int type, int key, bool reserved, bool inLevel)
{
	if (!ComputeKeyInRange(key))
		return false;
	if (type == kKeyDown)
	{
		const bool captured = ComputeDownCaptured(mode_, listed_[key], reserved, inLevel);
		downCaptured_[key] = captured;
		held_[key] = true;
		Push(kKeyDown, key);
		return captured;
	}
	if (type != kKeyUp)
		return false;
	// [Doruk-Aksoy] An up goes where its down went, so a binding that saw the down always sees the up.
	const bool captured = downCaptured_[key];
	downCaptured_[key] = false;
	if (held_[key])
	{
		held_[key] = false;
		Push(kKeyUp, key);
	}
	return captured;
}

void KeyInputState::SetGameHasKeys(bool has)
{
	if (!has)
		ReleaseHeld();
}

void KeyInputState::TakeForTic()
{
	tic_ = pending_;
	ticCount_ = pendingCount_;
	pendingCount_ = 0;
	ticHeld_ = held_;
	ticCursorX_ = cursorX_;
	ticCursorY_ = cursorY_;
}

void KeyInputState::ResetForLevel()
{
	// [Doruk-Aksoy] A UI mode ends with its level, as the script that set it does; its keys' ups queue and are dropped below.
	SetUiMode(kUiOff);
	mode_ = kCapturePass;
	listed_.reset();
	pendingCount_ = 0;
	ticCount_ = 0;
	ticHeld_.reset();
	cursorX_ = cursorY_ = ticCursorX_ = ticCursorY_ = kCursorOne / 2;
}

int KeyInputState::EventField(int index, int field) const
{
	if (index < 0 || index >= ticCount_)
		return 0;
	const KeyEvent &event = tic_[index];
	switch (field)
	{
	case kFieldType: return event.type;
	case kFieldKey: return event.key;
	case kFieldX: return event.x;
	case kFieldY: return event.y;
	case kFieldMods: return event.mods;
	default: return 0;
	}
}

bool KeyInputState::Held(int key) const
{
	return ComputeKeyInRange(key) && ticHeld_[key];
}

int KeyInputState::SetCaptureMode(int mode)
{
	const int before = mode_;
	mode_ = ComputeCaptureMode(mode);
	return before;
}

bool KeyInputState::SetKeyCaptured(int key, bool captured)
{
	if (!ComputeKeyInRange(key))
		return false;
	const bool before = listed_[key];
	listed_[key] = captured;
	return before;
}

int ComputeKeyCall(KeyInputState &state, int func, const int *args, int argCount, bool allowed)
{
	if (!allowed)
		return 0;
	switch (func)
	{
	case kKeyEventCount:
		return state.EventCount();
	case kKeyEvent:
		return argCount >= 2 ? state.EventField(args[0], args[1]) : 0;
	case kKeyHeld:
		return argCount >= 1 && state.Held(args[0]);
	case kCaptureKeys:
		return argCount >= 1 ? state.SetCaptureMode(args[0]) : state.CaptureMode();
	case kCaptureKey:
		return argCount >= 2 && state.SetKeyCaptured(args[0], args[1] != 0);
	case kSetUiMode:
		return argCount >= 1 ? state.SetUiMode(args[0]) : state.UiMode();
	case kUiCursor:
		return argCount >= 1 ? state.Cursor(args[0]) : 0;
	default:
		return 0;
	}
}

}} // namespace zx::keyinput
