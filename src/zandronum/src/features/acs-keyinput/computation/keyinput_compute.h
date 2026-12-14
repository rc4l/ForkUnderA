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
};

// [Doruk-Aksoy] An event's type, FUA_KEY_* in zcommon.bcs.
enum : int { kKeyDown = 1, kKeyUp = 2 };
// [Doruk-Aksoy] The fields fua_KeyEvent reads, FUA_KEV_*.
enum : int { kFieldType = 0, kFieldKey = 1 };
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

// [Doruk-Aksoy] This machine's keys as scripts see them: offered on the main thread, taken once a tic, guarded by the glue.
class KeyInputState
{
public:
	// [Doruk-Aksoy] A key going down or up; whether it is kept from the bindings.
	bool Offer(int type, int key, bool reserved, bool inLevel);
	// [Doruk-Aksoy] The console, a menu or chat took the keyboard (false) or gave it back: taking it lets go of every held key.
	void SetGameHasKeys(bool has);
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
	int Dropped() const { return dropped_; }

private:
	void Push(int type, int key);

	std::bitset<kNumKeys> held_, ticHeld_, downCaptured_, listed_;
	std::array<KeyEvent, kMaxEvents> pending_ {};
	std::array<KeyEvent, kMaxEvents> tic_ {};
	int pendingCount_ = 0;
	int ticCount_ = 0;
	int dropped_ = 0;
	int mode_ = kCapturePass;
};

// [Doruk-Aksoy] Runs one of the numeric functions (count, event, held, capture) for a script; 0 for any a script may not call.
int ComputeKeyCall(KeyInputState &state, int func, const int *args, int argCount, bool allowed);

}} // namespace zx::keyinput

#endif // ZX_KEYINPUT_COMPUTE_H
