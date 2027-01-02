// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/controls-search/controlsmenu.h"

#include "features/controls-search/computation/controlfilter_compute.h"
#include "features/controls-search/computation/menusearch_compute.h"

#include "menu/menu.h"
#include "c_dispatch.h"
#include "w_wad.h"
#include "sc_man.h"
#include "v_font.h"
#include "g_level.h"
#include "d_player.h"
#include "v_video.h"
#include "gi.h"
#include "i_system.h"
#include "c_bind.h"
#include "v_palette.h"
#include "d_event.h"
#include "d_gui.h"
#include "gstrings.h"
#include "menu/optionmenuitems.h"
#include "features/global-header/zx_globalheader.h"
#include "features/menu-widgets/menupicture.h"
#include "features/menu-widgets/textbox.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace
{

const int kMaxSearchLength = 32;

// [rc4l] Room between the search box and the rows above and below it, in clean pixels.
const int kSearchGap = 3;

// [Doruk-Aksoy] A string as drawn: a `$NAME` one is looked up in the string table first.
std::string Resolved( const char *text )
{
	if ( text == NULL )
		return std::string( );
	if ( *text == '$' )
		text = GStrings( text + 1 );
	return ( text != NULL ) ? std::string( text ) : std::string( );
}

// [Doruk-Aksoy] How the filter sees a menu row: anything selectable by label and action (a binding's action is its command), untitled blanks as spacers, other text as section titles.
zx::ControlRow RowOf( FOptionMenuItem *item )
{
	const std::string label = Resolved( item->GetLabel( ));

	if ( item->Selectable( ))
		return zx::ControlRow( zx::ControlRowKind::Item, label, item->GetAction( NULL ).GetChars( ));

	const bool bBlank = ( label.find_first_not_of( " 	" ) == std::string::npos );
	return zx::ControlRow( bBlank ? zx::ControlRowKind::Spacer : zx::ControlRowKind::Heading, label );
}

// [Doruk-Aksoy] A menu's title as drawn, or its name when it has none.
std::string TitleOf( FOptionMenuDescriptor *desc )
{
	const std::string title = Resolved( desc->mTitle.GetChars( ));
	return title.empty( ) ? std::string( desc->mMenuName.GetChars( )) : title;
}

// [rc4l] Small print, about half the size of the option menus' text.
int SmallScale( )
{
	return ( CleanXfac_1 + 1 ) / 2;
}

void DrawSmall( int color, int x, int y, const char *text )
{
	const int s = SmallScale( );
	screen->DrawText( SmallFont, color, x / s, y / s, text, DTA_VirtualWidth, screen->GetWidth( ) / s,
		DTA_VirtualHeight, screen->GetHeight( ) / s, DTA_KeepRatio, true, TAG_DONE );
}

void DrawMenuText( int color, int x, int y, const char *text )
{
	screen->DrawText( SmallFont, color, x, y, text, DTA_CleanNoMove_1, true, TAG_DONE );
}

zx::SearchSpan SpanOf( int indent )
{
	return zx::ComputeSearchSpan( indent, indent + CURSORSPACE, screen->GetWidth( ), CleanXfac_1 );
}

} // namespace

//*****************************************************************************
//
// [rc4l] The search row: one box across the menu with what is typed, how many rows match and a cross that empties it.
class FOptionMenuItemControlSearch : public FOptionMenuItem
{
public:
	zx::TextInput mInput;
	zx::TextBoxState mBox;
	std::string mRest;		// [rc4l] What Tab adds.
	int mMatches;

	FOptionMenuItemControlSearch( ) : FOptionMenuItem( "Search", NAME_None ), mMatches( -1 ), mPlace( SmallFont, CR_WHITE ), mTextX( 0 ), mTextY( 0 ), mClearX( 0 ), mRight( 0 ) { }

	const char *Query( ) const
	{
		return mInput.text.c_str( );
	}

	bool Typed( ) const
	{
		return !mInput.text.empty( );
	}

	// [rc4l] Only where the letters it adds would go.
	const char *Completion( ) const
	{
		return (( mInput.caret == mInput.text.size( )) && !zx::HasSelection( mInput )) ? mRest.c_str( ) : "";
	}

