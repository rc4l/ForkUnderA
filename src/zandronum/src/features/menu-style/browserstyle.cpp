// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/menu-style/browserstyle.h"
#include "features/menu-style/menustyle.h"

#include "c_console.h"
#include "v_video.h"

namespace zx
{

namespace
{

const char kLumpName[] = "FUABROWS";

// [Doruk-Aksoy] The tallest text and title fonts the menu's rows and boxes hold, in its 640x400 units.
const int kTextFontLimit = 12;
const int kTitleFontLimit = 20;

BrowserStyle g_Style = ComputeDefaultBrowserStyle( );
FFont *g_Font = NULL;
FFont *g_TitleFont = NULL;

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

	g_Font = LoadFont( style.font, kTextFontLimit, SmallFont, "SmallFont" );
	g_TitleFont = LoadFont( style.titleFont, kTitleFontLimit, BigFont, "BigFont" );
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

int SkinRadius( int radius )
{
	return ComputeStyledRadius( g_Style, radius );
}

void DrawSkinTint( SkinTint tint, int x, int y, int w, int h, float alpha )
{
	const StyleTint &t = GetSkinTint( tint );
	screen->Dim( PalEntry( t.r, t.g, t.b ), t.a * alpha, x, y, w, h );
}

} // namespace zx
