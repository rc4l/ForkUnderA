// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The online menu's current look, from the FUABROWS lumps, for the browser and the join strip to draw with.

#ifndef ZX_BROWSERSTYLE_H
#define ZX_BROWSERSTYLE_H

#include "features/menu-style/computation/browserstyle_compute.h"

#include "v_font.h"
#include "v_text.h"

namespace zx
{

// [Doruk-Aksoy] Reads every FUABROWS lump, once the fonts and text colours are loaded.
void BrowserStyle_Load( );

const SkinPartLook &GetSkinPart( SkinPart part );
const StyleTint &GetSkinTint( SkinTint tint );
EColorRange SkinTextColor( SkinPart part );
EColorRange SkinTextColor( SkinInk ink );

FFont *SkinFont( );
FFont *SkinTitleFont( );

// [Doruk-Aksoy] A corner radius as the style rounds it.
int SkinRadius( int radius );

// [Doruk-Aksoy] Fills a rect of screen pixels with a tint, its opacity scaled by `alpha`.
void DrawSkinTint( SkinTint tint, int x, int y, int w, int h, float alpha = 1.f );

} // namespace zx

#endif // ZX_BROWSERSTYLE_H
