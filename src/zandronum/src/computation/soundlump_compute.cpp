// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "computation/soundlump_compute.h"

#include <cstring>

namespace zx { namespace sound {

SoundLumpKind ComputeSoundLumpKind(const uint8_t *data, int size, bool loadRaw)
{
	static const char kVoc[] = "Creative Voice File";
	const int vocLength = (int)sizeof(kVoc) - 1;
	if (size >= vocLength && memcmp(data, kVoc, vocLength) == 0)
		return SoundLumpKind::Voc;
	if (loadRaw)
		return SoundLumpKind::Raw;
	if (size >= 8 && data[0] == 3 && data[1] == 0)
	{
		// [Doruk-Aksoy] DMX's sample count, little-endian and signed, after the format and rate words.
		const int32_t dmxlen = (int32_t)((uint32_t)data[4] | ((uint32_t)data[5] << 8) | ((uint32_t)data[6] << 16) | ((uint32_t)data[7] << 24));
		if (dmxlen <= size - 8)
			return SoundLumpKind::Raw;
	}
	return SoundLumpKind::Decoded;
}

}} // namespace zx::sound