	int Draw( FOptionMenuDescriptor *desc, int y, int indent, bool selected )
	{
		const int s = CleanXfac_1, top = y + ( OptionSettings.mLinespacing - 8 ) * CleanYfac_1;
		const zx::SearchSpan span = SpanOf( indent );
		const bool none = Typed( ) && ( mMatches == 0 ), focused = selected && !zx::GlobalHeader_HasFocus( );

		zx::DrawMenuBox( none ? zx::MenuBoxLook::Wrong : focused ? zx::MenuBoxLook::Typing : zx::MenuBoxLook::Chosen, span.left, top, span.right - span.left );
		zx::DrawMenuPicture( "fua_find", span.left + 4 * s, top, s );

		FString count;
		count.Format( "%d", mMatches );
		const int countWidth = SmallFont->StringWidth( count );
		mTextX = span.left + 15 * s;
		mTextY = top;
		mRight = span.right;
		mClearX = span.right - 13 * s;
		mPlace = zx::MenuBoxPlace(( span.right - span.left ) / s );
		mPlace.x = -15;
		mPlace.room = ( span.right - mTextX ) / s - 20 - countWidth;
		mPlace.selection = focused;

		if ( !Typed( ))
		{
			DrawMenuText( CR_DARKGRAY, mTextX + 3 * s, top, "Search" );
		}
		else
		{
			zx::DrawMenuPicture( "fua_clr", span.right - 10 * s, top + s, s );
			DrawMenuText( none ? CR_RED : CR_DARKGRAY, span.right - ( 15 + countWidth ) * s, top, count );
			if ( focused )
				DrawCompletion( top );
		}
		zx::DrawTextBox( Surface( ), mPlace, mInput, mBox, focused );
		return -1;
	}

	// [rc4l] One mouse event at a pixel; true when it was the box's.
	bool Mouse( int type, int x, int y )
	{
		if ( Typed( ) && !mBox.dragging && ( x >= mClearX ) && ( x < mRight ) && ( y >= mTextY - CleanYfac_1 ) && ( y < mTextY + 8 * CleanYfac_1 ))
		{
			if ( type == DMenu::MOUSE_Release )
				Empty( );
			return true;
		}
		return zx::TextBoxMouse( Surface( ), mPlace, mInput, mBox, zx::PointerEventOf( type ), x, y, false );
	}

	// [rc4l] One edit, so undo brings the search back.
	void Empty( )
	{
		Replace( zx::TextInput( ));
	}

	void Complete( )
	{
		Replace( zx::InsertText( mInput, Completion( ), kMaxSearchLength, false ));
	}

	bool Selectable( )
	{
		return true;
	}

	// [rc4l] A press in the box is the box's own, and one let go over it is nothing.
	bool MouseEvent( int type, int x, int y )
	{
		return true;
	}

private:
	zx::TextBoxPlace mPlace;
	int mTextX, mTextY, mClearX, mRight;

	zx::CleanTextSurface Surface( ) const
	{
		return zx::CleanTextSurface( mTextX, mTextY, true );
	}

	void Replace( const zx::TextInput &next )
	{
		zx::EndTextRun( mBox.history );
		zx::RecordTextEdit( mBox.history, mInput, next, false );
		mInput = next;
	}

	// [rc4l] The letters Tab adds and the key beside them, where there is room for both.
	void DrawCompletion( int top )
	{
		const int s = CleanXfac_1, at = SmallFont->StringWidth( Query( )), letters = SmallFont->StringWidth( Completion( ));
		const int key = SmallFont->StringWidth( "Tab" ) * SmallScale( ) + 4 * s;
		if (( letters == 0 ) || (( at + letters + 5 ) * s + key > mPlace.room * s ))
			return;

		DrawMenuText( CR_DARKGRAY, mTextX + at * s, top, Completion( ));
		// [rc4l] The key stands clear of the box's frame where a pixel is small enough to leave a gap.
		const int x = mTextX + ( at + letters + 5 ) * s, rimWidth = std::max( 1, s / 2 ), y = top + s / 2, h = ( mPlace.h - 2 ) * s - 2 * ( s / 2 );
		const PalEntry rim( 112, 112, 120 ), face( 44, 44, 50 );
		screen->Dim( rim, 1.f, x, y, key, h );
		screen->Dim( face, 1.f, x + rimWidth, y + rimWidth, key - 2 * rimWidth, h - 2 * rimWidth );
		int width;
		FTexture *letter = SmallFont->GetChar( 'T', &width );
		const int letterHeight = ( letter != NULL ) ? letter->GetScaledHeight( ) : SmallFont->GetHeight( );
		DrawSmall( CR_GRAY, x + 2 * s, y + ( h - letterHeight * SmallScale( )) / 2, "Tab" );
	}
};

