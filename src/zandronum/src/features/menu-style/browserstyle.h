// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The online menu's current look, from the FUABROWS lumps, for the browser and the join strip to draw with.

#ifndef ZX_BROWSERSTYLE_H
#define ZX_BROWSERSTYLE_H

#include "features/menu-style/computation/browserstyle_compute.h"

#include "textures/textures.h"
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

// [Doruk-Aksoy] The font of the server list's rows, and whether it is one of its own rather than SkinFont.
FFont *SkinListFont( );
bool SkinHasListFont( );

BrowserLayout SkinLayout( );

// [Doruk-Aksoy] The height the style gives the server list's rows, 0 to follow their font.
int SkinRowHeight( );

// [Doruk-Aksoy] Whether the layout leaves a panel out.
bool SkinPartHidden( SkinPart part );

// [Doruk-Aksoy] A corner radius as the style rounds it.
int SkinRadius( int radius );

// [Doruk-Aksoy] Fills a rect of screen pixels with a tint or its picture, its opacity scaled by `alpha`, cut to the rows from `clipTop` to `clipBottom` when clipTop is not negative.
void DrawSkinTint( SkinTint tint, int x, int y, int w, int h, float alpha = 1.f, int clipTop = -1, int clipBottom = -1 );

// [Doruk-Aksoy] Whether a tint is drawn as a picture, which then stands alone without the ring, halo or edge around it.
bool SkinTintHasPicture( SkinTint tint );

// [Doruk-Aksoy] Draws a shape's picture over a rect of screen pixels, or returns false when it has none and is a gradient.
bool DrawSkinPartPicture( SkinPart part, int x, int y, int w, int h, float alpha = 1.f, int clipTop = -1, int clipBottom = -1 );

// [Doruk-Aksoy] The picture behind the whole menu, when the style names one.
void DrawSkinBackdrop( );

// [Doruk-Aksoy] The style's title picture, icons and cursor, NULL where it names none.
FTexture *SkinTitlePicture( );
FTexture *SkinIconPicture( SkinIcon icon );
FTexture *SkinCursorPicture( );

// [Doruk-Aksoy] A label's words, looked up in LANGUAGE when they start with $.
const char *SkinWords( SkinLabel label );

void PlaySkinSound( SkinSound sound );

} // namespace zx

#endif // ZX_BROWSERSTYLE_H
