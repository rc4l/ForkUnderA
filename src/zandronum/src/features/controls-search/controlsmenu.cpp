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

#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace
{

const int kMaxSearchLength = 32;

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

} // namespace

//*****************************************************************************
//
// [Doruk-Aksoy] The search row: its label on the left, the typed text or a hint on the right, and how many rows match.
class FOptionMenuItemControlSearch : public FOptionMenuItem
{
public:
	FString mText;
	int mMatches;

	FOptionMenuItemControlSearch( ) : FOptionMenuItem( "Search", NAME_None ), mMatches( -1 ) { }

	int Draw( FOptionMenuDescriptor *desc, int y, int indent, bool selected )
	{
		drawLabel( indent, y, selected ? OptionSettings.mFontColorSelection : OptionSettings.mFontColor );

		const int textY = y + ( OptionSettings.mLinespacing - 8 ) * CleanYfac_1;
		int x = indent + CURSORSPACE;

		if ( mText.IsEmpty( ) && !selected )
		{
			screen->DrawText( SmallFont, CR_DARKGRAY, x, textY, "type to filter, * and ? match anything",
				DTA_CleanNoMove_1, true, TAG_DONE );
			return indent;
		}

		FString shown = mText;
		if ( selected && (( DMenu::MenuTime % 8 ) < 6 ))
			shown += "_";
		screen->DrawText( SmallFont, OptionSettings.mFontColorValue, x, textY, shown, DTA_CleanNoMove_1, true, TAG_DONE );

		if ( mText.IsNotEmpty( ) && ( mMatches >= 0 ))
		{
			FString count;
			count.Format( "  %d found", mMatches );
			x += ( SmallFont->StringWidth( mText ) + SmallFont->StringWidth( "_" )) * CleanXfac_1;
			screen->DrawText( SmallFont, ( mMatches > 0 ) ? CR_DARKGRAY : CR_RED, x, textY, count,
				DTA_CleanNoMove_1, true, TAG_DONE );
		}
		return indent;
	}