//*****************************************************************************
//
// [rc4l] A heading among the results: a menu's name with a line under it, or a section inside that menu.
class FOptionMenuItemSearchHeading : public FOptionMenuItem
{
	bool mSection;

public:
	FOptionMenuItemSearchHeading( const char *label, bool bSection ) : FOptionMenuItem( label, NAME_None ), mSection( bSection ) { }

	int Draw( FOptionMenuDescriptor *desc, int y, int indent, bool selected )
	{
		const int s = CleanXfac_1, x = SpanOf( indent ).left + ( mSection ? 6 * s : 0 );
		DrawMenuText( OptionSettings.mFontColorHeader, x, y, mLabel );
		if ( !mSection )
			screen->Dim( zx::MenuShade( OptionSettings.mFontColorHeader, 1., 0. ), 1.f, x, y + 8 * s, ( SmallFont->StringWidth( mLabel ) - 1 ) * s, s );
		return -1;
	}

	bool Selectable( )
	{
		return false;
	}
};

//*****************************************************************************
//
// [Doruk-Aksoy] Runs a private copy of a menu's descriptor whose rows are the menu's fixed top, the search row, and what the search keeps: its own rows, or with SearchesAllMenus every option menu it leads to.
class DFUAControlsMenu : public DOptionMenu
{
	DECLARE_CLASS( DFUAControlsMenu, DOptionMenu )

	FOptionMenuDescriptor *mOriginal;
	FOptionMenuDescriptor mFiltered;
	FOptionMenuItemControlSearch *mSearch;
	std::vector<FOptionMenuItemSearchHeading *> mHeadings;
	std::map<FOptionMenuItem *, int> mRowWidths;

	// [rc4l] What goes with each row of the copy: the room above it, and the command it was found by where only that matched.
	struct RowExtra
	{
		int gap;
		std::string command;
	};
	std::vector<RowExtra> mExtras;
	int mGapBelow;
	int mSearchIndex;
	int mFirstBelow;		// [rc4l] The original's first row under the search row.
	bool mStale;
	std::string mSearched;

public:
	DFUAControlsMenu( ) : mOriginal( NULL ), mSearch( NULL ), mGapBelow( 0 ), mSearchIndex( 0 ), mFirstBelow( 0 ), mStale( false ) { }

	~DFUAControlsMenu( )
	{
		// [Doruk-Aksoy] The rows belong to the shared descriptors, so the copy lets go of them before its array would delete them.
		mFiltered.mItems.Clear( );
		delete mSearch;
		for ( size_t i = 0; i < mHeadings.size( ); ++i )
			delete mHeadings[i];
	}

	void Init( DMenu *parent = NULL, FOptionMenuDescriptor *desc = NULL )
	{
		Super::Init( parent, desc );
		if ( desc == NULL )
			return;

		mOriginal = desc;
		mFiltered.mMenuName = desc->mMenuName;
		mFiltered.mNetgameMessage = desc->mNetgameMessage;
		mFiltered.mType = desc->mType;
		mFiltered.mClass = desc->mClass;
		mFiltered.mTitle = desc->mTitle;
		mFiltered.mPosition = desc->mPosition;
		mFiltered.mIndent = desc->mIndent;
		mFiltered.mDontDim = desc->mDontDim;
		mFiltered.mNetgameOnly = desc->mNetgameOnly;
		mFiltered.mRequiresRCON = desc->mRequiresRCON;
		mFiltered.mDrawTop = desc->mDrawTop;

		mSearch = new FOptionMenuItemControlSearch( );
		mFirstBelow = std::min( std::max( desc->mScrollTop, 0 ), static_cast<int>( desc->mItems.Size( )));
		// [rc4l] A blank row above the search box gives way to the box's own room.
		mSearchIndex = mFirstBelow;
		if (( mSearchIndex > 0 ) && ( RowOf( desc->mItems[mSearchIndex - 1] ).kind == zx::ControlRowKind::Spacer ))
			--mSearchIndex;
		mFiltered.mScrollTop = mSearchIndex + 1;
		mFiltered.mSelectedItem = -1;
		mFiltered.mScrollPos = 0;

		mDesc = &mFiltered;
		Rebuild( false );
	}

