// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The parser fuzz's edits to a script, from a random stream that is the same on every platform.
#pragma once

#include <cstdint>
#include <string>

namespace zs {

// [rc4l] SplitMix64, so a seed names the same run on every compiler and standard library.
struct FuzzRng
{
	uint64_t state;

	uint64_t Next();
	// [rc4l] A number from 0 to n - 1, or 0 when n is 0.
	unsigned Below(unsigned n);
};

// [rc4l] The text after one to four random edits: a span deleted, duplicated or moved, a character replaced, a token inserted, or the end cut off.
std::string ComputeFuzzMutation(const std::string &text, FuzzRng &rng);

} // namespace zs
