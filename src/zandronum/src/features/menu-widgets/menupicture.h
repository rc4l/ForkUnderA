// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] The small pictures option menus are drawn with, each of which a mod replaces by its name.
#ifndef ZX_MENU_MENUPICTURE_H
#define ZX_MENU_MENUPICTURE_H

#include "features/menu-widgets/computation/menuslider_compute.h"
#include "features/menu-widgets/computation/rowlist_compute.h"
#include "features/menu-widgets/textbox.h"

struct PalEntry;

namespace zx
{

// [rc4l] A picture at a pixel, at `scale` screen pixels to its own.
void DrawMenuPicture( const char *name, int x, int y, int scale );

// [rc4l] The same over `w` by `h`, its outermost `edgeX` and `edgeY` pixels keeping their size while the middle stretches.
void DrawMenuPicture( const char *name, int x, int y, int w, int h, int edgeX, int edgeY, int scale );

// [rc4l] One of a font colour's own shades, darkened by `keep` and lightened by `white`, for what is drawn to match its text.
PalEntry MenuShade( int color, double keep, double white );

// [rc4l] How far apart an option menu's rows stand, in menu pixels: MENUDEF's Linespacing, or what a box needs.
int OptionRowHeight( );

enum class MenuBoxLook
{
	Typing,		// [rc4l] With a frame, while the keys go to it.
	Chosen,		// [rc4l] On the chosen row.
	Wrong,		// [rc4l] What is typed cannot be taken.
};

// [rc4l] The dark box behind a line of text whose first pixel down is `y`, at the option menus' scale.
void DrawMenuBox( MenuBoxLook look, int x, int y, int w );

// [rc4l] The same at another scale.
void DrawMenuBox( MenuBoxLook look, int x, int y, int w, int scale );

// [rc4l] Where its text goes, for a box `w` menu pixels across whose text starts three in.
TextBoxPlace MenuBoxPlace( int w );

// [rc4l] A slider's bar on a row at `y`, lit on the chosen row; a mod's own CONFONT keeps the bar of characters it has.
void DrawMenuSlider( int x, int y, int length, double fraction, bool chosen );

// [rc4l] Whether a mod's own CONFONT draws the sliders.
bool SlidersAreCharacters( );

// [rc4l] The bar of pictures alone, at any scale.
void DrawPictureSlider( int x, int y, int length, int scale, double fraction, bool chosen );

// [rc4l] A bar for the part of `color` at bit `shift`, showing the colour each place on it would give.
void DrawColorSlider( int x, int y, int length, int scale, PalEntry color, int shift, double fraction, bool chosen );

// [rc4l] The fraction the pointer is at, `pixels` into that bar.
double MenuSliderFractionAt( int pixels, int length );

} // namespace zx

#endif // ZX_MENU_MENUPICTURE_H