	// [rc4l] The box takes the keys as they are, held ones and Ctrl included.
	bool TranslateKeyboardEvents( )
	{
		return !OnSearch( ) || zx::GlobalHeader_HasFocus( );
	}

	bool Responder( event_t *ev )
	{
		Refresh( );
		const bool bTyped = ( ev->type == EV_GUI_Event ) && ( ev->subtype == EV_GUI_Char );
		if ( bTyped && zx::GlobalHeader_HasFocus( ))
			zx::GlobalHeader_ReleaseFocus( );
		if (( mOriginal == NULL ) || ( ev->type != EV_GUI_Event ) || zx::GlobalHeader_HasFocus( ))
			return Super::Responder( ev );

		const bool bKey = ( ev->subtype == EV_GUI_KeyDown ) || ( ev->subtype == EV_GUI_KeyRepeat );
		if ( OnSearch( ))
		{
			// [rc4l] A key that moved here was latched as the menu's, and its release comes untranslated.
			if ( ev->subtype == EV_GUI_KeyUp )
				M_ReleaseMenuButtons( );

			if ( bKey && ( ev->data1 == GK_TAB ))
			{
				mSearch->Complete( );
				Edited( );
				return true;
			}
			if ( bKey && (( ev->data1 == GK_PGUP ) || ( ev->data1 == GK_PGDN )))
				return PressKey( ev, ( ev->data1 == GK_PGUP ) ? MKEY_PageUp : MKEY_PageDown );
		}
		else
		{
			// [rc4l] Typing or pasting anywhere in the menu goes on with the search.
			const bool bPaste = bKey && (( ev->data3 & ( GKM_CTRL | GKM_META )) != 0 ) && (( ev->data1 | 32 ) == 'v' );
			if ( !bTyped && !bPaste )
				return Super::Responder( ev );
			mFiltered.mSelectedItem = mSearchIndex;
			mSearch->mInput = zx::CaretEnd( mSearch->mInput, false );
		}

		switch ( zx::EditTextEvent( mSearch->mInput, mSearch->mBox, ev, zx::TextRules( kMaxSearchLength )))
		{
		case zx::FieldKey::Up:		return PressKey( ev, MKEY_Up );
		case zx::FieldKey::Down:	return PressKey( ev, MKEY_Down );
		case zx::FieldKey::Enter:	return PressKey( ev, MKEY_Enter );
		case zx::FieldKey::Escape:	return PressKey( ev, MKEY_Back );
		case zx::FieldKey::Handled:
			Edited( );
			return true;
		default:
			return Super::Responder( ev );
		}
	}

	bool MenuEvent( int mkey, bool fromcontroller )
	{
		Refresh( );

		if ( OnSearch( ) && ( mkey == MKEY_Clear ))
		{
			mSearch->mInput = zx::Backspace( mSearch->mInput );
			Edited( );
			return true;
		}

		// [Doruk-Aksoy] Escape on a non-empty search empties it first, as search boxes do, and leaves on the next press.
		if ( OnSearch( ) && ( mkey == MKEY_Back ) && mSearch->Typed( ))
		{
			mSearch->Empty( );
			Edited( );
			return true;
		}

		if ( OnSearch( ) && ( mkey == MKEY_Enter ))
			return Super::MenuEvent( MKEY_Down, fromcontroller );

		const bool bMoves = ( mkey == MKEY_Up ) || ( mkey == MKEY_Down ) || ( mkey == MKEY_PageUp ) || ( mkey == MKEY_PageDown );
		return Passed( Super::MenuEvent( mkey, fromcontroller ), !bMoves );
	}

