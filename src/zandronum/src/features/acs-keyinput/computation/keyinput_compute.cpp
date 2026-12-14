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

void KeyInputState::Push(int type, int key)
{
	if (pendingCount_ == kMaxEvents)
	{
		dropped_++;
		return;
	}
	pending_[pendingCount_++] = KeyEvent { type, key };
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
	if (has)
		return;
	for (int key = 1; key < kNumKeys; key++)
	{
		if (held_[key])
		{
			held_[key] = false;
			Push(kKeyUp, key);
		}
	}
}

void KeyInputState::TakeForTic()
{
	tic_ = pending_;
	ticCount_ = pendingCount_;
	pendingCount_ = 0;
	ticHeld_ = held_;
}

void KeyInputState::ResetForLevel()
{
	mode_ = kCapturePass;
	listed_.reset();
	pendingCount_ = 0;
	ticCount_ = 0;
	ticHeld_.reset();
}

int KeyInputState::EventField(int index, int field) const
{
	if (index < 0 || index >= ticCount_)
		return 0;
	if (field == kFieldType)
		return tic_[index].type;
	if (field == kFieldKey)
		return tic_[index].key;
	return 0;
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
	default:
		return 0;
	}
}

}} // namespace zx::keyinput