	bool Selectable( )
	{
		return true;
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
	FOptionMenuItemStaticText *mGap;
	std::vector<FOptionMenuItemStaticText *> mTitles;
	std::map<FOptionMenuItem *, int> mRowMenuIndents;
	int mSearchIndex;
	bool mStale;

public:
	DFUAControlsMenu( ) : mOriginal( NULL ), mSearch( NULL ), mGap( NULL ), mSearchIndex( 0 ), mStale( false ) { }

	~DFUAControlsMenu( )
	{
		// [Doruk-Aksoy] The rows belong to the shared descriptors, so the copy lets go of them before its array would delete them.
		mFiltered.mItems.Clear( );
		delete mSearch;
		delete mGap;
		for ( size_t i = 0; i < mTitles.size( ); ++i )
			delete mTitles[i];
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
		mGap = new FOptionMenuItemStaticText( " ", false );
		mSearchIndex = std::min( std::max( desc->mScrollTop, 0 ), static_cast<int>( desc->mItems.Size( )));
		mFiltered.mScrollTop = mSearchIndex + 2;
		mFiltered.mSelectedItem = -1;
		mFiltered.mScrollPos = 0;

		mDesc = &mFiltered;
		Rebuild( false );
	}

	bool Responder( event_t *ev )
	{
		Refresh( );
		if (( mOriginal != NULL ) && ( ev->type == EV_GUI_Event ) && ( ev->subtype == EV_GUI_Char ))
		{
			const int ch = ev->data1;
			if (( ch >= ' ' ) && ( ch < 127 ) && ( static_cast<int>( mSearch->mText.Len( )) < kMaxSearchLength ))
			{
				mSearch->mText += static_cast<char>( ch );
				Rebuild( true );
			}
			return true;
		}
		return Passed( Super::Responder( ev ));
	}

	bool MenuEvent( int mkey, bool fromcontroller )
	{
		Refresh( );
		const bool bOnSearch = ( mOriginal != NULL ) && ( mFiltered.mSelectedItem == mSearchIndex );

		if ( bOnSearch && ( mkey == MKEY_Clear ))
		{
			if ( mSearch->mText.IsNotEmpty( ))
			{
				mSearch->mText.Truncate( static_cast<long>( mSearch->mText.Len( )) - 1 );
				Rebuild( true );
			}
			return true;
		}

		// [Doruk-Aksoy] Escape on a non-empty search empties it first, as search boxes do, and leaves on the next press.
		if ( bOnSearch && ( mkey == MKEY_Back ) && mSearch->mText.IsNotEmpty( ))
		{
			mSearch->mText = "";
			Rebuild( true );
			return true;
		}

		if ( bOnSearch && ( mkey == MKEY_Enter ))
			return Super::MenuEvent( MKEY_Down, fromcontroller );

		return Passed( Super::MenuEvent( mkey, fromcontroller ));
	}

	bool MouseEvent( int type, int x, int y )
	{
		Refresh( );
		return Passed( Super::MouseEvent( type, x, y ));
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
	}

protected:
	virtual bool SearchesAllMenus( ) const
	{
		return false;
	}

	// [Doruk-Aksoy] Rows end at this menu's own column, a found row of a wider menu where its menu puts it, so nothing slides as the results change.
	int RowIndent( FOptionMenuItem *item, int indent )
	{
		std::map<FOptionMenuItem *, int>::const_iterator found = mRowMenuIndents.find( item );
		if ( found == mRowMenuIndents.end( ))
			return indent;
		return zx::ComputeMenuSearchRowIndent( indent, found->second, screen->GetWidth( ), CleanWidth_1, CleanXfac_1 );
	}

private:
	bool ShowsOtherMenus( ) const
	{
		return SearchesAllMenus( ) && ( mSearch != NULL ) && ( std::string( mSearch->mText.GetChars( )).find_first_not_of( " \t" ) != std::string::npos );
	}

	// [Doruk-Aksoy] Rows of other menus may be remade by what a row just did (a menu it opened rebuilding on open), so they are gathered again before they are next used.
	bool Passed( bool result )
	{
		if ( ShowsOtherMenus( ))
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
		std::vector<FOptionMenuItemStaticText *> oldTitles;
		oldTitles.swap( mTitles );

		mFiltered.mItems.Clear( );
		mRowMenuIndents.clear( );
		for ( int i = 0; i < mSearchIndex; ++i )
			mFiltered.mItems.Push( all[i] );
		mFiltered.mItems.Push( mSearch );
		mFiltered.mItems.Push( mGap );
		mFiltered.mIndent = mOriginal->mIndent;

		mSearch->mMatches = ShowsOtherMenus( ) ? FillFromAllMenus( ) : FillFromOwnRows( );

		for ( size_t i = 0; i < oldTitles.size( ); ++i )
			delete oldTitles[i];

		if ( bTyped || ( mFiltered.mSelectedItem < 0 ) || ( mFiltered.mSelectedItem >= static_cast<int>( mFiltered.mItems.Size( ))))
		{
			mFiltered.mSelectedItem = mSearchIndex;
			mFiltered.mScrollPos = 0;
		}
	}

	// [Doruk-Aksoy] The menu's own rows below the search row that the filter keeps; how many of them are items.
	int FillFromOwnRows( )
	{
		TArray<FOptionMenuItem *> &all = mOriginal->mItems;
		std::vector<zx::ControlRow> rows;
		for ( unsigned i = mSearchIndex; i < all.Size( ); ++i )
			rows.push_back( RowOf( all[i] ));

		const std::vector<int> kept = zx::ComputeControlFilter( rows, mSearch->mText.GetChars( ));
		int matches = 0;
		for ( size_t i = 0; i < kept.size( ); ++i )
		{
			mFiltered.mItems.Push( all[mSearchIndex + kept[i]] );
			if ( rows[kept[i]].kind == zx::ControlRowKind::Item )
				++matches;
		}
		return matches;
	}

	// [Doruk-Aksoy] The rows of every option menu this one leads to that the search keeps, under their menus' titles; how many of them are items.
	int FillFromAllMenus( )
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

		const std::vector<zx::MenuHit> hits = zx::ComputeMenuSearch( menus, mSearch->mText.GetChars( ));
		int matches = 0;
		for ( size_t i = 0; i < hits.size( ); ++i )
		{
			FOptionMenuDescriptor *od = descs[order[hits[i].menu]];
			if ( hits[i].kind == zx::MenuHitKind::Gap )
				mFiltered.mItems.Push( mGap );
			else if ( hits[i].kind == zx::MenuHitKind::Title )
			{
				mTitles.push_back( new FOptionMenuItemStaticText( menus[hits[i].menu].title.c_str( ), true ));
				mFiltered.mItems.Push( mTitles.back( ));
			}
			else
			{
				mFiltered.mItems.Push( od->mItems[hits[i].row] );
				mRowMenuIndents[od->mItems[hits[i].row]] = od->mIndent;
				if ( menus[hits[i].menu].rows[hits[i].row].kind == zx::ControlRowKind::Item )
					++matches;
			}
		}
		return matches;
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
	FMenuDescriptor **desc = MenuDescriptors.CheckKey( "OptionsMenu" );
	if (( desc != NULL ) && ( *desc != NULL ) && (( *desc )->mType == MDESC_OptionsMenu ) && ( ( *desc )->mClass == NULL ))
		( *desc )->mClass = RUNTIME_CLASS( DFUAOptionsSearchMenu );
}

} // namespace zx