	bool MouseEvent( int type, int x, int y )
	{
		Refresh( );
		if (( mSearch != NULL ) && CheckFocus( NULL ) && mSearch->Mouse( type, x, y ))
		{
			mFiltered.mSelectedItem = mSearchIndex;
			Edited( );
			return true;
		}
		return Passed( Super::MouseEvent( type, x, y ), type != MOUSE_Move );
	}

	void Ticker( )
	{
		Refresh( );
		Super::Ticker( );
	}

	void Drawer( )
	{
		Refresh( );
		Super::Drawer( );

		if (( mSearch != NULL ) && Searching( ) && ( mSearch->mMatches == 0 ))
		{
			const char *const none = "Nothing found";
			DrawMenuText( CR_GRAY, ( screen->GetWidth( ) - SmallFont->StringWidth( none ) * CleanXfac_1 ) / 2,
				FixedRowTop( mSearchIndex + 1 ) + 6 * CleanYfac_1, none );
		}
	}

protected:
	int RowGap( int row )
	{
		return ( row < static_cast<int>( mExtras.size( ))) ? mExtras[row].gap : 0;
	}

	int HeadGap( )
	{
		return kSearchGap;
	}

	void DrawRow( int row, int y, int indent )
	{
		Super::DrawRow( row, y, indent );
		if (( row >= static_cast<int>( mExtras.size( ))) || mExtras[row].command.empty( ))
			return;

		// [rc4l] Beside the scroll bar, and only clear of a slider and its number.
		const char *const command = mExtras[row].command.c_str( );
		const int x = screen->GetWidth( ) - 13 * CleanXfac_1 - SmallFont->StringWidth( command ) * SmallScale( );
		if ( x > RowIndent( mFiltered.mItems[row], indent ) + CURSORSPACE + 139 * CleanXfac_1 )
			DrawSmall( CR_GRAY, x, y + SmallFont->GetHeight( ) * ( CleanYfac_1 - SmallScale( )) / 2, command );
	}

	virtual bool SearchesAllMenus( ) const
	{
		return false;
	}

	// [Doruk-Aksoy] Rows end at this menu's own column, a found row too long for it as far right as it needs, so nothing slides as the results change.
	int RowIndent( FOptionMenuItem *item, int indent )
	{
		std::map<FOptionMenuItem *, int>::const_iterator found = mRowWidths.find( item );
		if ( found == mRowWidths.end( ))
			return indent;
		return zx::ComputeMenuSearchRowIndent( indent, found->second, screen->GetWidth( ), CleanWidth_1, CleanXfac_1 );
	}

private:
	bool OnSearch( ) const
	{
		return ( mOriginal != NULL ) && ( mFiltered.mSelectedItem == mSearchIndex );
	}

	bool Searching( ) const
	{
		return mSearch->mInput.text.find_first_not_of( " \t" ) != std::string::npos;
	}

	bool ShowsOtherMenus( ) const
	{
		return SearchesAllMenus( ) && ( mSearch != NULL ) && Searching( );
	}

	// [rc4l] A held key repeats from its first press, as anywhere else in the menus.
	bool PressKey( event_t *ev, int mkey )
	{
		if ( ev->subtype == EV_GUI_KeyDown )
			M_PressMenuKey( mkey, ev->data1, false );
		return true;
	}

	// [rc4l] Searches again when the text is no longer what was searched for.
	void Edited( )
	{
		if ( mSearched != mSearch->mInput.text )
			Rebuild( true );
	}

	// [Doruk-Aksoy] Rows of other menus may be remade by what a row just did (a menu it opened rebuilding on open), so they are gathered again before they are next used.
	bool Passed( bool result, bool bActed )
	{
		if ( bActed && ShowsOtherMenus( ))
			mStale = true;
		return result;
	}

	void Refresh( )
	{
		if ( mStale && ( DMenu::CurrentMenu == this ))
		{
			mStale = false;
			Rebuild( false );
		}
	}

