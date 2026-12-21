// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] SPROFS's rules for which sprites an entry moves, from uzdoom@6d6196388e33 (FTextureManager::AdjustSpriteOffsets).

#ifndef ZX_SPROFS_COMPUTE_H
#define ZX_SPROFS_COMPUTE_H

#include <cstdint>

namespace zx { namespace spriteoffsets {

// [Doruk-Aksoy] What an entry's optional fourth field asks for: "iwad" moves only the IWAD's sprite, "iwadforced" even one a later file replaces some frames of.
struct SprofsScope
{
	bool iwadOnly;
	bool forced;
};

// [Doruk-Aksoy] The scope `option` names, case ignored; NULL or any other word is the default, the SPROFS lump's own file.
SprofsScope ComputeSprofsScope(const char *option);

// [Doruk-Aksoy] The sprite a picture name belongs to: its first four characters as one key, shorter names padded with zeros.
uint32_t ComputeSpriteKey(const char *name);

// [Doruk-Aksoy] Whether an entry moves a picture from file `spriteFile`, the SPROFS lump being in `sprofsFile`, the IWAD spanning files `iwadFirst` to `iwadLast`.
bool ComputeSprofsApplies(SprofsScope scope, int spriteFile, int sprofsFile, int iwadFirst, int iwadLast, bool partlyReplaced);

// [Doruk-Aksoy] The offset a world or weapon sprite draws at: SPROFS's when it set one and r_spriteadjust's hardware bit (2) is on.
int ComputeSpriteOffset(int base, int adjusted, bool hasAdjusted, int spriteAdjust);

}} // namespace zx::spriteoffsets

#endif // ZX_SPROFS_COMPUTE_H
