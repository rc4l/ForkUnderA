// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/menu-style/menustyle.h"

#include "c_console.h"
#include "v_video.h"
#include "w_wad.h"

namespace zx
{

namespace
{

MenuPanelLook g_PanelLook = ComputeDefaultMenuPanelLook( );

} // namespace

void LoadStyleLumps( const char *lumpName, const std::function<bool( const std::string &, StyleLumpError & )> &apply )
{
	int lastLump = 0;
	int lump;
	while (( lump = Wads.FindLump( lumpName, &lastLump )) != -1 )
	{
		FMemLump data = Wads.ReadLump( lump );
		const char *mem = static_cast<const char *>( data.GetMem( ));
		const std::string text = ( mem != NULL ) ? std::string( mem, Wads.LumpLength( lump )) : std::string( );

		StyleLumpError err;
		if ( !apply( text, err ))
		{
			Printf( TEXTCOLOR_RED "%s, line %d: %s; this %s is ignored.\n",
				Wads.GetLumpFullPath( lump ).GetChars( ), err.line, err.message.c_str( ), lumpName );
		}
	}
}

EColorRange FindStyleColor( const std::string &name )
{
	return V_FindFontColor( FName( name.c_str( )));
}

void CheckStyleColor( const char *lumpName, std::string &name, const std::string &fallback )
{
	if (( FindStyleColor( name ) != CR_UNTRANSLATED ) || ( stricmp( name.c_str( ), "Untranslated" ) == 0 ))
		return;

	Printf( TEXTCOLOR_RED "%s: no text colour named '%s'; using '%s'.\n", lumpName, name.c_str( ), fallback.c_str( ));
	name = fallback;
}

FFont *LoadStyleFont( const char *lumpName, const std::string &name, const char *shipped )
{
	if ( name.empty( ))
		return NULL;

	FFont *font = V_GetFont( name.c_str( ));
	if ( font == NULL )
		Printf( TEXTCOLOR_RED "%s: no font named '%s'; using %s.\n", lumpName, name.c_str( ), shipped );
	return font;
}

void DrawRoundedGradient( int x, int y, int w, int h, int radius, const PanelColor &top, const PanelColor &bottom,
	int clipTop, int clipBottom )
{
	for ( int row = 0; row < h; ++row )
	{
		if (( clipTop >= 0 ) && (( y + row < clipTop ) || ( y + row >= clipBottom )))
			continue;

		const int inset = ComputeRoundedInset( row, h, radius );
		const int rowW = w - 2 * inset;
		if ( rowW <= 0 )
			continue;

		const PanelColor c = ComputePanelGradient( row, h, top, bottom );
		screen->Dim( PalEntry( c.r, c.g, c.b ), c.a / 255.f, x + inset, y + row, rowW, 1 );
	}
}

const MenuPanelLook &GetMenuPanelLook( )
{
	return g_PanelLook;
}

void SetMenuPanelLook( const MenuPanelLook &look )
{
	g_PanelLook = look;
}

} // namespace zx