	// [Doruk-Aksoy] Refills the copy; typing puts the cursor back on the search row at the top.
	void Rebuild( bool bTyped )
	{
		TArray<FOptionMenuItem *> &all = mOriginal->mItems;
		std::vector<FOptionMenuItemSearchHeading *> oldHeadings;
		oldHeadings.swap( mHeadings );

		mSearched = mSearch->mInput.text;
		mFiltered.mItems.Clear( );
		mRowWidths.clear( );
		mExtras.clear( );
		mGapBelow = 0;
		for ( int i = 0; i < mSearchIndex; ++i )
			Add( all[i] );
		Add( mSearch, ( mSearchIndex > 0 ) ? kSearchGap : 0 );
		mFiltered.mIndent = mOriginal->mIndent;

		std::vector<zx::ControlRow> found;
		if ( ShowsOtherMenus( ))
			FillFromAllMenus( found );
		else
			FillFromOwnRows( found );
		mSearch->mMatches = static_cast<int>( found.size( ));
		mSearch->mRest = Searching( ) ? zx::ComputeSearchCompletion( found, mSearched ) : std::string( );

		for ( size_t i = 0; i < oldHeadings.size( ); ++i )
			delete oldHeadings[i];

		if ( bTyped || ( mFiltered.mSelectedItem < 0 ) || ( mFiltered.mSelectedItem >= static_cast<int>( mFiltered.mItems.Size( ))))
		{
			mFiltered.mSelectedItem = mSearchIndex;
			ScrollToTop( );
		}
	}

	void Add( FOptionMenuItem *item, int gap = 0, int gapBelow = 0, const std::string &command = std::string( ))
	{
		mFiltered.mItems.Push( item );
		RowExtra extra;
		extra.gap = mGapBelow + gap;
		extra.command = command;
		mExtras.push_back( extra );
		mGapBelow = gapBelow;
	}

	// [rc4l] A menu's name stands apart from what is above it, a section only from the rows of the one before.
	void AddHeading( const std::string &label, bool bSection )
	{
		mHeadings.push_back( new FOptionMenuItemSearchHeading( label.c_str( ), bSection ));
		const bool bFirst = ( static_cast<int>( mFiltered.mItems.Size( )) == mSearchIndex + 1 );
		const bool bAfterRow = !bFirst && mFiltered.mItems[mFiltered.mItems.Size( ) - 1]->Selectable( );
		if ( bSection )
			Add( mHeadings.back( ), bAfterRow ? 3 : 0, 1 );
		else
			Add( mHeadings.back( ), bFirst ? 0 : 8, 3 );
	}

	// [rc4l] One row the search keeps, counted in `found` when it can be chosen; a setting that is greyed out is still drawn as itself.
	void AddFound( FOptionMenuItem *item, const zx::ControlRow &row, bool bSections, std::vector<zx::ControlRow> &found )
	{
		if ( row.kind == zx::ControlRowKind::Spacer )
			return;
		if (( row.kind == zx::ControlRowKind::Heading ) && ( item->GetAction( NULL ) == NAME_None ))
		{
			AddHeading( row.label, bSections );
			return;
		}

		Add( item, 0, 0, zx::ComputeFoundByCommand( row, mSearched ) ? row.command : std::string( ));
		if ( row.kind == zx::ControlRowKind::Item )
			found.push_back( row );
	}

	// [Doruk-Aksoy] The menu's own rows below the search row that the filter keeps; the items among them go to `found`.
	void FillFromOwnRows( std::vector<zx::ControlRow> &found )
	{
		TArray<FOptionMenuItem *> &all = mOriginal->mItems;
		std::vector<zx::ControlRow> rows;
		for ( unsigned i = mFirstBelow; i < all.Size( ); ++i )
			rows.push_back( RowOf( all[i] ));

		const std::vector<int> kept = zx::ComputeControlFilter( rows, mSearch->Query( ));
		for ( size_t i = 0; i < kept.size( ); ++i )
		{
			if ( Searching( ))
				AddFound( all[mFirstBelow + kept[i]], rows[kept[i]], false, found );
			else
				Add( all[mFirstBelow + kept[i]] );
		}
	}

