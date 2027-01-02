// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/menupicture.h"

#include "features/menu-style/menustyle.h"
#include "features/menu-widgets/computation/rowlist_compute.h"
#include "gi.h"
#include "menu/menu.h"
#include "v_font.h"
#include "v_video.h"
#include "w_wad.h"

#include <algorithm>

void M_DrawConText( int color, int x, int y, const char *str );

namespace zx
{

namespace
{

// [rc4l] A mod loaded after FUA that brings its own console font means its slider characters to be seen.
bool UsesCharacterBar( )
{
	const int font = Wads.CheckNumForName( "CONFONT" );
	const int bar = Wads.CheckNumForName( "fua_slid", ns_graphics );
	return ( bar < 0 ) || (( font >= 0 ) && ( Wads.GetLumpFile( font ) > Wads.GetLumpFile( bar )));
}

// [rc4l] The bar's picture is as long as the long bar; a shorter one is its start and its end.
void DrawBarPicture( const char *name, int x, int y, int length, int scale )
{
	FTexture *tex = FindStylePicture( name );
	if ( tex == NULL )
		return;

	const int w = tex->GetScaledWidth( ), h = tex->GetScaledHeight( ), end = 4;
	const int cut = ( length < w ) ? length - end : w;
	screen->DrawTexture( tex, x, y, DTA_DestWidth, w * scale, DTA_DestHeight, h * scale, DTA_LeftOffset, 0, DTA_TopOffset, 0,
		DTA_ClipRight, x + cut * scale, TAG_DONE );
	if ( cut < w )
		screen->DrawTexture( tex, x + ( length - w ) * scale, y, DTA_DestWidth, w * scale, DTA_DestHeight, h * scale, DTA_LeftOffset, 0, DTA_TopOffset, 0,
			DTA_ClipLeft, x + cut * scale, TAG_DONE );
}

void DrawCharacterBar( int x, int y, int length, double fraction )
{
	const bool full = ( length == kSliderBar );
	M_DrawConText( CR_WHITE, x, y, full ? "\x10\x11\x11\x11\x11\x11\x11\x11\x11\x11\x11\x12" : "\x10\x11\x11\x11\x11\x11\x12" );
	M_DrawConText( V_FindFontColor( gameinfo.mSliderColor != NAME_None ? gameinfo.mSliderColor : FName( "Orange" )),
		x + static_cast<int>(( 5 + fraction * ( full ? 78 : 38 )) * CleanXfac_1 ), y, "\x13" );
}

} // namespace

PalEntry MenuShade( int color, double keep, double white )
{
	const FRemapTable *remap = SmallFont->GetColorTranslation( static_cast<EColorRange>( color ));
	const PalEntry c = ( remap != NULL ) ? remap->Palette[remap->NumEntries * 2 / 3] : PalEntry( 240, 112, 36 );
	return PalEntry( static_cast<BYTE>( c.r * keep + ( 255 - c.r ) * white ), static_cast<BYTE>( c.g * keep + ( 255 - c.g ) * white ),
		static_cast<BYTE>( c.b * keep + ( 255 - c.b ) * white ));
}

void DrawMenuPicture( const char *name, int x, int y, int scale )
{
	FTexture *tex = FindStylePicture( name );
	if ( tex != NULL )
		DrawStylePicture( tex, x, y, tex->GetScaledWidth( ) * scale, tex->GetScaledHeight( ) * scale );
}

void DrawMenuPicture( const char *name, int x, int y, int w, int h, int edgeX, int edgeY, int scale )
{
	FTexture *tex = FindStylePicture( name );
	if ( tex == NULL )
		return;

	StylePicture picture;
	picture.left = picture.right = edgeX;
	picture.top = picture.bottom = edgeY;
	const PictureRect dest = { x, y, w, h };
	DrawPictureDraws( tex, ComputePictureDraws( picture, tex->GetScaledWidth( ), tex->GetScaledHeight( ), dest, scale ));
}

int OptionRowHeight( )
{
	return ComputeOptionRowHeight( OptionSettings.mLinespacing, SmallFont->GetHeight( ));
}

void DrawMenuBox( MenuBoxLook look, int x, int y, int w )
{
	const char *const name = ( look == MenuBoxLook::Typing ) ? "fua_boxt" : ( look == MenuBoxLook::Wrong ) ? "fua_boxe" : "fua_boxr";
	DrawMenuPicture( name, x, y - CleanYfac_1, w, ComputeMenuBoxHeight( SmallFont->GetHeight( )) * CleanYfac_1, 3, 1, CleanXfac_1 );
}

TextBoxPlace MenuBoxPlace( int w )
{
	TextBoxPlace place( SmallFont, CR_WHITE );
	place.x = -3;
	place.y = -1;
	place.w = w;
	place.h = ComputeMenuBoxHeight( SmallFont->GetHeight( ));
	place.room = w - 7;
	return place;
}

void DrawMenuSlider( int x, int y, int length, double fraction, bool chosen )
{
	const int s = CleanXfac_1;
	if ( UsesCharacterBar( ))
	{
		DrawCharacterBar( x, y, length, fraction );
		return;
	}

	const int top = y + s, knob = ComputeSliderKnob( fraction, length );
	DrawBarPicture( "fua_slid", x, top, length, s );

	// [rc4l] The filled part stops under the knob's middle.
	const int filled = ( knob + kSliderKnob / 2 ) * s;
	if ( gameinfo.mSliderColor != NAME_None )
	{
		const EColorRange color = V_FindFontColor( gameinfo.mSliderColor );
		screen->Dim( chosen ? MenuShade( color, 1., .36 ) : MenuShade( color, .85, 0. ), 1.f, x + s, top + 2 * s, filled - s, s );
		screen->Dim( chosen ? MenuShade( color, 1., 0. ) : MenuShade( color, .55, 0. ), 1.f, x + s, top + 3 * s, filled - s, s );
	}
	else
	{
		ScreenClip clip( x, top, filled, 8 * s );
		DrawBarPicture( chosen ? "fua_slih" : "fua_slif", x, top, length, s );
	}
	DrawMenuPicture( chosen ? "fua_slic" : "fua_slik", x + knob * s, top, s );
}

double MenuSliderFractionAt( int pixels, int length )
{
	if ( !UsesCharacterBar( ))
		return ComputeSliderFractionAt( pixels, length, CleanXfac_1 );

	const double range = ( length == kSliderBar ) ? 80 : 40;
	return std::min( 1., std::max( 0., ( static_cast<double>( pixels ) / CleanXfac_1 - 8 ) / range ));
}

} // namespace zx
