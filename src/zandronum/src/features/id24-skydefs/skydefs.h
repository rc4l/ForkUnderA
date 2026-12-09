// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ID24's SKYDEFS in the engine: the lump's skies by texture, its fire skies burning in their textures, and its flats drawn as sky.
#ifndef ZX_SKYDEFS_H
#define ZX_SKYDEFS_H

#include "features/id24-skydefs/computation/skydefs_compute.h"

class FTexture;

namespace zx { namespace skydefs {

// [Doruk-Aksoy] Reads the last SKYDEFS lump as TexMan.Init ends, before the animations: marks each foreground's colour 0 clear and puts a fire in each fire sky's texture.
void Load();

// [Doruk-Aksoy] The sky entry of texture index `texture` as the map names it (not its animation frame), or null.
const SkyDef *SkyOf(int texture);

// [Doruk-Aksoy] The texture index a foreground sky's top layer shows, or -1.
int ForegroundTextureOf(const SkyDef &sky);

// [Doruk-Aksoy] The sky texture index flat mapping `mapping` shows, or -1.
int FlatMapSky(int mapping);

// [Doruk-Aksoy] At level setup, on a server and its clients alike: each sector plane showing a mapped flat becomes sky, the sector showing that mapping's sky.
void ApplyFlatMaps();

// [Doruk-Aksoy] Steps each fire sky due at level clock `now` (tics), calling changed with each texture whose pixels moved.
void StepFires(int now, void (*changed)(FTexture *texture));

}} // namespace zx::skydefs

#endif // ZX_SKYDEFS_H