	// [Doruk-Aksoy] The rows of every option menu this one leads to that the search keeps, under their menus' titles; the items among them go to `found`.
	void FillFromAllMenus( std::vector<zx::ControlRow> &found )
	{
		std::vector<FOptionMenuDescriptor *> descs( 1, mOriginal );
		MenuDescriptorList::Iterator it( MenuDescriptors );
		MenuDescriptorList::Pair *pair;
		while ( it.NextPair( pair ))
		{
			if (( pair->Value == NULL ) || ( pair->Value == mOriginal ) || ( pair->Value->mType != MDESC_OptionsMenu ))
				continue;
			FOptionMenuDescriptor *od = static_cast<FOptionMenuDescriptor *>( pair->Value );
			const std::string cls = ( od->mClass != NULL ) ? od->mClass->TypeName.GetChars( ) : "";
			if ( zx::ComputeMenuSearchable( cls, od->mNetgameOnly, od->mRequiresRCON, od->mMenuName.GetChars( )))
				descs.push_back( od );
		}

		std::map<int, int> byName;
		for ( size_t i = 0; i < descs.size( ); ++i )
			byName[descs[i]->mMenuName.GetIndex( )] = static_cast<int>( i );

		std::vector<std::vector<int>> links( descs.size( ));
		for ( size_t i = 0; i < descs.size( ); ++i )
		{
			for ( unsigned j = 0; j < descs[i]->mItems.Size( ); ++j )
			{
				FOptionMenuItem *item = descs[i]->mItems[j];
				if ( !item->Selectable( ))
					continue;
				std::map<int, int>::const_iterator to = byName.find( item->GetAction( NULL ).GetIndex( ));
				if ( to != byName.end( ))
					links[i].push_back( to->second );
			}
		}

		const std::vector<int> order = zx::ComputeMenuWalk( links, 0 );
		std::vector<zx::SearchMenu> menus( order.size( ));
		for ( size_t m = 0; m < order.size( ); ++m )
		{
			FOptionMenuDescriptor *od = descs[order[m]];
			menus[m].title = TitleOf( od );
			for ( unsigned j = 0; j < od->mItems.Size( ); ++j )
				menus[m].rows.push_back( RowOf( od->mItems[j] ));
		}

		const std::vector<zx::MenuHit> hits = zx::ComputeMenuSearch( menus, mSearch->Query( ));
		for ( size_t i = 0; i < hits.size( ); ++i )
		{
			FOptionMenuDescriptor *od = descs[order[hits[i].menu]];
			if ( hits[i].kind == zx::MenuHitKind::Title )
				AddHeading( menus[hits[i].menu].title, false );
			else if ( hits[i].kind == zx::MenuHitKind::Row )
			{
				mRowWidths[od->mItems[hits[i].row]] = od->mItems[hits[i].row]->GetIndent( ) + 4;
				AddFound( od->mItems[hits[i].row], menus[hits[i].menu].rows[hits[i].row], true, found );
			}
		}
	}
};

IMPLEMENT_CLASS( DFUAControlsMenu )

//*****************************************************************************
//
// [Doruk-Aksoy] The Options menu's search, which finds rows in every option menu the Options menu leads to.
class DFUAOptionsSearchMenu : public DFUAControlsMenu
{
	DECLARE_CLASS( DFUAOptionsSearchMenu, DFUAControlsMenu )

protected:
	bool SearchesAllMenus( ) const
	{
		return true;
	}
};

IMPLEMENT_CLASS( DFUAOptionsSearchMenu )

namespace zx
{

void ControlsSearch_Install( FOptionMenuDescriptor *desc )
{
	if (( desc != NULL ) && ( desc->mClass == NULL ))
		desc->mClass = RUNTIME_CLASS( DFUAControlsMenu );
}

void OptionsSearch_Install( )
{
	MenuDescriptorList::Iterator it( MenuDescriptors );
	MenuDescriptorList::Pair *pair;
	while ( it.NextPair( pair ))
	{
		// [rc4l] Only once every MENUDEF is read, as a menu with a class can't be redefined by one without.
		if (( pair->Value == NULL ) || ( pair->Value->mType != MDESC_OptionsMenu ) || ( pair->Value->mClass != NULL ) || ( pair->Value->mMenuName == NAME_CustomizeControls ))
			continue;
		if (( pair->Value->mMenuName == FName( "OptionsMenu" )) || static_cast<FOptionMenuDescriptor *>( pair->Value )->mHasSearch )
			pair->Value->mClass = RUNTIME_CLASS( DFUAOptionsSearchMenu );
	}
}

} // namespace zx
