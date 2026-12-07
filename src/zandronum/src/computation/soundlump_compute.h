// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a sound lump's bytes are read, so the level's precache decodes ahead exactly the lumps S_LoadSound hands to a decoder.

#ifndef ZX_SOUNDLUMP_COMPUTE_H
#define ZX_SOUNDLUMP_COMPUTE_H

#include <cstdint>

namespace zx { namespace sound {

enum class SoundLumpKind
{
	Voc,       // [Doruk-Aksoy] a Creative Voice File
	Raw,       // [Doruk-Aksoy] raw samples, or Doom's DMX header and samples
	Decoded,   // [Doruk-Aksoy] a sound file for a decoder (WAV, Ogg, FLAC, MP3...)
};

// [Doruk-Aksoy] As S_LoadSound tells them apart: the Creative Voice header first, then raw where the sound asks for it or a DMX header whose length fits the lump, else a decoder's file.
SoundLumpKind ComputeSoundLumpKind(const uint8_t *data, int size, bool loadRaw);

}} // namespace zx::sound

#endif // ZX_SOUNDLUMP_COMPUTE_H
