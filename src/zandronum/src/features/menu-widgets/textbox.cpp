// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/menu-widgets/textbox.h"

#include "features/menu-widgets/computation/codedtext_compute.h"

#include "d_event.h"
#include "d_gui.h"
#include "zstring.h"
#include "i_input.h"
#include "menu/menu.h"
#include "v_font.h"
#include "v_video.h"

#include <algorithm>
#include <string>
#include <vector>

namespace zx
{

namespace
{

struct SystemClipboard : TextClipboard
{
	void Put( const std::string &text )
	{
		I_PutInClipboard( text.c_str( ));
	}

	std::string Get( )
	{
		return I_GetFromClipboard( false ).GetChars( );
	}
};

std::string ShownText( const TextBoxPlace &place, const TextInput &in )
{
	return place.masked ? std::string( in.text.size( ), '*' ) : in.text;
}

// [rc4l] Measured on what is drawn, since asterisks are not as wide as the characters behind them.
std::vector<int> EdgesOf( FFont *font, const std::string &text )
{
	std::vector<int> edges;
	for ( size_t i = 0; i <= text.size( ); ++i )
		edges.push_back( font->StringWidth( text.substr( 0, i ).c_str( )));
	return edges;
}

// [rc4l] The text in view with its colour codes in grey and the rest in the colours they give it, as FFont's text would be after them.
void DrawCodedText( const TextSurface &surface, const TextBoxPlace &place, const std::string &text, const std::vector<int> &edges, const TextBoxView &view )
{
	const int bold = ( place.color != 0 ) ? place.color - 1 : NumTextColors - 1;
	int color = place.color;
	for ( const TextRun &run : ComputeCodedRuns( text ))
	{
		if ( run.code && ( run.count > 2 ))
		{
			const BYTE *code = reinterpret_cast<const BYTE *>( text.c_str( )) + run.first + 2;
			const EColorRange given = V_ParseFontColor( code, place.color, bold );
			if ( given != CR_UNDEFINED )
				color = given;
		}

		const TextRun shown = ComputeShownRun( run, view.first, view.count );
		if ( shown.count > 0 )
			surface.Text( place.font, run.code ? CR_DARKGRAY : color, place.textX + edges[shown.first] - edges[view.first], place.textY,
				text.substr( shown.first, shown.count ).c_str( ));
	}
}

} // namespace

CleanTextSurface::CleanTextSurface( int left, int top, bool optionScale ) : mLeft( left ), mTop( top ),
	mScaleX( optionScale ? CleanXfac_1 : CleanXfac ), mScaleY( optionScale ? CleanYfac_1 : CleanYfac ), mOptionScale( optionScale )
{
}

void CleanTextSurface::Text( FFont *font, int color, int x, int y, const char *text ) const
{
	screen->DrawText( font, color, X( x ), Y( y ), text, mOptionScale ? DTA_CleanNoMove_1 : DTA_CleanNoMove, true, TAG_DONE );
}

void CleanTextSurface::Band( int x, int y, int w, int h ) const
{
	screen->Dim( PalEntry( 92, 92, 100 ), 1.f, x, y, w, h );
}

void CleanTextSurface::Caret( int x, int y, int w, int h ) const
{
	screen->Dim( PalEntry( 255, 255, 255 ), 1.f, x, y, w, h );
}

void DrawTextBox( const TextSurface &surface, const TextBoxPlace &place, const TextInput &in, TextBoxState &state, bool focused )
{
	const std::string text = ShownText( place, in );
	const std::vector<int> edges = EdgesOf( place.font, text );
	const TextBoxView view = ComputeTextBoxView( edges, in, state.first, place.room );
	state.first = view.first;
	state.entered = state.entered && focused;
	const TextBand band = ComputeTextBand( place.textY, place.font->GetHeight( ), place.y, place.h );

	if ( place.selection && ( view.selectionRight > view.selectionLeft ))
	{
		const int left = surface.X( place.textX + view.selectionLeft ), top = surface.Y( band.top );
		surface.Band( left, top, std::max( 1, surface.X( place.textX + view.selectionRight ) - left ),
			surface.Y( band.bottom ) - top );
	}

	if ( place.codes )
		DrawCodedText( surface, place, text, edges, view );
	else
		surface.Text( place.font, place.color, place.textX, place.textY, text.substr( view.first, view.count ).c_str( ));

	// [rc4l] Blinks, so an empty box with the keyboard is still visibly where typing goes.
	if ( focused && ((( DMenu::MenuTime / 16 ) % 2 ) == 0 ))
	{
		const int left = surface.X( place.textX + view.caret ), top = surface.Y( std::max( band.top, place.textY ));
		surface.Caret( left, top, std::max( 1, surface.X( place.textX + view.caret + 1 ) - left ),
			surface.Y( band.bottom ) - top );
	}
}

bool TextBoxMouse( const TextSurface &surface, const TextBoxPlace &place, TextInput &in, TextBoxState &state, PointerEvent event, int px, int py, bool shift )
{
	const bool bOver = ( px >= surface.X( place.x )) && ( px < surface.X( place.x + place.w )) &&
		( py >= surface.Y( place.y )) && ( py < surface.Y( place.y + place.h ));

	std::vector<int> edges = EdgesOf( place.font, ShownText( place, in ));
	for ( size_t i = 0; i < edges.size( ); ++i )
		edges[i] = surface.X( place.textX + edges[i] );

	return StepTextBoxMouse( in, state, event, bOver, ComputeTextCharAt( edges, state.first, px - surface.X( place.textX )),
		static_cast<int>( DMenu::MenuTime ), shift );
}

FieldKey EditTextEvent( TextInput &in, TextBoxState &state, const event_t *ev, const TextRules &rules )
{
	TextKey key;
	if ( ev->subtype == EV_GUI_Char )
		key.kind = TextKey::Kind::Char;
	else if ( ev->subtype == EV_GUI_KeyDown )
		key.kind = TextKey::Kind::Press;
	else if ( ev->subtype == EV_GUI_KeyRepeat )
		key.kind = TextKey::Kind::Repeat;
	key.code = ev->data1;
	key.ctrl = (( ev->data3 & ( GKM_CTRL | GKM_META )) != 0 );
	key.shift = (( ev->data3 & GKM_SHIFT ) != 0 );

	SystemClipboard clipboard;
	const FieldKey did = EditText( in, state.history, key, rules, clipboard );
	state.entered = state.entered || ( did == FieldKey::Handled );
	return did;
}

PointerEvent PointerEventOf( int type )
{
	if ( type == DMenu::MOUSE_Click )
		return PointerEvent::Press;
	if ( type == DMenu::MOUSE_Release )
		return PointerEvent::Release;
	return PointerEvent::Move;
}

} // namespace zx
