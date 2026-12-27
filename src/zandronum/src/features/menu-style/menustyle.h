// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] What every styled menu shares: reading its lumps, checking the names they give, and the rounded gradient it is all drawn in.

#ifndef ZX_MENUSTYLE_H
#define ZX_MENUSTYLE_H

#include "features/menu-style/computation/menupanel_compute.h"
#include "features/menu-style/computation/skinpicture_compute.h"
#include "features/menu-style/computation/stylelump_compute.h"

#include "m_fixed.h"
#include "textures/textures.h"
#include "v_font.h"
#include "v_text.h"

#include <functional>
#include <string>
#include <vector>

namespace zx
{

// [Doruk-Aksoy] Hands every lump of this name to `apply` in load order, reporting a malformed one, which `apply` left without effect.
void LoadStyleLumps( const char *lumpName, const std::function<bool( const std::string &, StyleLumpError & )> &apply );

EColorRange FindStyleColor( const std::string &name );

// [Doruk-Aksoy] A text colour name TEXTCOLO does not know becomes `fallback`, out loud.
void CheckStyleColor( const char *lumpName, std::string &name, const std::string &fallback );

// [Doruk-Aksoy] The font a lump names, or NULL, out loud, when there is none and `shipped` is used.
FFont *LoadStyleFont( const char *lumpName, const std::string &name, const char *shipped );

// [Doruk-Aksoy] A picture a lump names as MENUDEF names one, or NULL for no name or one that is not loaded.
FTexture *FindStylePicture( const std::string &name );

// [Doruk-Aksoy] A picture name no texture answers to is dropped, out loud, so the menu draws what it would without it.
void CheckStylePicture( const char *lumpName, std::string &name );

// [Doruk-Aksoy] A picture stretched over a rect of screen pixels, its own offsets ignored.
void DrawStylePicture( FTexture *tex, int x, int y, int w, int h, int alpha = int( FRACUNIT ));

// [Doruk-Aksoy] The pieces of a picture, each cut to its own pixels.
void DrawPictureDraws( FTexture *tex, const std::vector<PictureDraw> &draws, float alpha = 1.f );

// [Doruk-Aksoy] A rounded vertical gradient in screen pixels, cut to the rows from `clipTop` to `clipBottom` when clipTop is not negative.
void DrawRoundedGradient( int x, int y, int w, int h, int radius, const PanelColor &top, const PanelColor &bottom,
	int clipTop = -1, int clipBottom = -1 );

// [Doruk-Aksoy] The card behind the prompts and panel menus, which the menu tab bar's style sets.
const MenuPanelLook &GetMenuPanelLook( );
void SetMenuPanelLook( const MenuPanelLook &look );

} // namespace zx

#endif // ZX_MENUSTYLE_H
