// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] SPROFS lumps: new offsets for world and weapon sprites, as UZDoom reads them.

#ifndef ZX_SPRITEOFFSETS_H
#define ZX_SPRITEOFFSETS_H

namespace zx { namespace spriteoffsets {

// [Doruk-Aksoy] Reads every SPROFS lump into the sprites' SPROFS offsets; FTextureManager::Init calls it once the textures are in.
void Apply();

}} // namespace zx::spriteoffsets

#endif // ZX_SPRITEOFFSETS_H
