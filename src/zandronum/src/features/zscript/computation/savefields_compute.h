// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The signature a save keeps of a class's script fields, so a load with other scripts' fields is caught before it misreads the save.
#pragma once

#include <cstdint>

namespace zs {

// [rc4l] The FNV-1a hash of the signature so far with the text added, starting from ComputeFieldSignatureSeed.
inline uint32_t ComputeFieldSignature(uint32_t hash, const char *text)
{
	for (; *text != 0; text++) hash = (hash ^ uint8_t(*text)) * 16777619u;
	return hash;
}

constexpr uint32_t ComputeFieldSignatureSeed = 2166136261u;

} // namespace zs
