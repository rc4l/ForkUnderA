// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/menu-style/browserstyle.h"
#include "features/menu-style/menustyle.h"

#include "c_console.h"
#include "c_cvars.h"
#include "gstrings.h"
#include "menu/menu.h"
#include "s_sound.h"
#include "v_video.h"

#include <cstddef>
#include <string>
#include <vector>

EXTERN_CVAR( Float, snd_menuvolume )

namespace zx
{

namespace
{

const char kLumpName[] = "FUABROWS";

// [Doruk-Aksoy] The tallest text and title fonts the menu's rows and boxes hold, in its 640x400 units.
const int kTextFontLimit = 12;
const int kTitleFontLimit = 20;
const int kListFontLimit = 24;

BrowserStyle g_Style = ComputeDefaultBrowserStyle( );
FFont *g_Font = NULL;
FFont *g_TitleFont = NULL;
FFont *g_ListFont = NULL;

// [Doruk-Aksoy] The colour names looked up once per load, since the menu asks for them on every string it draws.
EColorRange g_PartText[kSkinParts];
EColorRange g_InkText[kSkinInks];

// [Doruk-Aksoy] A font the lump names, dropped out loud when the menu's rows cannot hold it.
FFont *LoadFont( const std::string &name, int limit, FFont *shipped, const char *shippedName )
{
	FFont *font = LoadStyleFont( kLumpName, name, shippedName );
	if (( font == NULL ) || ComputeStyleFontFits( font->GetHeight( ), limit, shipped->GetHeight( )))
		return font;

	Printf( TEXTCOLOR_RED "%s: font '%s' is %d tall and the menu holds %d; using %s.\n", kLumpName, name.c_str( ),
		font->GetHeight( ), limit, shippedName );
	return NULL;
}

// [Doruk-Aksoy] Screen pixels to one of a picture's own, in a menu laid out 400 units tall.
double PictureScale( )
{
	return screen->GetHeight( ) / 400.0;
}

// [Doruk-Aksoy] A sound SNDINFO does not know becomes the shipped one, out loud.
void CheckSound( std::string &name, const std::string &shipped )
{
	if (( name == shipped ) || ( S_FindSound( name.c_str( )) != 0 ))
		return;

	Printf( TEXTCOLOR_RED "%s: no sound named '%s'; using '%s'.\n", kLumpName, name.c_str( ), shipped.c_str( ));
	name = shipped;
}

// [Doruk-Aksoy] The cursor MENUDEF gives the main menu, so a mod's own or another game's comes along.
FTexture *MainMenuCursor( )
{
	FMenuDescriptor **desc = MenuDescriptors.CheckKey( NAME_Mainmenu );
	if (( desc == NULL ) || (( *desc )->mType != MDESC_ListMenu ))
		return NULL;

	const FTextureID selector = static_cast<FListMenuDescriptor *>( *desc )->mSelector;
	return selector.isValid( ) ? TexMan( selector ) : NULL;
}

bool DrawPicture( const StylePicture *picture, int x, int y, int w, int h, float alpha, int clipTop, int clipBottom )
{
	FTexture *tex = ( picture != NULL ) ? FindStylePicture( picture->name ) : NULL;
	if ( tex == NULL )
		return false;

	const PictureRect dest = { x, y, w, h };
	DrawPictureDraws( tex, ComputePictureDraws( *picture, tex->GetScaledWidth( ), tex->GetScaledHeight( ), dest, PictureScale( ),
		clipTop, clipBottom ), alpha );
	return true;
}

} // namespace

void BrowserStyle_Load( )
{
	const BrowserStyle defaults = ComputeDefaultBrowserStyle( );
	BrowserStyle style = defaults;
	LoadStyleLumps( kLumpName, [&style]( const std::string &text, StyleLumpError &err ) {
		return ComputeApplyBrowserStyle( text, style, err );
	});

	for ( int i = 0; i < kSkinParts; ++i )
	{
		if ( ComputeSkinPartHasText( static_cast<SkinPart>( i )))
			CheckStyleColor( kLumpName, style.parts[i].text, defaults.parts[i].text );
		g_PartText[i] = FindStyleColor( style.parts[i].text );
	}
	for ( int i = 0; i < kSkinInks; ++i )
	{
		if ( !style.inks[i].empty( ))
			CheckStyleColor( kLumpName, style.inks[i], ComputeSkinInkColor( defaults, static_cast<SkinInk>( i )));
	}
	for ( int i = 0; i < kSkinInks; ++i )
		g_InkText[i] = FindStyleColor( ComputeSkinInkColor( style, static_cast<SkinInk>( i )));

	const std::vector<std::string *> pictures = ComputeSkinPictureNames( style );
	for ( size_t i = 0; i < pictures.size( ); ++i )
		CheckStylePicture( kLumpName, *pictures[i] );
	for ( int i = 0; i < kSkinSounds; ++i )
		CheckSound( style.sounds[i], defaults.sounds[i] );

	g_Font = LoadFont( style.font, kTextFontLimit, SmallFont, "SmallFont" );
	g_TitleFont = LoadFont( style.titleFont, kTitleFontLimit, BigFont, "BigFont" );
	g_ListFont = LoadFont( ComputeListFontName( style ), kListFontLimit, SmallFont, "the menu's own" );
	g_Style = style;
}

const SkinPartLook &GetSkinPart( SkinPart part )
{
	return g_Style.parts[static_cast<int>( part )];
}

const StyleTint &GetSkinTint( SkinTint tint )
{
	return g_Style.tints[static_cast<int>( tint )];
}

EColorRange SkinTextColor( SkinPart part )
{
	return g_PartText[static_cast<int>( part )];
}

EColorRange SkinTextColor( SkinInk ink )
{
	return g_InkText[static_cast<int>( ink )];
}

FFont *SkinFont( )
{
	return ( g_Font != NULL ) ? g_Font : SmallFont;
}

FFont *SkinTitleFont( )
{
	return ( g_TitleFont != NULL ) ? g_TitleFont : BigFont;
}

FFont *SkinListFont( )
{
	return ( g_ListFont != NULL ) ? g_ListFont : SkinFont( );
}

bool SkinHasListFont( )
{
	return g_ListFont != NULL;
}

BrowserLayout SkinLayout( )
{
	return g_Style.layout;
}

int SkinRowHeight( )
{
	return g_Style.rowHeight;
}

bool SkinPartHidden( SkinPart part )
{
	return ComputeSkinPartHidden( g_Style, part );
}

int SkinRadius( int radius )
{
	return ComputeStyledRadius( g_Style, radius );
}

void DrawSkinTint( SkinTint tint, int x, int y, int w, int h, float alpha, int clipTop, int clipBottom )
{
	if ( DrawPicture( ComputeSkinTintPicture( g_Style, tint ), x, y, w, h, alpha, clipTop, clipBottom ))
		return;

	const int top = (( clipTop >= 0 ) && ( clipTop > y )) ? clipTop : y;
	const int bottom = (( clipTop >= 0 ) && ( clipBottom < y + h )) ? clipBottom : y + h;
	if (( w <= 0 ) || ( bottom <= top ))
		return;

	const StyleTint &t = GetSkinTint( tint );
	screen->Dim( PalEntry( t.r, t.g, t.b ), t.a * alpha, x, top, w, bottom - top );
}

bool SkinTintHasPicture( SkinTint tint )
{
	return ComputeSkinTintPicture( g_Style, tint ) != NULL;
}

bool DrawSkinPartPicture( SkinPart part, int x, int y, int w, int h, float alpha, int clipTop, int clipBottom )
{
	return DrawPicture( ComputeSkinPartPicture( g_Style, part ), x, y, w, h, alpha, clipTop, clipBottom );
}

void DrawSkinBackdrop( )
{
	FTexture *tex = FindStylePicture( g_Style.backdrop );
	if ( tex == NULL )
		return;

	DrawPictureDraws( tex, ComputeBackdropDraws( g_Style.backdropFit, tex->GetScaledWidth( ), tex->GetScaledHeight( ),
		screen->GetWidth( ), screen->GetHeight( ), PictureScale( )));
}

FTexture *SkinTitlePicture( )
{
	return FindStylePicture( g_Style.title );
}

FTexture *SkinIconPicture( SkinIcon icon )
{
	return FindStylePicture( g_Style.icons[static_cast<int>( icon )] );
}

FTexture *SkinCursorPicture( )
{
	if ( ComputeSkinTakesMenuCursor( g_Style ))
		return MainMenuCursor( );

	const StylePicture *picture = ComputeSkinTintPicture( g_Style, SkinTint::Glow );
	return ( picture != NULL ) ? FindStylePicture( picture->name ) : NULL;
}

const char *SkinWords( SkinLabel label )
{
	const std::string &own = g_Style.labels[static_cast<int>( label )];
	const char *localized = ( own[0] == '$' ) ? GStrings[own.c_str( ) + 1] : NULL;
	return ( localized != NULL ) ? localized : own.c_str( );
}

void PlaySkinSound( SkinSound sound )
{
	S_Sound( CHAN_VOICE | CHAN_UI, g_Style.sounds[static_cast<int>( sound )].c_str( ), snd_menuvolume, ATTN_NONE );
}

} // namespace zx
